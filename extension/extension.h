#ifndef _INCLUDE_SOURCETV_SUPPORT_H_
#define _INCLUDE_SOURCETV_SUPPORT_H_

// include these before smsdk_ext.h to let use debugging versions of the memory allocators (Windows only)
// sourcetvsupport/issues/6, sourcetvsupport/issues/14
#include "sdk/public/tier1/mempool.h"
#include "sdk/engine/packed_entity.h"

// Fix up mathlib-algorithm conflicts
#undef clamp

#include <smsdk_ext.h>

#include <cstdlib>
#include <cstdio>
#include <chrono>
#include <optional>
#include <string>

//#define TV_RELAYTEST

// SDK
#define TEAM_SPECTATOR			1	// spectator team

#include <netadr.h>
#include <bitbuf.h>
#include <ihltv.h>

#include <os/am-shared-library.h>

// Metamod Source
#include <sourcehook.h>

#include "core/runtime_resources.h"
#include "core/runtime_lifecycle.h"

#if defined _WIN32
#	define LIBSTEAMAPI_FILE "steam_api.dll"
#else
#	define LIBSTEAMAPI_FILE "libsteam_api.so"
#endif

class CLC_SplitPlayerConnect;
struct NetMessageCvar_t;
class SVC_ServerInfo;

#if SOURCE_ENGINE == SE_LEFT4DEAD2 && !defined _WIN32
using ConnectPlayers = CUtlVector<CLC_SplitPlayerConnect>;
#else
using ConnectPlayers = CUtlVector<NetMessageCvar_t>;
#endif

enum ESocketIndex_t
{
	NS_INVALID = -1,

	NS_CLIENT = 0,	// client socket
	NS_SERVER,	// server socket
	NS_HLTV,
};

class IClient;

#define PORT_SERVER			27015	// Default server port, UDP/TCP

class SMExtension :
	public SDKExtension
{
private:
	struct RuntimeOperations;
	struct MapChange {
		std::string map;
		std::optional<std::string> landmark;
		int spawnCount;
		int lastTick;
		std::chrono::steady_clock::time_point deadline;
	};
	bool Load(char* error, size_t maxlength);
	void Unload();
	bool SetupFromGameConfig(IGameConfig* gc, char* error, int maxlength);
	bool SetupFromSteamAPILibrary(char* error, int maxlength);
	void ClearSteamBindings();
	bool CreateDetours(char* error, size_t maxlength);
	bool CreateVCalls(char* error, size_t maxlength);
	bool EnableDetours(char* error, size_t maxlength);
	static void DisableDetours();
	static void ClearDetourTrampolines();
	bool BindHLTVServer(IHLTVServer* server, char* error, size_t maxlength);
	void RepairHLTVServer(IHLTVServer* server);
	bool BindSteamLogOff(char* error, size_t maxlength);
	bool HookMapChange(char* error, size_t maxlength);
	void Handler_ChangeLevel(const char* map, const char* landmark);
	static void OnMapChangeFrame(bool simulating);
	void ResumeMapChange();
	void FailRuntime();

	sourcetv::RuntimeLifecycle m_Lifecycle;
	char m_LifecycleError[256]{};
	int m_DirectorHook = 0;
	int m_LogOffHook = 0;
	int m_MapChangeHook = 0;
	SourceMod::GAME_FRAME_HOOK m_MapChangeFrameHook = nullptr;
	std::optional<MapChange> m_MapChange;
	ke::RefPtr<ke::SharedLib> m_SteamModule;
	sourcetv::RuntimeResources<13> m_Resources;
	int m_TraceStartHook = 0;
	sourcetv::RuntimeResources<8> m_HLTVHooks;
	sourcetv::RuntimeResources<1> m_SteamHooks;

public:
	void OnGameServerInitResult(bool initialized);

public: // SourceHook callbacks
	void Handler_CHLTVDirector_SetHLTVServer(IHLTVServer* pHLTVServer);
	void Handler_CHLTVDemoRecorder_RecordStringTables();
	void Handler_TraceStart(const char*, bool);
	void OnCoreMapEnd() override;
	void Handler_CHLTVDemoRecorder_RecordServerClasses(ServerClass* pClasses);
	void Handler_CHLTVServer_ReplyChallenge(netadr_s& adr, bf_read& inmsg);
	void Handler_ISteamGameServer_LogOff();
	void Handler_CHLTVServer_FillServerInfo(SVC_ServerInfo& serverinfo);
	void Handler_CServerGameEnts_CheckTransmit(CCheckTransmitInfo* pInfo, const unsigned short* pEdictIndices, int nEdicts);
	IClient* Handler_CHLTVServer_ConnectClient(netadr_t& adr, int protocol, int challenge, int authProtocol, const char* name,
		const char* password, const char* hashedCDkey, int cdKeyLen, ConnectPlayers& splitScreenClients, bool isClientLowViolence);

public: // SDKExtension
	/**
	 * @brief This is called after the initial loading sequence has been processed.
	 *
	 * @param error		Error message buffer.
	 * @param maxlen	Size of error message buffer.
	 * @param late		Whether or not the module was loaded after map load.
	 * @return			True to succeed loading, false to fail.
	 */
	bool SDK_OnLoad(char* error, size_t maxlen, bool late) override;

	/**
	 * @brief This is called right before the extension is unloaded.
	 */
	void SDK_OnUnload() override;

	/**
	 * @brief This is called once all known extensions have been loaded.
	 * Note: It is is a good idea to add natives here, if any are provided.
	 */
	void SDK_OnAllLoaded() override;

	/**
	 * @brief Called when Metamod is attached, before the extension version is called.
	 *
	 * @param error			Error buffer.
	 * @param maxlength		Maximum size of error buffer.
	 * @param late			Whether or not Metamod considers this a late load.
	 * @return				True to succeed, false to fail.
	 */
	bool SDK_OnMetamodLoad(ISmmAPI* ismm, char* error, size_t maxlength, bool late) override;

public: // IExtensionInterface
	/**
	 * @brief Asks the extension whether it's safe to remove an external
	 * interface it's using.  If it's not safe, return false, and the
	 * extension will be unloaded afterwards.
	 *
	 * NOTE: It is important to also hook NotifyInterfaceDrop() in order to clean
	 * up resources.
	 *
	 * @param pInterface		Pointer to interface being dropped.  This
	 * 							pointer may be opaque, and it should not
	 *							be queried using SMInterface functions unless
	 *							it can be verified to match an existing
	 *							pointer of known type.
	 * @return					True to continue, false to unload this
	 * 							extension afterwards.
	 */
	bool QueryInterfaceDrop(SMInterface* pInterface) override;

	/**
	 * @brief Notifies the extension that an external interface it uses is being removed.
	 *
	 * @param pInterface		Pointer to interface being dropped.  This
	 * 							pointer may be opaque, and it should not
	 *							be queried using SMInterface functions unless
	 *							it can be verified to match an existing
	 */
	void NotifyInterfaceDrop(SMInterface* pInterface) override;

	/**
	 * @brief Return false to tell Core that your extension should be considered unusable.
	 *
	 * @param error				Error buffer.
	 * @param maxlength			Size of error buffer.
	 * @return					True on success, false otherwise.
	 */
	bool QueryRunning(char* error, size_t maxlength) override;
};

#endif // _INCLUDE_SOURCETV_SUPPORT_H_
