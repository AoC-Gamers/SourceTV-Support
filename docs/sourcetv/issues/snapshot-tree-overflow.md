# L4D2 can hit a CUtlRBTree overflow when changing maps

A map transition can crash the server with `CUtlRBTree overflow` while it releases packed entity snapshots. The original report names several third-party maps as common cases. [Issue #37](https://github.com/shqke/sourcetvsupport/issues/37)

## Reproduce with the original server

1. Use an isolated server and a map from an affected run. Enable SourceTV and play until the point where the transition previously failed.
2. Change the level and record the exact error and call stack if the crash occurs.
3. Repeat from the same setup with Support active. Confirm that the next map loads and the master starts broadcasting again.

**Observed.** Cleanup can hit a tree overflow at the end of a map when the packed-entity pool has accumulated enough state.

**Expected.** The transition releases the packed entities and starts the next map without hitting the container limit.

## Server-side cause and fix

The engine cleanup path builds a `CUtlRBTree` with a 16-bit index while clearing the packed-entity pool. Support clears that pool before calling the original `CFrameSnapshotManager::LevelChanged` handler, so that cleanup receives an empty pool. The underlying engine fix would remove the index-size dependency from this cleanup path. This report covers the packed-entity case identified by its stack. [Snapshot cleanup hook](../../../extension/hooks/detours.cpp)

## Test environment

- Linux x86 SRCDS, L4D2 build `10097`. Routine chapter transitions with Support completed and broadcasting resumed.
- The routine transitions did not recreate the packed-entity load from issue #37. The original report supplies the affected error and call path. [Issue #37 crash references](https://github.com/shqke/sourcetvsupport/issues/37)
