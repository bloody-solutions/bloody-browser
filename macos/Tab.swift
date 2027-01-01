import Cocoa
import WebKit

func webURL(_ url: URL?) -> URL? {
    guard let url = url, let scheme = url.scheme?.lowercased(),
          scheme == "http" || scheme == "https", url.host?.isEmpty == false,
          url.user == nil, url.password == nil else { return nil }
    return url
}

@MainActor
final class Tab: NSObject, WKNavigationDelegate, WKUIDelegate {
    let view = WKWebView(frame: .zero, configuration: WKWebViewConfiguration())
    private let id: Int
    private weak var browser: Browser?
    private var watches = [NSKeyValueObservation]()
    private var pending = false
    private var failed = false

    init(id: Int, browser: Browser) {
        self.id = id
        self.browser = browser
        super.init()
        view.navigationDelegate = self
        view.uiDelegate = self
        view.allowsBackForwardNavigationGestures = true
        watch(\.url)
        watch(\.title)
        watch(\.isLoading)
        watch(\.canGoBack)
        watch(\.canGoForward)
    }

    private func watch<T>(_ path: KeyPath<WKWebView, T>) {
        watches.append(view.observe(path) { [weak self] _, _ in
            DispatchQueue.main.async { [weak self] in self?.update() }
        })
    }

    // Several properties often change together. Emit one snapshot per turn.
    private func update() {
        guard !pending else { return }
        pending = true
        DispatchQueue.main.async { [weak self] in
            guard let self = self else { return }
            self.pending = false
            guard !self.failed else { return }
            let page = self.view
            self.browser?.send([
                "type": "state", "id": self.id, "url": webURL(page.url)?.absoluteString ?? "",
                "title": page.title ?? "", "loading": page.isLoading,
                "back": page.canGoBack, "forward": page.canGoForward
            ])
        }
    }

    private func allowed(_ url: URL?, main: Bool) -> Bool {
        if webURL(url) != nil || url?.absoluteString == "about:blank" { return true }
        guard !main, let scheme = url?.scheme else { return false }
        return ["data", "blob", "about"].contains(scheme.lowercased())
    }

    private func popup(_ action: WKNavigationAction) {
        if action.navigationType == .linkActivated, let link = webURL(action.request.url) {
            browser?.send(["type": "popup", "id": id, "url": link.absoluteString])
        }
    }

    func webView(_ view: WKWebView, createWebViewWith configuration: WKWebViewConfiguration,
                 for action: WKNavigationAction, windowFeatures: WKWindowFeatures) -> WKWebView? {
        popup(action)
        return nil
    }

    func webView(_ view: WKWebView, decidePolicyFor action: WKNavigationAction) async -> WKNavigationActionPolicy {
        guard let frame = action.targetFrame else {
            popup(action)
            return .cancel
        }
        return allowed(action.request.url, main: frame.isMainFrame) ? .allow : .cancel
    }

    func webView(_ view: WKWebView, decidePolicyFor response: WKNavigationResponse) async -> WKNavigationResponsePolicy {
        guard allowed(response.response.url, main: response.isForMainFrame) else {
            return .cancel
        }
        if response.isForMainFrame && !response.canShowMIMEType {
            failure("This file can't be displayed.")
            return .cancel
        }
        return .allow
    }

    func webView(_ view: WKWebView, didStartProvisionalNavigation navigation: WKNavigation!) {
        failed = false
        update()
    }

    func webView(_ view: WKWebView, didFinish navigation: WKNavigation!) { update() }

    private func failure(_ message: String) {
        failed = true
        browser?.send(["type": "error", "id": id, "message": message])
    }

    private func navigationError(_ error: Error) {
        let reason = error as NSError
        if reason.domain == NSURLErrorDomain && reason.code == NSURLErrorCancelled { return }
        // Navigation interrupted by our own policy decision.
        if reason.domain == "WebKitErrorDomain" && reason.code == 102 { return }
        failure(reason.localizedDescription)
    }

    func webView(_ view: WKWebView, didFail navigation: WKNavigation!, withError error: Error) {
        navigationError(error)
    }

    func webView(_ view: WKWebView, didFailProvisionalNavigation navigation: WKNavigation!,
                 withError error: Error) {
        navigationError(error)
    }

    func webViewWebContentProcessDidTerminate(_ view: WKWebView) {
        failure("The page stopped responding. Reload to try again.")
    }
}
