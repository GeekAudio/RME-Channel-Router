import AppKit

struct RouteApp: Identifiable {
    var id: String
    var name: String
    var icon: NSImage?
    var running: Bool
    var playing = false
}
