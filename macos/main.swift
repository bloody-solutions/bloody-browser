import Cocoa
import WebKit

@MainActor
final class Browser: NSObject, NSApplicationDelegate, WKNavigationDelegate, WKScriptMessageHandler {
    private let window = NSWindow(
        contentRect: NSRect(x: 0, y: 0, width: 1160, height: 760),
        styleMask: [.titled, .closable, .miniaturizable, .resizable],
        backing: .buffered, defer: false)
    private let chrome = WKWebView(frame: .zero, configuration: WKWebViewConfiguration())
    private let index = Bundle.main.resourceURL!.appendingPathComponent("ui/index.html")
    private let toolbarHeight: CGFloat = 92
    private var tabs: [Int: Tab] = [:]
    private var current: Tab?
    private var ready = false
    private var keyMonitor: Any?

    func applicationDidFinishLaunching(_ notification: Notification) {
        installMenus()
        let assets = index.deletingLastPathComponent()
        if let icon = NSImage(contentsOf: assets.appendingPathComponent("icon.svg")), icon.isValid {
            NSApp.applicationIconImage = icon
        }
        window.title = "New Tab - Bloody Browser"
        window.contentMinSize = NSSize(width: 640, height: 420)
        window.backgroundColor = NSColor(srgbRed: 16.0/255, green: 17.0/255, blue: 21.0/255, alpha: 1)
        window.appearance = NSAppearance(named: .darkAqua)
        window.isReleasedWhenClosed = false
        window.center()

        // Only this local view has a script message handler.
        chrome.configuration.userContentController.add(self, name: "bloody")
        chrome.navigationDelegate = self
        chrome.underPageBackgroundColor = window.backgroundColor
        chrome.frame = window.contentView!.bounds
        chrome.autoresizingMask = [.width, .height]
        window.contentView!.addSubview(chrome)
        chrome.loadFileURL(index, allowingReadAccessTo: assets)

        keyMonitor = NSEvent.addLocalMonitorForEvents(matching: .keyDown) { [weak self] event in
            guard let self = self, self.ready, event.window === self.window,
                  let key = browserShortcut(event) else { return event }
            self.send(["type": "key", "key": key])
            return nil
        }
        window.makeKeyAndOrderFront(nil)
        window.makeFirstResponder(chrome)
        NSApp.activate(ignoringOtherApps: true)
    }

    func applicationShouldTerminateAfterLastWindowClosed(_ sender: NSApplication) -> Bool { true }

    func applicationWillTerminate(_ notification: Notification) {
        if let monitor = keyMonitor { NSEvent.removeMonitor(monitor) }
        chrome.configuration.userContentController.removeScriptMessageHandler(forName: "bloody")
    }

    private func localIndex(_ url: URL?) -> Bool {
        guard let url = url, url.isFileURL else { return false }
        return url.standardizedFileURL == index.standardizedFileURL
    }

    func webView(_ view: WKWebView, decidePolicyFor action: WKNavigationAction) async -> WKNavigationActionPolicy {
        let local = action.targetFrame?.isMainFrame == true && localIndex(action.request.url)
        return local ? .allow : .cancel
    }

    func send(_ event: [String: Any]) {
        guard ready, let data = try? JSONSerialization.data(withJSONObject: event),
              let json = String(data: data, encoding: .utf8) else { return }
        chrome.evaluateJavaScript("window.receive(\(json))", completionHandler: nil)
    }

    // Only the active page participates in window layout. AppKit's origin is
    // bottom left, so subtracting the toolbar leaves its space at the top.
    private func show(_ tab: Tab?) {
        if current !== tab {
            current?.view.removeFromSuperview()
            current = tab
            if let view = tab?.view, let root = window.contentView {
                var frame = root.bounds
                frame.size.height -= toolbarHeight
                view.frame = frame
                view.autoresizingMask = [.width, .height]
                root.addSubview(view)
            }
        }
        window.makeFirstResponder(tab?.view ?? chrome)
    }

    func userContentController(_ controller: WKUserContentController,
                               didReceive message: WKScriptMessage) {
        guard message.webView === chrome, message.frameInfo.isMainFrame,
              localIndex(message.frameInfo.request.url),
              let line = message.body as? String else { return }
        let parts = line.split(separator: " ", maxSplits: 2, omittingEmptySubsequences: false)
        guard parts.count >= 2, let id = Int(parts[1]), (0...2147483647).contains(id),
              parts[1].utf8.allSatisfy({ (48...57).contains($0) }) else { return }
        let value = parts.count == 3 ? String(parts[2]) : ""

        switch parts[0] {
        case "ready" where id == 0 && !ready:
            ready = true
            if let url = CommandLine.arguments.dropFirst().first, !url.hasPrefix("-") {
                send(["type": "open", "url": url])
            }
        case "focus" where id == 0: window.makeFirstResponder(chrome)
        case "title" where id == 0: window.title = value
        case "quit" where id == 0: NSApp.terminate(nil)
        case "show" where id == 0: show(nil)
        case "show":
            if let tab = tabs[id] { show(tab) }
        case "drop":
            if let tab = tabs.removeValue(forKey: id) {
                if current === tab { show(nil) }
                tab.view.stopLoading()
            }
        case "load" where id > 0:
            guard let url = webURL(URL(string: value)) else {
                send(["type": "error", "id": id, "message": "Invalid web address"])
                return
            }
            let tab = tabs[id] ?? Tab(id: id, browser: self)
            tabs[id] = tab
            tab.view.load(URLRequest(url: url))
        case "back": tabs[id]?.view.goBack()
        case "forward": tabs[id]?.view.goForward()
        case "reload": tabs[id]?.view.reload()
        case "stop": tabs[id]?.view.stopLoading()
        case "zoom":
            if let scale = Double(value), (0.3...3).contains(scale) {
                tabs[id]?.view.pageZoom = CGFloat(scale)
            }
        default: break
        }
    }
}

@main
struct BloodyBrowser {
    @MainActor
    static func main() {
        let app = NSApplication.shared
        let browser = Browser()
        app.delegate = browser
        app.setActivationPolicy(.regular)
        withExtendedLifetime(browser) { app.run() }
    }
}
