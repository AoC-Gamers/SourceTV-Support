# L4D2 SourceTV omits survivor arms in first person

A SourceTV viewer can follow a survivor and see the weapon animate as it fires or reloads while the survivor's arms are absent. The symptom is easier to see by switching between first-person SourceTV and an ordinary spectator on the game port. The original report also mentions blinking world-model attachments, which remain a separate issue. [Issue #32](https://github.com/shqke/sourcetvsupport/issues/32)

## Reproduce with the original client

1. Join a map normally as a survivor and equip a pistol or shotgun. Join the SourceTV port with a second stock client using the original models.
2. Follow the survivor in first person. Fire and reload while watching the weapon and the space where the arms should appear.
3. Repeat with survivors from the other game cast. After installing the addon and activating the native extension, switch targets and weapons, then join the game port to check normal gameplay.

**Observed.** The original SourceTV first-person view can animate the weapon without the matching arms.

**Expected.** The arms match the current survivor during firing, reloading and target changes. A playing client continues to see one pair of arms.

## Correction with the original client

SourceTV has the weapon viewmodel and its animation. The missing piece is a way to show the observed survivor's arm geometry in that view. The addon embeds the eight survivor arm variants into compatible first-person models. The extension reads the observed survivor's model, captures the corresponding `m_nBody` choice for each SourceTV snapshot, and uses it when serializing that snapshot. It applies the change to the delayed TV frame. The game connection uses the original viewmodel state. [Native selection](../../../extension/hooks/survivor_arms.cpp) · [VPK manifest](../../../client/vpks/survivor-arms/manifest.json)

## Distribution limits

Spectators need the VPK. The native selector checks the Linux x86 engine layout at startup and targets live master broadcasts. A client fix from Valve could select the observed survivor's stock arm model when entering or switching SourceTV first-person view. That would avoid maintaining arm variants for each supported weapon model. [Build and installation](../guides/client-addons.md)

## Test environment

- Linux client and Linux x86 DEV dedicated server, L4D2 `2.2.4.3`, engine build `10097`. The operator confirmed the arm selection after testing both survivor casts, including the correction for Ellis and Coach.
- After moving selection into the extension, the native status reported `enabled=1 captured=1240 sent=1240 frames=310`. That counter confirms transmission. Visual checks across every supported weapon, Windows and demo playback remain unverified.
