# Bloody Browser

A small desktop browser written in Blood 0.0.30. Native controls talk directly to WebKitGTK on Linux, WKWebView on macOS and WebView2 on Windows. The OS engine handles HTML, CSS, JavaScript and networking.

[Builds and test runs](https://github.com/bloody-solutions/bloody-browser/actions/workflows/desktop.yml)

Pick a successful run and download the archive for your platform. GitHub requires sign-in for these test builds. Extract the archive before launching. These are developer previews. The Mac app is locally signed without Apple notarisation. The Windows build is unsigned.

On one Linux CI runner, a local page title appeared in **236.0 ms** at the median of five repeat launches. Chrome took **337.4 ms** on the same machine. [Method, versions and all samples](BENCHMARK.md)

## How it works

The address bar, tabs, navigation policy, platform bindings, tests and benchmark are Blood. The start page is a static HTML document with inline styles and SVG. It makes no network requests. There is no JavaScript command bridge.

- Bare domains open over HTTPS. Localhost and loopback IPs default to HTTP.
- Search terms go to DuckDuckGo. Credentials and unsupported URL schemes are refused.
- On Linux and macOS, blank tabs share a single local page. Each visited tab gets its own view.
- On Linux, passing a URL skips the start page entirely.
- Windows creates a controller per tab and supports eight open tabs.

## Build and run

Install [Blood 0.0.30](https://github.com/anomalyco/blood/releases/tag/v0.0.30), Make and a compatible Clang. Run from the repository root.

### Linux x64

Use a desktop with WebKitGTK 4.1 and a working WebKit process sandbox. On Ubuntu 22.04 install the dependencies below. Use Clang 16 or newer.

```sh
sudo apt install build-essential pkg-config libwebkit2gtk-4.1-dev
make
./build/bloody-browser https://github.com/bloody-solutions
```

### macOS 15 or later on Apple Silicon

Install Xcode Command Line Tools. The bundle uses the macOS app sandbox and permits outgoing connections.

```sh
make bundle
open "build/Bloody Browser.app"
```

### Windows x64

Use Git Bash with GNU Make, LLVM, Visual Studio's C++ build tools, the Windows SDK, NuGet and Microsoft's WebView2 Evergreen Runtime.

```sh
make PLATFORM=win
nuget install Microsoft.Web.WebView2 -Version 1.0.3856.49 -ExcludeVersion -OutputDirectory build/deps
cp build/deps/Microsoft.Web.WebView2/runtimes/win-x64/native/WebView2Loader.dll build/
./build/BloodyBrowser.exe
```

Keep the loader DLL beside the executable.

## Keyboard

Use Ctrl+L for the address bar, Ctrl+T to open a tab, Ctrl+W to close it and Ctrl+R to reload. On macOS use Command for these. Ctrl+Tab and Ctrl+Shift+Tab cycle tabs on all three platforms. Alt+Left and Alt+Right navigate history. Use Option on macOS.

## Checks

- `make -j2 check` on Linux runs native tests, checks file lengths, builds the benchmark and emits LLVM IR for all three platforms.
- `make smoke` opens the actual browser and checks its local page. On Linux install Xvfb and xauth. On Windows pass `PLATFORM=win`.
- `make compare` on Linux uses Chrome, xdotool and Xvfb. See [the benchmark](BENCHMARK.md) for the workload.

## Preview limits

This version has no bookmark manager, preferences panel, extensions, sync or installer. Platform shortcuts vary. Reopening closed tabs is currently available on macOS. Keep the system web engine updated.
