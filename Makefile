CC ?= cc
PKGS = gtk+-3.0 webkit2gtk-4.1 json-glib-1.0
CFLAGS ?= -O2
UI = $(patsubst ui/%,build/ui/%,$(wildcard ui/*))

.PHONY: all run check smoke
all: build/bloody-browser $(UI)

build/bloody-browser: linux/main.c Makefile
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
	node --check ui/browser.js
	node --test tests/*.test.js

smoke: all
	xvfb-run -a python3 tests/smoke.py
