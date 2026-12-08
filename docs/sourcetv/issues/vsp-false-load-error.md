# L4D2 logs a VSP load failure after successful SourceTV setup

The dedicated server can print `VSP early setup complete` and immediately report `Failed to load plugin "addons/sourcetvsupport/bin/vsp_l4d2"`. SourceTV can still start and accept spectators. [Issue #42](https://github.com/shqke/sourcetvsupport/issues/42)

## Reproduce with the previous VSP

1. Install a previous Support VSP that returns failure after cvar setup. Keep the VDF in place and start SRCDS with `+tv_enable 1`.
2. Check the startup log and `plugin_print`. Join the SourceTV port during the first map.
3. Repeat with the corrected VSP. Check for the completion log, registration in `plugin_print` and a connected spectator before any map change.

**Observed.** The previous VSP prepares the cvars but returns `false`. The engine reports a load failure and does not register that VSP.

**Expected.** Successful cvar setup is logged as success, the VSP appears in `plugin_print`, and SourceTV is available on the first map.

## Cause and verified fix

The old return value made the engine discard the plugin after its one-time setup. The VSP now returns `true` on completion. A missing engine factory or `ICvar` interface still produces a setup failure. The change fixes the VSP's own load contract and requires no change to the game client. [VSP implementation](../../../vsp/plugin_vsp.cpp) · [VSP startup test](../../../tests/native/vsp_startup.cpp)

## Test environment

- Linux x86 DEV, L4D2 `2.2.4.3`, engine build `10097`. The restarted server reported `25 of 25 cvars available (0 missing)` without the false load warning. `tv_status` showed one spectator on the first map.
- The VSP fixture checks failed and successful setup, the exported callback interface, and cvar flags with a controlled engine interface.
