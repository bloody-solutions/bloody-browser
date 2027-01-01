- Before starting work, read and follow the [Bloody Solutions guidelines](https://github.com/bloody-solutions/.github/blob/main/AGENTS.md).
- If offline, use `AGENTS.md` from a local clone of `bloody-solutions/.github`.

## Build and test

- Run `make check` with Node.js 20+ before committing.
- On Linux, run `make -j2`, then `make smoke` with Xvfb.
- On macOS, run `sh macos/build.sh`, then `python3 tests/launch.py "build/Bloody Browser.app/Contents/MacOS/BloodyBrowser"`.
- On Windows, run `dotnet publish windows/BloodyBrowser.csproj -c Release -r win-x64 --self-contained false -o build`, then `python tests/launch.py build/BloodyBrowser.exe`.
- On Linux, measure tab latency with `xvfb-run -a python3 tests/benchmark.py`.
- Keep the native command bridge isolated from websites. Keep the WebKit sandbox enabled.
- See [the build guide](README.md#build-and-run) for dependencies.
