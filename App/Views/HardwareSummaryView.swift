import SwiftUI

struct HardwareSummaryView: View {
    var store: RouterStore
    @AppStorage("windowAlwaysOnTop") private var alwaysOnTop = false
    var body: some View {
        HStack(spacing: 8) {
            Image(systemName: "hifispeaker.2").foregroundStyle(RouterTheme.secondary)
            if store.snapshot.devices.count > 1 {
                    Picker("声卡", selection: Binding(get: { store.preferences.deviceUID }, set: { uid in Task { await store.chooseDevice(uid) } })) {
                        if store.hardware == nil { Text("选择声卡").tag(store.preferences.deviceUID) }
                        ForEach(store.snapshot.devices) { Text($0.name).tag($0.uid) }
                    }.labelsHidden().frame(maxWidth: 215)
            } else if let hardware = store.hardware {
                Text(hardware.name).font(.system(size: 12, weight: .semibold))
                    .lineLimit(1).truncationMode(.middle).help(hardware.name)
            }
            if let hardware = store.hardware {
                Text("·").foregroundStyle(RouterTheme.secondary)
                Text("\(hardware.rate / 1000, specifier: "%.1f") kHz").fixedSize().monospacedDigit().foregroundStyle(RouterTheme.secondary)
                Text("\(hardware.inputChannels) 输入 / \(hardware.outputChannels) 输出").fixedSize().foregroundStyle(RouterTheme.secondary)
            } else if store.snapshot.devices.isEmpty {
                Text("等待声卡连接").foregroundStyle(RouterTheme.secondary)
            }
            Spacer()
            HStack(spacing: 6) {
                Circle().fill(store.snapshot.running ? RouterTheme.green : Color.primary.opacity(0.3)).frame(width: 5, height: 5)
                Text(store.snapshot.running ? "音频桥运行中" : store.snapshot.desired ? "等待连接" : "音频桥已停止")
                    .foregroundStyle(store.snapshot.running ? RouterTheme.green : RouterTheme.secondary)
            }.font(.system(size: 11)).fixedSize()
            Rectangle().fill(Color.primary.opacity(0.10)).frame(width: 1, height: 12).padding(.horizontal, 5)
            Toggle(isOn: $alwaysOnTop) { Image(systemName: alwaysOnTop ? "pin.fill" : "pin") }
                .toggleStyle(.button).buttonStyle(.plain)
                .foregroundStyle(alwaysOnTop ? RouterTheme.accent : RouterTheme.secondary)
                .help("窗口置顶").accessibilityLabel("窗口置顶")
            Button { Task { await store.refresh() } } label: { Image(systemName: "arrow.clockwise") }
                .buttonStyle(.plain).foregroundStyle(RouterTheme.secondary).help("刷新设备")
        }.font(.system(size: 12)).frame(height: 32).padding(.horizontal, 20)
    }
}
