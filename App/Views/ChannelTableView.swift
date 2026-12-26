import SwiftUI

struct ChannelNameView: View {
    let pair: ChannelPair

    var body: some View {
        let parts = pair.displayParts
        HStack(spacing: 6) {
            Text(parts.port).frame(minWidth: 46, alignment: .leading)
            Text(parts.numbers).monospacedDigit().fixedSize()
        }
        .lineLimit(1)
        .help(pair.displayName)
        .accessibilityElement(children: .combine)
    }
}

struct ChannelTableView: View {
    var rows: [ChannelTableRow]
    var running: Bool
    var installed: Bool
    var visibility: ChannelVisibility
    var body: some View {
        VStack(spacing: 0) {
            HStack(spacing: 12) {
                Text("组号").frame(width: 50, alignment: .leading)
                Text("播放设备").frame(maxWidth: .infinity, alignment: .leading)
                Text("录制设备").frame(maxWidth: .infinity, alignment: .leading)
                Text("状态").frame(width: 52, alignment: .trailing)
            }.font(.system(size: 11, weight: .medium)).foregroundStyle(RouterTheme.secondary)
                .padding(.horizontal, 12).frame(height: 28)
            Rectangle().fill(Color.primary.opacity(0.08)).frame(height: 1)
            ScrollView {
                LazyVStack(spacing: 0) {
                    ForEach(rows) { row in
                        HStack(spacing: 12) {
                            Text((row.playback ?? row.recording)?.groupNumber ?? "")
                                .font(.system(size: 11).monospacedDigit())
                                .foregroundStyle(RouterTheme.secondary).frame(width: 50, alignment: .leading)
                                .help(channelRange(row))
                            channel(row.playback, icon: "speaker.wave.2", hidden: visibility.hiddenPlayback.contains(row.id))
                            channel(row.recording, icon: "mic", hidden: visibility.hiddenRecording.contains(row.id))
                            let visible = (row.playback != nil && !visibility.hiddenPlayback.contains(row.id)) ||
                                (row.recording != nil && !visibility.hiddenRecording.contains(row.id))
                            Text(visible ? status : "—")
                                .font(.system(size: 11)).foregroundStyle(visible && running ? RouterTheme.green : RouterTheme.secondary)
                                .frame(width: 52, alignment: .trailing)
                        }.padding(.horizontal, 12).frame(minHeight: 22)
                            .background(Color.primary.opacity(row.id.isMultiple(of: 2) ? 0.025 : 0))
                            .accessibilityElement(children: .combine)
                            .accessibilityIdentifier("router.channel.\(row.id)")
                    }
                }
            }
        }
    }
    private var status: String { running ? "转发中" : installed ? "未启动" : "待安装" }
    private func channelRange(_ row: ChannelTableRow) -> String {
        let first = row.id * 2 + 1
        let width = max(row.playback?.width ?? 0, row.recording?.width ?? 0)
        return width == 2 ? "硬件通道 \(first)–\(first + 1)" : "硬件通道 \(first)"
    }
    private func channel(_ pair: ChannelPair?, icon: String, hidden: Bool) -> some View {
        HStack(spacing: 9) {
            if let pair {
                Image(systemName: icon).font(.system(size: 11)).foregroundStyle(RouterTheme.secondary).frame(width: 16)
                ChannelNameView(pair: pair).font(.system(size: 12))
                if hidden {
                    Text("已隐藏").font(.system(size: 10)).foregroundStyle(RouterTheme.secondary).fixedSize()
                }
            } else {
                Text("—").font(.system(size: 12)).foregroundStyle(RouterTheme.secondary).padding(.leading, 25)
            }
        }.frame(maxWidth: .infinity, alignment: .leading)
    }
}
