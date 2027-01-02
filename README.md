# Bloody Browser

A native desktop browser in Blood using the system web engine.

[Architecture · C1 and C2](https://github.com/bloody-solutions/bloody-browser/blob/main/ARCHITECTURE.md) · [Preview builds and CI](https://github.com/bloody-solutions/bloody-browser/actions/workflows/desktop.yml) · [Launch time vs Chrome](BENCHMARK.md) · [Address policy](https://github.com/bloody-solutions/bloody-browser/blob/main/core/address.blood)

## Preview 0.2.0-rc.1

- Downloads require sign-in. Windows builds are unsigned. macOS builds are locally signed without notarisation.
- The start page is offline. Websites have no command bridge to the app.
- Bare domains use HTTPS. Loopback defaults to HTTP. Searches default to DuckDuckGo. URLs with credentials are rejected.
- `profile-v1` stores up to 128 bookmarks in plain text, with 8,192 bytes per URL. Use one instance at a time. External changes block saves.
- Windows supports eight tabs. No sync, extensions or installer.

## Build and test

Install [Blood 0.0.30](https://github.com/anomalyco/blood/releases/tag/v0.0.30), Make and Clang. Linux and macOS accept a URL or quoted search. All targets accept `--smoke` for a temporary profile.

| Target | CI host | Engine | Profile folder |
| --- | --- | --- | --- |
| Linux x64 | Ubuntu 22.04 | WebKitGTK 4.1 | `$XDG_CONFIG_HOME/bloody-browser` or `~/.config/bloody-browser` |
| macOS 15+ arm64 | macOS 26 | WKWebView | `~/Library/Application Support/BloodyBrowser` in the app container |
| Windows x64 | windows-latest | WebView2 Evergreen | `%LOCALAPPDATA%\BloodyBrowser` |

- Linux needs Clang 16+, pkg-config, `libwebkit2gtk-4.1-dev` and the WebKit process sandbox. Run `make` then `./build/bloody-browser`.
- macOS needs Xcode Command Line Tools. Run `MACOSX_DEPLOYMENT_TARGET=15.0 make bundle` for `build/Bloody Browser.app`.
- Windows needs Git Bash, LLVM, Visual Studio C++ tools, the Windows SDK and NuGet. Run `make PLATFORM=win` and [stage the loader](https://github.com/bloody-solutions/bloody-browser/blob/main/.github/workflows/desktop.yml) beside `build/BloodyBrowser.exe`.
- Run `make smoke` before `make archive`. Use `make smoke-bundle` on macOS and pass `PLATFORM=win` on Windows.
- Linux runs `make -j2 check`, `make profile-smoke` and `make compare`. Browser tests need Xvfb and xauth. Profile and comparison tests also need xdotool.
