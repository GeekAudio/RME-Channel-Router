import SwiftUI

struct RouterHeaderView: View {
    @Bindable var store: RouterStore
    @Environment(\.openSettings) private var openSettings
    private var selection: Binding<RouterSection> {
        Binding(get: { store.selectedSection ?? .applications }, set: { store.selectedSection = $0 })
    }
    var body: some View {
        ZStack {
            TopNavigationView(selection: selection)
            HStack(spacing: 12) {
                Spacer()
                Button { openSettings() } label: { Image(systemName: "gearshape").font(.system(size: 15)) }
                    .buttonStyle(.plain).foregroundStyle(RouterTheme.secondary)
                    .help("设置（⌘,）").accessibilityLabel("设置").accessibilityIdentifier("router.settings")
                Button {
                    Task { if store.snapshot.desired { await store.stop() } else { await store.start() } }
                } label: {
                    HStack(spacing: 7) {
                        if store.busy { ProgressView().controlSize(.mini).tint(RouterTheme.green) }
                        else { Circle().fill(store.snapshot.running ? RouterTheme.green : RouterTheme.green.opacity(0.65)).frame(width: 6, height: 6) }
                        Text(store.snapshot.desired ? "停止路由" : "启动路由").font(.system(size: 12, weight: .semibold))
                    }
                    .foregroundStyle(RouterTheme.text.opacity(0.9))
                    .padding(.horizontal, 13).padding(.vertical, 9)
                    .background(RouterTheme.green.opacity(0.10), in: Capsule())
                    .overlay(Capsule().strokeBorder(RouterTheme.green.opacity(0.17), lineWidth: 1))
                }
                .buttonStyle(.plain)
                .disabled(store.busy || (!store.snapshot.desired && (store.hardware == nil || store.needsFullInstallation)))
                .opacity(store.hardware == nil || store.needsFullInstallation ? 0.4 : 1)
                .accessibilityIdentifier("router.transport")
            }.padding(.horizontal, 20)
        }
        .frame(height: 56)
        .background(WindowDragRegion())
    }
}
