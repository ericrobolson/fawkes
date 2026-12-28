.DEFAULT_GOAL := all
export PATH := $(CURDIR)/../.tools/py/ziglang:$(CURDIR)/../.tools/py/clang_format/data/bin:$(PATH)
ifneq ($(wildcard ../.tools/py/ziglang/zig),)
export ZIG_GLOBAL_CACHE_DIR ?= $(CURDIR)/../.tools/zig-cache
endif
GAMES := rock-paper-scissors connect-4 beacon-siege rts
FLAGS := -std=c++20 -fno-exceptions -fno-rtti -Wall -Wextra -Wconversion -Werror -pedantic-errors -I.
OPEN ?= xdg-open
CHROME ?= google-chrome

.PHONY: all test check browser-test format $(addprefix run-,$(GAMES))
all: $(addprefix .build/,$(addsuffix .html,$(GAMES)))

.build:
	mkdir -p $@

.build/%.wasm: examples/%/game.hpp examples/bridge.cpp fawkes.hpp | .build
	zig c++ $(FLAGS) $(if $(filter rts,$*),-O3,-Os) -target wasm32-wasi -mexec-model=reactor -Iexamples/$* examples/bridge.cpp \
		-Wl,--export=create,--export=destroy,--export=submit,--export=read_value,--export=event_count -o $@

.build/%.html: .build/%.wasm examples/%/view.js examples/page.html examples/embed.py
	python3 examples/embed.py $* $@

$(addprefix run-,$(GAMES)): run-%: .build/%.html
	$(OPEN) "$(CURDIR)/$<"

.build/test-%: tests/%.cpp tests/check.hpp fawkes.hpp | .build
	zig c++ $(FLAGS) $< -o $@
.build/test-games: $(wildcard examples/*/game.hpp)

test: .build/test-header_only .build/test-games
	.build/test-header_only
	.build/test-games

browser-test: all
	$(CHROME) --headless --allow-file-access-from-files --virtual-time-budget=12000 \
		--dump-dom "file://$(CURDIR)/tests/browser.html" | grep -F 'passed</body>'
check: test browser-test
format:
	clang-format -i fawkes.hpp tests/*.cpp tests/*.hpp examples/*.cpp examples/*/*.hpp

.PHONY: bench-rts
bench-rts: .build/rts.html
	CHROME="$(CHROME)" python3 tests/bench_rts.py
