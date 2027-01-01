from http.server import BaseHTTPRequestHandler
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
