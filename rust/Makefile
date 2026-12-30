GAMES := rock-paper-scissors connect-4 beacon-siege rts
CPP := ../header-only
WEB := target/browser
CHROME ?= google-chrome

.PHONY: test browser browser-test parity check
test:
	cargo test

browser:
	cargo build --release --target wasm32-unknown-unknown $(addprefix --example ,$(GAMES))
	mkdir -p $(WEB)/.build
	for game in $(GAMES); do \
		cp target/wasm32-unknown-unknown/release/examples/$$game.wasm $(WEB)/.build/ && \
		python3 $(CPP)/examples/embed.py $$game $(WEB)/.build/$$game.html Rust || exit 1; \
	done

browser-test: browser
	mkdir -p $(WEB)/tests
	cp $(CPP)/tests/browser.html $(WEB)/tests/
	$(CHROME) --headless --allow-file-access-from-files --virtual-time-budget=12000 \
		--dump-dom "file://$(CURDIR)/$(WEB)/tests/browser.html" | grep -F 'passed</body>'

parity: browser
	$(MAKE) -C $(CPP) .build/mooncall $(addprefix .build/,$(addsuffix .wasm,$(GAMES)))
	cargo build --example mooncall
	node tests/parity.mjs

check: test browser-test parity
