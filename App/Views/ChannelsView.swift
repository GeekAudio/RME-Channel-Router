import SwiftUI

struct ChannelsView: View {
    var store: RouterStore
    private var rows: [ChannelTableRow] {
        guard let hardware = store.hardware else { return [] }
        let ids = Set(hardware.outputs.map(\.id)).union(hardware.inputs.map(\.id))
        return ids.sorted().map { id in
            ChannelTableRow(id: id, playback: hardware.outputs.first { $0.id == id }, recording: hardware.inputs.first { $0.id == id })
        }
    }
    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            HStack {
                Text("通道设备").font(.system(size: 16, weight: .semibold))
                Spacer()
                if let hardware = store.hardware {
                    Text("\(hardware.outputs.count) 组播放 · \(hardware.inputs.count) 组录制")
                        .font(.system(size: 12).monospacedDigit()).foregroundStyle(RouterTheme.secondary)
                }
            }.frame(height: 32)
            if store.hardware != nil {
                ChannelTableView(rows: rows, running: store.snapshot.running, installed: store.driverInstalled)
                RouterNotice(text: store.hardware?.isRME == true ? "录制信号跟随 TotalMix：Loopback 关闭时为物理输入，开启时为对应输出混音。采样率升高时，可用 ADAT 通道数会减少。" : "录制设备读取声卡对应的硬件输入。")
            } else {
                VStack(spacing: 12) {
                    Image(systemName: "cable.connector.slash").font(.system(size: 30)).foregroundStyle(RouterTheme.secondary)
                    Text("尚未选择声卡").font(.system(size: 14, weight: .medium))
                    Text("接回声卡后显示实际可用的播放和录制通道。").font(.system(size: 12)).foregroundStyle(RouterTheme.secondary)
                }.frame(maxWidth: .infinity, maxHeight: .infinity)
            }
        }.padding(.horizontal, 20).padding(.top, 6).padding(.bottom, 12)
    }
}
