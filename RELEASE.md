Bloody Browser 0.2.0-rc.1 moves the desktop controls, navigation, bookmarks and preferences to Blood 0.0.30. Websites run in WebKitGTK, WKWebView or WebView2.

- Press Ctrl+D or Command+D to save a page. Use Menu to open bookmarks, pick a search engine or customise the new tab page.
- On Linux a direct URL skips the start page. Five repeat launches on one Ubuntu 22.04 runner took a median [218.8 ms to show a local page title, compared with 315.2 ms for Chrome](https://github.com/bloody-solutions/bloody-browser/actions/runs/53183547414/job/164692518296). Site load times will vary.

## Choose a download

| Platform | Package | Requirements |
| --- | --- | --- |
| Linux x64 | `bloody-browser-v0.2.0-rc.1-linux-x64.tar.gz` | GTK 3 and WebKitGTK 4.1 with the process sandbox enabled |
| Apple Silicon | `bloody-browser-v0.2.0-rc.1-macos-arm64.tar.gz` | macOS 15 or later. Locally signed, without Apple notarisation |
| Windows x64 | `bloody-browser-v0.2.0-rc.1-windows-x64.zip` | WebView2 Evergreen Runtime. The app is unsigned |

Check the archive against `SHA256SUMS`, then extract it. Run `bloody-browser`, `Bloody Browser.app` or `BloodyBrowser.exe`. On Windows keep `WebView2Loader.dll` beside the executable.

## Upgrading from an earlier preview

Save a copy of the URLs you want to keep before switching. This version starts a separate profile. Re-add bookmarks and select your search engine in Menu. The Windows preview supports eight tabs. Intel Macs are outside this preview's targets.
