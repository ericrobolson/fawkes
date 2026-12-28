# Verification record

Debian 13, x86-64. The checks below ran on the Cloud development host.

1. Bootstrap — Makefile, scripts/install-tools.sh and build.zig. A Zig C++20
   smoke program printed ok. A fresh make install in an isolated project
   directory completed, then repeated offline. The permanent Zig targets
   exercise the real library and tests instead of retaining the smoke app.
2. Compiler — GameSpec, Decl, Expr and Typed in compiler/ast.lisp plus
   validate and emit. GCC accepted the generated translation unit. The
   compiler suite rejects duplicate, missing and unsafe names, incorrect
   types, invalid scopes, unreachable phases, unconditional cycles and
   unsupported native expressions. Source context is by definition and
   field. Coalton macroexpansion offsets are not file line numbers.
3. Runtime — Session stages each command, reduce applies simultaneous
   updates and react schedules facts. Zig tests passed numeric boundaries,
   budget rollback, invariant rejection, timeline causality, schema errors,
   command replay and reducer-only replay. Session copies favor simplicity
   over throughput.
4. Game — make build and make run < tests/match.txt ended with One winning
   2–0. make test passed all nine combinations in both orders, a win for
   Two, privacy, duplicate and invalid commands, post-match rejection,
   restart, malformed input, EOF, authored tests, protected files and
   C11/C++ ABI consumers. make format and absolute custom OUTPUT generation
   succeeded. make clean preserved the custom manifest and installed tools.
5. Enforcement — make check passed after a clean rebuild. make lint accepted
   the core and positive fixture. Clang-Tidy reported 11 suppressed warnings
   and no failing diagnostics. The AST fixtures rejected floating point,
   unordered maps, clock access, RNG and platform headers. Two generations
   compared byte-for-byte. Zig 0.14.1 Debug and ReleaseFast and GCC 14.2.0
   produced identical scripted output and digest 13611908800460925461.
   GCC ASan/UBSan passed with leak detection disabled because LeakSanitizer
   failed under tracing. make unreal exported the module and Zig compiled
   its portable translation unit. GCC ran the exported core. An isolated
   edit to the authored goal produced a one-round match without C++ edits.

No UBT, Godot, Emscripten, macOS, second CPU architecture or interactive
terminal privacy test was run. Engine loading, browser memory access and
live terminal echo behavior remain unverified. The regression suites
target the bundled game. Compiler and runner support a single two-enum
action. The runtime intentionally has no random source or binary decoder.

## Phase 2 on Ubuntu 24.04.5 x86-64

The imported Init history contained the Phase 1 JSON implementation.
The baseline passed make check. EnTT 3.15.0 compiled under Zig 0.14.1 with
exceptions and RTTI disabled. The compiler diagnostics now cover ECS schemas,
constructors, membership checks, named reads and writes. Combat tests cover
causal history, atomic failure, bounded attacks, replay, strict JSON and
continued play from a snapshot.

The two-game check compared Zig Debug, Zig ReleaseFast and GCC scripted
outputs. The RPS journal digest remained 13611908800460925461 and Combat
Sandbox produced 18220519158943802773. Checks include portable Unreal source
exports, ASan/UBSan, regenerated files, policy fixtures and the original
goal-edit test. Engine loading and WASM builds remain unverified.
See [measured swarm results](benchmarks/results/report.md) for the native
batch workload and the distinct transaction probe.
