// SPDX-License-Identifier: GPL-3.0-only
#include "extension.h"
#include "hooks/survivor_arms.h"

#if defined(__linux__) && defined(__i386__)

#include "engine/wrappers.h"
#include "engine/visual_bindings.h"
#include "survivor_models.generated.h"

#include <CDetour/detours.h>
#include <am-string.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <map>
#include <vector>

extern CGlobalVars* gpGlobals;
extern IHLTVServer* g_pHLTVServer;
extern INetworkStringTableContainer* networkStringTableContainerServer;

namespace sourcetv::arms {
namespace {

constexpr char ConfigName[] = GAMEDATA_FILE;
using namespace sourcetv::visual;
constexpr int SizeOfPack = 52;
static_assert(sizeof(CClientFrame) == FrameSnapshot + sizeof(void*));
static_assert(sizeof(PackedEntity) == SizeOfPack);

using Encode = bool (*)(const SendTable*, const void*, bf_write*, int,
	CUtlMemory<CSendProxyRecipients, int>*, bool);
using CalcDelta = int (*)(const SendTable*, const void*, int, const void*, int, int*, int, int);
using GetPack = PackedEntity* (*)(void*, const CFrameSnapshot*, int);
// The local Linux compiler passes CEntityWriteInfo in EAX in this build.
using DetermineUpdate = void (__attribute__((regparm(1))) *)(void*);

Encode encode = nullptr;
CalcDelta calcDelta = nullptr;
GetPack getPack = nullptr;
void* snapshotManager = nullptr;
DetermineUpdate determineUpdate = nullptr;
SendProp* bodyProp = nullptr;
SendVarProxyFn originalBodyProxy = nullptr;
sm_sendprop_info_t playerModel{}, playerViewmodel{}, weaponModel{};
int viewHandleOffset = 0;
ConVar* enabled = nullptr;

template<class T>
T Read(const void* object, int offset)
{
	T value;
	std::memcpy(&value, static_cast<const char*>(object) + offset, sizeof(value));
	return value;
}

template<class T>
void Write(void* object, int offset, T value)
{
	std::memcpy(static_cast<char*>(object) + offset, &value, sizeof(value));
}

struct Selection {
	const PackedEntity* original;
	std::vector<uint32_t> data;
};

struct Frame {
	const CFrameSnapshot* snapshot;
	std::map<int, Selection> choices;
};

std::map<int, Frame> frames;
std::map<const SendTable*, int> bodyIndices;

struct Encoding {
	int entity;
	int body;
	bool applied = false;
};

using ShadowPack = std::array<uint32_t, SizeOfPack / sizeof(uint32_t)>;
struct Sending {
	ShadowPack from, to;
	const SendTable* enteringTable = nullptr;
	int enteringEntity = -1;
};

thread_local Encoding* activeEncoding = nullptr;
thread_local Sending* activeSend = nullptr;
unsigned captured = 0;
unsigned sent = 0;
bool loggedMismatch = false;

void BodyProxy(const SendProp* prop, const void* object, const void* field, DVariant* result,
	int element, int entity)
{
	originalBodyProxy(prop, object, field, result, element, entity);
	if (activeEncoding && activeEncoding->entity == entity && result->m_Int == 0) {
		result->m_Int = activeEncoding->body;
		activeEncoding->applied = true;
	}
}

const Selection* Find(const CFrameSnapshot* snapshot, int entity, const PackedEntity* pack)
{
	if (!snapshot || !pack)
		return nullptr;
	const auto frame = frames.find(Read<int>(snapshot, SnapshotTick));
	if (frame == frames.end() || frame->second.snapshot != snapshot)
		return nullptr;
	const auto found = frame->second.choices.find(entity);
	return found != frame->second.choices.end() && found->second.original == pack ? &found->second : nullptr;
}

PackedEntity* Substitute(ShadowPack& shadow, const PackedEntity* original, const Selection* selection)
{
	std::memcpy(shadow.data(), original, SizeOfPack);
	// The engine falls back to comparing the two payloads when the change list is absent.
	Write(shadow.data(), PackChangeList, static_cast<IChangeFrameList*>(nullptr));
	if (selection) {
		Write(shadow.data(), PackData, selection->data.data());
		Write(shadow.data(), PackBits, static_cast<int>(selection->data.size() * 32));
	}
	return reinterpret_cast<PackedEntity*>(shadow.data());
}

void __attribute__((regparm(1))) Determine(void* info)
{
	if (!activeSend) {
		determineUpdate(info);
		return;
	}
	const auto* to = Read<PackedEntity*>(info, ToPack);
	const int toIndex = Read<int>(info, ToIndex);
	const auto* table = to && to->m_pServerClass ? to->m_pServerClass->m_pTable : nullptr;
	const bool isViewmodel = table && bodyIndices.find(table) != bodyIndices.end();
	activeSend->enteringTable = isViewmodel ? table : nullptr;
	activeSend->enteringEntity = toIndex;
	if (isViewmodel && toIndex >= 1 && toIndex < MAX_EDICTS) {
		const auto* from = Read<PackedEntity*>(info, FromPack);
		const bool sameEntity = Read<int>(info, FromIndex) == toIndex;
		const auto* next = Find(Read<CFrameSnapshot*>(info, ToSnapshot), toIndex, to);
		const auto* previous = sameEntity ? Find(Read<CFrameSnapshot*>(info, FromSnapshot), toIndex, from) : nullptr;
		if (next || previous) {
			Write(info, ToPack, Substitute(activeSend->to, to, next));
			if (sameEntity && from)
				Write(info, FromPack, Substitute(activeSend->from, from, previous));
			if (next)
				++sent;
		}
	}
	determineUpdate(info);
}

DETOUR_DECL_MEMBER1(SendTVSnapshot, void, CClientFrame*, frame)
{
	// CBaseClient's IClient interface follows its event listener vptr on Linux x86.
	auto* client = reinterpret_cast<IClient*>(reinterpret_cast<char*>(this) + sizeof(void*));
	if (!g_pHLTVServer || client->GetServer() != g_pHLTVServer->GetBaseServer() || frames.empty()) {
		DETOUR_MEMBER_CALL(SendTVSnapshot)(frame);
		return;
	}
	Sending sending;
	auto* outer = activeSend;
	activeSend = &sending;
	DETOUR_MEMBER_CALL(SendTVSnapshot)(frame);
	activeSend = outer;
}

DETOUR_DECL_STATIC7(WriteAllProps, void, const SendTable*, table, const void*, from, int, fromBits,
	const void*, to, int, toBits, int, entity, bf_write*, buffer)
{
	// An instance baseline can predate the client-facing variant. Send a complete viewmodel
	// when it enters the PVS so the body is applied even when the engine's baseline is zero.
	constexpr uint32_t noProps = 0x7FFE;
	if (activeSend && table == activeSend->enteringTable && entity == activeSend->enteringEntity) {
		from = &noProps;
		fromBits = 32;
	}
	DETOUR_STATIC_CALL(WriteAllProps)(table, from, fromBits, to, toBits, entity, buffer);
}

struct Detour {
	Symbol symbol;
	void* callback;
	void** trampoline;
	CDetour* hook = nullptr;
};

Detour detours[] = {
	{ { "CHLTVClient::SendSnapshot", "_ZN11CHLTVClient12SendSnapshotEP12CClientFrame", Binding::SendSnapshot },
		GET_MEMBER_CALLBACK(SendTVSnapshot), GET_MEMBER_TRAMPOLINE(SendTVSnapshot) },
	{ { "SV_DetermineUpdateType", "_ZL22SV_DetermineUpdateTypeR16CEntityWriteInfo", Binding::DetermineUpdate },
		reinterpret_cast<void*>(&Determine), reinterpret_cast<void**>(&determineUpdate) },
	{ { "SendTable_WriteAllDeltaProps", "_Z28SendTable_WriteAllDeltaPropsPK9SendTablePKviS3_iiP8bf_write" },
		GET_STATIC_CALLBACK(WriteAllProps), GET_STATIC_TRAMPOLINE(WriteAllProps) },
};

bool FindProps()
{
	sm_sendprop_info_t body{};
	if (!gamehelpers->FindSendPropInfo("CTerrorPlayer", "m_nModelIndex", &playerModel) ||
		!gamehelpers->FindSendPropInfo("CTerrorPlayer", "m_hViewModel", &playerViewmodel) ||
		!gamehelpers->FindSendPropInfo("CTerrorViewModel", "m_nModelIndex", &weaponModel) ||
		!gamehelpers->FindSendPropInfo("CTerrorViewModel", "m_nBody", &body))
		return false;
	if (!playerModel.prop || !weaponModel.prop || !body.prop || !playerViewmodel.prop ||
		playerModel.prop->GetType() != DPT_Int || weaponModel.prop->GetType() != DPT_Int ||
		!playerModel.actual_offset || !weaponModel.actual_offset ||
		body.prop->GetType() != DPT_Int || !body.prop->GetProxyFn())
		return false;
	const auto* array = playerViewmodel.prop;
	const SendProp* slot = nullptr;
	if (array->GetType() == DPT_Array && array->GetNumElements() > 0)
		slot = array->GetArrayProp();
	else if (array->GetType() == DPT_DataTable && array->GetDataTable() && array->GetDataTable()->GetNumProps() > 0)
		slot = array->GetDataTable()->GetProp(0);
	if (!slot || slot->GetType() != DPT_Int)
		return false;
	if (!ValidHandleOffset(playerViewmodel.actual_offset, slot->GetOffset())) {
		META_CONPRINTF("[STVS] Invalid m_hViewModel offset (table=%u, slot=%d)\n",
			playerViewmodel.actual_offset, slot->GetOffset());
		return false;
	}
	viewHandleOffset = playerViewmodel.actual_offset + slot->GetOffset();
	bodyProp = body.prop;
	return true;
}

int ModelIndex(const void* entity, const sm_sendprop_info_t& prop)
{
	return Read<short>(entity, prop.actual_offset);
}

int Survivor(const char* model)
{
	if (model) {
		for (size_t index = 0; index < std::size(SurvivorModels); ++index) {
			if (strcasecmp(model, SurvivorModels[index]) == 0)
				return static_cast<int>(index + 1);
		}
	}
	return 0;
}

bool Weapon(const char* model)
{
	if (model) {
		for (auto* supported : WeaponModels) {
			if (strcasecmp(model, supported) == 0)
				return true;
		}
	}
	return false;
}

void CaptureModel(Frame& frame, int index, IServerUnknown* entity, int body)
{
	const auto* original = getPack(snapshotManager, frame.snapshot, index);
	if (!original || !original->m_pServerClass)
		return;
	const auto bits = Read<int>(original, PackBits);
	const auto* stock = Read<const void*>(original, PackData);
	if (!stock || bits <= 0 || bits > MAX_PACKEDENTITY_DATA * 8)
		return;
	const auto* table = original->m_pServerClass->m_pTable;
	std::array<uint32_t, MAX_PACKEDENTITY_DATA / sizeof(uint32_t)> encoded{};
	bf_write writer(encoded.data(), sizeof(encoded));
	Encoding selection{index, body};
	activeEncoding = &selection;
	const bool encodedOk = encode(table, entity, &writer, index, nullptr, false);
	activeEncoding = nullptr;
	if (!encodedOk || !selection.applied || writer.IsOverflowed())
		return;
	const int words = (writer.GetNumBitsWritten() + 31) / 32;
	std::array<int, MAX_DATATABLE_PROPS> changed{};
	std::array<int, MAX_DATATABLE_PROPS> reverse{};
	auto bodyIndex = bodyIndices.find(table);
	if (bodyIndex == bodyIndices.end()) {
		std::array<uint32_t, MAX_PACKEDENTITY_DATA / sizeof(uint32_t)> neutral{};
		bf_write reference(neutral.data(), sizeof(neutral));
		if (!encode(table, entity, &reference, index, nullptr, false) || reference.IsOverflowed())
			return;
		const int neutralBits = ((reference.GetNumBitsWritten() + 31) / 32) * 32;
		const int diff = calcDelta(table, neutral.data(), neutralBits, encoded.data(), words * 32,
			changed.data(), changed.size(), index);
		if (diff != 1)
			return;
		bodyIndex = bodyIndices.emplace(table, changed[0]).first;
	}
	const int n = calcDelta(table, stock, bits, encoded.data(), words * 32, changed.data(), changed.size(), index);
	const int m = calcDelta(table, encoded.data(), words * 32, stock, bits, reverse.data(), reverse.size(), index);
	if (n != 1 || m != 1 || changed[0] != bodyIndex->second || reverse[0] != bodyIndex->second) {
		if (!loggedMismatch) {
			META_CONPRINTF("[STVS] Survivor arms skipped a viewmodel whose frame differed in other properties (%d/%d)\n", n, m);
			loggedMismatch = true;
		}
		return;
	}
	frame.choices.emplace(index, Selection{original, {encoded.begin(), encoded.begin() + words}});
	++captured;
}

CON_COMMAND(sourcetv_survivor_arms_status, "Report native survivor arms capture and SourceTV send counts")
{
	META_CONPRINTF("[STVS] Survivor arms native hooks=%s enabled=%d captured=%u sent=%u frames=%zu\n",
		bodyProp && originalBodyProxy ? "ready" : "unavailable", enabled && enabled->GetBool(), captured, sent, frames.size());
}

} // namespace

void Start()
{
	static ConVar armsEnabled("tv_survivor_arms", "1", FCVAR_NONE, "Select survivor arms in the SourceTV stream");
	IGameConfig* config = nullptr;
	char error[256]{};
	if (!gameconfs->LoadGameConfigFile(ConfigName, &config, error, sizeof(error))) {
		META_CONPRINTF("[STVS] Survivor arms disabled: %s.txt: %s\n", ConfigName, error);
		if (config)
			gameconfs->CloseGameConfigFile(config);
		return;
	}
	auto* encoder = Resolve(config, Module::Engine,
		{"SendTable_Encode", "_Z16SendTable_EncodePK9SendTablePKvP8bf_writeiP10CUtlMemoryI20CSendProxyRecipientsiEb"});
	auto* calculator = Resolve(config, Module::Engine,
		{"SendTable_CalcDelta", "_Z19SendTable_CalcDeltaPK9SendTablePKviS3_iPiii"});
	auto* getter = Resolve(config, Module::Engine,
		{"CFrameSnapshotManager::GetPackedEntity", "_ZN21CFrameSnapshotManager15GetPackedEntityEP14CFrameSnapshoti"});
	auto* manager = Resolve(config, Module::Engine,
		{"g_FrameSnapshotManager", "_ZL22g_FrameSnapshotManager", Binding::Data});
	std::array<void*, std::size(detours)> targets{};
	for (std::size_t i = 0; i < targets.size(); ++i)
		targets[i] = Resolve(config, Module::Engine, detours[i].symbol);
	gameconfs->CloseGameConfigFile(config);
	if (!encoder || !calculator || !getter || !manager ||
		std::find(targets.begin(), targets.end(), nullptr) != targets.end())
		return;
	if (!FindProps()) {
		META_CONPRINTF("[STVS] Survivor arms disabled: incompatible CTerrorPlayer/CTerrorViewModel sendprops\n");
		return;
	}
	for (std::size_t i = 0; i < targets.size(); ++i) {
		auto& detour = detours[i];
		detour.hook = CDetourManager::CreateDetour(detour.callback, detour.trampoline, targets[i]);
		if (!detour.hook) {
			META_CONPRINTF("[STVS] Survivor arms disabled: could not prepare %s\n", detour.symbol.key);
			Stop();
			return;
		}
	}
	for (auto& detour : detours) {
		detour.hook->EnableDetour();
		if (!detour.hook->IsEnabled()) {
			META_CONPRINTF("[STVS] Survivor arms disabled: could not enable %s\n", detour.symbol.key);
			Stop();
			return;
		}
	}
	snapshotManager = manager;
	enabled = &armsEnabled;
	g_pCVar->RegisterConCommand(enabled);
	g_pCVar->RegisterConCommand(&sourcetv_survivor_arms_status_command);
	encode = reinterpret_cast<Encode>(encoder);
	calcDelta = reinterpret_cast<CalcDelta>(calculator);
	getPack = reinterpret_cast<GetPack>(getter);
	originalBodyProxy = bodyProp->GetProxyFn();
	bodyProp->SetProxyFn(&BodyProxy);
	META_CONPRINTF("[STVS] Survivor arms native hooks ready (tv_survivor_arms)\n");
}

void Stop()
{
	if (originalBodyProxy && bodyProp->GetProxyFn() == &BodyProxy)
		bodyProp->SetProxyFn(originalBodyProxy);
	originalBodyProxy = nullptr;
	bodyProp = nullptr;
	for (auto it = std::rbegin(detours); it != std::rend(detours); ++it) {
		if (it->hook) {
			it->hook->Destroy();
			it->hook = nullptr;
		}
	}
	encode = nullptr;
	calcDelta = nullptr;
	getPack = nullptr;
	snapshotManager = nullptr;
	determineUpdate = nullptr;
	bodyIndices.clear();
	ClearFrames();
	if (enabled) {
		g_pCVar->UnregisterConCommand(&sourcetv_survivor_arms_status_command);
		g_pCVar->UnregisterConCommand(enabled);
		enabled = nullptr;
	}
}

void ClearFrames()
{
	frames.clear();
	loggedMismatch = false;
}

void Capture(CHLTVServer* server, CClientFrame* clientFrame)
{
	if (!bodyProp || !enabled || !enabled->GetBool() || !clientFrame || !g_pHLTVServer || !g_pHLTVServer->IsMasterProxy() ||
		server != CHLTVServer::FromBaseServer(CBaseServer::FromIHLTVServer(g_pHLTVServer)))
		return;
	const auto* snapshot = Read<CFrameSnapshot*>(clientFrame, FrameSnapshot);
	if (!snapshot || Read<int>(snapshot, SnapshotTick) != clientFrame->tick_count)
		return;
	auto* models = networkStringTableContainerServer->FindTable("modelprecache");
	if (!models)
		return;
	const auto nameAt = [models](int index) {
		return index > 0 && index < models->GetNumStrings() ? models->GetString(index) : nullptr;
	};
	Frame frame{snapshot, {}};
	for (int client = 1; client <= playerhelpers->GetMaxClients(); ++client) {
		auto* player = playerhelpers->GetGamePlayer(client);
		if (!player || !player->IsInGame())
			continue;
		auto* info = player->GetPlayerInfo();
		auto* playerEdict = player->GetEdict();
		auto* entity = playerEdict ? playerEdict->GetUnknown() : nullptr;
		if (!info || !entity || info->GetTeamIndex() != 2 || info->IsDead())
			continue;
		const int body = Survivor(nameAt(ModelIndex(entity, playerModel)));
		if (!body)
			continue;
		CBaseHandle handle(Read<unsigned long>(entity, viewHandleOffset));
		auto* edict = gamehelpers->GetHandleEntity(handle);
		auto* viewmodel = edict ? edict->GetUnknown() : nullptr;
		const char* model = viewmodel ? nameAt(ModelIndex(viewmodel, weaponModel)) : nullptr;
		if (!Weapon(model))
			continue;
		const int index = gamehelpers->IndexOfEdict(edict);
		if (index > playerhelpers->GetMaxClients() && index < MAX_EDICTS)
			CaptureModel(frame, index, viewmodel, body);
	}
	if (!frame.choices.empty())
		frames.insert_or_assign(clientFrame->tick_count, std::move(frame));
	// SourceTV delay is bounded to 120 seconds. Retain additional frames for deltas.
	const int retentionTicks = static_cast<int>(150.0f / gpGlobals->interval_per_tick);
	frames.erase(frames.begin(), frames.lower_bound(clientFrame->tick_count - retentionTicks));
}

} // namespace sourcetv::arms

#else

namespace sourcetv::arms {
void Start() {}
void Stop() {}
void ClearFrames() {}
void Capture(CHLTVServer*, CClientFrame*) {}
} // namespace sourcetv::arms

#endif
