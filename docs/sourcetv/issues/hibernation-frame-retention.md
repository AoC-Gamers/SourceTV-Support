# L4D2 SourceTV retains old frames during hibernation

A dedicated server with SourceTV can accumulate old broadcast frames over idle and wake cycles. This can appear as memory growth even after the connected clients leave.

## Reproduce with the original server

1. Start an isolated dedicated server with SourceTV, a fixed `tv_delay` and `tv_snapshotrate`, and hibernation enabled.
2. Join and leave repeatedly to move the server between active and hibernating states. Sample the SourceTV frame count and process memory at the same points in each cycle.
3. Repeat with Support using the same map, delay, and snapshot rate. Compare retained frames as well as memory, since allocator behavior can affect RSS.

**Observed.** The original project reported a leak from adding HLTV frames around hibernation. [Original correction list](https://github.com/shqke/sourcetvsupport#fixed-issues)

**Expected.** The retained frame history stabilizes around the amount needed for the configured delay. The delayed broadcast has enough history to resume.

## Server-side cause and fix

Support trims the oldest frames after the engine adds a new HLTV frame. The threshold uses the delay and the snapshot rate with headroom and a floor from the engine. It bounds the accumulation addressed by this report. Hibernation can also affect whether the master wakes up broadcasting. That behavior was observed separately in the test environment below. [Frame hook](../../../extension/hooks/detours.cpp) · [Retention policy](../../../extension/hooks/frame_retention.h)

## Test environment

- The Linux x86 native test checks the frame limit and oldest-first pruning. [Frame retention test](../../../tests/native/frame_retention.cpp)
- An isolated SRCDS run, L4D2 build `10097`, reproduced a wake-up state where SourceTV stayed inactive until map change on both compared builds. It did not measure memory growth over an extended series of cycles.
