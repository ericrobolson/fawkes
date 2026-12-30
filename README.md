# gamec

Compile trusted Coalton game declarations into a standalone C++20 library and a
terminal game. The default is local two-player Rock Paper Scissors, first to two
wins. Combat Sandbox exercises typed components and EnTT 3.15.0. No Lisp, Zig runtime or game engine is required by the game logic.

## Phase 2

Start with [how it works](docs/how-it-works.md), [ECS authoring](docs/ecs.md),
[save and restore](docs/serialization.md), [determinism](docs/determinism.md)
and [benchmark results](benchmarks/results/report.md). The official EnTT
single header and MIT license are included in runtime/entt.

To start from the offline Git bundle, run these commands in the download
directory. First-time tool installation needs network access.

```sh
git clone gamec.bundle gamec
cd gamec
make install
make check
make run GAME=combat-sandbox
make bench
```

Enter 1 then 2 three times to defeat the dummy. Use quit to exit.
To publish your clone later, first create an empty repository on GitHub.
The clone points origin at the bundle. Replace that URL before pushing.

```sh
git remote set-url origin https://github.com/YOUR-ACCOUNT/YOUR-REPO.git
git push -u origin main
```

## Standalone Rust crate

[The Rust quick start](rust/README.md) covers the dependency-free Cargo library,
the five example games and their replay tests. Run `make rust-test` with Cargo
or `make rust-check` to include the browser and C++ comparisons.
Run `cargo run --manifest-path rust/Cargo.toml --example mooncall -- 42`
to play a seeded doubles battle.

## Standalone C++ builder

