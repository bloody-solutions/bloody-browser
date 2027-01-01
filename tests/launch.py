"""Check that the packaged app can run JavaScript in a separate site view.

Run on a desktop or CI machine with a graphical session. Pass the executable
path followed by optional browser flags. The only test site is served on loopback.
Measure from process creation to a request issued by the first inline script.
This includes the UI, the page engine and local HTTP, but excludes display time.
"""
from http.server import ThreadingHTTPServer
from pathlib import Path
from statistics import median
import subprocess
import sys
import threading
import time

from launch_fixture import Fixture


def check_window_title(pid):
    # The normal title update must reach our WinForms window. A website command
    # must never replace it. Check the owning PID as well as the exact title.
    import ctypes
    from ctypes import wintypes

    api = ctypes.WinDLL('user32')
    api.FindWindowW.restype = wintypes.HWND
    api.FindWindowW.argtypes = [wintypes.LPCWSTR, wintypes.LPCWSTR]
    api.GetWindowThreadProcessId.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.DWORD)]
    owner = wintypes.DWORD()
    window = api.FindWindowW(None, 'Local test - Bloody Browser')
    if window:
        api.GetWindowThreadProcessId(window, ctypes.byref(owner))
    if owner.value != pid:
        raise RuntimeError('The app did not retain the expected page title')


def launch(executable, *flags):
    with ThreadingHTTPServer(('127.0.0.1', 0), Fixture) as server:
        server.result = None
        server.ready_at = None
        threading.Thread(target=server.serve_forever, daemon=True).start()
        url = f'http://127.0.0.1:{server.server_port}/'
        start = time.perf_counter()
        with subprocess.Popen([executable, *flags, url]) as browser:
            try:
                deadline = time.monotonic() + 90
                while not server.result or server.ready_at is None:
                    if browser.poll() is not None:
                        raise RuntimeError(f'App exited with status {browser.returncode}')
                    if time.monotonic() > deadline:
                        raise TimeoutError('No response from the local page')
                    time.sleep(0.1)
                if server.result != '/ok':
                    raise RuntimeError('Unexpected message handler in website view')
                if sys.platform == 'win32':
                    check_window_title(browser.pid)
                return (server.ready_at - start) * 1000
            finally:
                browser.terminate()
                server.shutdown()
                try:
                    browser.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    browser.kill()


if __name__ == '__main__':
    executable = str(Path(sys.argv[1]).resolve())
    first = launch(executable, *sys.argv[2:])
    print(f'First launch to local page script: {first:.1f} ms', flush=True)
    repeats = [launch(executable, *sys.argv[2:]) for _ in range(3)]
    print('Repeat launches (ms)', [round(n, 1) for n in repeats])
    print(f'Median repeat launch to local page script: {median(repeats):.1f} ms')
    print('PASS  app launch, local navigation, JavaScript and bridge isolation')
