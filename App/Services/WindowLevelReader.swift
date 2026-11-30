import SwiftUI
import AppKit
// SwiftUI has no general window-level modifier on the supported macOS versions.
struct WindowLevelReader: NSViewRepresentable {
    var floating: Bool
    func makeNSView(context: Context) -> LevelView { LevelView() }
    func updateNSView(_ view: LevelView, context: Context) {
        view.floating = floating
        view.window?.level = floating ? .floating : .normal
    }
    final class LevelView: NSView {
        var floating = false
        override func viewDidMoveToWindow() {
            super.viewDidMoveToWindow()
            window?.level = floating ? .floating : .normal
        }
    }
}
