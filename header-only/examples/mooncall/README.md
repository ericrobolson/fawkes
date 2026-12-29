# Mooncall

Mooncall is a headless doubles combat example. It uses only C++20, the Fawkes header and numeric builds. From the Fawkes repository root, run

```sh
make -C header-only run-mooncall SEED=42
make -C header-only test
```

The demo switches A2 out for A4, guards B2, sets rain and fires a field attack. Both teams use the CPU after the first turn. With seed 42, B wins in nine turns. Pass another unsigned 64-bit seed to vary the match.

## Using the battle in another application

Add the header-only directory to the include path. Keep one battle instance per match.

```cpp
#include "examples/mooncall/game.hpp"

mooncall::Roster builds{};
mooncall::Picks picks{0,1,2,3,6,7,8,9};
mooncall::Battle battle(42, builds, picks);
if (battle.valid()) {
  mooncall::Turn plan{{{0,0}, {-1,3}, {-2,0}, {-2,0}}};
  if (battle.resolve(plan)) {
    const auto &frame = battle.state();
    const auto &lines = battle.log();
    // Read the new frame and this turn's log before submitting another turn.
  }
}
```

- Builds 0–5 belong to A and 6–11 to B. Pick four distinct indices from each side. The first two on each side lead. The next two serve as reserves in replacement order.
- Each build has a primary type, optional secondary type (−1 for none), coverage type, skill, ability, held item and six final stats in the range 1–999. The level-50 damage formula uses these stats directly. See the enums in [game.hpp](game.hpp).
- Submit four actions ordered A left, A right, B left, B right. Empty slots are ignored. Move −2 delegates to the CPU. Move −1 switches into reserve slot 2 or 3. Moves 0–3 select Strike, Pulse, skill or Protect. Move 4 is available after all PP are exhausted. Use opposing slot 0 or 1 for attacks and zero for untargeted moves. Call `move_info(build, index)` for presentation. On the returned move, `quarters_against(target_build)` gives type effectiveness in quarters (4 means neutral, 0 means immune, −1 means no damage rating).
- `resolve` rejects illegal choices and event-budget exhaustion atomically. This includes both random streams. For a replay, build a new instance with the original seed, builds and picks, then resubmit the turns in `commands()`. The event journal is available from `events()`.
- `state().result` is 0 during play, 1 for an A win, 2 for a B win and 3 for a draw. Each entry in `log()` carries the kind, active slot, a unit snapshot and display text for playback. Log tags identify original roster positions, so B3 always refers to build 8.

## Rules exercised

Switches resolve before moves. Move priority, speed at turn start and seeded tie-breakers determine the remaining order. A creature entering mid-turn can take an attack aimed at its slot. It cannot inherit the departing creature's action. Immediate replacements and healing finish before the next deferred action.

This example has a small, fixed set of moves, status effects, items and abilities. The CPU scores direct damage and does not plan switches. [test.cpp](test.cpp) covers validation, forced rollback, ordering, reactions, weather, type multipliers and seeded replay across all 153 distinct single and dual types.
