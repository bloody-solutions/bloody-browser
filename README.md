# Bloody Browser

A small desktop browser for Windows, macOS and Linux. It uses the web engine on your machine and loads its interface from local files. Opening a blank tab creates a tab button and a little state. The browser only allocates a page view when you visit a site.

[Desktop builds and test runs](https://github.com/bloody-solutions/bloody-browser/actions/workflows/desktop.yml)

Open a successful run and download the artifact for your platform. Extract the archive and keep the app files together. These builds are for testing and require a GitHub sign-in to download.

## Build and run

Run these commands from the repository root. You can pass one URL or a quoted search query to the executable.

### Linux

On recent Debian or Ubuntu with WebKitGTK 4.1 (2.40 or newer) and a working WebKit process sandbox, run

```sh
sudo apt install build-essential pkg-config libgtk-3-dev libwebkit2gtk-4.1-dev libjson-glib-dev
make -j
./build/bloody-browser
```

Keep the `ui` directory beside the binary. The app uses GTK 3 and the system WebKitGTK runtime. The Linux build runs on Ubuntu 22.04 in CI. On our Ubuntu 24.04 runner, the system blocked Bubblewrap from starting WebKit. If you see a `bwrap: loopback` error, check your distribution's sandbox policy. The browser requires a working sandbox.

### macOS

Use macOS 13 or later with Xcode Command Line Tools installed.

```sh
sh macos/build.sh
open "build/Bloody Browser.app"
```

This builds one universal WKWebView app for Intel and Apple Silicon. The bundle is locally signed and has no Apple notarisation.

### Windows

Use the .NET 10 SDK and the Microsoft Edge WebView2 Evergreen Runtime.

```powershell
dotnet run --project windows/BloodyBrowser.csproj -c Release
```

The Windows x64 build from Actions also needs the .NET 10 Desktop Runtime. Extract the entire folder before launching `BloodyBrowser.exe`.

## Getting around

Start typing to search, or enter an address. Bare domains use HTTPS. Loopback addresses default to HTTP so local dev servers work. DuckDuckGo is the default search engine. Choose another in Settings.

| Action | Shortcut |
| --- | --- |
| Focus the address bar | Ctrl+L |
| New tab, close tab | Ctrl+T, Ctrl+W |
| Reopen the last closed page | Ctrl+Shift+T |
| Next or previous tab | Ctrl+Tab, Ctrl+Shift+Tab |
| Jump to a tab, jump to the last tab | Ctrl+1 through Ctrl+8, Ctrl+9 |
| Go back or forward | Alt+Left, Alt+Right |
| Reload or stop | Ctrl+R, Esc |
| Toggle bookmark | Ctrl+D |
| Zoom in, out or reset | Ctrl+Plus, Ctrl+Minus, Ctrl+0 |

On a Mac use Command in place of Ctrl, except for tab cycling. Use Option for Alt.

## Scope

This is a developer preview. Visited tabs keep their page views until closed. Reopening a closed page loads its URL again. Bookmarks and preferences use local storage, and the system engine manages site data. There is no account, cloud sync, extension support, password manager or integrated download manager. Some sites may need permissions or pop-ups that this version blocks. Keep your platform web engine updated.

Only the bundled interface has the native command bridge. Websites open in separate views. The new tab page uses local artwork, fonts and icons, with no remote suggestions or background requests from the interface.

## Tests

Use Node.js 20+ for `make check`. On Linux, `make smoke` uses Python 3, Xvfb, xauth, x11-utils and libXtst to navigate two local pages, go back and forward, reload, switch tabs and reopen a closed page. The test starts with a temporary profile.

On Windows and macOS, `python3 tests/launch.py <executable>` starts the packaged app, serves a local page and checks that website scripts run separately from browser controls. Use `python` on Windows.

To benchmark new tabs on Linux, run `xvfb-run -a python3 tests/benchmark.py`. After five warm-ups, it opens a blank tab from a loaded local page and closes it 60 times. It reports the median and 95th percentile from Ctrl+T to the X11 window title change. That measures the interface response. It excludes startup, frame presentation and network time.

## Linux startup compared with Chrome

Run `WEBKIT_DISABLE_COMPOSITING_MODE=1 xvfb-run -a make compare` with Google Chrome installed.

[CI run at 6076251](https://github.com/bloody-solutions/bloody-browser/actions/runs/53168651721/job/164645529316) used one Ubuntu 22.04 VM with an AMD EPYC 9V74.

| Browser | Fresh profile | Three repeat launches (ms) | Repeat median |
| --- | ---: | --- | ---: |
| Bloody Browser with WebKitGTK 2.50.4 | 459.5 ms | 411.1, 427.6, 401.7 | 411.1 ms |
| Google Chrome 159.0.8154.58 | 4821.9 ms | 311.7, 307.2, 299.5 | 307.2 ms |

- Time runs from process creation to the first script request on the same local page. It excludes drawing the page.
- Bloody Browser started sooner with a fresh profile. Chrome was 103.9 ms faster on repeat launches by median.
- Each browser reused its own profile. Bloody Browser ran first. VM load and caches can affect this small sample.
- Profile the gap between creating the WebKit views and starting navigation to investigate the repeat-launch cost.
