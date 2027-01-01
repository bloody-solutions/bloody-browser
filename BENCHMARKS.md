# Desktop launch benchmarks

## Bloody Browser 0.2.0-rc.1

Each run tested both browsers on the same AMD EPYC 7763 VM with Ubuntu 22.04 x64, Xvfb, Blood 0.0.30 and Clang 21.0.0.

Time from spawning each browser to its local page title appearing on a visible X11 window. Lower is better for all times.

| Main build | Browser | Fresh (ms) | Repeat runs in order (ms) | Repeat median (ms) |
| --- | --- | ---: | --- | ---: |
| [17d7c68][new] | Bloody Browser with WebKitGTK 2.50.4 | 266.9 | 303.6, 292.1, 303.4, 292.9, 291.1 | 292.9 |
| [17d7c68][new] | Chrome 159.0.8154.58 | 5641.9 | 417.4, 373.1, 384.3, 397.8, 367.7 | 384.3 |
| [f84f653][old] | Bloody Browser with WebKitGTK 2.50.4 | 273.0 | 321.7, 295.4, 290.7, 293.3, 302.3 | 295.4 |
| [f84f653][old] | Chrome 159.0.8154.58 | 6757.9 | 428.8, 372.8, 378.3, 385.9, 387.4 | 385.9 |

[new]: https://github.com/bloody-solutions/bloody-browser/actions/runs/53191290014/job/164717038294
[old]: https://github.com/bloody-solutions/bloody-browser/actions/runs/53188112955/job/164707008607

Bloody Browser took 23.8% less time at the repeat median on 17d7c68 and 23.5% less on f84f653. Each fresh launch is a single sample. Initial profile setup can vary widely. This local test does not measure first paint, memory use or how quickly a complex site becomes interactive.

## Reproduce

Install the [Linux dependencies](README.md#linux-x64), Google Chrome, Xvfb, xauth and xdotool. Run as a desktop user.

```sh
WEBKIT_DISABLE_COMPOSITING_MODE=1 make compare
```

See the [workload and earlier results](BENCHMARK.md) for profile isolation, alternating launch order and timing details.
