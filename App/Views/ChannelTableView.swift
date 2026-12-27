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
    var snapshot: AudioSnapshot
    var visibility: ChannelVisibility

    var body: some View {
        VStack(spacing: 0) {
            HStack(spacing: 14) {
                Text("组号").frame(width: 40, alignment: .leading)
                header(.playback)
                Divider()
                header(.recording)
            }.font(.system(size: 11, weight: .medium)).foregroundStyle(RouterTheme.secondary)
                .padding(.horizontal, 12).frame(height: 28)
            Rectangle().fill(Color.primary.opacity(0.08)).frame(height: 1)
            ScrollView {
                LazyVStack(spacing: 0) {
                    ForEach(rows) { row in
                        HStack(spacing: 14) {
                            Text((row.playback ?? row.recording)?.groupNumber ?? "")
                                .font(.system(size: 11).monospacedDigit())
                                .foregroundStyle(RouterTheme.secondary).frame(width: 40, alignment: .leading)
                                .help(channelRange(row))
                            channel(row.playback, direction: .playback)
                            Divider()
                            channel(row.recording, direction: .recording)
                        }.padding(.horizontal, 12).frame(height: 22)
                            .background(Color.primary.opacity(row.id.isMultiple(of: 2) ? 0.025 : 0))
                            .accessibilityElement(children: .contain)
                            .accessibilityIdentifier("router.channel.\(row.id)")
                    }
                }
            }
        }
    }
    private func header(_ direction: ChannelDirection) -> some View {
        HStack {
            Image(systemName: direction == .playback ? "speaker.wave.2" : "mic")
                .accessibilityHidden(true)
            Text("\(direction.title)设备")
            Spacer()
            Text("状态")
        }.frame(maxWidth: .infinity)
    }
    private func channelRange(_ row: ChannelTableRow) -> String {
        let first = row.id * 2 + 1
        let width = max(row.playback?.width ?? 0, row.recording?.width ?? 0)
        return width == 2 ? "硬件通道 \(first)–\(first + 1)" : "硬件通道 \(first)"
    }
    private func channel(_ pair: ChannelPair?, direction: ChannelDirection) -> some View {
        HStack(spacing: 8) {
            if let pair {
                let status = snapshot.status(for: pair, direction: direction, visibility: visibility)
                ChannelNameView(pair: pair)
                    .font(.system(size: 12))
                    .foregroundStyle(status == .hidden ? RouterTheme.secondary : RouterTheme.text)
                Spacer(minLength: 0)
                Text(status.rawValue)
                    .font(.system(size: 11, weight: status == .active ? .semibold : .regular))
                    .foregroundStyle(status == .active ? RouterTheme.green : status == .ready ? RouterTheme.text : RouterTheme.secondary)
                    .fixedSize()
                    .accessibilityLabel("\(direction.title)状态，\(status.rawValue)")
                    .accessibilityIdentifier("router.\(direction.rawValue).\(pair.id).status")
            } else {
                Text("—").font(.system(size: 12)).foregroundStyle(RouterTheme.secondary)
                    .accessibilityLabel("无\(direction.title)通道")
            }
        }.frame(maxWidth: .infinity, alignment: .leading)
    }
}
