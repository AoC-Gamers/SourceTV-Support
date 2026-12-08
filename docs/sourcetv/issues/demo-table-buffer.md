# L4D2 SourceTV demo tables can exceed the recorder's buffer

A map with large network string tables or server class data can exceed the buffer used while SourceTV prepares a demo record. Playback depends on complete table records.

## Reproduce with the original client

1. Use a test map or server setup whose ordinary network tables exceed the affected recorder's capacity.
2. Record and close a SourceTV demo. Inspect recorder errors and play the file from a freshly started stock client.
3. Repeat with Support. Check whether the large records fit and whether playback reaches the end. If the writer logs a discarded record, check playback as a separate result.

**Observed.** The original recorder had insufficient room for either type of table. [Original correction list](https://github.com/shqke/sourcetvsupport#fixed-issues)

**Expected.** Valid records within capacity are written in full. The recorder reports an error for a table it cannot write.

## Server-side cause and fix

Support serializes string tables and server classes into a 2 MiB temporary buffer. It validates field sizes and commits a record only after checking the payload and destination. It logs the reason for omitting a record, which can still leave an incomplete demo. An engine fix would size the buffer for the complete encoded record and report failed writes to the recorder. [Demo writer hooks](../../../extension/demo/demo_tables.cpp) · [Payload validation](../../../extension/demo/demo_payload.h)

## Test environment

- Linux x86 native tests cover exact capacity, overflow, invalid field sizes, byte ordering, and an unavailable destination with controlled data. [Demo payload test](../../../tests/native/demo_payload.cpp)
- A routine DEV recording on build `10097` played to completion. That run did not exceed the stock buffer or test playback after a discarded record.
