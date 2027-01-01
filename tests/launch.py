"""Check that the packaged app can run JavaScript in a separate site view.

Run on a desktop or CI machine with a graphical session. Pass the executable
path as the sole argument. The only test site is served on loopback.
Measure from process creation to a request issued by the first inline script.
This includes the UI, the page engine and local HTTP, but excludes display time.
"""
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from statistics import median
import subprocess
import sys
import threading
import time


class Fixture(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path == '/':
            self.send_response(200)
            self.send_header('Content-Type', 'text/html')
            self.send_header('Cache-Control', 'no-store')
            self.end_headers()
            self.wfile.write(b'''<!doctype html><title>Local test</title>
                <script>
                fetch('/script-ready');
                if (window.webkit?.messageHandlers?.bloody) {
                    fetch('/unexpected-bridge');
                } else {
                    // The WebView2 JavaScript stub may return even when no native
                    // receiver is listening. Exercise a real host command instead.
                    setTimeout(() => {
                        try {
                            window.chrome?.webview?.postMessage('title 0 Website command');
                        } catch { /* The runtime can also reject at the call site. */ }
                        setTimeout(() => fetch('/ok'), 750);
                    }, 750);
                }
                </script>''')
        elif self.path == '/script-ready':
            self.server.ready_at = time.perf_counter()
            self.send_response(204)
            self.end_headers()
        elif self.path in ('/ok', '/unexpected-bridge'):
            self.send_response(204)
            self.end_headers()
            self.server.result = self.path
        else:
            self.send_error(404)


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


def launch(executable):
    with ThreadingHTTPServer(('127.0.0.1', 0), Fixture) as server:
        server.result = None
        server.ready_at = None
        threading.Thread(target=server.serve_forever, daemon=True).start()
        url = f'http://127.0.0.1:{server.server_port}/'
        start = time.perf_counter()
        with subprocess.Popen([executable, url]) as browser:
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
    first = launch(executable)
    print(f'First launch to local page script: {first:.1f} ms', flush=True)
    repeats = [launch(executable) for _ in range(3)]
    print('Repeat launches (ms)', [round(n, 1) for n in repeats])
    print(f'Median repeat launch to local page script: {median(repeats):.1f} ms')
    print('PASS  app launch, local navigation, JavaScript and bridge isolation')
