# L4D2 emits a game-player connection event for a SourceTV viewer

A spectator joining SourceTV can generate a `player_full_connect` event. The spectator's user ID may match a game player's ID, so a plugin that receives the event can act on the wrong player.

## Reproduce with the original client

1. Enable SourceTV on a test server and log `player_full_connect` events on the game server.
2. Join the game with one stock client. Join the SourceTV port with another client.
3. Compare the recorded IDs and event counts for both joins. Repeat with Support loaded.

**Observed.** The original engine can emit a game connection event for the viewer on the SourceTV port. An ID collision is possible and is not required to observe the extra event. [Original correction list](https://github.com/shqke/sourcetvsupport#fixed-issues)

**Expected.** A game client emits its usual event. A SourceTV viewer's join does not emit the game-player event.

## Server-side cause and fix

Both connections can reach `CBaseClient::SendFullConnectEvent`. The Support hook checks the owning server and suppresses the event for HLTV clients while calling the engine handler for game clients. In the engine, the event could be scoped to game clients before it is emitted. [Connection event hook](../../../extension/hooks/detours.cpp)

## Test environment

- Linux x86 DEV, L4D2 build `10097`. A game client and a SourceTV client were connected together in prior validation.
- The historical event behavior and the filter are documented in code. A paired `player_full_connect` trace with and without the hook remains unverified.
