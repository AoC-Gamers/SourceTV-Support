// SPDX-License-Identifier: GPL-3.0-only
#include "extension.h"
#include "hooks/muzzle_light.h"

#if defined(__linux__) && defined(__i386__) && SOURCE_ENGINE == SE_LEFT4DEAD2

#include <algorithm>
#include <array>
#include <basehandle.h>
#include <cstring>
#include <igameevents.h>
#include <irecipientfilter.h>

extern IHLTVServer* g_pHLTVServer;

namespace sourcetv::muzzle_light {
namespace {

using GetAttachment = bool (*)(CBaseEntity*, const char*, Vector&, QAngle&);
using SendLight = void (*)(IRecipientFilter&, float, const Vector*, int, int, int, int, float, float, float);

constexpr std::array shotguns{"pumpshotgun", "shotgun_chrome", "autoshotgun", "shotgun_spas"};
constexpr int EngineBuild = 10097;

IGameEventManager2* events = nullptr;
ConVar* enabled = nullptr;
GetAttachment getAttachment = nullptr;
SendLight sendLight = nullptr;
int activeWeaponOffset = 0;
unsigned sent = 0;
unsigned withoutMuzzle = 0;
int lastShooter = 0;
Vector lastOrigin(0, 0, 0);

class TVRecipient final : public IRecipientFilter {
public:
	explicit TVRecipient(int index) : index(index) {}
	bool IsReliable() const override { return false; }
	bool IsInitMessage() const override { return false; }
	int GetRecipientCount() const override { return 1; }
	int GetRecipientIndex(int slot) const override { return slot == 0 ? index : -1; }

private:
	int index;
};

class ShotListener final : public IGameEventListener2 {
public:
	int GetEventDebugID() override { return EVENT_DEBUG_ID_INIT; }

	void FireGameEvent(IGameEvent* event) override
	{
		if (!enabled->GetBool() || !g_pHLTVServer || !g_pHLTVServer->IsMasterProxy())
			return;
		const char* weaponName = event->GetString("weapon");
		if (std::none_of(shotguns.begin(), shotguns.end(), [weaponName](const char* name) {
			return std::strcmp(name, weaponName) == 0;
		}))
			return;

		const int tvIndex = g_pHLTVServer->GetHLTVSlot() + 1;
		const int shooter = playerhelpers->GetClientOfUserId(event->GetInt("userid"));
		if (tvIndex <= 0 || tvIndex > playerhelpers->GetMaxClients() || shooter <= 0)
			return;
		auto* tv = playerhelpers->GetGamePlayer(tvIndex);
		auto* player = gamehelpers->ReferenceToEntity(shooter);
		if (!tv || !tv->IsSourceTV() || !player)
			return;

		unsigned long activeWeaponHandle;
		std::memcpy(&activeWeaponHandle, reinterpret_cast<const char*>(player) + activeWeaponOffset, sizeof(activeWeaponHandle));
		const CBaseHandle handle(activeWeaponHandle);
		if (!handle.IsValid())
			return;
		auto* weapon = gamehelpers->ReferenceToEntity(handle.GetEntryIndex());
		if (!weapon)
			return;
		const char* classname = gamehelpers->GetEntityClassname(weapon);
		if (!classname || std::strncmp(classname, "weapon_", 7) || std::strcmp(classname + 7, weaponName))
			return;

		Vector origin;
		QAngle angles;
		if (!getAttachment(weapon, "muzzle_flash", origin, angles) || !origin.IsValid()) {
			++withoutMuzzle;
			return;
		}
		TVRecipient filter(tvIndex);
		sendLight(filter, 0.0f, &origin, 255, 100, 35, 5, 230.0f, 0.55f, 400.0f);
		++sent;
		lastShooter = shooter;
		lastOrigin = origin;
	}
} listener;

CON_COMMAND(sourcetv_muzzle_light_status, "Report experimental SourceTV muzzle lights")
{
	META_CONPRINTF("[STVS] Muzzle light enabled=%d sent=%u missing_attachment=%u shooter=%d muzzle=(%.1f %.1f %.1f)\n",
		enabled && enabled->GetBool(), sent, withoutMuzzle, lastShooter, lastOrigin.x, lastOrigin.y, lastOrigin.z);
}

void* Resolve(IGameConfig* config, const char* key, const char* library)
{
	void* address = nullptr;
	const bool present = config->GetMemSig(key, &address);
	if (!address) {
		META_CONPRINTF("[STVS] " GAMEDATA_FILE ".txt Signatures \"%s\" [linux, %s]: %s; muzzle light disabled\n",
			key, library, present ? "selector did not match" : "key missing");
	}
	return address;
}

} // namespace

void Start()
{
	IGameConfig* config = nullptr;
	char error[256]{};
	if (!gameconfs->LoadGameConfigFile(GAMEDATA_FILE, &config, error, sizeof(error))) {
		META_CONPRINTF("[STVS] Muzzle light disabled: " GAMEDATA_FILE ".txt: %s\n", error);
		if (config)
			gameconfs->CloseGameConfigFile(config);
		return;
	}
	auto buildNumber = reinterpret_cast<int (*)()>(Resolve(config, "build_number", "engine"));
	getAttachment = reinterpret_cast<GetAttachment>(Resolve(config, "CBaseAnimating::GetAttachmentByName", "server"));
	sendLight = reinterpret_cast<SendLight>(Resolve(config, "TE_DynamicLight", "server"));
	gameconfs->CloseGameConfigFile(config);
	if (!buildNumber || !getAttachment || !sendLight)
		return;
	if (buildNumber() != EngineBuild) {
		META_CONPRINTF("[STVS] Muzzle light disabled: engine build %d, expected %d\n", buildNumber(), EngineBuild);
		return;
	}
	sm_sendprop_info_t weapon{};
	if (!gamehelpers->FindSendPropInfo("CTerrorPlayer", "m_hActiveWeapon", &weapon)) {
		META_CONPRINTF("[STVS] Muzzle light disabled: CTerrorPlayer::m_hActiveWeapon is unavailable\n");
		return;
	}
	activeWeaponOffset = weapon.actual_offset;
	auto* manager = static_cast<IGameEventManager2*>(g_SMAPI->GetEngineFactory()(INTERFACEVERSION_GAMEEVENTSMANAGER2, nullptr));
	if (!manager || !manager->AddListener(&listener, "weapon_fire", true)) {
		META_CONPRINTF("[STVS] Muzzle light disabled: weapon_fire is unavailable\n");
		return;
	}
	events = manager;
	static ConVar value("tv_muzzle_light", "0", FCVAR_NONE, "Send experimental shotgun lights to SourceTV");
	enabled = &value;
	g_pCVar->RegisterConCommand(enabled);
	g_pCVar->RegisterConCommand(&sourcetv_muzzle_light_status_command);
}

void Stop()
{
	if (!enabled)
		return;
	events->RemoveListener(&listener);
	g_pCVar->UnregisterConCommand(&sourcetv_muzzle_light_status_command);
	g_pCVar->UnregisterConCommand(enabled);
	events = nullptr;
	enabled = nullptr;
}

} // namespace sourcetv::muzzle_light

#else

namespace sourcetv::muzzle_light {
void Start() {}
void Stop() {}
}

#endif
