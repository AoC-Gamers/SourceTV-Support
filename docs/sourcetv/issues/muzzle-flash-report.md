# L4D2 SourceTV projects another player's muzzle flash in first person

When SourceTV follows Coach in first person, Nick firing the same shotgun can briefly light up Coach's view. Coach is holding his weapon idle. The flash can appear even when Nick is far from the observer's camera.

## Reproduce with the original client

1. Start a Linux dedicated server with SourceTV enabled. Set `tv_transmitall 1` and `tv_delay 0`.
2. Give Nick and Coach the same shotgun model. Use Nick as the shooter and leave Coach idle. Coach can be a bot.
3. Connect a second, unmodified L4D2 client to the SourceTV port. Follow Coach in first person and have Nick fire several times from a distance.
4. Switch the SourceTV camera to Nick in first person and repeat as a control.

**Observed.** Nick's shots can trigger a projected flash in Coach's view. When following Nick, his own shots also produce the normal first-person flash.

**Expected.** The first-person projected flash should follow the current camera target's weapon. A nearby shot may still light the scene from its own muzzle through the normal world effect.

The same-weapon pairing made the issue reproducible in this test. The ownership check below is independent of weapon type.

## Client-side cause and verified fix

In the tested Linux client, a viewmodel animation event reaches `C_TerrorGun::OnFireEvent`. The `AE_MUZZLEFLASH` branch dispatches a particle at the weapon attachment and separately calls `FlashlightEffectManager().TriggerMuzzleFlash()`. The projection branch can reach the flashlight effect manager without checking whether the event's viewmodel belongs to the player currently followed by SourceTV. The manager then lights the active camera view.

The Linux x86 proof of concept guards **only the projection call**. In SourceTV it requires first-person mode, a valid camera target, and matching owners for both the viewmodel and the weapon. If the event passes those checks, the original effect runs. The existing muzzle particle and the ordinary gameplay path keep their original behavior. [Tested guard](../../../client/linux/muzzleflash/guard.S) · [Guard test cases](../../../tests/native/client_muzzleflash_guard.S)

With the guarded client, Coach's view stopped showing the flash when Nick shot. Nick's own first-person flash was still visible when the spectator followed him. This is the behavior an official client fix should preserve when the spectator switches between players or camera modes.

## Distribution limits

The proof of concept patches native instructions in `client.so` and checks the exact SHA-256 of the Linux x86 Steam binary before applying the patch. We ran it from an isolated copy against an insecure dedicated server. A client update may change the binary layout and requires revalidation. Valve can apply the ownership check in the client source and ship it for supported platforms through the regular game update.

With `tv_transmitall 1`, each viewer selects their camera locally. SourceTV-Support can see who fired and can rewrite the state it sends. The server has no reliable input for which player a stock SourceTV viewer is following at the time the client processes the event. Dropping Nick's firing animation from the shared stream would also affect spectators who follow Nick. A Workshop VPK can replace the projection texture. The camera and ownership check runs in native client code.

## Workaround with the original client

The experimental `sourcetv_muzzle_light.vpk` supplies a generated black `materials/effects/muzzleflash_light.vtf`. When the client reads that texture, it suppresses the camera projection for every view using the replacement. The muzzle particle can still play. A `.vmt` that pointed to an existing black texture left the projector's direct `.vtf` lookup unchanged.

SourceTV-Support listens for `weapon_fire` from a shotgun, resolves the firing weapon's `muzzle_flash` attachment and sends a temporary point light only to the SourceTV master. The stock client renders that light at a position in the map. `tv_muzzle_light` defaults to `0`. [Experimental server code](../../../extension/hooks/muzzle_light.cpp) · [Valve SDK dynamic light implementation](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/client/c_te_dynamiclight.cpp)

In an isolated asset profile with the original `client.so`, a deliberately bright orange test pulse was visible at Nick's muzzle when he stood near Coach. When Nick fired from farther than roughly ten metres, Coach's view stayed free of the spurious flash. The shorter initial pulse was visually inconclusive. This workaround produces a world-space light, so its appearance differs from the stock first-person projection.

A later check in the regular Steam installation put the VPK ahead of the stock `pak01_dir.vpk` in `show_addon_load_order`. We also reproduced a lookup failure when the test's 130-byte addon path was truncated during priority handling. Visual validation of the full workaround with an ordinary Workshop installation remains open. [Valve's addon load-order command](https://store.steampowered.com/oldnews/4235)

## Test environment

- Steam client build `26770911`, native Linux x86, using Vulkan.
- Linux dedicated server running L4D2 `2.2.4.3`, engine build `10097`, with live SourceTV and `tv_transmitall 1`. The test map was `c2m1_highway` and the broadcast delay was zero.
- Stock Linux `client.so` SHA-256 `6d129e8335a2957747e92c63a28faa72f657bfdf12f2586a6a977ce0336126d6`.
- Validation covered live SourceTV on this Linux build. Windows, Proton, and SourceTV demo playback remain outside the tested scope.
