import Foundation
struct ChannelPair: Codable, Equatable, Identifiable, Sendable {
    var id: Int
    var name: String
    var width: Int
    var firstChannel: Int
    var groupNumber: String { String(format: "%03d", id + 1) }

    // Keep the raw Core Audio name for matching saved routes. Port-local
    // numbers can differ from physical channel offsets on mixed interfaces.
    var displayParts: (port: String, numbers: String) {
        if let space = name.lastIndex(of: " ") {
            let tail = name[name.index(after: space)...]
            let parts = tail.split(separator: "/", omittingEmptySubsequences: false)
            if parts.count == 2, let left = Int(parts[0]), let right = Int(parts[1]),
               (1...512).contains(left), (1...512).contains(right) {
                return (String(name[..<space]), String(format: "%02d/%02d", left, right))
            }
        }
        let range = width == 1 ? String(format: "%02d", firstChannel)
            : String(format: "%02d/%02d", firstChannel, firstChannel + 1)
        if name.hasSuffix(" \(firstChannel)") && width == 1 {
            return (String(name.dropLast(String(firstChannel).count + 1)), range)
        }
        return (name, range)
    }
    var displayName: String {
        let parts = displayParts
        return "\(parts.port) \(parts.numbers)"
    }
}
struct AudioHardware: Codable, Equatable, Identifiable, Sendable {
    var id: UInt32
    var uid: String
    var legacyUID: String
    var isRME: Bool
    var usesTotalMix: Bool
    var name: String
    var rate: Double
    var inputChannels: Int
    var outputChannels: Int
    var inputs: [ChannelPair]
    var outputs: [ChannelPair]
}
struct RouteStatus: Codable, Equatable, Sendable {
    var bundleID: String
    var pair: Int
    var active: Bool
    var error: String
}
struct AudioSnapshot: Codable, Equatable, Sendable {
    var devices: [AudioHardware] = []
    var virtualDevices = 0
    var driverInstalled = false
    var running = false
    var desired = false
    var error = ""
    var routes: [RouteStatus] = []
    var playingBundles: Set<String> = []
    var inputFrames: UInt64 = 0
    var outputFrames: UInt64 = 0
}
struct RouteRule: Codable, Equatable, Sendable {
    var bundleID: String
    var name: String
    var pair: Int
    var outputName: String?
    var gain: Float = 1
}
struct Preferences: Codable, Sendable {
    var deviceUID = ""
    var rules: [String: [RouteRule]] = [:]
    var resumeOnLaunch = false
    var recordingUsesOutputLabels = true
    var channelVisibility: [String: ChannelVisibility]?
}
struct ChannelVisibility: Codable, Equatable, Sendable {
    var hiddenPlayback: Set<Int> = []
    var hiddenRecording: Set<Int> = []
}
enum RouterSection: String, CaseIterable, Identifiable {
    case applications = "应用分流", channels = "通道设备", setup = "设置与安装"
    var id: Self { self }
    var identifier: String {
        switch self {
        case .applications: "applications"
        case .channels: "channels"
        case .setup: "setup"
        }
    }
    var shortcut: String {
        switch self {
        case .applications: "1"
        case .channels: "2"
        case .setup: "3"
        }
    }
    var icon: String {
        switch self {
        case .applications: "app.connected.to.app.below.fill"
        case .channels: "slider.horizontal.3"
        case .setup: "gearshape"
        }
    }
}
