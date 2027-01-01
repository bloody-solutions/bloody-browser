import ctypes as C
import re
import subprocess
import time

SUFFIX = " - Bloody Browser"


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
