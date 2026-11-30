import SwiftUI

struct InstallBanner: View {
    var store: RouterStore
    var body: some View {
        HStack(spacing: 12) {
            Image(systemName: "shippingbox").font(.system(size: 18)).foregroundStyle(RouterTheme.accent)
            VStack(alignment: .leading, spacing: 5) {
                Text("安装 App 与通道驱动").font(.system(size: 12, weight: .semibold))
                Text("完整安装并重启后，从“应用程序”启动，即可使用播放和录制通道。")
                    .font(.system(size: 11)).foregroundStyle(RouterTheme.secondary)
            }
            Spacer()
            Button(store.installedInApplications ? "安装驱动…" : "完整安装…") { store.openInstaller() }
                .buttonStyle(RouterActionStyle())
        }.padding(15).background(RouterTheme.surface, in: .rect(cornerRadius: 12))
            .overlay(RoundedRectangle(cornerRadius: 12).strokeBorder(RouterTheme.outline, lineWidth: 1))
    }
}
