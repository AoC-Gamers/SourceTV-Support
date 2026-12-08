# L4D2 SourceTV can send an empty string-table CRC

The fresh SourceTV master can advertise an unset string-table checksum in its server info. A client that requires the checksum can reject the connection during sign-on.

## Reproduce with the original client

1. Start a new game map with the original engine and an active SourceTV master. Run the baseline without the Support extension supplying the checksum.
2. Connect a stock client to the SourceTV port as the first spectator.
3. Record the string-table CRC on the game server and the SourceTV server during sign-on. Repeat with Support loaded, then repeat after a map change.

**Observed.** The original project identified that `CHLTVServer::StartMaster` left `stringTableCRC` unset. The client requires a populated field. [Original correction list](https://github.com/shqke/sourcetvsupport#fixed-issues)

**Expected.** SourceTV sign-on includes the checksum for the string tables of the current game server.

## Server-side cause and fix

The SourceTV master has a separate server object with its own CRC field. While binding and repairing the active master, Support copies that field from the game server. This initializes sign-on metadata. The serialization of tables inside demo files uses a separate path. Valve could initialize the field when the master starts with the corresponding game state. [Master initialization hook](../../../extension/hooks/runtime_hooks.cpp) · [Demo table report](demo-table-buffer.md)

## Test environment

- Linux x86 DEV with engine build `10097` accepted a stock spectator with Support active. That connection covered sign-on as a whole.
- The historical finding and the current hook identify the CRC mechanism. An isolated before-and-after capture of the field on build `10097` remains unverified.
