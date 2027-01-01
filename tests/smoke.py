#!/usr/bin/env python3
"""Exercise the real GUI on an isolated X11 display with a US keymap."""

import ctypes as C
import os
from pathlib import Path
import re
import subprocess
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from tempfile import TemporaryDirectory
from threading import Thread
import time

BINARY = Path(__file__).resolve().parents[1] / "build" / "bloody-browser"
SUFFIX = " - Bloody Browser"


class Page(BaseHTTPRequestHandler):
    titles = {"/a": "First", "/b": "Second"}

    def do_GET(self):
        title = self.titles.get(self.path)
        if title is None:
            self.send_error(404)
            return
        body = f"<!doctype html><title>{title}</title><h1>{title}</h1>".encode()
        self.send_response(200)
        self.send_header("Content-Type", "text/html")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *_):
        pass


def wait_for_title(browser, expected):
    deadline = time.monotonic() + 10
    last = []
    while time.monotonic() < deadline:
        if browser.poll() is not None:
            raise RuntimeError(f"Browser exited with status {browser.returncode}")
        tree = subprocess.check_output(["xwininfo", "-root", "-tree"], text=True)
        windows = re.findall(r'^\s*(0x[\da-f]+) "(.*?)":', tree, re.MULTILINE)
        last = [name for _, name in windows if name.endswith(SUFFIX)]
        for wid, name in windows:
            if name != expected + SUFFIX:
                continue
            pid = subprocess.check_output(["xprop", "-id", wid, "_NET_WM_PID"], text=True)
            if pid.strip().endswith(f"= {browser.pid}"):
                return int(wid, 16)
        time.sleep(0.05)
    raise AssertionError(f"Expected {expected + SUFFIX!r}, saw {last!r}")


class Keyboard:
    def __init__(self, window):
        self.x = C.CDLL("libX11.so.6")
        self.xtest = C.CDLL("libXtst.so.6")
        self.x.XOpenDisplay.restype = C.c_void_p
        self.x.XStringToKeysym.restype = C.c_ulong
        self.x.XKeysymToKeycode.restype = C.c_ubyte
        self.display = C.c_void_p(self.x.XOpenDisplay(None))
        if not self.display:
            raise RuntimeError("Cannot open X11 display")
        self.x.XSetInputFocus(self.display, C.c_ulong(window), 2, 0)
        self.x.XSync(self.display, 0)

    def press(self, *names):
        codes = []
        for name in names:
            symbol = ord(name) if len(name) == 1 else self.x.XStringToKeysym(name.encode())
            code = self.x.XKeysymToKeycode(self.display, C.c_ulong(symbol))
            if not code:
                raise RuntimeError(f"No key for {name!r}")
            codes.append(code)
        for code in codes:
            self.xtest.XTestFakeKeyEvent(self.display, code, 1, 0)
        for code in reversed(codes):
            self.xtest.XTestFakeKeyEvent(self.display, code, 0, 0)
        self.x.XSync(self.display, 0)

    def visit(self, url):
        self.press("Control_L", "l")
        for char in url:
            if char == ":":
                self.press("Shift_L", ";")
            else:
                self.press(char)
        self.press("Return")


def exercise(browser, origin):
    keyboard = Keyboard(wait_for_title(browser, "New Tab"))

    def shortcut(expected, *keys):
        keyboard.press(*keys)
        wait_for_title(browser, expected)

    keyboard.visit(origin + "/a")
    wait_for_title(browser, "First")
    keyboard.visit(origin + "/b")
    wait_for_title(browser, "Second")
    shortcut("First", "Alt_L", "Left")
    shortcut("Second", "Alt_L", "Right")
    Page.titles["/b"] = "Reloaded"
    shortcut("Reloaded", "Control_L", "r")
    shortcut("New Tab", "Control_L", "t")
    shortcut("Reloaded", "Control_L", "Tab")
    shortcut("New Tab", "Control_L", "w")
    shortcut("Reloaded", "Control_L", "Shift_L", "t")
    keyboard.x.XCloseDisplay(keyboard.display)


def main():
    with TemporaryDirectory() as home, ThreadingHTTPServer(("127.0.0.1", 0), Page) as server:
        env = os.environ.copy()
        env.setdefault("XAUTHORITY", str(Path.home() / ".Xauthority"))
        env.update(HOME=home, GDK_BACKEND="x11")
        for key in ("CACHE", "CONFIG", "DATA", "STATE"):
            env[f"XDG_{key}_HOME"] = str(Path(home) / key.lower())
        Thread(target=server.serve_forever, daemon=True).start()
        with subprocess.Popen([BINARY], env=env) as browser:
            try:
                exercise(browser, f"http://127.0.0.1:{server.server_port}")
            finally:
                browser.terminate()
                server.shutdown()
                try:
                    browser.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    browser.kill()
    print("PASS  navigation, history, reload, tab switching, close and reopen")


if __name__ == "__main__":
    main()
