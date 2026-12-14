// SPDX-License-Identifier: GPL-3.0-only
#include "extension.h"
#include "engine/wrappers.h"
#include "hooks/table_trace.h"
#include "hooks/table_compare.h"
#include <iserver.h>

extern IHLTVServer* g_pHLTVServer;
extern IServer* g_pGameIServer;
extern INetworkStringTableContainer* networkStringTableContainerServer;

#if defined(__linux__)
SH_DECL_HOOK0_void(INetworkStringTableContainer, RemoveAllTables, SH_NOATTRIB, 0);
#endif

namespace sourcetv::trace {
#if defined(__linux__)
namespace {
bool active;
unsigned generation;
const char* const names[] = {"soundprecache", "Scenes", "downloadables", "modelprecache", "genericprecache"};

struct Progress {
	int cursor = 0;
	int startTick = 0;
	int nextTick = 0;
	Counts game, mirror;
};
Progress scans[sizeof(names) / sizeof(names[0])];

struct SavedTable {
	Baseline entries;
	int count = -1;
};
SavedTable saved[MAX_TABLES];
int beforeHook, afterHook;
bool armed, clearing;
using Clock = std::chrono::steady_clock;
Clock::time_point mapEnd, clearStart;

long long Elapsed(Clock::time_point start)
{
	return std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - start).count();
}

void InspectTables(INetworkStringTableContainer& mirror, bool capture)
{
	const char* phase = capture ? "baseline" : "before_clear";
	const int total = mirror.GetNumTables();
	if (total < 0 || total > MAX_TABLES) {
		smutils->LogMessage(myself, "[stv-tables] gen=%u phase=%s invalid_tables=%d", generation, phase, total);
		return;
	}
	for (int id = 0; id < total; ++id) {
		auto* table = mirror.GetTable(id);
		const int count = table ? table->GetNumStrings() : -1;
		if (count < 0 || count > 65535 || count > table->GetMaxStrings() || table->GetTableId() != id) {
			smutils->LogMessage(myself, "[stv-tables] gen=%u phase=%s id=%d unavailable_or_invalid=%d",
				generation, phase, id, count);
			continue;
		}
		auto& prior = saved[id];
		if (capture && prior.count >= 0)
			continue; // Already sampled with the game table at map end.
		if (capture)
			prior.entries.reserve(count);
		Counts now;
		const Baseline empty;
		if (!InspectMirror(*table, count, capture ? empty : prior.entries, now, capture ? &prior.entries : nullptr)) {
			if (capture)
				prior = {};
			smutils->LogMessage(myself, "[stv-tables] gen=%u phase=%s id=%d read_unavailable errno=%d",
				generation, phase, id, errno);
			continue;
		}
		if (capture)
			prior.count = count;
		smutils->LogMessage(myself,
			"[stv-tables] gen=%u phase=%s id=%d table=%.64s baseline=%d count=%d hash=%08x unreadable=%d first_bad=%d long=%d diff=%d first_diff=%d",
			generation, phase, id, table->GetTableName(), prior.count, count, now.digest, now.failures, now.firstFailure,
			now.truncated, prior.count < 0 ? -1 : now.different, now.firstDifferent);
	}
}

void BeforeClear()
{
	if (!armed || clearing)
		RETURN_META(MRES_IGNORED);
	auto* mirror = META_IFACEPTR(INetworkStringTableContainer);
	armed = false;
	clearing = true;
	active = false;
	const auto begin = Clock::now();
	smutils->LogMessage(myself, "[stv-tables] gen=%u phase=clear_enter tables=%d since_end_us=%lld",
		generation, mirror->GetNumTables(), mapEnd == Clock::time_point{} ? -1LL : Elapsed(mapEnd));
	InspectTables(*mirror, false);
	smutils->LogMessage(myself, "[stv-tables] gen=%u phase=clear_ready us=%lld", generation, Elapsed(begin));
	clearStart = Clock::now();
	RETURN_META(MRES_IGNORED);
}

void AfterClear()
{
	if (clearing) {
		clearing = false;
		// Only the container survives RemoveAllTables. Never revisit a table.
		smutils->LogMessage(myself, "[stv-tables] gen=%u phase=clear_return us=%lld tables=%d",
			generation, Elapsed(clearStart), META_IFACEPTR(INetworkStringTableContainer)->GetNumTables());
	}
	RETURN_META(MRES_IGNORED);
}

void Check(const char* phase, Progress* rolling)
{
	if (!active || !g_pGameIServer || !g_pHLTVServer || !networkStringTableContainerServer)
		return;
	auto* base = CBaseServer::FromIHLTVServer(g_pHLTVServer);
	auto* mirror = base ? base->m_StringTables() : nullptr;
	if (!mirror) {
		smutils->LogMessage(myself, "[stv-tables] gen=%u phase=%s mirror=missing", generation, phase);
		return;
	}
	const int tick = g_pGameIServer->GetTick();
	const auto begin = std::chrono::steady_clock::now();
	const bool capture = !rolling && armed && std::strcmp(phase, "map_end") == 0;
	int budget = 768;
	for (unsigned k = 0; k < sizeof(scans)/sizeof(scans[0]); ++k) {
		Progress local;
		auto& p = rolling ? rolling[k] : local;
		if (rolling && (tick < p.nextTick || budget == 0))
			continue;
		auto* a = networkStringTableContainerServer->FindTable(names[k]);
		auto* b = mirror->FindTable(names[k]);
		const int na = a ? a->GetNumStrings() : -1;
		const int nb = b ? b->GetNumStrings() : -1;
		const int limit = na < nb ? na : nb;
		if (limit < 0 || na > a->GetMaxStrings() || nb > b->GetMaxStrings() || na > 65535 || nb > 65535) {
			smutils->LogMessage(myself, "[stv-tables] gen=%u phase=%s tick=%d table=%s unavailable_or_invalid=%d/%d",
				generation, phase, tick, names[k], na, nb);
			p = {};
			p.nextTick = tick + 120;
			continue;
		}
		if (p.cursor > limit)
			p = {};
		if (p.cursor == 0)
			p.startTick = tick;
		const int stop = rolling && limit > p.cursor + budget ? p.cursor + budget : limit;
		const int id = b->GetTableId();
		auto* saving = capture && na == nb && id >= 0 && id < MAX_TABLES ? &saved[id] : nullptr;
		if (saving) {
			saving->entries.clear();
			saving->entries.reserve(nb);
		}
		if (!Compare(*a, *b, p.cursor, stop, p.game, p.mirror, saving ? &saving->entries : nullptr)) {
			if (saving)
				*saving = {};
			smutils->LogMessage(myself, "[stv-tables] gen=%u phase=%s read_unavailable errno=%d", generation, phase, errno);
			active = false;
			return;
		}
		if (saving)
			saving->count = nb;
		budget -= stop - p.cursor;
		const bool anomaly = p.game.failures || p.mirror.failures || p.game.different;
		if (stop == limit || anomaly) {
			smutils->LogMessage(myself,
				"[stv-tables] gen=%u phase=%s ticks=%d..%d table=%s count=%d/%d checked=%d hash=%08x/%08x unreadable=%d/%d first_bad=%d/%d long=%d/%d diff=%d first_diff=%d",
				generation, phase, p.startTick, tick, names[k], na, nb, stop, p.game.digest, p.mirror.digest,
				p.game.failures, p.mirror.failures, p.game.firstFailure, p.mirror.firstFailure,
				p.game.truncated, p.mirror.truncated, p.game.different, p.game.firstDifferent);
			p = {};
			p.nextTick = tick + 120;
		} else {
			p.cursor = stop;
		}
	}
	if (capture)
		InspectTables(*mirror, true);
	if (!rolling) {
		const auto elapsed = std::chrono::steady_clock::now() - begin;
		smutils->LogMessage(myself, "[stv-tables] gen=%u phase=%s tick=%d us=%lld", generation, phase, tick,
			static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(elapsed).count()));
	}
}
} // namespace

