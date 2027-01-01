BLOOD ?= blood
export BLOOD_CPU ?= generic
export BLOOD_LTO ?= off
HOST := $(shell uname -s)
PLATFORM ?= $(if $(filter Darwin,$(HOST)),mac,$(if $(filter Linux,$(HOST)),gtk,win))
BIN := $(if $(filter win,$(PLATFORM)),BloodyBrowser.exe,bloody-browser)
SRC := $(wildcard core/*.blood $(PLATFORM)/*.blood)
PKG := build/$(PLATFORM)

.PHONY: all check test size ir-mac ir-win smoke compare clean
all: build/$(BIN)

# Stage just one native backend with the same shared Blood code on each OS.
$(PKG)/.ready: $(SRC) Makefile
	rm -rf $(PKG)
	mkdir -p $(PKG)
	cp $(SRC) $(PKG)/
	touch $@

build/$(BIN): $(PKG)/.ready
	cd $(PKG) && $(BLOOD) build -o ../$(BIN)

check: size test ir-mac ir-win
size:
	git ls-files -z | xargs -0 awk 'FNR == 101 { print FILENAME " exceeds 100 lines"; bad=1 } END { exit bad }'

test:
	$(BLOOD) check
	$(BLOOD) test --engine native
	cd bench && $(BLOOD) test --engine native

ir-mac ir-win:
	$(MAKE) PLATFORM=$(patsubst ir-%,%,$@) build/$(patsubst ir-%,%,$@)/.ready
	cd build/$(patsubst ir-%,%,$@) && $(BLOOD) build --target $(if $(filter ir-mac,$@),macos-arm64,windows-x64) --emit ir -o check.ll

smoke: all
	$(if $(filter gtk,$(PLATFORM)),xvfb-run -a timeout 35s) ./build/$(BIN) --smoke

build/launch: $(wildcard bench/*.blood)
	mkdir -p build
	cd bench && $(BLOOD) build -o ../launch

compare: all build/launch
	lscpu | grep 'Model name'
	"$${CHROME_BIN:-google-chrome}" --version
	pkg-config --modversion webkit2gtk-4.1
	xvfb-run -a ./build/launch

clean:
	rm -rf build
