import AppKit
import AVFoundation
import Observation
import ServiceManagement
@Observable @MainActor
final class RouterStore {
    var snapshot = AudioSnapshot()
    var preferences = Preferences()
    var runningApps: [RunningApp] = []
    var busy = false
    var message: String?
    var selectedSection: RouterSection? = .applications
    @ObservationIgnored private let audio = AudioService()
    @ObservationIgnored private var pendingLaunchResume = false
    @ObservationIgnored private var loaded = false
    @ObservationIgnored private var monitor: Task<Void, Never>?
    @ObservationIgnored private let defaultsKey = "RMEChannelRouter.preferences.v1"
    var hardware: AudioHardware? { snapshot.devices.first { $0.uid == preferences.deviceUID } }
    var rules: [RouteRule] { preferences.rules[preferences.deviceUID] ?? [] }
    var channelVisibility: ChannelVisibility { preferences.channelVisibility?[preferences.deviceUID] ?? ChannelVisibility() }
    var activeCount: Int { snapshot.routes.filter(\.active).count }
    var driverInstalled: Bool { snapshot.driverInstalled }
    var installedInApplications: Bool { Bundle.main.bundleURL.deletingLastPathComponent().path == "/Applications" }
    var needsFullInstallation: Bool { !driverInstalled || !installedInApplications }
    var loginEnabled: Bool { SMAppService.mainApp.status == .enabled }
    init() {
        if let data = UserDefaults.standard.data(forKey: defaultsKey),
           let value = try? JSONDecoder().decode(Preferences.self, from: data) { preferences = value }
    }
    func beginMonitoring() {
        guard monitor == nil else { return }
        monitor = Task { await watch() }
    }
    func shutdown() { monitor?.cancel(); audio.shutdown() }
    private func watch() async {
        if loaded { return }; loaded = true
        await audio.setRecordingLabels(preferences.recordingUsesOutputLabels)
        pendingLaunchResume = preferences.resumeOnLaunch
        await refresh()
        while !Task.isCancelled {
            try? await Task.sleep(for: .seconds(2))
            if Task.isCancelled { break }
            await refresh(tick: true)
        }
        loaded = false
    }
    func refresh(tick: Bool = false) async {
        do {
            snapshot = try await audio.snapshot(tick: tick)
            if hardware == nil && !busy {
                let rme = snapshot.devices.filter(\.isRME)
                let candidates = rme.isEmpty ? snapshot.devices : rme
                if candidates.count == 1 {
                    await chooseDevice(candidates[0].uid)
                }
            }
            if pendingLaunchResume && hardware != nil && driverInstalled && installedInApplications && !busy {
                pendingLaunchResume = false
                if !snapshot.desired { await start() }
            }
            let apps: [RunningApp] = NSWorkspace.shared.runningApplications.compactMap { app -> RunningApp? in
                guard app.activationPolicy == .regular, let bundle = app.bundleIdentifier,
                      bundle != Bundle.main.bundleIdentifier else { return nil }
                return RunningApp(id: bundle, name: app.localizedName ?? bundle, icon: app.icon)
            }.sorted { $0.name.localizedStandardCompare($1.name) == .orderedAscending }
            if apps.map(\.id) != runningApps.map(\.id) || apps.map(\.name) != runningApps.map(\.name) { runningApps = apps }
        } catch { message = error.localizedDescription }
    }
    func chooseDevice(_ uid: String) async {
        guard !busy, snapshot.devices.contains(where: { $0.uid == uid }), uid != preferences.deviceUID else { return }
        let resume = preferences.resumeOnLaunch || snapshot.desired
        busy = true
        await audio.stop()
        preferences.deviceUID = uid
        persist()
        await audio.synchronize(rules)
        busy = false
        if resume && driverInstalled && installedInApplications { pendingLaunchResume = false; await start() }
        else if let updated = try? await audio.snapshot() { snapshot = updated }
    }
    func start() async {
        guard !busy, let hardware else { return }; busy = true; defer { busy = false }
        let granted = hardware.inputChannels == 0 ? true : await AVCaptureDevice.requestAccess(for: .audio)
        guard granted else { message = "请在系统设置 → 隐私与安全性 → 麦克风中允许 RME Channel Router，以读取 声卡录制通道。"; return }
        do {
            try await audio.start(uid: preferences.deviceUID, rules: rules, visibility: channelVisibility)
            preferences.resumeOnLaunch = true; persist()
        } catch { message = error.localizedDescription }
        await refresh()
    }
    func stop() async {
        busy = true; await audio.stop(); preferences.resumeOnLaunch = false; persist(); await refresh(); busy = false
    }
    func setRoute(bundle: String, name: String, pair: Int) async {
        let outputName = hardware?.outputs.first { $0.id == pair }?.name
        var updated = rules
        if pair < 0 { updated.removeAll { $0.bundleID == bundle } }
        else if let index = updated.firstIndex(where: { $0.bundleID == bundle }) { updated[index].pair = pair; updated[index].outputName = outputName }
        else { updated.append(RouteRule(bundleID: bundle, name: name, pair: pair, outputName: outputName)) }
        preferences.rules[preferences.deviceUID] = updated; persist()
        await audio.synchronize(updated); await refresh()
    }
    func setGain(bundle: String, gain: Float) async {
        var updated = rules
        guard let index = updated.firstIndex(where: { $0.bundleID == bundle }) else { return }
        updated[index].gain = gain; preferences.rules[preferences.deviceUID] = updated; persist()
        await audio.synchronize(updated); await refresh()
    }
    func setRecordingLabels(_ value: Bool) async {
        preferences.recordingUsesOutputLabels = value; persist()
        await audio.setRecordingLabels(value); await refresh()
    }
    func setChannelVisibility(_ value: ChannelVisibility, for deviceUID: String) async -> Bool {
        guard !busy, hardware?.uid == deviceUID else { return false }
        busy = true
        defer { busy = false }
        await audio.setChannelVisibility(value)
        var byDevice = preferences.channelVisibility ?? [:]
        byDevice[deviceUID] = value
        preferences.channelVisibility = byDevice
        persist()
        await refresh()
        return true
    }
    var legacyRules: [RouteRule] {
        guard let hardware, rules.isEmpty else { return [] }
        return preferences.rules[hardware.legacyUID] ?? []
    }
    func importLegacyRules() async {
        guard let hardware, !legacyRules.isEmpty else { return }
        let imported = legacyRules.map { rule in
            var result = rule
            result.outputName = hardware.outputs.first { $0.id == rule.pair }?.name
            return result
        }
        preferences.rules[hardware.uid] = imported
        persist()
        await audio.synchronize(imported)
        await refresh()
    }
    func setLogin(_ enabled: Bool) {
        do { if enabled { try SMAppService.mainApp.register() } else { try SMAppService.mainApp.unregister() } }
        catch { message = error.localizedDescription }
    }
    func openTotalMix() {
        if let url = NSWorkspace.shared.urlForApplication(withBundleIdentifier: "de.rme-audio.TotalmixFX") {
            NSWorkspace.shared.openApplication(at: url, configuration: .init())
        }
    }
    func openPrivacySettings() {
        if let url = URL(string: "x-apple.systempreferences:com.apple.preference.security") { NSWorkspace.shared.open(url) }
    }
    func openInstaller() {
        if !installedInApplications {
            let version = Bundle.main.infoDictionary?["CFBundleShortVersionString"] as? String ?? "0.1.0"
            let package = Bundle.main.bundleURL.deletingLastPathComponent().appendingPathComponent("RME-Channel-Router-\(version).pkg")
            if FileManager.default.fileExists(atPath: package.path) { NSWorkspace.shared.open(package) }
            else { message = "请运行完整的 RME-Channel-Router-\(version).pkg，将 App 和驱动一起安装到这台 Mac。App ZIP 仅用于预览。" }
            return
        }
        guard let url = Bundle.main.url(forResource: "RME Channel Router Driver", withExtension: "pkg") else { message = "安装包缺失，请使用完整安装包更新。"; return }
        NSWorkspace.shared.open(url)
    }
    private func persist() {
        if let data = try? JSONEncoder().encode(preferences) { UserDefaults.standard.set(data, forKey: defaultsKey) }
    }
}
struct RunningApp: Identifiable {
    var id: String
    var name: String
    var icon: NSImage?
}
