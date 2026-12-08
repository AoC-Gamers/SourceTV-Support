# Early tv_autorecord can produce an L4D2 demo that crashes on playback

A SourceTV demo recorded from the start of a map can crash the L4D2 client when opened from a clean main menu. The original reporter could load a local map first and then play the same demo. [Issue #10](https://github.com/shqke/sourcetvsupport/issues/10)

## Reproduce with the original client

1. Launch a dedicated server with SourceTV and `tv_autorecord 1` active before the first map. Let that recording close normally.
2. Put the resulting `.dem` in the client's game directory. Restart the client and run `playdemo <name>` from the main menu before loading any other map.
3. Compare with a recording started manually after the map is ready. Repeat the early recording with Support loaded. Check a custom tick rate if the server normally uses one.

**Observed.** The early recording can fail during playback load. Client state from a previously loaded map can mask the failure.

**Expected.** Both early and manual recordings play in a freshly started client.

## Server-side cause and fix

The affected early recording needs the initial `GameRulesCreation` string-table data from the beginning of the level. Support restores the table to the tick equivalent to one second when setting up the master. Converting that time to ticks preserves the intended behavior at a custom tick rate. A recorder fix in the engine would make the early sign-on metadata available when writing the demo header and initial state. [Master setup](../../../extension/hooks/runtime_hooks.cpp) · [Original autorecord fix](https://github.com/shqke/sourcetvsupport/commit/01d19495227bea4acb1321f8315e12e2a529c205) · [Tick-rate follow-up](https://github.com/shqke/sourcetvsupport/commit/6d944de31a48b8e2f0c5f1056060c14ff695786e)

## Test environment

- The original playback crash and the local-map control are recorded in issue #10. [Original report](https://github.com/shqke/sourcetvsupport/issues/10)
- On Linux x86 DEV with L4D2 build `10097`, a managed recording played from beginning to end with a stock client. That run did not isolate `tv_autorecord` before the first map or use a custom tick rate.
