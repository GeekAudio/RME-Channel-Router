import SwiftUI

struct ChannelsView: View {
    var store: RouterStore
    @State private var editingHardware: AudioHardware?
    private var rows: [ChannelTableRow] {
        guard let hardware = store.hardware else { return [] }
        let playback = Dictionary(uniqueKeysWithValues: hardware.outputs.map { ($0.id, $0) })
        let recording = Dictionary(uniqueKeysWithValues: hardware.inputs.map { ($0.id, $0) })
        let ids = Set(playback.keys).union(recording.keys)
        return ids.sorted().map { id in
            ChannelTableRow(id: id, playback: playback[id], recording: recording[id])
        }
    }
    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            HStack {
                Text("通道设备").font(.system(size: 16, weight: .semibold))
                Spacer()
                if let hardware = store.hardware {
                    let visibleOutputs = hardware.outputs.filter { !store.channelVisibility.hiddenPlayback.contains($0.id) }.count
                    let visibleInputs = hardware.inputs.filter { !store.channelVisibility.hiddenRecording.contains($0.id) }.count
                    Text("已选 \(visibleOutputs) 播放 · \(visibleInputs) 录制")
                        .font(.system(size: 12).monospacedDigit())
                        .foregroundStyle(RouterTheme.secondary)
                    Button("系统显示…") { editingHardware = hardware }
                        .accessibilityIdentifier("router.channelVisibility")
                }
            }.frame(height: 32)
            if store.hardware != nil {
                ChannelTableView(rows: rows, running: store.snapshot.running, installed: store.driverInstalled,
                                 visibility: store.channelVisibility)
                RouterNotice(text: store.hardware?.usesTotalMix == true ? "在 TotalMix 打开 Loopback 后，对应录制通道会接收输出混音。可用通道随声卡模式和采样率变化。" : "可用的播放与录制通道由声卡当前模式和采样率决定。")
            } else {
                VStack(spacing: 12) {
                    Image(systemName: "cable.connector.slash").font(.system(size: 30)).foregroundStyle(RouterTheme.secondary)
                    Text("尚未选择声卡").font(.system(size: 14, weight: .medium))
                    Text("接回声卡后显示实际可用的播放和录制通道。").font(.system(size: 12)).foregroundStyle(RouterTheme.secondary)
                }.frame(maxWidth: .infinity, maxHeight: .infinity)
            }
        }.padding(.horizontal, 20).padding(.top, 6).padding(.bottom, 12)
            .sheet(item: $editingHardware) { hardware in
                ChannelVisibilitySheet(store: store, hardware: hardware)
            }
    }
}

private struct ChannelVisibilitySheet: View {
    var store: RouterStore
    let hardware: AudioHardware
    @Environment(\.dismiss) private var dismiss
    @State private var draft: ChannelVisibility

    init(store: RouterStore, hardware: AudioHardware) {
        self.store = store
        self.hardware = hardware
        _draft = State(initialValue: store.channelVisibility)
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 16) {
            VStack(alignment: .leading, spacing: 5) {
                Text("系统声音设备").font(.system(size: 17, weight: .semibold))
                Text(hardware.name).foregroundStyle(.secondary)
                Text("勾选要在系统声音设置中显示的通道。")
            }
            HStack(spacing: 24) {
                columnHeader("播放", hardware.outputs, hidden: \.hiddenPlayback)
                columnHeader("录制", hardware.inputs, hidden: \.hiddenRecording)
            }
            ScrollView {
                HStack(alignment: .top, spacing: 24) {
                    channelColumn("播放", hardware.outputs, hidden: \.hiddenPlayback)
                    channelColumn("录制", hardware.inputs, hidden: \.hiddenRecording)
                }
            }
            Divider()
            HStack {
                if !store.snapshot.desired { Text("启动路由后，所选通道会出现在系统中。").foregroundStyle(.secondary) }
                Spacer()
                Button("取消") { dismiss() }.keyboardShortcut(.cancelAction)
                Button("确定") {
                    Task {
                        if await store.setChannelVisibility(draft, for: hardware.uid) { dismiss() }
                    }
                }.keyboardShortcut(.defaultAction)
                    .disabled(store.busy || store.hardware?.uid != hardware.uid)
            }
        }
        .padding(20)
        .frame(width: 560, height: 500)
        .interactiveDismissDisabled(store.busy)
    }

    private func columnHeader(_ title: String, _ channels: [ChannelPair],
                              hidden: WritableKeyPath<ChannelVisibility, Set<Int>>) -> some View {
        HStack {
            Text(title).font(.system(size: 13, weight: .semibold))
            Spacer()
            Button("全选") { draft[keyPath: hidden].subtract(channels.map(\.id)) }
                .accessibilityLabel("\(title)全选")
            Button("全不选") { draft[keyPath: hidden].formUnion(channels.map(\.id)) }
                .accessibilityLabel("\(title)全不选")
        }.disabled(channels.isEmpty).frame(maxWidth: .infinity)
    }

    private func channelColumn(_ title: String, _ channels: [ChannelPair],
                               hidden: WritableKeyPath<ChannelVisibility, Set<Int>>) -> some View {
        LazyVStack(alignment: .leading, spacing: 0) {
            if channels.isEmpty { Text("没有可用通道").foregroundStyle(.secondary) }
            ForEach(channels) { channel in
                Toggle(isOn: Binding(
                    get: { !draft[keyPath: hidden].contains(channel.id) },
                    set: { enabled in
                        if enabled { draft[keyPath: hidden].remove(channel.id) }
                        else { draft[keyPath: hidden].insert(channel.id) }
                    }
                )) {
                    HStack(spacing: 10) {
                        Text(channel.groupNumber).monospacedDigit().foregroundStyle(.secondary)
                        ChannelNameView(pair: channel)
                    }
                }
                .frame(height: 25)
                .toggleStyle(.checkbox)
                .accessibilityLabel("\(title) \(channel.displayName)")
            }
        }
        .padding(.leading, 2)
        .frame(maxWidth: .infinity, alignment: .leading)
    }
}
