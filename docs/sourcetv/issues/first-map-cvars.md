# L4D2 SourceTV cannot be enabled from the first map

The dedicated server can start the first map without a SourceTV broadcast even when `+tv_enable 1` is in its launch options. A later map loads a broadcast after the setting has been made available.

## Reproduce with the original server

1. Start an unmodified L4D2 dedicated server with `+tv_enable 1` before the initial `+map` command. Use `-hltv` and set a dedicated `+tv_port` for the test.
2. On the first map, check `tv_status` and try to connect a stock client directly to the SourceTV port.
3. Repeat with the SourceTV-Support VSP and its VDF installed. Keep the rest of the launch options identical.

**Observed.** The engine marks `tv_enable` and other SourceTV settings as development-only. The original server can miss the startup setting and load its first map without a broadcast.

**Expected.** The SourceTV master should be available to spectators from the first map when the server is launched with SourceTV enabled.

## Server-side cause and fix

The VSP loads early enough to remove `FCVAR_DEVELOPMENTONLY` from the relevant cvars before the first map. It preserves their values and other flags. This requires installing the VSP and its VDF alongside the SourceMod extension. [VSP implementation](../../../vsp/plugin_vsp.cpp) · [VSP startup test](../../../tests/native/vsp_startup.cpp)

An engine-side fix would make the supported SourceTV cvars available before the server processes startup settings. The cvar registration and the VSP's reported load result are separate behaviors. [VSP load result](vsp-false-load-error.md)

## Test environment

- Linux x86 dedicated server, L4D2 `2.2.4.3`, engine build `10097`. A DEV restart with the VSP reported 25 of 25 cvars available and accepted a spectator on the first map.
- The VSP startup test checks flag removal, preservation of unrelated flags, and repeated loads against the supplied SDK interface. [SRCDS validation scenarios](../../testing/README.md)
