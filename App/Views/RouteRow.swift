import SwiftUI

struct RouteRow: View {
    static let columnSpacing: CGFloat = 14
    static let horizontalInset: CGFloat = 8
    static let outputWidth: CGFloat = 154
    static let statusWidth: CGFloat = 120

    var app: RouteApp
    var rule: RouteRule?
    var status: RouteStatus?
    var outputs: [ChannelPair]
    var enabled: Bool
    var choose: (Int) -> Void
    @State private var hovered = false
    private var selectedOutput: Int {
        guard let rule else { return -1 }
        guard let name = rule.outputName else { return rule.pair }
        if outputs.contains(where: { $0.id == rule.pair && $0.name == name }) { return rule.pair }
        let matches = outputs.filter { $0.name == name }
        return matches.count == 1 ? matches[0].id : -2
    }
    private var statusText: String {
        if let error = status?.error, !error.isEmpty { return error }
        if status?.active == true { return "正在分流" }
        if rule != nil { return enabled ? "等待应用音频" : "已保存分配" }
        if app.playing { return "正在输出音频" }
        return app.running ? "跟随系统默认输出" : "应用未运行"
    }
    private var statusColor: Color {
        if let error = status?.error, !error.isEmpty { return RouterTheme.accent }
        return status?.active == true || app.playing ? RouterTheme.green : RouterTheme.secondary
    }
    var body: some View {
        HStack(spacing: Self.columnSpacing) {
            HStack(spacing: 9) {
                Group {
                    if let icon = app.icon { Image(nsImage: icon).resizable() }
                    else { Image(systemName: "app.fill").resizable().foregroundStyle(RouterTheme.secondary) }
                }.frame(width: 26, height: 26)
                Text(app.name).font(.system(size: 13, weight: .semibold)).lineLimit(1).help(app.name)
                if rule != nil {
                    Image(systemName: "pin.fill").font(.system(size: 9)).foregroundStyle(RouterTheme.accent)
                        .accessibilityLabel("已固定输出")
                }
            }.frame(maxWidth: .infinity, alignment: .leading)
            Picker("\(app.name) 输出通道", selection: Binding(get: { selectedOutput }, set: { value in choose(value) })) {
                Text("系统默认").tag(-1)
                if let rule, !outputs.contains(where: { $0.id == selectedOutput }) { Text("\(rule.outputName ?? "通道 \(rule.pair * 2 + 1)/\(rule.pair * 2 + 2)") · 不可用").tag(selectedOutput) }
                ForEach(outputs) { Text($0.displayName).monospacedDigit().tag($0.id) }
            }.pickerStyle(.menu).labelsHidden().controlSize(.small)
                .frame(width: Self.outputWidth, alignment: .leading).disabled(outputs.isEmpty)
                .accessibilityIdentifier("router.output.\(app.id)")
            Text(statusText)
                .font(.system(size: 11)).foregroundStyle(statusColor)
                .fixedSize(horizontal: false, vertical: true)
                .frame(width: Self.statusWidth, alignment: .leading)
        }
        .padding(.horizontal, Self.horizontalInset).padding(.vertical, 4).frame(minHeight: 41)
        .background(Color.primary.opacity(hovered ? 0.035 : 0), in: .rect(cornerRadius: 10))
        .contentShape(.rect).onHover { hovered = $0 }
    }
}
