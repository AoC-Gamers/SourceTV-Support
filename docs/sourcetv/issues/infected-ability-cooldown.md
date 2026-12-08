# L4D2 SourceTV omits infected ability cooldowns from the HUD

A SourceTV viewer can follow a Special Infected in first person and see it use its ability, but the HUD does not show the cooldown available to the player controlling it. The same transmission policy is relevant to ordinary in-game spectators. [PR #50](https://github.com/shqke/sourcetvsupport/pull/50)

## Reproduce with the original client

1. Start a Versus match with SourceTV and control a Special Infected with a visible ability cooldown.
2. From a second stock client on the SourceTV port, follow that infected in first person. Use its ability and compare the cooldown display with the playing client.
3. Repeat with Support active. Check an ordinary game connection as a control.

**Observed.** The first-person TV view can omit the cooldown after the ability fires.

**Expected.** The viewer following the infected sees the cooldown update in the spectator HUD.

## Server-side cause and fix

The HUD needs the ability entity, and the default `CBaseAbility::ShouldTransmit` policy can exclude it from spectator transmission. Support returns the always-transmit flag for SourceTV and spectator recipients, preserving the original decision for ordinary players. Valve could make the ability entity available to those spectators through the engine's transmission policy. [Ability hook](../../../extension/hooks/detours.cpp) · [Audience policy](../../../extension/hooks/transmission_policy.h)

## Test environment

- The Linux x86 native test exercises the decisions for a player, a spectator, and SourceTV, including the path where the engine already transmits the entity. [Transmission policy test](../../../tests/native/transmission_policy.cpp)
- Visual HUD comparison with the original and corrected server remains unverified on build `10097`.
