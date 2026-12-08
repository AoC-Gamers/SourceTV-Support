# L4D2 SourceTV misses temporary third-person camera transitions

Some infected attacks move the gameplay camera from first to third person for the duration of the action. A viewer manually following that infected in SourceTV can stay in first person and miss the animation shown by the external camera.

## Reproduce with the original client

1. Start a Linux dedicated server with SourceTV enabled. Set `tv_transmitall 1`, `tv_delay 0` and `tv_allow_camera_man 0`.
2. Keep a player connected to the game port and connect a stock L4D2 client to the SourceTV port. Select the infected manually in first person.
3. Have the Charger charge, the Jockey mount a survivor or the Tank lift and throw a rock. Watch the beginning of the action, its end and the return to the previous view.
4. Repeat while switching to another player during the action. Compare the framing with the view of the player controlling the infected on the game port.

**Expected.** SourceTV uses the temporary third-person camera for the action while keeping the viewer's selected target. The viewer can choose another target immediately. The camera resumes the viewer's preferred mode when the action ends or the viewer switches away.

## Observations by action

| Infected | Camera phases to compare | Evidence |
| --- | --- | --- |
| Charger | Enter third person at the start of the charge and return to first person at the end. | DEV reproduced the missing transition in manual mode. The client demo recorded both `hltv_chase` orders in each mode. With the experimental hook and automatic director, a real charge showed the full transition. [Charger test and ticks](charger-charge-camera.md) |
| Jockey | Show the mount and ride in third person, then return to first person when the survivor is freed. | Reported while following the Jockey in SourceTV. A controlled comparison with the game port and a client event trace are pending. |
| Tank | Show the Tank lifting and throwing the rock in third person, then return to first person. | The experimental hook with the automatic director showed the lift and the return to first person in the local lab. The paired manual and automatic comparison in DEV is pending. [Tank lab result](charger-charge-camera.md#tank-rock-throw) |

## Client-side cause and proposed fix

With `tv_transmitall 1`, the client owns the manual target and camera mode. The camera's event handler skips director commands such as `hltv_chase` while the automatic director is off and the PVS is unlocked. The Charger trace confirms that the client can receive the orders and stay in first person. The same rule applies whenever an action uses a director order to request the change. The Jockey's camera path still needs to be confirmed in DEV. [Valve SDK camera event handling](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/client/hltvcamera.cpp#L690-L743)

Valve could derive the temporary view from the **currently selected player's action state** and apply the corresponding gameplay camera rules. The effective view should change without replacing the selected target or saving third person as the viewer's preference. It should be recomputed when the action ends, the target changes or the viewer changes modes. For delayed SourceTV, the camera should use the action state from the same point in the stream as the rendered player.

## Retired director experiment

The experimental `tv_action_camera` hook scheduled director shots for the Charger charge and Tank rock throw. It worked with the automatic director. The viewer's manual target stays local to the client, and the camera decision runs in native client code. The hook was retired after the tests. [Director experiment and Linux client module test](charger-charge-camera.md#retired-director-experiment)

## Test environment

- Charger comparison in DEV and Tank director check in the local lab used live SourceTV on Linux engine build `10097` with `tv_transmitall 1` and zero delay.
- The DEV spectator used the original Linux x86 client from Steam build `26770911` with Vulkan. The Jockey observation is a gameplay report pending a controlled test.
