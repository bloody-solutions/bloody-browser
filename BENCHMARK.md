# Linux launch time

The previous implementation started a separate web view for its controls. That made it easy to share UI code, but even a direct URL had to wait for the interface. Chrome offers mature site support and fast repeat launches at the cost of initial profile setup.

The Blood build creates native controls and goes straight to the requested site. The target is a shorter time from process creation to the page title appearing on the visible window.

## Reproduce

Install Google Chrome, Xvfb, xauth, xdotool and the Linux build dependencies. Run the following on an ordinary desktop user account.

```sh
WEBKIT_DISABLE_COMPOSITING_MODE=1 make compare
```

The Blood harness serves one no-store HTML document on loopback with a unique title per launch. It measures elapsed time from just before spawning each process until xdotool finds a visible window with that title. This includes polling and excludes frame presentation and external network latency.

Each browser starts with a separate empty profile. The harness then runs five repeat launches on each profile, alternating the order. The first pair starts with Bloody Browser. Host load, disk caches and the small sample affect results.

## Blood 0.0.30 results

[Linux CI on 1 January 2027](https://github.com/bloody-solutions/bloody-browser/actions/runs/53182890616/job/164690538665) ran commit `67cefe1` with Clang 21.0.0, Xvfb and Ubuntu 22.04 on one AMD EPYC 9V74 VM. Bookmarks and preferences were enabled. The profiles contained no bookmarks.

| Browser | Fresh (ms) | Repeat launches in order (ms) | Repeat median (ms) |
| --- | ---: | --- | ---: |
| Bloody Browser, WebKitGTK 2.50.4 | 214.1 | 237.7, 237.8, 231.8, 231.9, 229.1 | 231.9 |
| Google Chrome 159.0.8154.58 | 663.5 | 509.6, 294.9, 300.4, 290.7, 294.9 | 294.9 |

Bloody Browser took 63.0 ms less at the repeat median, about 21% less time. Chrome also took longer in the single fresh-profile pair. Both applications logged desktop service warnings under Xvfb.

This workload favours a small interface and a direct URL. It says little about complex websites, idle memory, tab switching or the time until a frame is visible. Chrome offers a much broader set of browser features.

## Earlier comparison

The [earlier build](https://github.com/bloody-solutions/bloody-browser/actions/runs/53168651721/job/164645529316) used a different timer. On one Ubuntu 22.04 VM with an AMD EPYC 9V74, it measured time to the first script request, with one fresh and three repeat launches.

| Browser | Fresh (ms) | Repeat median (ms) |
| --- | ---: | ---: |
| Previous desktop app, WebKitGTK 2.50.4 | 459.5 | 411.1 |
| Chrome 159.0.8154.58 | 4821.9 | 307.2 |

The previous app was quicker with a fresh profile. Chrome led repeat launches by 103.9 ms. These timings describe the old implementation only.
