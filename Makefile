BLOOD ?= blood
export BLOOD_CPU ?= generic
export BLOOD_LTO ?= off
HOST := $(shell uname -s)
PLATFORM ?= $(if $(filter Darwin,$(HOST)),mac,$(if $(filter Linux,$(HOST)),gtk,win))
BIN := $(if $(filter win,$(PLATFORM)),BloodyBrowser.exe,bloody-browser)
SRC := $(wildcard core/*.blood $(PLATFORM)/*.blood)
PKG := build/$(PLATFORM)

.PHONY: all check test size ir-mac ir-win ir-gtk smoke compare bundle smoke-bundle clean
all: build/$(BIN)

# Stage just one native backend with the same shared Blood code on each OS.
$(PKG)/.ready: $(SRC) Makefile
	rm -rf $(PKG)
	mkdir -p $(PKG)
	cp $(SRC) $(PKG)/
	touch $@

build/$(BIN): $(PKG)/.ready
	cd $(PKG) && $(BLOOD) build -o ../$(BIN)

check: size test ir-mac ir-win ir-gtk build/launch
size:
	git ls-files -z | xargs -0 awk 'FNR == 101 { print FILENAME " exceeds 100 lines"; bad=1 } END { exit bad }'

test:
	$(BLOOD) check
	$(BLOOD) test --engine native
	cd bench && $(BLOOD) test --engine native

ir-gtk: TARGET = linux-x64
ir-mac: TARGET = macos-arm64
ir-win: TARGET = windows-x64
ir-mac ir-win ir-gtk:
	$(MAKE) PLATFORM=$(patsubst ir-%,%,$@) build/$(patsubst ir-%,%,$@)/.ready
	cd build/$(patsubst ir-%,%,$@) && $(BLOOD) build --target $(TARGET) --emit ir -o check.ll

smoke: all
	$(if $(filter gtk,$(PLATFORM)),xvfb-run -a timeout 35s) ./build/$(BIN) --smoke

build/launch: $(wildcard bench/*.blood)
	mkdir -p build
	cd bench && $(BLOOD) build -o ../build/launch

.PHONY: profile-smoke
profile-smoke: all build/launch
	xvfb-run -a ./build/launch --profile-test

compare: all build/launch
	lscpu | grep 'Model name'
	"$${CHROME_BIN:-google-chrome}" --version
	pkg-config --modversion webkit2gtk-4.1
	xvfb-run -a ./build/launch

smoke-bundle: bundle
	"$(APP)/Contents/MacOS/BloodyBrowser" --smoke

APP := build/Bloody Browser.app
bundle: build/bloody-browser
	mkdir -p "$(APP)/Contents/MacOS"
	cp mac/Info.plist "$(APP)/Contents/"
	cp $< "$(APP)/Contents/MacOS/BloodyBrowser"
	codesign --force --sign - --entitlements mac/Browser.entitlements "$(APP)"
	codesign --verify --strict "$(APP)"

clean:
	rm -rf build

# Package the binary just exercised by the native smoke test.
VERSION := $(shell awk '/^    version:/ { gsub(/"/,"",$$2); print $$2 }' package.blood)
PAIR := $(if $(filter win,$(PLATFORM)),windows-x64,$(if $(filter mac,$(PLATFORM)),macos-arm64,linux-x64))
ARCHIVE := bloody-browser-v$(VERSION)-$(PAIR)
STAGE := build/stage-$(PAIR)
.PHONY: archive
archive:
	test -n "$(VERSION)"
	grep -Fx '    version: "$(VERSION)"' $(PLATFORM)/package.blood
	rm -rf "$(STAGE)"
	mkdir -p "$(STAGE)"
	cp README.md BENCHMARK.md Blood-MIT.txt "$(STAGE)/"
	echo "$(VERSION)" > "$(STAGE)/VERSION"
	git rev-parse HEAD > "$(STAGE)/REVISION"
ifeq ($(PLATFORM),win)
	cp build/BloodyBrowser.exe build/WebView2Loader.dll "$(STAGE)/"
	powershell.exe -NoProfile -Command "Compress-Archive -Path '$(STAGE)/*' -DestinationPath 'build/$(ARCHIVE).zip' -Force"
else
ifeq ($(PLATFORM),mac)
	test "$$(plutil -extract BloodyReleaseVersion raw '$(APP)/Contents/Info.plist')" = "$(VERSION)"
	ditto "$(APP)" "$(STAGE)/Bloody Browser.app"
	codesign --verify --strict "$(STAGE)/Bloody Browser.app"
else
	cp build/bloody-browser "$(STAGE)/"
endif
	tar -czf "build/$(ARCHIVE).tar.gz" -C "$(STAGE)" .
endif
