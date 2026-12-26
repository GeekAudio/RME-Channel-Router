import SwiftUI

struct SettingsView: View {
    var store: RouterStore
    @AppStorage("windowAlwaysOnTop") private var alwaysOnTop = false
    @State private var confirmImport = false
    private var driverStatus: String {
        if !store.driverInstalled { return "需要安装配套版本的通道驱动" }
        return store.snapshot.virtualDevices > 0 ? "已识别 \(store.snapshot.virtualDevices) 个通道设备" : "已安装，启动音频桥后显示通道"
    }
    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 22) {
                SettingsGroup("通道驱动") {
                    SettingsRow(title: "驱动状态", detail: driverStatus) {
                        Button("安装 / 更新…") { store.openInstaller() }.buttonStyle(RouterActionStyle())
                    }
                    Text("根据所选声卡的 Core Audio 通道拆分设备。首次安装后请重启 macOS。")
                        .font(.system(size: 11)).foregroundStyle(RouterTheme.secondary).padding(.top, 2)
                }
                SettingsGroup("运行方式") {
                    SettingsRow(title: "登录时启动", detail: "登录后在菜单栏运行 RME Channel Router") {
                        Toggle("登录时启动", isOn: Binding(get: { store.loginEnabled }, set: { store.setLogin($0) }))
                            .labelsHidden().toggleStyle(.switch).controlSize(.small).tint(RouterTheme.green)
                    }
                    settingsDivider
                    SettingsRow(title: "控制台窗口置顶", detail: "保持控制台显示在其他窗口上方") {
                        Toggle("控制台窗口置顶", isOn: $alwaysOnTop).labelsHidden().toggleStyle(.switch).controlSize(.small).tint(RouterTheme.green)
                    }
                    Text("关闭窗口后继续在菜单栏运行。退出 App 后停止桥接，已分流的应用恢复原有输出。")
                        .font(.system(size: 11)).foregroundStyle(RouterTheme.secondary).padding(.top, 4)
                }
                if store.hardware?.usesTotalMix == true {
                SettingsGroup("录制通道") {
                    SettingsRow(title: "按硬件输出 / Loopback 命名", detail: "RME 录制通道可采用对应输出的名称，关闭后显示输入名称") {
                        Toggle("按硬件输出 / Loopback 命名", isOn: Binding(get: { store.preferences.recordingUsesOutputLabels }, set: { value in Task { await store.setRecordingLabels(value) } }))
                            .labelsHidden().toggleStyle(.switch).controlSize(.small).tint(RouterTheme.green)
                    }
                    settingsDivider
                    SettingsRow(title: "TotalMix FX", detail: "录制信号由硬件输出上的 Loopback 开关决定，名称设置仅调整显示") {
                        Button("打开 TotalMix") { store.openTotalMix() }.buttonStyle(RouterActionStyle())
                    }
                }
                }
                if !store.legacyRules.isEmpty, let hardware = store.hardware {
                    SettingsGroup("旧版应用分配") {
                        SettingsRow(title: "导入到当前声卡", detail: "旧版保存了 \(store.legacyRules.count) 条分配。请核对新声卡的通道顺序。") {
                            Button("导入…") { confirmImport = true }
                                .buttonStyle(RouterActionStyle())
                                .confirmationDialog("将旧版通道编号应用到 \(hardware.name)？", isPresented: $confirmImport) {
                                    Button("导入分配") { Task { await store.importLegacyRules() } }
                                    Button("取消", role: .cancel) {}
                                }
                        }
                    }
                }
                SettingsGroup("音频权限") {
                    SettingsRow(title: "麦克风与系统音频", detail: "麦克风权限用于 RME 输入，系统音频权限用于应用分流。音频仅在本机处理。") {
                        Button("系统设置") { store.openPrivacySettings() }.buttonStyle(RouterActionStyle())
                    }
                }
                RouterNotice(text: "声卡断开时暂停转发，接回后自动恢复；采样率变化时重新连接音频桥。每台声卡的应用分配独立保存。")
                Text("需要 macOS 14.2 或更新版本").font(.system(size: 10)).foregroundStyle(RouterTheme.secondary.opacity(0.8))
            }.padding(.horizontal, 20).padding(.top, 12).padding(.bottom, 20)
                .frame(maxWidth: 700).frame(maxWidth: .infinity)
        }
    }
    private var settingsDivider: some View { Rectangle().fill(Color.primary.opacity(0.06)).frame(height: 1).padding(.vertical, 3) }
}

private struct SettingsGroup<Content: View>: View {
    let title: String
    let content: Content
    init(_ title: String, @ViewBuilder content: () -> Content) {
        self.title = title
        self.content = content()
    }
    var body: some View {
        VStack(alignment: .leading, spacing: 11) {
            Text(title).font(.system(size: 12, weight: .semibold)).foregroundStyle(RouterTheme.text.opacity(0.82))
                .padding(.leading, 3)
            VStack(alignment: .leading, spacing: 11) { content }
                .padding(17).frame(maxWidth: .infinity, alignment: .leading)
                .background(RouterTheme.surface, in: .rect(cornerRadius: 12))
                .overlay(RoundedRectangle(cornerRadius: 12).strokeBorder(RouterTheme.outline, lineWidth: 1))
        }
    }
}

private struct SettingsRow<Control: View>: View {
    var title: String
    var detail: String
    @ViewBuilder var control: Control
    var body: some View {
        HStack(alignment: .center, spacing: 20) {
            VStack(alignment: .leading, spacing: 5) {
                Text(title).font(.system(size: 12, weight: .medium))
                Text(detail).font(.system(size: 11)).foregroundStyle(RouterTheme.secondary)
                    .fixedSize(horizontal: false, vertical: true)
            }.frame(maxWidth: .infinity, alignment: .leading)
            control
        }.frame(minHeight: 36)
    }
}
