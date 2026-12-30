# Fawkes for Rust

Fawkes turns player commands into ordered events. A session commits the new
state, command and event history together. If a guard, reducer, invariant or
event budget fails, all three stay unchanged.

This crate uses only the Rust standard library. The game logic runs independently
of C++, Zig, Coalton and the browser. To use a local checkout, point Cargo at
this directory. Adjust the relative path from your application's Cargo.toml.

```toml
[dependencies]
fawkes = { path = "../fawkes/rust" }
```

## Quick start

The door example mirrors the C++ quick start. A guard rejects the second
request. Only the reducer receives mutable state.

```rust
use fawkes::prelude::*;

#[derive(Clone, Copy, Debug, PartialEq)]
enum Door { Closed, Open }
#[derive(Clone, Copy)]
struct Open;
#[derive(Debug, PartialEq)]
struct Opened;

fn main() -> Result<(), Error> {
    let game = Game::<Door, Open, Opened>::builder(Door::Closed)
        .require(|door, _| *door == Door::Closed)
        .command(|_, _| Ok(Opened))
        .reduce(|door, _| *door = Door::Open)
        .build()?;

    let mut session = game.create();
    session.submit(Open)?;
    assert_eq!(session.submit(Open), Err(Error::Rejected));
    assert_eq!(session.state(), &Door::Open);
    assert_eq!(session.events(), &[Opened]);

    let mut replay = game.create();
    for &command in session.commands() {
        replay.submit(command)?;
    }
    assert_eq!(session.events(), replay.events());
    Ok(())
}
```

## Define rules

Use `Game<State, Command, Event>` with enums for multiple command and event
types. An exhaustive `match` takes the place of the C++ registrations for
each variant. Register exactly one `command` and optionally one `reduce`.
Missing or duplicate handlers return `Error::InvalidRules` at build time.
Rust checks function signatures and excludes null callbacks at compile time.

1. Each `require` checks the current state and command in registration order.
   The first false result stops processing with `Error::Rejected`.
2. The command handler returns the first event or an error. A successful
   command stages an independent clone of the state.
3. The reducer applies each event and returns `()` or `Result<(), Error>`.
   Use checked arithmetic and return `Error::Overflow` on failure. Each
   `invariant` must hold at build time and after every event.
4. Each reaction returns `Some(event)` or `None`. Use a match guard or
   `bool::then` for the C++ conditional `when` behavior.
5. Once all work succeeds, `events()` records execution order and
   `commands()` records accepted inputs. Deliver external effects after success.

```rust
use fawkes::prelude::*;

enum Command { Attack(u32), Rest }
#[derive(Debug, PartialEq)]
enum Event { Hit(u32), Defeated, Rested }

let game = Game::<u32, Command, Event>::builder(10)
    .require(|hp, _| *hp > 0)
    .command(|_, cmd| Ok(match *cmd {
        Command::Attack(n) => Event::Hit(n),
        Command::Rest => Event::Rested,
    }))
    .reduce(|hp, event| {
        match *event {
            Event::Hit(n) => *hp = hp.saturating_sub(n),
            Event::Rested => *hp = hp.checked_add(1).ok_or(Error::Overflow)?,
            Event::Defeated => {}
        }
        Ok(())
    })
    .invariant(|hp| *hp <= 10)
    .react(|hp, event| match event {
        Event::Hit(_) if *hp == 0 => Some(Event::Defeated),
        _ => None,
    })
    .build()?;
let mut session = game.create();
assert_eq!(session.submit(Command::Rest), Err(Error::Invariant));
session.submit(Command::Attack(10))?;
assert_eq!(session.events(), &[Event::Hit(10), Event::Defeated]);
# Ok::<(), Error>(())
```

## Reaction order and limits

- `immediate(priority, f)` suspends the parent until the child's immediate
  descendants finish. Higher priorities run first, with registration order
  breaking ties. Each sibling sees the state left by previous children.
- `deferred(priority, f)` evaluates the condition and builds the payload
  after the parent's immediate children finish. Queued events compete
  globally by descending priority with FIFO ties. They run when the immediate
  stack is empty. Their conditions are evaluated only at enqueue time.
