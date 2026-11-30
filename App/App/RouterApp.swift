import SwiftUI
import AppKit

@main
struct RouterApp: App {
    @NSApplicationDelegateAdaptor(RouterDelegate.self) private var delegate
    @State private var store = RouterStore()
    var body: some Scene {
        WindowGroup("RME Channel Router", id: "main") {
            ContentView(store: store)
                .font(.system(size: 13)).dynamicTypeSize(.large)
                .task { store.beginMonitoring(); delegate.onQuit = { store.shutdown() } }
        }
        .windowStyle(.hiddenTitleBar)
        .windowResizability(.contentMinSize)
        .defaultSize(width: 700, height: 646)
        .commands { RouterCommands(store: store) }
        MenuBarExtra("RME Router", systemImage: "waveform.path") {
            RouterMenu(store: store).font(.system(size: 13)).dynamicTypeSize(.large)
        }
        Settings {
            ZStack {
                RouterBackdrop(section: .setup)
                SettingsView(store: store)
            }
            .font(.system(size: 13)).dynamicTypeSize(.large)
            .foregroundStyle(RouterTheme.text).tint(RouterTheme.accent)
            .frame(width: 560, height: 620)
        }
    }
}

@MainActor final class RouterDelegate: NSObject, NSApplicationDelegate {
    var onQuit: (() -> Void)?
    func applicationDidFinishLaunching(_ notification: Notification) {
        NSApp.setActivationPolicy(.regular)
        NSApp.activate(ignoringOtherApps: true)
    }
    func applicationShouldTerminateAfterLastWindowClosed(_ sender: NSApplication) -> Bool { false }
    func applicationWillTerminate(_ notification: Notification) { onQuit?() }
}
