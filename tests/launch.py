"""Check that the packaged app can run JavaScript in a separate site view.

Run on a desktop or CI machine with a graphical session. Pass the executable
path as the sole argument. The only test site is served on loopback.
"""
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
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


def main(executable):
    with ThreadingHTTPServer(('127.0.0.1', 0), Fixture) as server:
        server.result = None
        threading.Thread(target=server.serve_forever, daemon=True).start()
        url = f'http://127.0.0.1:{server.server_port}/'
        with subprocess.Popen([str(Path(executable).resolve()), url]) as browser:
            try:
                deadline = time.monotonic() + 40
                while not server.result:
                    if browser.poll() is not None:
                        raise RuntimeError(f'App exited with status {browser.returncode}')
                    if time.monotonic() > deadline:
                        raise TimeoutError('No response from the local page')
                    time.sleep(0.1)
                if server.result != '/ok':
                    raise RuntimeError('Unexpected message handler in website view')
                if sys.platform == 'win32':
                    check_window_title(browser.pid)
                print('PASS  app launch, local navigation, JavaScript and bridge isolation')
            finally:
                browser.terminate()
                server.shutdown()
                try:
                    browser.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    browser.kill()


if __name__ == '__main__':
    main(sys.argv[1])
