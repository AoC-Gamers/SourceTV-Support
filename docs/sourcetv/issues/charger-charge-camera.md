# L4D2 SourceTV stays in first person during a Charger charge

When a SourceTV viewer manually follows the Charger in first person, the camera stays there during the charge. Third person lets the viewer see the Charger's body and motion during the attack.

See the [temporary third-person camera report](temporary-third-person-camera.md) for the Charger, Jockey and Tank cases.

## Reproduce with the original client

1. Start a Linux dedicated server with SourceTV enabled. Set `tv_transmitall 1`, `tv_delay 0` and `tv_allow_camera_man 0`.
2. Join the game and keep a player connected. Connect a second stock L4D2 client to the SourceTV port.
3. Select the Charger manually and switch to first person. Have the Charger charge along a clear path and let the attack end.

**Observed.** The manual view stays in first person through the charge. The camera changes when the viewer manually cycles camera modes.

**Expected.** While following the charging Charger in first person, the viewer gets a temporary third-person view and returns to first person when the charge ends. The viewer can switch targets at any time.

## DEV measurements

The test used the experimental camera hook in SourceTV-Support. A temporary SourceMod probe sent matching two-second charge start and end signals for the same Charger bot in both passes. The spectator's own demo recorded the resulting `hltv_chase` messages. The table gives the server ticks from that trace.

| Client mode | Third-person order (`ineye=0`) | First-person order (`ineye=1`) | Rendered view |
| --- | ---: | ---: | --- |
| Manual, following the Charger | 35893 | 35953 | Stayed in first person |
| Automatic director | 36229 | 36289 | Switched to third person, then returned to first person |

A separate DEV pass with a real Charger charge and the automatic director reproduced the full transition. The two orders for that Charger arrived at ticks 39584 and 39624. The capture showed the Charger running in third person and the return to first person before the next director shot.

## Client-side cause and proposed fix

With `tv_transmitall 1`, SourceTV sends the entities needed for free target selection. The client owns the manual target and view mode. In `C_HLTVCamera::FireGameEvent()`, the manual path with an unlocked PVS returns before handling director events such as `hltv_chase`. The client demo confirms delivery of both orders in DEV. [Valve SDK camera implementation](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/client/hltvcamera.cpp#L690-L743)

Valve could apply the temporary chase view in the manual first-person camera when the selected target is performing an action that uses a temporary third-person view in gameplay. It should keep the selected target, restore the preferred view when the action ends and recompute the effective view immediately when the viewer changes targets. A viewer following someone else should see no camera change. The action state should come from the same point in the stream as the player snapshots so the camera also follows the attack on a delayed broadcast.

## Tank rock throw

The client checks the viewer's camera mode before inspecting the director event's target, so the same limit applies to any action that relies on `hltv_chase` for the transition. The Tank has the same camera requirement when it lifts and throws a rock. In the local lab on build `10097`, the stock Linux client showed the Tank lifting the rock in third person and returned to first person when using the experimental hook with the automatic director. The paired manual and automatic comparison in DEV used the Charger. The Tank still needs the same comparison in DEV.

## Retired director experiment

The experimental `tv_action_camera` hook scheduled paired director shots at the broadcast tick for Charger charges and Tank rock throws. A charge used the start and end events. A rock throw began with `ability_use` for `ability_throw` and used animation sequence changes to decide when to return to first person, with a four-second limit. With the automatic director active, the stock Linux client used both Charger shots in DEV. The hook was removed from the extension after testing.

On the tested build, `help spec_autodirector` showed the active value. Entering `spec_autodirector 1` had no effect in the test. Pressing a key temporarily bound to `+strafe` from the spectator view enabled the director. Choosing the next or previous target manually disables it. [Valve SDK spectator controls](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/client/game_controls/SpectatorGUI.cpp)

## Distribution limits

The server has no per-viewer manual target to match against the charge. A Workshop asset VPK has no callback for the local camera decision. Using a cameraman gives viewers a shared shot and overrides the rendered target, as seen in the [incapacitation camera test](incapacitated-survivor-camera.md).

A separate Linux tool module compiled to read the local target and call `spec_mode` through the client interfaces. The retail client accepted the `-tools` option and recognized `toolload`. The module failed to load, so the manual camera experiment stopped before the live test. The test module was removed from the Steam installation.

## Test environment

- Steam client build `26770911`, native Linux x86 with Vulkan. The original `client.so` SHA-256 was `6d129e8335a2957747e92c63a28faa72f657bfdf12f2586a6a977ce0336126d6`.
- Linux DEV dedicated server running L4D2 `2.2.4.3`, engine build `10097`, on `c2m1_highway`. Live SourceTV used `tv_transmitall 1` and zero broadcast delay.
- The diagnostic plugins were removed and `tv_action_camera` was restored to `0` in DEV. Testing covered live SourceTV on Linux. Delayed broadcasts, Windows, Proton and demo playback remain unverified.
