import SwiftUI
import AppKit

struct ApplicationRoutesView: View {
    var store: RouterStore
    @SceneStorage("router.applicationSearch") private var search = ""
    @SceneStorage("router.onlyAssigned") private var onlyAssigned = false
    private var items: [RouteApp] {
        let playing = store.snapshot.playingBundles
        var all = store.runningApps.map {
            RouteApp(id: $0.id, name: $0.name, icon: $0.icon, running: true, playing: playing.contains($0.id))
        }
        for rule in store.rules where !all.contains(where: { $0.id == rule.bundleID }) {
            let url = NSWorkspace.shared.urlForApplication(withBundleIdentifier: rule.bundleID)
            all.append(RouteApp(id: rule.bundleID, name: rule.name, icon: url.map { NSWorkspace.shared.icon(forFile: $0.path) }, running: false))
        }
        return all.filter { app in
            (search.isEmpty || app.name.localizedCaseInsensitiveContains(search)) &&
            (!onlyAssigned || store.rules.contains { $0.bundleID == app.id })
        }.sorted { first, second in
            if first.playing != second.playing { return first.playing }
            let leftPinned = store.rules.contains { $0.bundleID == first.id }
            let rightPinned = store.rules.contains { $0.bundleID == second.id }
            if leftPinned != rightPinned { return leftPinned }
            return first.name.localizedStandardCompare(second.name) == .orderedAscending
        }
    }
    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            HStack(spacing: 12) {
                RouteScopeControl(onlyAssigned: $onlyAssigned)
                Button { Task { await store.refresh() } } label: { Image(systemName: "arrow.clockwise").font(.system(size: 13)) }
                    .buttonStyle(.plain).foregroundStyle(RouterTheme.secondary).help("刷新应用列表")
                Spacer()
                HStack(spacing: 8) {
                    Image(systemName: "magnifyingglass").foregroundStyle(RouterTheme.secondary)
                    TextField("搜索应用", text: $search).textFieldStyle(.plain).font(.system(size: 12))
                    if !search.isEmpty {
                        Button { search = "" } label: { Image(systemName: "xmark.circle.fill").foregroundStyle(RouterTheme.secondary) }.buttonStyle(.plain)
                    }
                }.padding(.horizontal, 12).frame(width: 168, height: 30)
                    .background(Color.primary.opacity(0.045), in: Capsule())
            }.frame(height: 38)
            if store.needsFullInstallation { InstallBanner(store: store) }
            else if !store.snapshot.desired, store.hardware != nil {
                RouterNotice(text: "点击「启动路由」后，所选通道会出现在系统声音设置。可在设置中启用登录时启动。")
            }
            if !store.snapshot.error.isEmpty { RouterNotice(text: store.snapshot.error, warning: true) }
            HStack(spacing: RouteRow.columnSpacing) {
                Text("\(onlyAssigned ? "已分配" : "可分配")应用 \(items.count) 个")
                    .frame(maxWidth: .infinity, alignment: .leading)
                Text("输出通道").frame(width: RouteRow.outputWidth, alignment: .leading)
                Text("状态").frame(width: RouteRow.statusWidth, alignment: .leading)
            }
            .font(.system(size: 11, weight: .medium)).foregroundStyle(RouterTheme.secondary)
            .padding(.horizontal, RouteRow.horizontalInset)
            ScrollView {
                LazyVStack(spacing: 0) {
                    ForEach(items) { app in
                        RouteRow(app: app, rule: store.rules.first { $0.bundleID == app.id },
                                 status: store.snapshot.routes.first { $0.bundleID == app.id },
                                 outputs: store.hardware?.outputs ?? [], enabled: store.snapshot.running) { pair in
                            Task { await store.setRoute(bundle: app.id, name: app.name, pair: pair) }
                        }
                    }
                    if items.isEmpty {
                        VStack(spacing: 12) {
                            Image(systemName: onlyAssigned ? "pin.slash" : "magnifyingglass").font(.system(size: 28)).foregroundStyle(RouterTheme.secondary)
                            Text(onlyAssigned ? "尚未固定应用输出" : "没有匹配的应用").font(.system(size: 14, weight: .medium))
                            Text(onlyAssigned ? "在“全部应用”中选择输出通道，分配会自动保留。" : "启动要分流的应用，或更换搜索词。")
                                .font(.system(size: 12)).foregroundStyle(RouterTheme.secondary)
                        }.frame(maxWidth: .infinity).padding(.top, 36)
                    }
                }
            }
            RouterNotice(text: store.hardware?.usesTotalMix == true ? "输出对应 TotalMix 的 Software Playback。使用 Straight playback 可独立播放。" : "为应用选择所需的硬件输出通道。")
        }.padding(.horizontal, 20).padding(.top, 6).padding(.bottom, 12)
    }
}

private struct RouteScopeControl: View {
    @Binding var onlyAssigned: Bool
    var body: some View {
        HStack(spacing: 2) {
            scopeButton("全部应用", selected: !onlyAssigned) { onlyAssigned = false }
            scopeButton("已分配", selected: onlyAssigned) { onlyAssigned = true }
        }.padding(3).background(Color.primary.opacity(0.055), in: Capsule())
    }
    private func scopeButton(_ label: String, selected: Bool, action: @escaping () -> Void) -> some View {
        Button(action: action) {
            Text(label).font(.system(size: 12, weight: .semibold))
                .foregroundStyle(selected ? RouterTheme.text : RouterTheme.secondary)
                .padding(.horizontal, 15).frame(height: 28)
                .background(Color.primary.opacity(selected ? 0.09 : 0), in: Capsule())
        }.buttonStyle(.plain).accessibilityAddTraits(selected ? .isSelected : [])
    }
}
