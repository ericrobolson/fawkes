# Reproducing the swarm benchmark

From the repository root on Linux, run the following after `make install`.

```sh
make bench
make bench BENCH_COUNTS="20000"
make bench BENCH_COUNTS="1000 5000 20000 50000"
```

The default includes 100,000. Each invocation writes .build/swarm.csv.
The [recorded report](results/report.md) and CSVs stay untouched. Each
population runs in its own process. The harness fails on inconsistent final
digests, canonical JSON round-trip failures, incorrect population size or
a failed transaction probe. Counts from 1 to 100,000 are supported.
Populations up to 1,000 also run a brute-force oracle.

## Measurement boundaries

The harness uses Zig C++20 at -O3 with NDEBUG, exceptions and RTTI disabled.
A monotonic steady clock samples movement plus index construction, target
queries and damage plus replacement. The sum includes intermediate clock
reads. Warm up for 120 ticks then measure 1,200, three times from seed 12491.
Exclude startup, printing and all post-run probes. Each CSV row reports
one repetition. Percentiles use nearest rank and the median averages the two
middle observations. Rates use elapsed simulation time. Peak RSS in KiB is
the process high-water mark including codecs and previous repetitions.

The native system uses the generated Combat Sandbox records and World.
There are N mobile enemies plus the authored hero and a stationary dummy
reserved for a transaction probe. The player follows two triangle waves.
Enemies take one step per axis toward it. Each tick generates 512 independent
area attacks at seeded positions on a 4096 by 4096 integer field. Each
selects the closest enemy within 32 units. The uniform grid uses 64-unit
cells. Selection compares squared distance then stable ID. A tie is
independent of storage order. These are instantaneous attacks with no
projectile flight or complex AI.

Each enemy starts with 3 HP. Hit requests enter a FIFO write buffer.
Requests arriving after a kill are skipped. Dead entities are destroyed
and replaced in kill order after all borrowed component pointers have
been consumed. Counters count issued requests plus deaths and respawns as
native events. Hits count effective damage applications. Updates count one
movement per live enemy per tick. This batch path has no command journal
or general rollback.

After each run the harness times one deep copy and one generated Session
submit on the populated copy, which attacks the reserved dummy and resolves
two facts. The latter includes staging, rules, validation and commit.
Session restoration is outside this sample. Other separate probes time
canonical bytes and generated JSON encode/decode of the complete ECS state.
The harness owns the PRNG. Its final seed joins the canonical bytes for the
digest and is outside the game's JSON schema. Compilation and terminal I/O
are excluded from timing.
