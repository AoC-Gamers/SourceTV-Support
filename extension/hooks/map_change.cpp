// SPDX-License-Identifier: GPL-3.0-only
#include "extension.h"
#include "hooks/table_trace.h"

#include <am-string.h>
#include <iserver.h>
#include <utility>

extern SMExtension g_Extension;
extern IHLTVServer* g_pHLTVServer;
extern IServer* g_pGameIServer;

SH_DECL_HOOK2_void(IVEngineServer, ChangeLevel, SH_NOATTRIB, 0, const char*, const char*);

namespace {

using Clock = std::chrono::steady_clock;
constexpr auto broadcastGrace = std::chrono::seconds(5);

void RemoveMapChangeHook(int id)
{
	SH_REMOVE_HOOK_ID(id);
}

void RemoveMapChangeFrameHook(GAME_FRAME_HOOK callback)
{
	smutils->RemoveGameFrameHook(callback);
}

float ConfiguredDelay()
{
	static ConVarRef delayMapChange("tv_delaymapchange"), delay("tv_delay");
	return delayMapChange.IsValid() && delayMapChange.GetBool() && delay.IsValid() ? delay.GetFloat() : 0.0f;
}

IServer* ActiveBroadcast()
{
	if (!g_pHLTVServer || !g_pHLTVServer->IsMasterProxy())
		return nullptr;
	auto* broadcast = g_pHLTVServer->GetBaseServer();
	return broadcast && broadcast->IsActive() ? broadcast : nullptr;
}

} // namespace

bool SMExtension::HookMapChange(char* error, size_t maxlength)
{
	const int hook = SH_ADD_HOOK(IVEngineServer, ChangeLevel, engine,
		SH_MEMBER(this, &SMExtension::Handler_ChangeLevel), false);
	if (!m_Resources.Take<RemoveMapChangeHook>(m_MapChangeHook, hook)) {
		ke::SafeStrcpy(error, maxlength, "Unable to hook IVEngineServer::ChangeLevel");
		return false;
	}

	smutils->AddGameFrameHook(OnMapChangeFrame);
	if (!m_Resources.Take<RemoveMapChangeFrameHook>(m_MapChangeFrameHook, &OnMapChangeFrame)) {
		ke::SafeStrcpy(error, maxlength, "Unable to track the SourceTV map change frame hook");
		return false;
	}
	return true;
}

void SMExtension::Handler_ChangeLevel(const char* map, const char* landmark)
{
	if (!m_Lifecycle.IsActive() || !g_pGameIServer->IsActive() || !map || !*map)
		RETURN_META(MRES_IGNORED);

	sourcetv::trace::Snapshot("change_request");
	const int spawnCount = g_pGameIServer->GetSpawnCount();
	const float delay = ConfiguredDelay();
	auto* broadcast = ActiveBroadcast();
	if (!(delay > 0.0f) || !broadcast) {
		m_MapChange.reset();
		RETURN_META(MRES_IGNORED);
	}

	// Repeated requests during intermission must not move the cutoff forward.
	if (m_MapChange && m_MapChange->spawnCount == spawnCount)
		RETURN_META(MRES_SUPERCEDE);
	m_MapChange.reset();

	const int lastTick = g_pGameIServer->GetTick();
	if (broadcast->GetTick() >= lastTick)
		RETURN_META(MRES_IGNORED);

	const auto timeout = std::chrono::duration<float>(delay) + broadcastGrace;
	m_MapChange = MapChange{map, landmark ? std::optional<std::string>(landmark) : std::nullopt,
		spawnCount, lastTick, Clock::now() + std::chrono::duration_cast<Clock::duration>(timeout)};
	RETURN_META(MRES_SUPERCEDE);
}

void SMExtension::OnMapChangeFrame(bool /*simulating*/)
{
	auto& extension = g_Extension;
	if (extension.m_Lifecycle.IsActive())
		sourcetv::trace::Frame();
	if (!extension.m_MapChange)
		return;

	const auto& change = *extension.m_MapChange;
	if (!g_pGameIServer->IsActive() || g_pGameIServer->GetSpawnCount() != change.spawnCount) {
		extension.m_MapChange.reset();
		return;
	}

	auto* broadcast = ActiveBroadcast();
	if (!broadcast || !(ConfiguredDelay() > 0.0f) || broadcast->GetTick() >= change.lastTick) {
		extension.ResumeMapChange();
	} else if (Clock::now() >= change.deadline) {
		smutils->LogError(myself, "SourceTV did not reach tick %d before the map change timeout (at tick %d)",
			change.lastTick, broadcast->GetTick());
		extension.ResumeMapChange();
	}
}

void SMExtension::ResumeMapChange()
{
	auto change = std::exchange(m_MapChange, std::nullopt);
	if (change && g_pGameIServer->IsActive() && g_pGameIServer->GetSpawnCount() == change->spawnCount) {
		SH_CALL(engine, &IVEngineServer::ChangeLevel)(change->map.c_str(),
			change->landmark ? change->landmark->c_str() : nullptr);
	}
}
