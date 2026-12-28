# Headless swarm results

**The 20,000-enemy native simulation sustained 60 Hz on this machine.**
The slowest of 3,600 measured ticks took 0.505 ms. None exceeded 16.67 ms.
Even the slowest observed tick fit the 8.33 ms, 16.67 ms and 33.33 ms budgets
for 120, 60 and 30 Hz. These measurements exclude rendering, host integration
and per-shot generated transactions.

Ubuntu 24.04.5, x86-64, Intel Core i9-12900K, 16 cores, 24 logical CPUs
available (0–23). Visible user cgroups reported unlimited CPU quota
(`max 100000`). lscpu reported no hypervisor. This was a single-thread
run on a shared desktop with no CPU pinning or frequency control. No cloud
instance or engine was benchmarked. Zig 0.14.1, C++20, -O3 -DNDEBUG,
-fno-exceptions -fno-rtti. See [methodology](../README.md).

## Native tick times in milliseconds

Each column averages three run statistics except max and peak RSS, which
show the highest observed values. All grid runs had zero ticks over 16.67 ms.

| Enemies | Mean | Median | P95 | P99 | Max | Ticks/s | Peak KiB |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 1,000 | 0.0251 | 0.0250 | 0.0274 | 0.0289 | 0.0456 | 39,922 | 3,760 |
| 5,000 | 0.0990 | 0.0987 | 0.1054 | 0.1089 | 0.1150 | 10,106 | 10,576 |
| 20,000 | 0.3097 | 0.3088 | 0.3212 | 0.3340 | 0.5051 | 3,229 | 34,924 |
| 50,000 | 0.6891 | 0.6911 | 0.7253 | 0.7601 | 0.8227 | 1,451 | 81,428 |
| 100,000 | 1.3317 | 1.3557 | 1.4335 | 1.4810 | 1.6356 | 751 | 160,876 |

At 20,000 each repetition evaluated 11,958,342 candidates, applied 528,365
hits, and recorded 175,761 deaths and the same number of respawns. The
883,109 native events averaged 2.38 million per second. Movement throughput
averaged 64.6 million enemy updates per second. All three final digests
were `4950522985407542166`.

## What costs time

* At 1,000 enemies, a full scan evaluated 614,400,000 candidates against
  595,227 for the grid. Tick time fell from 0.4020 to 0.0251 ms with
  identical final digests and counts for hits and deaths.
* At 20,000, movement and rebuilding the grid cost 0.2009 ms, queries
  0.0444 ms and batched damage plus replacement 0.0644 ms per tick.
  Movement and index construction dominate after spatial partitioning.
* Initialization averaged 3.69 ms. A deep copy originally took 5.65 ms.
  Reusing the source and destination handles during reconstruction removed
  repeated ordered-map lookups and reduced this to 2.13 ms. One generated
  Attack submission fell from 5.32 to 1.97 ms. These are single probes per
  repetition, subject to cache and allocation noise. The change targeted
  copying. Native tick means moved from 0.3051 to 0.3097 ms.
* JSON took 25.43 ms to encode 2,111,203 bytes and 144.20 ms to decode.
  Canonical serialization took 3.10 ms. At 100,000, JSON decode averaged
  2.86 seconds. Keep save/load outside the tick loop.

The [original measurements](before.csv) and [optimized measurements](swarm.csv)
contain every repetition, including system timings and serialization probes.
All corresponding final digests matched. The batch buffer is suitable for
independent damage work. The copy cost makes a separate full-world transaction
per attack impractical at this scale. A generated batch reducer with a tested
rollback journal is a future experiment.
