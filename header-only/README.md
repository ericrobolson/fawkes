# Fawkes

Copy [fawkes.hpp](fawkes.hpp) into your include path. It uses only the C++20
standard library. Supply your own state, command, and event types.

```cpp
#include "fawkes.hpp"

enum class Door { closed, open };
struct Open {};
struct Opened {};
using Doors = fawkes::Game<Door, fawkes::Commands<Open>, fawkes::Events<Opened>>;

int main() {
  auto game = Doors::builder(Door::closed)
      .command<Open>([](auto &cmd) {
        cmd.require([](Door door, Open) { return door == Door::closed; })
           .emit([](Door, Open) { return Opened{}; });
      })
      .event<Opened>([](auto &event) {
        event.reduce([](Door &door, Opened) { door = Door::open; });
      })
      .build();
  if (!game)
    return 1;

  auto session = game->create();
  if (session.submit(Open{}) != fawkes::Error::ok)
    return 2;
  return session.state() == Door::open ? 0 : 3;
}
```

Each command needs exactly one emitter. Guards run in registration order and
stop at the first rejection. Each event may have one reducer and any number
of reactions. A reducer can return `void` or a `fawkes::Error`. The builder
returns an empty optional for missing or duplicate emitters, duplicate
reducers, or an initial state that violates an invariant.

After reduction, the session checks every invariant before running reactions.
Use `.react(emit)` or `.when(predicate, emit)` to queue another event. Both
callbacks see the updated state and the triggering event. Events run in FIFO
order. The default budget of 64 includes the command's first event. Pass a
different limit as the second argument to `submit`.

Each session shares the immutable definition and owns its state and journals.
A failed submission discards the staged state and all pending events. Copy
`state()` for a snapshot or submit the entries from `commands()` into a fresh
session to replay. Inspect `events()` with `std::visit` or `std::get_if`.

Use copyable value types with independent state copies. Keep callbacks
deterministic and capture configuration by value. Only reducers receive
mutable state. C++ cannot roll back writes through shared pointers, references
or external side effects. Callbacks are stored in `std::function` and can
allocate. Keep builder references local to their configuration callbacks.

See [the unit tests](tests/header_only.cpp) for conditional reactions,
checked arithmetic, rollback, and replay. Run `make test` from
this directory.

## Play the examples

Run these commands here or at the repository root. Each one builds a local
HTML file with embedded WebAssembly and opens it in the default browser.

| Command | Game | Builder features |
| --- | --- | --- |
| `make run-rock-paper-scissors` | First to three against the computer | [Guards and scoring reactions](examples/rock-paper-scissors/game.hpp) |
| `make run-connect-4` | Two players sharing a board | [Column validation, placement, wins and draws](examples/connect-4/game.hpp) |
| `make run-beacon-siege` | Solo or two-player cooperative card game | [Seeded deals, reserve swaps, paired effects, invariants and chained events](examples/beacon-siege/game.hpp) |
| `make run-rts` | Continuous two-army stress test | [Fixed ticks, orders, tile targeting and capture scoring](examples/rts/game.hpp) |

Use **Rules** in each game for instructions. The browser supplies the random
deal seed or opponent throw. The C++ sessions resolve every command. To
replay a siege, initialize it with the same seed before submitting the journal.

### Build and test independently

The Makefile uses Make, Zig 0.14.1 and Python 3. It can use the repository's
local Zig or a Zig on PATH. The library itself requires only C++20.

- `make` builds all four offline files in `.build/`.
- `make test` runs the native library and game tests.
- `make check` also builds the demos and runs the browser tests with headless
  Google Chrome. Set `CHROME=chromium` to select Chromium.
- The run targets use `xdg-open` by default. Set `OPEN=open` on macOS.

### Frontline stress test

Run `make run-rts`. Click the map to move Blue's rally point. Coral always
attacks the central square. The side with more units inside earns one point
every 30 ticks. Destroyed units immediately respawn at their edge to keep
the load constant. Choose 500 to 50,000 total units and 15 to 120 ticks per
second. Changing population resets the battle. Pause and Step let you
inspect a single simulation tick.

The browser schedules fixed ticks. One Fawkes command stages a copy of
the whole state, moves both armies, resolves combat, and journals an
advance event plus any scoring event. A padded spatial grid bounds target
search to nine tiles per shooter. Units can overlap and move directly
toward formation positions. This workload excludes pathfinding, collision
avoidance, and separate commands for individual units. The session retains
its command and event history until reset.

Tick p95 measures the last 180 simulation submissions. Paint measures the
latest position readback and canvas update on the CPU. FPS counts browser
animation callbacks. The loop limits catch-up to six ticks and checks a
20 ms time allowance between ticks. Missed counts discarded ticks since
the last rate change or reset. Hidden tabs and the rules dialog pause play.

Run `make bench-rts` for a roughly 45-second headless Chrome benchmark.
Each population/rate pair warms up for 3.5 seconds, then samples six
seconds with rendering enabled. The CSV reports measured simulation rate,
animation callbacks per second, tick p95 in milliseconds, discarded ticks
during the sample and cumulative kills. Browser timer resolution affects
short ticks. Compare results on the same machine under similar load.
