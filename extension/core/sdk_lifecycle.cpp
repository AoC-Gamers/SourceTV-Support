// SPDX-License-Identifier: GPL-3.0-only
// Extracted from SourceTV-Support by Evgeniy Kazakov and contributors.
#include "extension.h"
#include "hooks/muzzle_light.h"
#include "hooks/survivor_arms.h"
#include <inetmsghandler.h>
#include "sdk/public/engine/inetsupport.h"

#include <am-string.h>
#include <extensions/IBinTools.h>
#include <extensions/ISDKTools.h>
#include <game/server/iplayerinfo.h>
#include <ihltvdirector.h>
#include <networkstringtabledefs.h>

extern INetworkStringTableContainer* networkStringTableContainerServer;
extern INetSupport* g_pNetSupport;
extern IHLTVDirector* hltvdirector;
extern IPlayerInfoManager* playerinfomanager;
extern IServerGameEnts* gameents;
extern IBinTools* bintools;
extern ISDKTools* sdktools;
extern IServer* g_pGameIServer;
extern CGlobalVars* gpGlobals;

void SMExtension::SDK_OnUnload()
{
	Unload();
	bintools = nullptr;
	sdktools = nullptr;
}

void SMExtension::FailRuntime()
{
	Unload();
	smutils->LogError(myself, "%s", m_LifecycleError);
}

void SMExtension::SDK_OnAllLoaded()
{
	if (!m_Lifecycle.IsPrepared())
		return;

	SM_GET_LATE_IFACE(SDKTOOLS, sdktools);
	SM_GET_LATE_IFACE(BINTOOLS, bintools);

	if (!sdktools || !bintools) {
		ke::SafeStrcpy(m_LifecycleError, sizeof(m_LifecycleError),
			!sdktools ? "SDKTools is unavailable" : "BinTools is unavailable");
		FailRuntime();
		return;
	}

	if (!Load(m_LifecycleError, sizeof(m_LifecycleError)))
		FailRuntime();
	else {
		sourcetv::arms::Start();
		sourcetv::muzzle_light::Start();
	}
}

bool SMExtension::SDK_OnMetamodLoad(ISmmAPI* ismm, char* error, size_t maxlen, bool late)
{
	GET_V_IFACE_CURRENT(GetEngineFactory, networkStringTableContainerServer, INetworkStringTableContainer, INTERFACENAME_NETWORKSTRINGTABLESERVER);
	GET_V_IFACE_CURRENT(GetEngineFactory, g_pNetSupport, INetSupport, INETSUPPORT_VERSION_STRING);

	GET_V_IFACE_CURRENT(GetServerFactory, hltvdirector, IHLTVDirector, INTERFACEVERSION_HLTVDIRECTOR);
	GET_V_IFACE_CURRENT(GetServerFactory, playerinfomanager, IPlayerInfoManager, INTERFACEVERSION_PLAYERINFOMANAGER);
	GET_V_IFACE_CURRENT(GetServerFactory, gameents, IServerGameEnts, INTERFACEVERSION_SERVERGAMEENTS);

	gpGlobals = ismm->GetCGlobals();

	// For ConVarRef
	GET_V_IFACE_CURRENT(GetEngineFactory, g_pCVar, ICvar, CVAR_INTERFACE_VERSION);

	return true;
}

bool SMExtension::QueryInterfaceDrop(SMInterface* interface)
{
	if (bintools && bintools == interface)
		return false;

	if (sdktools && sdktools == interface)
		return m_Lifecycle.CanDropSDKTools(g_pGameIServer != nullptr);

	return IExtensionInterface::QueryInterfaceDrop(interface);
}

void SMExtension::NotifyInterfaceDrop(SMInterface* interface)
{
	if (bintools && bintools == interface) {
		// SourceMod notifies dependents before unloading the provider module.
		// The call wrappers can still destroy themselves here.
		ke::SafeStrcpy(m_LifecycleError, sizeof(m_LifecycleError), "BinTools was unloaded");
		m_Lifecycle.DropBinTools([this] { Unload(); }, [] { bintools = nullptr; });
	} else if (sdktools && sdktools == interface) {
		// SDKTools only supplies the pointer. The engine owns the game server.
		m_Lifecycle.DropSDKTools(g_pGameIServer != nullptr, [this] {
			ke::SafeStrcpy(m_LifecycleError, sizeof(m_LifecycleError), "SDKTools was unloaded before resolving IServer");
			Unload();
		}, [] { sdktools = nullptr; });
	}
}

bool SMExtension::QueryRunning(char* error, size_t maxlength)
{
	if (m_Lifecycle.IsActive())
		return true;

	if (error && maxlength) {
		ke::SafeStrcpy(error, maxlength, m_LifecycleError[0] ? m_LifecycleError :
			"SourceTV Support is not active");
	}
	return false;
}
