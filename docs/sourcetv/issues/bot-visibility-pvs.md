# Bots can disappear from L4D2 SourceTV with tv_transmitall disabled

With `tv_transmitall 0`, SourceTV prunes entities outside the current camera's potentially visible set (PVS). On affected builds, bots can be left with empty PVS data and disappear even when the camera should see them.

## Reproduce with the original client

1. Start a map with bots, enable SourceTV, and set `tv_transmitall 0`.
2. Join SourceTV and watch a bot enter and leave the view of a camera the director selects. Use a live game client as a comparison from the same area.
3. Repeat with `tv_transmitall 1` as a control, then return to `0` and retest with Support.

**Observed.** The historical failure occurs when filtered transmission has empty visibility data for a bot. [Original PVS change](https://github.com/shqke/sourcetvsupport/commit/e8cc6010334a27172e57532160a212fb08f972fb)

**Expected.** Bots appear in the broadcast when their areas are visible to the active camera and follow the normal visibility rules as they move.

## Server-side cause and fix

The engine can reach the SourceTV transmission pass with stale or empty bot area data. Support refreshes area information by calling `AreaNum()` on the networkable player edicts in that pass. This addresses entity visibility. The choice of director camera is handled independently. Valve could refresh bot PVS data before the HLTV entity filter runs. [Transmission hook](../../../extension/hooks/transmission.cpp)

## Test environment

- The current native fixture checks traversal of valid player edicts, including unordered lists. [Transmission policy test](../../../tests/native/transmission_policy.cpp)
- The historical change identifies the PVS symptom. A stock-client visual comparison with filtering on and off remains unverified on build `10097`.
