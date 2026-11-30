import SwiftUI

struct RouterFooterView: View {
    var hardware: AudioHardware?
    var activeRoutes: Int
    private var version: String { Bundle.main.infoDictionary?["CFBundleShortVersionString"] as? String ?? "0.1.1" }
    var body: some View {
        HStack {
            Text("RME Channel Router · \(version)")
            Spacer()
            if let hardware {
                Text("\(hardware.outputs.count) 组播放 · \(hardware.inputs.count) 组录制")
                Text("·")
                Text("\(activeRoutes) 个应用正在分流")
            } else { Text("连接声卡后显示可用通道") }
        }
        .font(.system(size: 10)).foregroundStyle(RouterTheme.secondary.opacity(0.8))
        .padding(.horizontal, 20).frame(height: 26)
    }
}
