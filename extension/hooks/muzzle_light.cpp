// SPDX-License-Identifier: GPL-3.0-only
#include "extension.h"
#include "hooks/muzzle_light.h"

#if defined(__linux__) && defined(__i386__) && SOURCE_ENGINE == SE_LEFT4DEAD2

#include "engine/visual_bindings.h"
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
		if (!enabled || !enabled->GetBool() || !g_pHLTVServer || !g_pHLTVServer->IsMasterProxy())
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
	auto* attachment = visual::Resolve(config, visual::Module::Server,
		{"CBaseAnimating::GetAttachmentByName", "_ZN14CBaseAnimating13GetAttachmentEPKcR6VectorR6QAngle"});
	auto* light = visual::Resolve(config, visual::Module::Server,
		{"TE_DynamicLight", "_Z15TE_DynamicLightR16IRecipientFilterfPK6Vectoriiiifff"});
	gameconfs->CloseGameConfigFile(config);
	if (!attachment || !light)
		return;
	sm_sendprop_info_t weapon{};
	if (!gamehelpers->FindSendPropInfo("CTerrorPlayer", "m_hActiveWeapon", &weapon) ||
		!weapon.prop || weapon.prop->GetType() != DPT_Int || !visual::ValidHandleOffset(weapon.actual_offset, 0)) {
		META_CONPRINTF("[STVS] Muzzle light disabled: CTerrorPlayer::m_hActiveWeapon is unavailable\n");
		return;
	}
	auto* manager = static_cast<IGameEventManager2*>(g_SMAPI->GetEngineFactory()(INTERFACEVERSION_GAMEEVENTSMANAGER2, nullptr));
	if (!manager || !manager->AddListener(&listener, "weapon_fire", true)) {
		META_CONPRINTF("[STVS] Muzzle light disabled: weapon_fire is unavailable\n");
		return;
	}
	getAttachment = reinterpret_cast<GetAttachment>(attachment);
	sendLight = reinterpret_cast<SendLight>(light);
	activeWeaponOffset = weapon.actual_offset;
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
	getAttachment = nullptr;
	sendLight = nullptr;
	activeWeaponOffset = 0;
}

} // namespace sourcetv::muzzle_light

#else

namespace sourcetv::muzzle_light {
void Start() {}
void Stop() {}
}

#endif
