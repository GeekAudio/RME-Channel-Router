import SwiftUI

struct ContentView: View {
    @Bindable var store: RouterStore
    @AppStorage("windowAlwaysOnTop") private var alwaysOnTop = false
    var body: some View {
        ZStack {
            RouterBackdrop(section: store.selectedSection ?? .applications)
            VStack(spacing: 0) {
                RouterHeaderView(store: store)
                HardwareSummaryView(store: store).padding(.vertical, 3)
                Group {
                    switch store.selectedSection ?? .applications {
                    case .applications: ApplicationRoutesView(store: store)
                    case .channels: ChannelsView(store: store)
                    case .setup: SettingsView(store: store)
                    }
                }.frame(maxWidth: .infinity, maxHeight: .infinity)
                RouterFooterView(hardware: store.hardware, activeRoutes: store.activeCount)
            }.frame(maxWidth: 780)
        }
        .tint(RouterTheme.accent)
        .foregroundStyle(RouterTheme.text)
        .frame(minWidth: 620, minHeight: 515)
        .background(WindowLevelReader(floating: alwaysOnTop))
        .alert("RME Channel Router", isPresented: Binding(get: { store.message != nil }, set: { if !$0 { store.message = nil } })) {
            Button("好", role: .cancel) { store.message = nil }
        } message: { Text(store.message ?? "") }
    }
}
