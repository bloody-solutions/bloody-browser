import Cocoa

@MainActor
func browserShortcut(_ event: NSEvent) -> String? {
    let flags = event.modifierFlags.intersection([.command, .option, .control, .shift])
    let key = event.charactersIgnoringModifiers?.lowercased() ?? ""
    switch flags {
    case .command:
        switch key {
        case "l": return "location"
        case "t": return "new"
        case "w": return "close"
        case "r": return "reload"
        case "d": return "bookmark"
        case "=", "+": return "in"
        case "-": return "out"
        case "0": return "reset"
        case "1", "2", "3", "4", "5", "6", "7", "8", "9": return key
        default: return nil
        }
    case [.command, .shift]:
        if key == "t" { return "restore" }
        if key == "+" || key == "=" { return "in" }
    case .control:
        if event.keyCode == 48 { return "next" }
    case [.control, .shift]:
        if event.keyCode == 48 { return "prev" }
    case .option:
        if event.keyCode == 123 { return "back" }
        if event.keyCode == 124 { return "forward" }
    case []:
        if event.keyCode == 53 { return "escape" }
        if event.keyCode == 96 { return "reload" }
    default: break
    }
    return nil
}

@MainActor
func installMenus() {
    let bar = NSMenu()
    let app = NSMenu()
    bar.addItem(withTitle: "Bloody Browser", action: nil, keyEquivalent: "").submenu = app
    app.addItem(withTitle: "Hide Bloody Browser", action: #selector(NSApplication.hide(_:)), keyEquivalent: "h")
    app.addItem(withTitle: "Quit Bloody Browser", action: #selector(NSApplication.terminate(_:)), keyEquivalent: "q")

    let edit = NSMenu(title: "Edit")
    bar.addItem(withTitle: "Edit", action: nil, keyEquivalent: "").submenu = edit
    for (name, action, key) in [("Undo", "undo:", "z"), ("Redo", "redo:", "Z"),
                                ("Cut", "cut:", "x"), ("Copy", "copy:", "c"),
                                ("Paste", "paste:", "v"), ("Select All", "selectAll:", "a")] {
        edit.addItem(withTitle: name, action: NSSelectorFromString(action), keyEquivalent: key)
    }
    NSApp.mainMenu = bar
}
