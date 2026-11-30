import SwiftUI
import AppKit

enum RouterTheme {
    static let text = Color.primary
    static let secondary = Color.secondary
    static let accent = Color(nsColor: .systemOrange)
    static let green = Color(nsColor: .systemTeal)
    static let surface = Color.primary.opacity(0.035)
    static let outline = Color.primary.opacity(0.075)
}

struct RouterBackdrop: View {
    var section: RouterSection
    @Environment(\.colorScheme) private var colorScheme
    private var top: Color {
        if colorScheme == .light {
            switch section {
            case .applications: return Color(red: 0.975, green: 0.968, blue: 0.958)
            case .channels: return Color(red: 0.953, green: 0.968, blue: 0.985)
            case .setup: return Color(red: 0.971, green: 0.965, blue: 0.980)
            }
        }
        switch section {
        case .applications: return Color(red: 0.18, green: 0.135, blue: 0.12)
        case .channels: return Color(red: 0.12, green: 0.15, blue: 0.20)
        case .setup: return Color(red: 0.15, green: 0.145, blue: 0.17)
        }
    }
    var body: some View {
        LinearGradient(colors: [top, colorScheme == .dark ? Color(red: 0.105, green: 0.11, blue: 0.135) : Color(red: 0.978, green: 0.980, blue: 0.985)], startPoint: .top, endPoint: .bottom)
            .ignoresSafeArea()
    }
}

struct RouterActionStyle: ButtonStyle {
    var prominent = false
    @Environment(\.colorScheme) private var colorScheme
    func makeBody(configuration: Configuration) -> some View {
        configuration.label
            .font(.system(size: 12, weight: .semibold))
            .padding(.horizontal, 15).padding(.vertical, 9)
            .foregroundStyle(prominent ? (colorScheme == .dark ? Color.black : Color.white) : RouterTheme.text)
            .background(prominent ? Color.primary.opacity(configuration.isPressed ? 0.8 : 1) : Color.primary.opacity(configuration.isPressed ? 0.12 : 0.065), in: Capsule())
            .overlay(Capsule().strokeBorder(RouterTheme.outline, lineWidth: 1))
            .contentShape(Capsule())
    }
}

struct RouterNotice: View {
    var text: String
    var warning = false
    var body: some View {
        HStack(alignment: .top, spacing: 9) {
            Image(systemName: warning ? "exclamationmark.triangle" : "info.circle")
                .foregroundStyle(warning ? RouterTheme.accent : RouterTheme.secondary)
            Text(text).foregroundStyle(warning ? RouterTheme.text.opacity(0.82) : RouterTheme.secondary)
                .fixedSize(horizontal: false, vertical: true)
        }.font(.system(size: 11)).frame(maxWidth: .infinity, alignment: .leading)
    }
}
