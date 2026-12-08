# L4D2 SourceTV loses the end of a delayed chapter when the map changes

With a delayed live broadcast, the game can load the next chapter while SourceTV is still playing back the previous one. Viewers see the transition before the end of the old chapter reaches them. The upstream report also distinguishes that live cut from a complete auto-recorded demo. [Issue #8](https://github.com/shqke/sourcetvsupport/issues/8)

## Reproduce with the original client

1. Start a Linux dedicated server with SourceTV enabled. Set `tv_delay 30` before the spectator joins the TV port.
2. Finish the chapter through its normal in-game transition. Mark a visible action just before the transition and another at the start of the next chapter.
3. Repeat with `tv_delaymapchange 0` and `tv_delaymapchange 1`. Record when the players move to the next map and whether both markers reach the spectator.

**Observed.** The original live broadcast can skip the last delayed portion of the old chapter. In the DEV test of the mitigation, the game clients waited at the transition while SourceTV caught up.

**Expected.** The players load the next chapter on schedule and the spectator receives the end of the old one before switching to the new broadcast.

## Server-side cause and mitigation

When the server transitions, it can discard state from the old map while the SourceTV master is still behind the game tick. With `tv_delaymapchange 1`, Support holds the engine's normal `ChangeLevel` request until SourceTV reaches the tick at which the game requested the transition. If the broadcast stalls, the hold times out after the configured delay plus five seconds. This keeps the current map active for players during the hold. The default `tv_delaymapchange 0` lets players move immediately. Direct `map` and `changelevel` commands can bypass the hooked transition. [Map-change hook](../../../extension/hooks/map_change.cpp) · [Commit in develop](https://github.com/AoC-Gamers/SourceTV-Support/commit/e43aa8aaa8538011dc5482b373c9c82d7242eeff)

## Limit of the mitigation

Preserving the full broadcast while players move immediately requires the output to retain the previous chapter's frames and map state while input begins the next chapter. The relay prototype sustained a delay within one chapter, but its output buffer reset on chapter changes and the queued end was lost. In a separate manual test, the operator reported that a 10-second delay made the remaining cut small enough for their use. [Relay results](../guides/relay.md)

## Test environment

- Linux x86 dedicated server and stock L4D2 spectator, engine build `10097`. The DEV test used `tv_delay 30` and `tv_delaymapchange 1` and confirmed that players waited for the broadcast at the transition.
- The isolated relay tests checked markers across a map boundary and showed the reset of the delayed buffer. Independent player and spectator transitions remain unverified.
