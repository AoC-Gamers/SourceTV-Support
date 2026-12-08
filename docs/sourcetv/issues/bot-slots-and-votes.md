# The L4D2 SourceTV bot can count as a player or voter

The dedicated server can leave its SourceTV bot in the unassigned team. The bot still represents the broadcast, but the game can treat it as a participant when assigning teams or counting players and voters.

## Reproduce with the original server

1. Launch a dedicated server with SourceTV active. Before anyone joins, compare the SourceTV bot's team with the human and bot counts shown by `status`.
2. Join with one player and start an ordinary in-game vote. Check the eligible voter count and whether the SourceTV bot changes the quorum.
3. Repeat with SourceTV-Support and compare counts before and after a map change.

**Observed.** In the original behavior the bot can remain unassigned and contribute to game player or voter counts. [Original correction list](https://github.com/shqke/sourcetvsupport#fixed-issues)

**Expected.** The SourceTV bot is a spectator, uses no human game slot, and never contributes to the vote quorum.

## Server-side cause and fix

The master runs `spectate` for the bot during startup. L4D2 can leave it in team zero, where ordinary team assignment can pick it up. Support identifies the bot by its HLTV slot, adds `FL_FAKECLIENT`, and moves it to `TEAM_SPECTATOR`. The engine can set both properties at master startup. [Bot setup](../../../extension/hooks/runtime_hooks.cpp)

## Test environment

- Linux x86 DEV, L4D2 `2.2.4.3`, engine build `10097`. The first-map status showed SourceTV active and zero human players before any game client joined.
- A vote-quorum comparison on that build remains unverified. Team assignment and vote behavior are covered by the historical report and the current setup code.
