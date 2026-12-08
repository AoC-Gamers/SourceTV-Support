# L4D2 SourceTV keeps a standing first-person view when a survivor is incapacitated

When a SourceTV viewer follows a survivor in first person, the survivor can fall and fire a pistol from the ground while the camera stays at standing height and level. The pistol still fires on screen, but the view makes the survivor look as if they were shooting from a standing position.

## Reproduce with the original client

1. Start a Linux dedicated server with SourceTV enabled. Set `tv_delay 0`, `tv_transmitall 1` and `tv_allow_camera_man 0`.
2. Connect to the game port as a spectator and follow a survivor with a pistol in first person. Incapacitate the survivor, have them fire from the ground, then revive them.
3. Connect the same stock client to the SourceTV port. Select the same survivor manually in first person and repeat the sequence.
4. Run `getpos` on the spectator client in each phase. Compare the rendered camera Z with the survivor's server-side origin and read the roll from the last angle printed by `getpos`.

**Observed.** On the game port the camera drops and tilts as the survivor falls. In SourceTV's manual first-person view the pistol fires while the camera stays at standing height and zero roll. The game-port view returns to standing height and zero roll after revival.

**Expected.** Each SourceTV viewer follows the selected survivor's first-person camera through standing, incapacitation, firing and revival.

## DEV measurements

Coach was the observed survivor in both runs. Height is in Source units relative to Coach's origin. Roll is the angle measured in the rendered camera.

| Phase | Game port height | Game port roll | Manual SourceTV height | Manual SourceTV roll |
| --- | ---: | ---: | ---: | ---: |
| Standing | 61.88 | 0° | 61.93 | 0° |
| Incapacitated | 23.90 | 20° | 61.93 | 0° |
| Firing while incapacitated | 23.90 | 20° | 61.93 | 0° |
| Revived | 61.90 | 0° | 61.93 | 0° |

## Client-side cause and proposed fix

The measurements are consistent with `C_HLTVCamera::CalcInEyeCamView()` placing the camera at the followed player's origin plus the standing or crouching offset. It then positions the weapon viewmodel using that camera origin and angle. The regular L4D2 spectator camera applies the incapacitated eye height and roll. The public Source SDK shows the shared HLTV camera structure. The table above records the behavior of the retail L4D2 client. [Valve Source SDK camera implementation](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/client/hltvcamera.cpp)

Valve could make the manual first-person SourceTV path use the same incapacitation camera rules as the game-port spectator. For a living survivor incapacitated on the ground, use the followed player's incapacitated eye offset and the configured incapacitation roll before calling `CalcViewModelView()`. Preserve normal aim and recoil. Return to the normal camera on revival, and recompute the offset and roll when the viewer changes targets or camera modes. This lets each spectator keep choosing their own target with `tv_transmitall 1`.

## Workaround with the original client

The SourceTV cameraman feature delegates the broadcast camera to a spectator on the game server. In DEV, a temporary SourceMod probe created that spectator, put it in first person following Coach and invoked the engine's cameraman control. We activated it with `tv_allow_camera_man 1` and `tv_transmitall 0`. The stock SourceTV client used the lower, tilted view and still showed the pistol as Coach fired.

| Cameraman test | Height | Roll |
| --- | ---: | ---: |
| Incapacitated, `tv_transmitall 0` | 23.91 | 20° |
| Firing, `tv_transmitall 0` | 23.91 | 20° |
| Revived, `tv_transmitall 0` | 61.91 | 0° |
| Incapacitated after changing to `tv_transmitall 1` | 23.89 | 20° |
| Same cameraman shot after `spec_player Ellis` | 23.89 | 20° |
| Operator released, fresh manual SourceTV connection | 61.89 | 0° |

While the cameraman is active, SourceTV uses the operator's observer target and calls the operator's `CalcView()` before it reaches the manual camera path. `tv_transmitall 1` gives viewers the entity data needed to choose a target manually, but the active cameraman still determines the rendered view. The SourceTV client handles `spec_player` locally, so the command changes its manual target and never changes the operator's target. [Valve SDK camera dispatch](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/client/hltvcamera.cpp#L480-L513) · [Valve SDK spectator controls](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/client/game_controls/SpectatorGUI.cpp#L813-L836)

In DEV with `tv_transmitall 1`, the test client continued following Coach after `spec_player Ellis` and `spec_mode 6`. Removing the cameraman and reconnecting restored manual target selection and reproduced the standing camera. The temporary probe was removed and the DEV settings were restored after the test.

## Retired pistol pose experiment

An experimental arms VPK tilted the single pistol and arm meshes during incapacitation. It preserved firing, reloading and manual target selection in DEV, but the world still rendered from the standing camera. The experimental variant was removed. The VPK and extension use the regular survivor arms in all poses.

## Original client test environment

- Steam client build `26770911`, native Linux x86 with Vulkan and the original Steam assets. The test loaded no client addons and disabled the SourceTV arms selector.
- Linux dedicated server running L4D2 `2.2.4.3`, engine build `10097`, on `c2m1_highway`. The live SourceTV delay was zero.
- Stock Linux `client.so` SHA-256 `6d129e8335a2957747e92c63a28faa72f657bfdf12f2586a6a977ce0336126d6`.
- Validation covered the live game-port spectator, manual SourceTV and the cameraman on this Linux build. Windows, Proton and demo playback remain unverified.
