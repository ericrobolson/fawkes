# Fawkes · C++20 single-header library

Fawkes turns player commands into ordered events. Each session owns its
state, command history and event history. A failed command leaves all three
unchanged. Copy [fawkes.hpp](fawkes.hpp) into your include path to use it.
The header depends only on the C++20 standard library.

[Quick start](#quick-start) · [Rules](#define-rules) · [Reactions](#order-reactions) ·
[Schedule and RNG](#schedule-actions-and-reproduce-draws) · [Replay](#run-a-headless-battle) ·
[Browser demos](#play-the-browser-examples) · [Tests](#build-and-test-independently)

## Quick start

All commands below run from `header-only/` unless stated otherwise.
The Makefile uses Zig 0.14.1 as the C++ compiler. It prefers the repository's
`../.tools/py/ziglang/zig` and otherwise searches PATH. If you need just
the compiler, install it locally with `python3 -m pip install --target ../.tools/py ziglang==0.14.1`.

```sh
make test
make run-mooncall SEED=42
```

Expect the native suite to report 153 type combinations and 153 journal
replays. The scripted match ends with `B wins in 9 turns, 62 events.`
Neither command needs a display, game assets or a Godot installation.

## Define rules

Save this complete example beside the header as `door.cpp`. The command
asks to open a door. A guard rejects repeated requests. The reducer owns
the actual state change.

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
  if (session.submit(Open{}) != fawkes::Error::rejected)
    return 3;
  return session.state() == Door::open && session.events().size() == 1 ? 0 : 4;
}
```

Compile with any C++20 compiler. A successful run exits silently with code zero.

```sh
c++ -std=c++20 -I. door.cpp -o door
./door
```

| Method | Callback | When it runs |
| --- | --- | --- |
| `cmd.require` | `bool(const State&, const T&)` | Before staging a command |
| `cmd.emit` | `Event(const State&, const T&)` | Once all guards pass |
| `event.reduce` | `void` or `Error` with `(State&, const T&)` | Once per event |
| `invariant` | `bool(const State&)` | At build time and after every reduction |

Pass a configuration lambda to `command<T>` or `event<T>` as shown above.
The emitter may return any alternative of the event variant.
Each command needs exactly one emitter. Guards run in registration order and
stop at the first rejection. Each event may have one reducer and any number
of reactions. A reducer can return `void` or a `fawkes::Error`. The builder
returns an empty optional for missing or duplicate emitters, duplicate
reducers, empty `std::function` callbacks, null function pointers, or an
initial state that violates an invariant.

After reduction, the session checks every invariant before running reactions.
Use `.react(emit)` or `.when(predicate, emit)` to queue another event. Both
callbacks see the updated state and the triggering event. The default order
is FIFO. The default budget of 64 includes the command's first event and
every immediate or deferred event. Pass a different limit as the second
argument to `submit`.

### Submission results

| `fawkes::Error` | Meaning |
| --- | --- |
| `ok` | The session committed the new state and appended both journals. |
| `rejected` | A guard returned false. |
| `invariant` | A staged state failed a check. |
| `limit` | The first event or a follow-up would exceed the budget. Check for cycles before increasing it. |
| `overflow` | A reducer explicitly reported arithmetic overflow. The game performs the arithmetic check. |

Reducers can return any of these errors to abort the entire submission.
Publish UI effects or write to disk only after `submit` returns `ok`.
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

## Order reactions

Use `.immediate(priority, predicate, emit)` to settle an effect before
checking the next reaction. Each immediate child runs its own immediate
chain first. Higher priorities run first among siblings, with registration
order breaking ties. Predicates and emitters see the latest state, so a
heal can prevent a subsequent low-health effect.

Use `.deferred(priority, predicate, emit)` to queue work after the current
event's immediate children finish. Predicates are checked and payloads
created at enqueue time. The session then runs queued events by descending
priority across the whole submission. Ties keep FIFO order. The existing
`.react` and `.when` APIs use deferred priority zero. Both new methods accept
an unconditional form with the predicate omitted.

A minimal ordering example uses these registrations inside the builder.
Here `low_hp` checks the latest state and `consume` emits an item event.

```cpp
.event<Hit>([](auto &event) {
  event.reduce(apply_damage)
       .immediate(20, knocked_out, replace_unit)
       .immediate(10, low_hp, consume)
       .deferred(0, next_action);
})
```

For example, a hit can consume a berry and heal the target before checking
whether a second item should activate. A later queued attack sees both
effects. The event journal records execution order. If a reaction loops,
the event budget stops the submission and the session rolls back.

## Schedule actions and reproduce draws

Keep the scheduler and generator in your copyable game state. Only reducers
should change them during a session. Draw a tie breaker once when adding an
action so sorting never consumes randomness.

```cpp
#include "fawkes.hpp"

struct Turn {
  fawkes::Rng rng{42};
  fawkes::Schedule<std::uint32_t> actions;

  void plan(std::uint32_t actor, std::uint32_t speed) {
    actions.add(actor, {.phase = 1, .priority = 0, .initiative = speed,
                        .tie_breaker = rng.next()});
  }
};

int main() {
  Turn turn;
  turn.plan(1, 50);
  turn.plan(2, 90);
  return turn.actions.pop() == 2 && turn.actions.pop() == 1 ? 0 : 1;
}
```

`actions.pop()` returns the next action or an empty optional. Order is lower
phase, higher signed priority, higher initiative, lower tie breaker, then
insertion order. Omitted fields default to zero. Game rules decide when to
pop and whether a queued action remains legal.

`Rng` uses xoshiro256** seeded by SplitMix64. The default seed is zero.
`next()` produces a 64-bit value. Bounded draws use rejection sampling.

| Call | Result |
| --- | --- |
| `rng.uniform(n)` | An integer from 0 through n − 1, or 0 for n = 0 |
| `rng.range(lo, hi)` | An integer including both endpoints, or lo if hi ≤ lo |
| `rng.chance(k, n)` | True with probability k/n, always false for n = 0, always true for k ≥ n > 0 |
| `rng.roll(n)` | A roll from 1 through n, or 0 for n = 0 |
| `rng.shuffle(deck)` | An in-place Fisher–Yates shuffle of an indexed container |

Copying state preserves pending actions and the exact next draw. A failed
submission leaves both unchanged. For reproducible matches, keep unrelated
AI or presentation draws on separate streams and replay with the same
initial state, rules, and commands. See [the unit tests](tests/header_only.cpp)
for examples of replay and rollback.

## Run a headless battle

From this directory, run `make run-mooncall SEED=42` to play the
[Mooncall doubles demo](examples/mooncall/README.md). Its C++20 simulation
uses independent AI and combat draws, a turn schedule and immediate reactions
for held items and reserve replacements. The demo needs no assets or display.

To confirm a deterministic run, compare two complete traces.

```sh
make .build/mooncall
.build/mooncall 42 > .build/first.log
.build/mooncall 42 > .build/replay.log
cmp .build/first.log .build/replay.log
```

For player-controlled games, keep the original setup and accepted commands.
A seed alone cannot reconstruct player choices. Given an existing session
and its game definition, replay the journal into a fresh session.

```cpp
auto replay = game->create();
for (const auto &cmd : session.commands()) {
  if (replay.submit(cmd) != fawkes::Error::ok)
    return 1;
}
```

See [Mooncall's tests](examples/mooncall/test.cpp) for comparisons of HP,
random generator state, submitted turns and battle reports. The example's
[README](examples/mooncall/README.md) lists move indices and target slots.

## Play the browser examples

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

## Build and test independently

The browser builds use Python 3 to embed the WebAssembly in HTML.
`make check` additionally needs Google Chrome or Chromium on PATH.

- `make` builds all four offline files in `.build/`.
- `make test` runs the native library and game tests.
- `make check` also builds the demos and runs the browser tests with headless
  Google Chrome. Set `CHROME=chromium` to select Chromium.
- The browser run targets use `xdg-open` by default. Set `OPEN=open` on macOS.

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