- `react(f)` is shorthand for `deferred(0, f)`. A reaction returning `None`
  costs no events. `submit` allows 64 events, including the first and any
  queued children. Use `submit_with_budget(cmd, limit)` to override it.
  Exceeding the budget returns `Error::Limit` and discards the submission.

## Deterministic sessions

Rules are shared through an Arc. Callbacks implement `Fn + Send + Sync + 'static`.
Clone a session to branch with its histories, or create a new session and
resubmit accepted commands with the original rules, seed and sufficient budget.
Use independent state copies. Shared mutable data, clocks, I/O and callback
side effects can escape rollback. Store any future draws and actions in state.

`Rng::new(seed)` uses SplitMix64 and xoshiro256** with the same sequence as
the C++ header. The default seed is zero. Use `next_u64`, `uniform(bound)`,
inclusive `range(lo, hi)`, `roll(sides)`, `chance(successes, total)` and
Fisher-Yates `shuffle`. Keep AI draws separate from combat draws when needed.

`Schedule<T>` handles small batches of actions. Lower phase runs first, then
higher priority, higher initiative and lower tie breaker. Exact ties are FIFO.
Draw a random tie breaker once at insertion. Check that the actor is still
eligible when an action is popped.

```rust
use fawkes::prelude::*;
let mut rng = Rng::new(42);
let mut queue = Schedule::new();
queue.add("attack", OrderKey { phase: 1, initiative: 90,
    tie_breaker: rng.next_u64(), ..Default::default() });
queue.add("switch", OrderKey::default());
assert_eq!(queue.pop(), Some("switch"));
assert_eq!(queue.pop(), Some("attack"));
assert_eq!(queue.pop(), None);
```

## Run the examples

From the rust directory, run `cargo run --example mooncall -- 42` or
`cargo run --example connect-4`. Each of the four arcade examples accepts
an optional initial value followed by numeric action and argument pairs.
Omit pairs to run a short demo. For example, `cargo run --example
rock-paper-scissors -- 0 0 2 1 0 2 1` plays three winning throws.

| Example | Initial value | Action and argument |
| --- | --- | --- |
| rock-paper-scissors | Ignored | Player and rival throws, numbered 0–2 for rock, paper, scissors |
| connect-4 | Ignored | Column 0–6 and 0 |
| beacon-siege | Deck seed | Hand slot 0–5 and 0 to play or 1 to swap |
| rts | Even unit count 2–50,000 | 0 0 to tick, or 1 and y × 1024 + x to rally |
| mooncall | Unsigned 64-bit seed | Scripted opening followed by CPU turns |

Mooncall uses two teams of six builds. Each picks four distinct members,
two active and two in reserve. A turn contains four (move, target) pairs
in A-left, A-right, B-left, B-right order. Move −2 delegates to the CPU,
−1 switches to reserve 2 or 3, and 0–4 select Strike, Pulse, skill, Protect
or Struggle. Struggle requires exhausted PP. Attacks target opposing slot
0 or 1. Use zero for untargeted moves. Each report includes the active slot,
unit snapshot, kind and text. Seed 42 ends with B winning in 9 turns and
62 events.

## Verification

- `cargo test` runs core tests, the five games and these documentation examples.
  Mooncall covers 153 type combinations, 951 turns and 153 journal replays.
- `make browser` builds four self-contained HTML files in
  `target/browser/.build/`. Open them directly in a browser. This requires the
  wasm32-unknown-unknown Rust target, Python 3 and the sibling header-only
  directory for the shared HTML and JavaScript views.
- `make browser-test` runs the shared browser exercises in headless Chrome.
  Override the executable with `CHROME=chromium` if needed.
- `make parity` uses Node.js and the C++ Makefile with Zig to compare return
  codes, event counts and exposed fields after scripted commands. It also
  compares complete Mooncall transcripts for five seeds.
- `make check` runs all three suites. Use `cargo doc --open` for API docs.
