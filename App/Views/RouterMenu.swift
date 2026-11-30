import SwiftUI
import AppKit

struct RouterMenu: View {
    var store: RouterStore
    @Environment(\.openWindow) private var openWindow
    var body: some View {
        Text(store.snapshot.running ? "路由运行中 · \(store.activeCount) 个应用" : "路由已停止")
        Button("打开控制台") { openWindow(id: "main"); NSApp.activate(ignoringOtherApps: true) }
        Button(store.snapshot.desired ? "停止路由" : "启动路由") {
            Task { if store.snapshot.desired { await store.stop() } else { await store.start() } }
        }.disabled(store.busy || (!store.snapshot.desired && (store.hardware == nil || store.needsFullInstallation)))
        Divider()
        SettingsLink { Text("设置…") }
        Button("退出 RME Router") { NSApp.terminate(nil) }.keyboardShortcut("q")
    }
}
