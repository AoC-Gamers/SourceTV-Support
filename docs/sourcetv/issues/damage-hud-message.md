# L4D2 SourceTV omits the damage announcement from the HUD

A Hunter can damage a survivor with a high pounce while the SourceTV viewer misses the announcement on the left side of the screen. The server sends the `PZDmgMsg` user message to game clients but can omit the SourceTV master from that event. [PR #56](https://github.com/shqke/sourcetvsupport/pull/56)

## Reproduce with the original client

1. Start a Versus match with SourceTV. Set up a Hunter and a survivor so the Hunter can land a high pounce that awards bonus damage.
2. Watch from a stock SourceTV client. Land the pounce and compare the announcement on the left of the screen with the one on the playing client.
3. Repeat with Support loaded, using the same event and camera target.

**Observed.** SourceTV can omit the HUD feedback even when the associated hit is visible.

**Expected.** The broadcast carries the damage announcement so the client can render the HUD feedback for the appropriate view.

## Server-side cause and fix

Support lets the original hit announcement run, then sends a reliable `PZDmgMsg` to the SourceTV bot. The message carries the event type, relevant user IDs, and damage amount. If the required entities are missing or the fields cannot be encoded, Support skips the added message. Valve could include the master when routing supported damage announcements. [Recipient and message hook](../../../extension/hooks/transmission.cpp) · [Message layout](../../../extension/hooks/transmission_policy.h)

## Test environment

- Linux x86 native tests verify the encoded bytes, invalid-field rejection, and how the message writer is opened and closed. [Transmission policy test](../../../tests/native/transmission_policy.cpp)
- The upstream change documents the visual symptom and fix. A stock-client HUD comparison on build `10097` remains unverified.
