CC ?= cc
PKGS = gtk+-3.0 webkit2gtk-4.1 json-glib-1.0
CFLAGS ?= -O2
UI = $(patsubst ui/%,build/ui/%,$(wildcard ui/*))

.PHONY: all run check smoke compare
all: build/bloody-browser $(UI)

build/bloody-browser: linux/main.c $(wildcard linux/*.inc) Makefile
	@mkdir -p build
	pkg-config --atleast-version=2.40 webkit2gtk-4.1
	$(CC) -std=c11 -Wall -Wextra $(CFLAGS) $(CPPFLAGS) $$(pkg-config --cflags $(PKGS)) $< \
		$(LDFLAGS) -o $@ $$(pkg-config --libs $(PKGS))

build/ui/%: ui/%
	@mkdir -p build/ui
	cp $< $@

run: all
	./build/bloody-browser

check:
	for file in ui/*.js; do node --check "$$file" || exit 1; done
	node --test tests/*.test.js

smoke: all
	xvfb-run -a python3 tests/smoke.py

# Run under one X11 display with a fresh profile for each browser.
compare: all
	google-chrome --version
	pkg-config --modversion webkit2gtk-4.1
	@set -eu; \
	profile=$$(mktemp -d); \
	trap 'rm -rf "$$profile"' EXIT; \
	export XDG_CONFIG_HOME="$$profile/config" XDG_DATA_HOME="$$profile/data"; \
	export XDG_CACHE_HOME="$$profile/cache"; \
	echo 'Bloody Browser'; \
	python3 tests/launch.py build/bloody-browser; \
	echo 'Google Chrome'; \
	python3 tests/launch.py "$$(command -v google-chrome)" \
		--user-data-dir="$$profile/chrome" --no-first-run --no-default-browser-check
