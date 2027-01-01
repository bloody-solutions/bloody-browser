#!/usr/bin/env python3
"""Measure Ctrl+T to X11 window title change, excluding startup and page loads.

Run with xvfb-run -a python3 tests/benchmark.py after building on Linux.
The title signals a UI state change. Frame presentation may happen later.
"""

import ctypes as C
from http.server import ThreadingHTTPServer
import math
import os
from pathlib import Path
from statistics import median
import subprocess
from tempfile import TemporaryDirectory
from threading import Thread
import time

from smoke import BINARY, SUFFIX, Keyboard, Page, wait_for_title

WARMUP = 5
SAMPLES = 60


def measure(browser):
    window = wait_for_title(browser, "First")
    keyboard = Keyboard(window)

    def shortcut(key, target):
        expected = (target + SUFFIX).encode()
        # Allow the preceding tab switch to settle outside the timed interval.
        time.sleep(0.05)
        start = time.perf_counter_ns()
        keyboard.press("Control_L", key)
        while time.perf_counter_ns() - start < 5_000_000_000:
            title = C.c_char_p()
            if keyboard.x.XFetchName(keyboard.display, C.c_ulong(window), C.byref(title)):
                seen = time.perf_counter_ns()
                matches = title.value == expected
                keyboard.x.XFree(title)
                if matches:
                    return (seen - start) / 1_000_000
            time.sleep(0.0002)
        raise TimeoutError(f"Ctrl+{key} did not switch to {target}")

    samples = []
    try:
        for i in range(WARMUP + SAMPLES):
            elapsed = shortcut("t", "New Tab")
            shortcut("w", "First")
            if i >= WARMUP:
                samples.append(elapsed)
    finally:
        keyboard.x.XCloseDisplay(keyboard.display)
    return samples


def main():
    with TemporaryDirectory() as home, ThreadingHTTPServer(("127.0.0.1", 0), Page) as server:
        env = os.environ.copy()
        env.setdefault("XAUTHORITY", str(Path.home() / ".Xauthority"))
        env.update(HOME=home, GDK_BACKEND="x11")
        for key in ("CACHE", "CONFIG", "DATA", "STATE"):
            env[f"XDG_{key}_HOME"] = str(Path(home) / key.lower())
        Thread(target=server.serve_forever, daemon=True).start()
        with subprocess.Popen([BINARY, f"http://127.0.0.1:{server.server_port}/a"], env=env) as browser:
            try:
                samples = measure(browser)
            finally:
                browser.terminate()
                server.shutdown()
                try:
                    browser.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    browser.kill()
    p95 = sorted(samples)[math.ceil(len(samples) * 0.95) - 1]
    print(f"Ctrl+T to New Tab title ({SAMPLES} samples after {WARMUP} warmups)")
    print(f"Median {median(samples):.2f} ms, p95 {p95:.2f} ms")


if __name__ == "__main__":
    main()
