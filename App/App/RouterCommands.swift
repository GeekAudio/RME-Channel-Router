import SwiftUI

struct RouterCommands: Commands {
    var store: RouterStore
    var body: some Commands {
        CommandGroup(replacing: .newItem) { }
        CommandMenu("页面") {
            ForEach(RouterSection.allCases) { section in
                Button(section.rawValue) { store.selectedSection = section }
                    .keyboardShortcut(KeyEquivalent(Character(section.shortcut)), modifiers: .command)
            }
        }
        CommandMenu("路由") {
            Button("启动路由") { Task { await store.start() } }
                .disabled(store.snapshot.running || store.busy || store.hardware == nil || store.needsFullInstallation)
            Button("停止路由") { Task { await store.stop() } }.disabled(!store.snapshot.desired)
            Divider()
            Button("刷新设备") { Task { await store.refresh() } }.keyboardShortcut("r")
        }
    }
}
