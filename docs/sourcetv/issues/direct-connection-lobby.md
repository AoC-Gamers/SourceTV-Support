# L4D2 SourceTV treats a direct spectator connection as a lobby connection

An L4D2 spectator joining the advertised SourceTV port from the console can be blocked by the game server's lobby-only connection policy.

## Reproduce with the original client

1. Start a dedicated server with an active SourceTV master on a separate port. Use a game configuration that restricts direct joins to the game port.
2. From a stock client outside the lobby, run `connect <server>:<tv_port>`.
3. Record the result and repeat with SourceTV-Support active. Keep the game-port policy unchanged so it can serve as a control.

**Observed.** The historical failure is that the SourceTV connection is handled by the lobby restriction even though the client is joining to spectate.

**Expected.** A spectator can connect directly to the SourceTV master under its own connection policy. The game port still enforces its configured lobby rules.

## Server-side cause and fix

The SourceTV server uses the lobby policy inherited from the game server. Support intercepts the lobby check for an HLTV instance and lets the game server use the original check. The SourceTV challenge reply also goes through the HLTV socket and includes the engine build and the authentication fields expected by the client. An engine fix would assign the separate policy and challenge handling to the HLTV instance. [Lobby check](../../../extension/hooks/detours.cpp) · [Challenge reply](../../../extension/hooks/runtime_hooks.cpp) · [Original correction list](https://github.com/shqke/sourcetvsupport#fixed-issues)

## Test environment

- A stock client connected and reconnected on the SourceTV port in Linux x86 DEV with L4D2 build `10097`. The session verified a real spectator connection. The same lobby-restricted configuration was not exercised without the extension.
- The native challenge test checks the reply fields in isolation. [Spectator reply test](../../../tests/native/spectator_reply.cpp)
