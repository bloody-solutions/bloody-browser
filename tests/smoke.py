#!/usr/bin/env python3
"""Exercise the real GUI on an isolated X11 display with a US keymap."""

import os
from pathlib import Path
import subprocess
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from tempfile import TemporaryDirectory
from threading import Thread

from x11 import Keyboard, SUFFIX, wait_for_title

BINARY = Path(__file__).resolve().parents[1] / "build" / "bloody-browser"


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
