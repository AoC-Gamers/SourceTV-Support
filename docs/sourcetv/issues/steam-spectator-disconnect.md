# L4D2 can crash when a SourceTV spectator disconnects

The historical crash occurs in the Steam client library when a SourceTV connection closes and the server tries to end an authentication session for a client without a valid Steam identity.

## Reproduce with the original client

1. In an isolated Steam-enabled test server, start a SourceTV master and join its port with a stock spectator client.
2. Disconnect normally from the client, then reconnect. Record the server's console and whether SRCDS remains responsive.
3. Compare the same sequence with the Support extension active. Treat a clean ordinary disconnect as a smoke result unless the authentication path from the original report is observed.

**Observed.** The original project records a crash on HLTV spectator disconnect in its ticket-authentication path. [Original correction list](https://github.com/shqke/sourcetvsupport#fixed-issues)

**Expected.** The spectator disconnects and can reconnect. The game server continues to process valid player disconnects through the usual Steam path.

## Server-side cause and fix

The disconnect handler can pass an unauthenticated spectator's invalid Steam identity to `EndAuthSession`. Support skips the Steam disconnect callback for clients that are disconnected, fake, or have an invalid SteamID. An engine fix would end authentication only for a client with a valid session to close. [Disconnect hook](../../../extension/hooks/detours.cpp) · [Original SteamID check](https://github.com/shqke/sourcetvsupport/commit/8de64c2)

## Test environment

- The mechanism is documented in the historical implementation. Linux x86 DEV with engine build `10097` accepted normal spectator reconnections with Support active.
- The DEV reconnect check did not reproduce the original crash or capture the authenticated Steam callback. The authenticated regression remains unverified on this build.