[header-only/fawkes.hpp](header-only/fawkes.hpp) provides an independent C++20
rule builder. Run `make header-only-test` with Zig to exercise it without
Coalton, generated code, or EnTT. The existing games still use Coalton.
Run `make -C header-only run-mooncall SEED=42` for an asset-free doubles battle.
See the [C++ quick start](header-only/README.md#quick-start) for setup and
the [browser examples](header-only/README.md#play-the-browser-examples) for
`make run-rock-paper-scissors`, `make run-connect-4`, `make run-beacon-siege` and `make run-rts`.

## Browser demo

Run `make combat-html`, then open [zig-out/combat.html](zig-out/combat.html) locally.
The file embeds the Combat Sandbox as WebAssembly and works offline. Click
Attack to strike the dummy and inspect the emitted events. Restart creates
a fresh session. Rebuild after changing the Coalton rules.

Run `make test-combat-html` for the optional headless browser smoke test
(set `CHROME=chromium` to use Chromium).

## Play

Use GNU Make, Bash, Python 3.10+ with pip, curl, tar and a native C++ development
environment (headers for Clang tooling). Run from the repository root.

```sh
make install
make run
```

Enter one number per line. Player 1 is One, player 2 is Two. Choices are
1 Rock, 2 Paper and 3 Scissors. Either player may go first. For example,
enter 1, 1, 2, 3 on separate lines to give One a round win. Type
`restart` or `quit` at any prompt. EOF also exits. For a scripted match run
`make build && zig-out/bin/play --digest < tests/match.txt`. See
[terminal privacy](runner/README.md).

## Toolchain and commands

Tested on Debian 13 x86-64. Use SBCL 2.5.2, the Coalton snapshot and dependency
URLs in scripts/deps, Zig 0.14.x (tested 0.14.1), clang-format 19.1.7,
clang-tidy 19.1.0 and Python libclang 18.1.1 as the compatibility baseline.
Coalton syntax varies by snapshot. The bootstrap tries ASDF first, then
downloads the listed Lisp archives if Coalton fails to load. Use a clean
ASDF environment if your existing Coalton uses different calling conventions.
Downloads require HTTPS access to Debian, PyPI and beta.quicklisp.org.
Tools and caches live in .tools. No sudo or global shell changes.
The local SBCL fallback uses dpkg-deb on Linux x86-64. On other hosts install
SBCL first. On macOS use Xcode command line tools, Homebrew SBCL and GNU Make
(`gmake`), and Python with pip. macOS is unverified. Windows is unsupported.

| Command | Result |
| --- | --- |
| `make install` | Bootstrap missing dependencies, safe to repeat |
| `make generate GAME=rock-paper-scissors OUTPUT=./generated/custom` | Generate into that exact directory |
| `make build` | zig-out/lib/libgame.a and zig-out/bin/play |
| `make test` | Zig C++/C tests, compiler diagnostics and CLI regressions |
| `make lint` | Clang-Tidy and libclang policy including negative fixtures |
| `make format` | Regenerate formatted output and format handwritten core, runner and native tests |
| `make bench` | Headless swarm scaling, results in .build/swarm.csv |
| `make check` | Both games, ECS tests, lint, export, regeneration, cross-build and sanitizer checks |
| `make clean` | Remove local build products and verified default files for GAME. Keep .tools and custom outputs |
| `make unreal` | Export zig-out/unreal/Source/GameCore |
| `make wasm` | Optional Emscripten JS/WASM build |

The default output is generated/rock-paper-scissors. GAME selects an examples/
directory by name. SPEC is unsupported. Authored Lisp executes at build time.
Only run trusted inputs. Keep custom output outside build caches. Publication
stages within OUTPUT, verifies SHA-256 hashes from manifest.json, refuses
collisions and replaces individual files atomically, manifest last. Files with
unknown layouts require manual review. Avoid concurrent writers. Generated
files in the default tree are ignored. Ignore any other in-repo output
locations yourself. Build and test run offline after installation.

## Authoring

See [game.lisp](examples/rock-paper-scissors/game.lisp) and
[tests.lisp](examples/rock-paper-scissors/tests.lisp). The two files load in
order in gamec.dsl. Define `spec` as a `Game` with an ASCII alphanumeric
name starting with a letter, positive U32 schema version and ordered list
of declarations. Names are case sensitive. Bump the version whenever replay
semantics or encoding change. To play first to three, change

```lisp
(define goal (Lit 3))
```

in place of the existing goal and run `make run`. The default regression
suite expects two wins. Update expectations if making that change permanent.

* EnumDef takes name and tags, numbered from 1 in order. Slot takes field,
  type, constant initializer and visibility. Use Bool, U32 or a declared enum.
  Include round U32, phase Phase and a Phase enum. Edge declares a legal
  transition. Staying in the same phase is always allowed.
  ECS games reserve the slot names `entities` and `nextId` for JSON snapshots.
  Slot, component field and payload names cannot be `alse`, `loat`, `or` or
  `riend` because the generated C++ prefix `f` turns them into keywords.
* Action takes name, typed parameters, guard, initial fact name and arguments.
  The runner supports one action with two enum or Entity parameters. Fact takes a name,
  parameters, visibility and simultaneous field assignments evaluated against
  the prior state. Nil assignments explicitly mean no-op. Parameters and
  assignments are ordered lists of Tuple pairs.
* React takes name, source fact, post-state guard, target fact and arguments.
  Ensure takes name and state predicate. Scenario takes name, a list of
  parameter tag or entity name pairs and a final predicate. Each scenario starts fresh.
* Expressions include Lit, Always, Never, Tag, Field, Param, Same, Both,
  Either, Plus, Minus, Minimum, Maximum, LessThan, AtMost, GreaterThan,
  AtLeast, NegateBool and Choose. U32 addition and subtraction are checked.
  See [Combat Sandbox](examples/combat-sandbox/game.lisp) for Component,
  Entity, RefEntity, HasComponent, Attr and Assign. Ordinary Coalton
  functions compose expressions. There are no raw C++ escape nodes.

## Execution and wire format

compiler/ast.lisp defines Coalton ADTs, name lookup, expression type checking
and lowering. Common Lisp validates ordered declarations and dependency graphs,
assembles a validated-game, and emits headers and an ABI translation unit.
Only this validated representation enters emission. Conditional cycles warn,
literal Always cycles fail. Phase reachability uses declared edges. This
analysis cannot prove termination or predicate feasibility.

Include OUTPUT/include/game.hpp and runtime/ on the include path and compile
OUTPUT/src/game.cpp with C++20, exceptions and RTTI disabled. Each game has a
game_NAME namespace, also aliased as selected for a single-game build.
Use selected::Session, parse, submit, state(), events(), commands(), snapshot()
and journal(). The header contains the inline model. The archive exposes the
C functions. No callbacks run during simulation. A private copy validates
and drains FIFO events, applies each reducer, checks transitions and invariants,
records pre-event round/phase and then runs reactions in declaration order.
Failure, including more than 64 events by default, discards the copy.
Resource exhaustion is outside simulation semantics.

Session::replay_commands(version, commands, budget) reruns validation and rules.
The optional per-command budget defaults to 64. Supply the higher limit used
during play when replaying longer event chains.
Session::replay_events(version, entries) applies reducers only to trusted
resolved facts, checking sequence and phase/round context. These are typed
in-memory journals. There is no canonical binary decoder or untrusted journal
authentication. Both reject a different schema number.

Canonical integers are little-endian. A snapshot starts with U32 schema,
then slots in declaration order and optional [ECS data](docs/serialization.md). Enums use one byte, bool uses 0 or 1.
journal() starts with the snapshot, then U32 tag 1 and parameter bytes per
command, U32 zero terminator, then entries until EOF. Each entry encodes U64
sequence, U32 round, phase byte, U64 parent (zero absent), U64 command ID,
one-based fact byte and ordered payload. IDs start at one. The diagnostic
digest is FNV-1a 64 with defined modulo arithmetic. Both journals contain
private data. In RPS readiness bits distinguish empty slots from a choice.
The winner field is meaningful only in Over.

runtime/core.hpp also provides checked signed 32-bit add/subtract/multiply/
divide, strong IDs and scale-1000 fixed point multiply/divide with signed
64-bit intermediates. Division truncates toward zero. Zero divisors and
out-of-range results are errors. No floating point or wall-clock time is
needed. Lint inspects owned types, expressions, calls and includes, with
explicit compiler flags. Its deny lists are regression checks, not a proof.

## JSON for C++ consumers

Include `game_json.hpp` to opt in. Use the same include paths as the core.
The compiler generates the codecs from the validated declarations. The
single-header [nlohmann/json 3.12.0](https://github.com/nlohmann/json/releases/tag/v3.12.0)
and its MIT license live in runtime/nlohmann. The simulation, C ABI and
terminal do not require the JSON header.

```cpp
#include "game_json.hpp"

bool restore_match(const std::string& saved) {
  namespace g = selected;
  using Commands = std::vector<g::Model::Command>;
  auto commands = g::json_codec::decode<Commands>(saved);
  if (!commands) return false;
  auto replay = g::Session::replay_commands(g::Model::version, commands.value);
  if (!replay) return false;
  // replay.value owns the rebuilt session.
  return true;
}
```

For a session called `game`, save commands with
`selected::json_codec::encode(game.commands())`. The same API handles
generated enums, GameState, the command, individual fact records, EventData,
Session::Entry and the two journal vectors returned by commands() and events().
For example a single command has this JSON representation (key order is
insignificant).

```json
{
  "game": "RockPaperScissors",
  "version": 1,
  "type": "SubmitChoice",
  "data": {"player": "One", "choice": "Paper"}
}
```

Enum values use authored names. The Event variant carries a fact name and
payload. A timeline entry includes sequence, round, phase, nullable parent,
command ID and event. Preserve 64-bit integers when exchanging timelines
with consumers that use floating-point numbers. Raw JSON contains private
choices. Keep it off shared displays.

Check the Result from decode before reading its value. Mismatched game or
schema versions yield Error::incompatible. Invalid JSON, missing or extra
fields, duplicate keys, raw NULs, nesting beyond depth 12, unknown tags and
out-of-range integers fail decoding. Invalid in-memory enum values encode
as null and cannot be decoded. State decoding
checks authored invariants. Use Session::restore for a new journal from a validated snapshot. A decoded object alone does not establish legal
play. Replay commands to enforce the game's rules. Use replay_events only
with trusted facts. Canonical bytes remain the source for replay digests.

## Integration

runtime/game_abi.h declares an opaque handle. Pair gc_create with gc_destroy.
gc_submit takes two one-based U32 inputs. Return codes are 0 success,
1 rejected, 2 overflow, 3 zero divisor, 4 invariant, 5 event limit,
6 incompatible schema, 7 invalid. gc_snapshot returns required byte length
(0 for invalid handle). Supply null to query, then a caller-owned buffer.
Short buffers receive no writes. Never share STL or pass private snapshot
bytes directly to the player display.

* Unreal — copy the exported GameCore folder under Source, add the module to
  your project and game dependencies, and compile with UBT. The module entry
  is separate from portable sources. Use the inline C++ session or add your
  project's module export macros for cross-DLL C calls. Do not link the Zig
  archive across incompatible STL ABIs.
* Godot — compile the same game.cpp with both include paths in a version-matched
  godot-cpp GDExtension. Own the session inside the extension, translate
  commands and expose only projected state and public events.
* Browser — activate an Emscripten SDK and run make wasm. Load zig-out/game.js,
  use Module._gc_create and the other exported functions after runtime
  initialization. Allocate via _malloc, copy HEAPU8 bytes before _free and
  destroy the handle. The target omits the runner and does not target WASI.

See [verification notes](CHECKPOINTS.md) for coverage and platform limits.
