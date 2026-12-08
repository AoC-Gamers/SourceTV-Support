# Stopping L4D2 SourceTV can log the game server out of Steam

Stopping the SourceTV master with `tv_stop` can take down the Steam session used by the still-running game server.

## Reproduce with the original server

1. In a disposable Steam-enabled dedicated server, confirm a live authenticated game session with SourceTV running.
2. Keep a player in the game and issue `tv_stop`. Check the game server's Steam state and whether the player stays connected.
3. Repeat with SourceTV-Support active, with and without SteamWorks loaded. Shut down SRCDS in a separate run to check normal session cleanup.

**Observed.** The historical report is a loss of connection to Steam when only the SourceTV master shuts down. [Original correction list](https://github.com/shqke/sourcetvsupport#fixed-issues)

**Expected.** The Steam session remains available to the game server after `tv_stop`. Shutting down the game server can still close the session.

## Server-side cause and fix

The SourceTV shutdown calls the shared server shutdown routine, which invokes `ISteamGameServer::LogOff`. Support blocks that call while the game server is active. It rebinds the hook when Steam initializes successfully again. The engine can fix the lifecycle by keeping ownership of the Steam session with the game server. [LogOff hook and binding](../../../extension/hooks/runtime_hooks.cpp)

## Test environment

- Linux x86 SRCDS, L4D2 build `10097`. A local smoke run loaded SteamWorks with the Support hooks present.
- The smoke run used an isolated server without Steam network access. An authenticated `tv_stop` and full shutdown comparison remains unverified. [Steam validation scenario](../../testing/README.md)
