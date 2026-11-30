import SwiftUI

struct ChannelTableView: View {
    var rows: [ChannelTableRow]
    var running: Bool
    var installed: Bool
    var body: some View {
        VStack(spacing: 0) {
            HStack(spacing: 12) {
                Text("通道").frame(width: 50, alignment: .leading)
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
                            Text(max(row.playback?.width ?? 0,row.recording?.width ?? 0) == 1 ? "\(row.id * 2 + 1)" : "\(row.id * 2 + 1)–\(row.id * 2 + 2)").font(.system(size: 11).monospacedDigit())
                                .foregroundStyle(RouterTheme.secondary).frame(width: 50, alignment: .leading)
                            channel(row.playback, icon: "speaker.wave.2")
                            channel(row.recording, icon: "mic")
                            Text(running ? "转发中" : installed ? "未启动" : "待安装")
                                .font(.system(size: 11)).foregroundStyle(running ? RouterTheme.green : RouterTheme.secondary)
                                .frame(width: 52, alignment: .trailing)
                        }.padding(.horizontal, 12).frame(minHeight: 24)
                            .background(Color.primary.opacity(row.id.isMultiple(of: 2) ? 0.025 : 0))
                            .accessibilityElement(children: .combine)
                            .accessibilityIdentifier("router.channel.\(row.id)")
                    }
                }
            }
        }
    }
    private func channel(_ pair: ChannelPair?, icon: String) -> some View {
        HStack(spacing: 9) {
            Image(systemName: icon).font(.system(size: 11)).foregroundStyle(RouterTheme.secondary).frame(width: 16)
            Text(pair?.name ?? "—").font(.system(size: 12))
        }.frame(maxWidth: .infinity, alignment: .leading)
    }
}
