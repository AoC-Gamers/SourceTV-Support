# SourceTV string table checks on dkr_m1_motel

## Reproduction attempt

A Coop incident occurred while clearing the previous SourceTV master on a same-map reload without a demo. Another incident occurred in Versus while writing initial demo data. The table of the first failure is unknown. The second involved soundprecache. A common cause remains unconfirmed.

1. Use an empty, unreserved Linux DEV server with [Dark Carnival Remix](https://steamcommunity.com/sharedfiles/filedetails/?id=1575673903). Keep the original extension for rollback. Install the diagnostic build while stopped and create `data/stv_tables_dev.enable` under the private SourceMod root before startup.
2. Load `dkr_m1_motel` in Coop with SourceTV active and four bots. Collect `[stv-tables]` lines from the SourceMod daily log. Reload the same map with `changelevel dkr_m1_motel` after about 102 seconds without a recording.
3. In separate runs start and close a short demo via `tv_record` and via SourceTV Manager's `SourceTV_StartRecordingEx`. Stop only the recording owned by the test. Check for recording errors, inspect the closed headers and repeat the map change.
4. With the server empty and stopped, remove the marker and restore the original extension. Verify the loaded binary after restarting. Removing the marker alone does not stop an active scan.

## Reading the trace

Each generation starts at the director callback after the engine populated the mirror. Compare `master_ready` with `after_repair`, then the periodic scans and `map_end`. A console changelevel can bypass `change_request`. The Manager path also samples `record_request` before recording. The `record_tables` hook runs after the engine writes initial server information.

Values are ordered game/HLTV. Compare counts, readable names and per-index differences within each generation. Indices are zero-based. An unreadable name, a name without a terminator in 256 bytes or an incomplete scan requires separate review. Periodic checks share a budget of 768 name pairs per frame. Full snapshots run synchronously and can affect timing.

### Checking the old TV master on reload

Trace v3 registers an instance-specific pre-hook and post-hook on the TV container's `INetworkStringTableContainer::RemoveAllTables`. The pre-hook remains armed after the frame scanner stops. The extension detaches both hooks at the next master binding or at unload. The game server's container is excluded.

- At `map_end`, keep the length and FNV-1a fingerprint of each TV name in table ID and index order. The five periodic tables supply their own snapshots. The remaining tables have separate `baseline` records. No entry text is logged.
- `clear_enter` reports the old master’s table count and microseconds since the end of the map snapshot. Each `before_clear` row compares that same TV table with its baseline. These rows do not compare against the incoming game map. Check cardinality separately from `diff`, which covers overlapping indices. A negative baseline or difference means that the comparison was unavailable.
- `clear_ready` reports inspection time. The following `clear_return` reports elapsed time across the original call and the number of tables remaining. Only the container is queried on return. A missing return requires checking the process and crash logs. Missing callbacks are not evidence of successful destruction.

These samples cover the boundaries of container cleanup. They cannot observe individual frees, validate allocator metadata, inspect user data or exclude changes between samples. Fingerprints can collide. A matching name can still belong to storage that fails on release.

## Initial run without cleanup hooks

On 2026-12-13 Vanilla DEV ran L4D2 Linux x86 build 10097 with Support 0.10.3 instrumented, Manager 1.2, zero TV delay and no human players. Four same-map reloads completed in one server process. The fifth load confirmed that the master came back.

| Load | Recording | Last map-end tick before reload |
| --- | --- | --- |
| 1 | None | 4564 |
| 2 | Console, 13.2 s, record_tables at tick 857 | 3083 |
| 3 | Manager, 11.8 s, record_request and record_tables at tick 903 | 1868 |
| 4 | None | 3089 |

All five tracked tables matched at every completed check. The game and mirror had 19,107 soundprecache names with the same digest `50ebf9b6`, 15,774 Scenes, 527 downloadables, 1,041 modelprecache and 13 genericprecache. Model name digests varied between loads and agreed within each load. Both demo headers were finalized. Client playback was not tested.

The crash did not reproduce. The original environment had 490 downloadables and 1,010 models. Bot-only runs do not cover the human gameplay sequence. Full snapshots took about 26–28 ms each. Keep this probe limited to DEV. The next useful comparison is a Coop run with matching content and the original sequence of gameplay events before reload.

## Follow-up with RemoveAllTables instrumentation

On the same DEV host and engine build, four more Coop reloads ran with four bots and no demo. The first pair inspected five tables. The second pair covered every table by ID. Each pair ran in a single process with a fresh TV master after each cleanup.

| Trace | Map-end tick | Time from snapshot to cleanup | Inspection | Original call | Tables on entry / return | Names inspected |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| v2 | 729 | 3.438 s | 13.815 ms | 2.642 ms | 17 / 0 | 36,462 |
| v2 | 3099 | 3.353 s | 14.038 ms | 2.579 ms | 17 / 0 | 36,462 |
| v3 | 3071 | 3.450 s | 14.794 ms | 2.606 ms | 17 / 0 | 37,290 |
| v3 | 877 | 3.340 s | 14.937 ms | 2.602 ms | 17 / 0 | 37,290 |

All sampled names were readable, none reached the length cap and all counts and per-index fingerprints matched the previous map-end snapshot. The full checks found two tables large enough for index 11948 in this configuration, soundprecache (ID 3) and Scenes (ID 14). That observation cannot identify the affected table in the Coop incident. The clearing operation returned normally on every attempt.
