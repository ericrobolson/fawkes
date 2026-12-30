GAME ?= rock-paper-scissors
OUTPUT ?= generated/$(GAME)
export GAME OUTPUT
export PATH := $(CURDIR)/.tools/usr/bin:$(CURDIR)/.tools/py/ziglang:$(CURDIR)/.tools/py/clang_format/data/bin:$(CURDIR)/.tools/py/clang_tidy/data/bin:$(PATH)
export PYTHONPATH := $(CURDIR)/.tools/py:$(PYTHONPATH)
export XDG_CACHE_HOME := $(CURDIR)/.tools/cache
export ZIG_GLOBAL_CACHE_DIR := $(CURDIR)/.tools/zig-cache
export CL_SOURCE_REGISTRY := $(CURDIR)/.tools/lisp//:$(CURDIR)/:
ifneq ($(wildcard .tools/usr/bin/sbcl),)
export SBCL_HOME := $(CURDIR)/.tools/usr/lib/sbcl
endif
.PHONY: install generate build test run lint format clean check unreal wasm
install:
	bash scripts/install-tools.sh
generate:
	python3 scripts/generate.py
build: generate
	zig build -j3 "-Dgame=$$OUTPUT"
run: build
	zig-out/bin/play
test: build
	zig build test -j3 -Dcombat=$(if $(filter combat-sandbox,$(GAME)),true,false) "-Dgame=$$OUTPUT"
	sbcl --dynamic-space-size 3072 --script tests/compiler.lisp
	python3 tests/integration.py
lint: generate
	bash scripts/lint.sh
format: generate
	$(MAKE) -C header-only format
	clang-format -i runtime/*.hpp runtime/*.h runtime/*.inc runner/*.cpp tests/*.cpp tests/*.hpp tests/*.c
check: ecs-test header-only-test
	$(MAKE) check-game GAME=rock-paper-scissors OUTPUT=generated/rock-paper-scissors
	$(MAKE) check-game GAME=combat-sandbox OUTPUT=generated/combat-sandbox
.PHONY: check-game
check-game: test lint unreal
	bash scripts/check.sh
unreal: generate
	bash scripts/export.sh
wasm: generate
	mkdir -p zig-out
	em++ -std=c++20 -fno-exceptions -fno-rtti -Iruntime -I"$$OUTPUT/include" "$$OUTPUT/src/game.cpp" --no-entry -sEXPORTED_FUNCTIONS=_gc_create,_gc_destroy,_gc_submit,_gc_snapshot,_malloc,_free -o zig-out/game.js
clean:
	python3 scripts/generate.py --clean
	rm -rf .zig-cache zig-out .build
.PHONY: ecs-test
ecs-test:
	mkdir -p .build
	zig c++ -std=c++20 -fno-exceptions -fno-rtti -Wall -Wconversion -Werror -Iruntime tests/ecs.cpp -o .build/ecs
	.build/ecs

BENCH_COUNTS ?= 1000 5000 20000 50000 100000
export BENCH_COUNTS
.PHONY: bench
bench:
	$(MAKE) generate GAME=combat-sandbox OUTPUT=generated/combat-sandbox
	mkdir -p .build
	zig c++ -O3 -DNDEBUG -std=c++20 -fno-exceptions -fno-rtti -Iruntime -Igenerated/combat-sandbox/include benchmarks/swarm.cpp -o .build/swarm
	bash -eo pipefail -c '{ .build/swarm; for n in $$BENCH_COUNTS; do .build/swarm "$$n" || exit 1; done; } | tee .build/swarm.csv'

.PHONY: combat-html
combat-html:
	$(MAKE) generate GAME=combat-sandbox OUTPUT=generated/combat-sandbox
	mkdir -p zig-out
	zig c++ -target wasm32-wasi -mexec-model=reactor -std=c++20 -Os -fno-exceptions -fno-rtti \
		-Iruntime -Igenerated/combat-sandbox/include examples/combat-sandbox/web/bridge.cpp \
		-Wl,--export=gc_create,--export=gc_destroy,--export=gc_submit,--export=health,--export=maximum,--export=over,--export=event_text,--export=release_text \
		-o zig-out/combat.wasm
	python3 examples/combat-sandbox/web/embed.py

CHROME ?= google-chrome
.PHONY: test-combat-html
test-combat-html: combat-html
	$(CHROME) --headless --allow-file-access-from-files --virtual-time-budget=10000 \
		--dump-dom "file://$(CURDIR)/tests/combat-html.html" | grep -F 'passed</body>'

HEADER_DEMOS := run-rock-paper-scissors run-connect-4 run-beacon-siege run-rts bench-rts
.PHONY: header-only-test $(HEADER_DEMOS)
header-only-test:
	$(MAKE) -C header-only test
$(HEADER_DEMOS):
	$(MAKE) -C header-only $@

.PHONY: rust-test rust-check
rust-test:
	$(MAKE) -C rust test
rust-check:
	$(MAKE) -C rust check
