import Foundation
struct ChannelPair: Codable, Equatable, Identifiable, Sendable {
    var id: Int
    var name: String
    var width: Int
    var firstChannel: Int
}
struct AudioHardware: Codable, Equatable, Identifiable, Sendable {
    var id: UInt32
    var uid: String
    var legacyUID: String
    var isRME: Bool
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
