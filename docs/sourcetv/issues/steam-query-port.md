# L4D2 can pass the occupied SourceTV port to Steam initialization

With SourceTV enabled at launch, the game server can supply its already bound HLTV port as the Steam query port. Steam initialization can fail and leave the game server stalled.

## Reproduce with the original server

1. Start a disposable, Steam-enabled dedicated server with `-hltv` and its own `+tv_port`.
2. Record the bound game and SourceTV ports and the effective query port at Steam game-server initialization. Check that the server finishes startup and answers queries.
3. Repeat with SourceTV-Support active. Exercise both values of `sv_master_share_game_socket` in separate starts.

**Observed.** The original correction documents a failed Steam initialization when the query port is already bound to HLTV. [Original correction list](https://github.com/shqke/sourcetvsupport#fixed-issues)

**Expected.** Steam uses the designated shared game socket or an available query port, and SourceTV keeps its own socket.

## Server-side cause and fix

The engine's initialization call can carry the HLTV port as `usQueryPort`. Support substitutes the Steam shared-socket sentinel when `sv_master_share_game_socket` is enabled. In the separate-socket case it uses the port immediately below the `usPort` argument. It passes the initialization result back to the extension so the Steam hook can be refreshed after a successful init. An engine fix would select the Steam query endpoint independently of the presence of an HLTV socket. [Initialization hook](../../../extension/hooks/detours.cpp) · [Port selection](../../../extension/core/steam_runtime.h)

## Test environment

- The Linux x86 native fixture checks both port choices and verifies that the hook preserves the original initialization result. The isolated SRCDS smoke runs used engine build `10097` without Steam network access. [Steam initialization test](../../../tests/native/runtime_lifecycle.cpp)
- A two-run comparison of authenticated Steam initialization with and without the hook remains unverified. [Steam validation scenario](../../testing/README.md)