bool Enabled()
{
	char path[PLATFORM_MAX_PATH];
	smutils->BuildPath(Path_SM, path, sizeof(path), "data/stv_tables_dev.enable");
	return access(path, F_OK) == 0;
}

void Shutdown()
{
	active = armed = clearing = false;
	if (beforeHook)
		SH_REMOVE_HOOK_ID(beforeHook);
	if (afterHook)
		SH_REMOVE_HOOK_ID(afterHook);
	beforeHook = afterHook = 0;
	for (auto& table : saved)
		table = {};
	mapEnd = {};
}

void MasterReady()
{
	if (armed)
		smutils->LogMessage(myself, "[stv-tables] gen=%u phase=clear_not_observed", generation);
	Shutdown();
	if (!Enabled() || !g_pGameIServer || !g_pHLTVServer)
		return;
	const char* map = g_pGameIServer->GetMapName();
	if (!map || std::strcmp(map, "dkr_m1_motel") != 0)
		return;
	for (auto& scan : scans)
		scan = {};
	++generation;
	active = true;
	smutils->LogMessage(myself, "[stv-tables] v=3 gen=%u map=%s spawn=%d", generation, map, g_pGameIServer->GetSpawnCount());
	auto* base = CBaseServer::FromIHLTVServer(g_pHLTVServer);
	auto* mirror = base ? base->m_StringTables() : nullptr;
	if (mirror && mirror != networkStringTableContainerServer) {
		beforeHook = SH_ADD_HOOK(INetworkStringTableContainer, RemoveAllTables, mirror, SH_STATIC(&BeforeClear), false);
		afterHook = SH_ADD_HOOK(INetworkStringTableContainer, RemoveAllTables, mirror, SH_STATIC(&AfterClear), true);
	}
	if (!beforeHook || !afterHook) {
		smutils->LogMessage(myself, "[stv-tables] gen=%u phase=clear_hook_unavailable", generation);
		Shutdown();
		return;
	}
	armed = true;
	Snapshot("master_ready");
}
void Snapshot(const char* phase)
{
	Check(phase, nullptr);
	if (armed && std::strcmp(phase, "map_end") == 0)
		mapEnd = Clock::now();
}
void Frame() { if (active) Check("scan", scans); }
void End() { active = false; }
#else
bool Enabled() { return false; }
void MasterReady() {}
void Snapshot(const char*) {}
void Frame() {}
void End() {}
void Shutdown() {}
#endif
} // namespace sourcetv::trace
