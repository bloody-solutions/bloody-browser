# Bloody Browser

Read the [Bloody Solutions guidelines](https://github.com/bloody-solutions/.github/blob/main/AGENTS.md).
Offline, use the same file from a local clone of the org's .github repository.

## Working here

- Use Blood 0.0.30 for the browser, platform bindings, tests and benchmarks.
- Keep production and test files under the shared 100-line limit.
- Keep the controls native. Never give websites a bridge to privileged commands.
- Keep the WebKit process sandbox enabled.
- Use the shared address policy in `core` for every submitted address.
- Keep the offline start document free of scripts and external resources.
- Compare launches on the same runner. Document the timer and both browser versions.

## Checks

- On Linux run `make -j2 check` to test the shared code and emit IR for all hosts.
- Run `make` and `make smoke` on each target OS.
- On Windows use Git Bash and pass `PLATFORM=win` to Make.
- Run `make compare` on Linux with Xvfb, xdotool and Chrome.
- See [the build guide](README.md) for native libraries and packaging.
