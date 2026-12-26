import Foundation
final class AudioService: @unchecked Sendable {
    private let queue = DispatchQueue(label: "com.geekaudio.rme.control", qos: .userInitiated)
    private var appliedBundles = Set<String>()
    func snapshot(tick: Bool = false) async throws -> AudioSnapshot {
        try await withCheckedThrowingContinuation { continuation in
            queue.async {
                if tick { RME_Tick() }
                guard let bytes = RME_CopySnapshot() else {
                    continuation.resume(throwing: ServiceError.message("无法读取音频设备。")); return
                }
                defer { RME_Free(bytes) }
                do {
                    let data = Data(String(cString: bytes).utf8)
                    continuation.resume(returning: try JSONDecoder().decode(AudioSnapshot.self, from: data))
                } catch { continuation.resume(throwing: error) }
            }
        }
    }
    func start(uid: String, rules: [RouteRule], visibility: ChannelVisibility) async throws {
        try await control {
            RME_Stop()
            self.apply(visibility)
            self.apply(rules)
            let error = uid.withCString { RME_Start($0) }
            try self.consume(error)
        }
    }
    func setChannelVisibility(_ value: ChannelVisibility) async {
        try? await control { self.apply(value) }
    }
    func setRecordingLabels(_ enabled: Bool) async { try? await control { RME_SetRecordingLabels(enabled ? 1 : 0) } }
    func shutdown() { queue.sync { RME_Stop() } }
    func stop() async { try? await control { RME_Stop() } }
    func synchronize(_ rules: [RouteRule]) async { try? await control { self.apply(rules) } }
    private func apply(_ value: ChannelVisibility) {
        let playback = value.hiddenPlayback.compactMap { Int32(exactly: $0) }
        let recording = value.hiddenRecording.compactMap { Int32(exactly: $0) }
        RME_SetHiddenChannels(playback, playback.count, recording, recording.count)
    }
    private func apply(_ rules: [RouteRule]) {
        let wanted = Set(rules.map(\.bundleID))
        for bundle in appliedBundles.subtracting(wanted) {
            bundle.withCString { RME_Free(RME_SetRoute($0, -1, nil, 1)) }
        }
        for rule in rules {
            rule.bundleID.withCString { bundle in
                (rule.outputName ?? "").withCString { name in
                    RME_Free(RME_SetRoute(bundle, Int32(rule.pair), name, rule.gain))
                }
            }
        }
        appliedBundles = wanted
    }
    private func consume(_ bytes: UnsafeMutablePointer<CChar>?) throws {
        guard let bytes else { return }
        defer { RME_Free(bytes) }
        throw ServiceError.message(String(cString: bytes))
    }
    private func control(_ work: @escaping @Sendable () throws -> Void) async throws {
        try await withCheckedThrowingContinuation { (continuation: CheckedContinuation<Void, Error>) in
            queue.async {
                do { try work(); continuation.resume() }
                catch { continuation.resume(throwing: error) }
            }
        }
    }
}
enum ServiceError: LocalizedError {
    case message(String)
    var errorDescription: String? { if case let .message(text) = self { return text }; return nil }
}
