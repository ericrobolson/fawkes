# Performance and next steps

Run `make bench BENCH_COUNTS="20000"` after bootstrap. The default
`make bench` runs all five populations. Read the [harness guide](../benchmarks/README.md)
and [measured report](../benchmarks/results/report.md). The 20,000-enemy
native system averaged 0.310 ms per tick across three repetitions. The
generated transaction probe averaged 1.97 ms for one accepted Attack on
that world. These costs measure distinct operations.

For a larger action RPG, start by authoring components and guarded commands
for discrete decisions. Keep presentation interpolation outside simulation.
For continuous movement and many attacks, the experiment favors shared
spatial queries and one ordered damage batch per tick. A future compiler
extension could represent a tick reducer explicitly, buffer old values for
rollback, and stage spawn/destruction requests until validation succeeds.
A scheduler would need stable ordering for equal due ticks and serialized
pending work. A gameplay RNG would need a versioned state field and replay
tests. Neither is currently part of the DSL.
