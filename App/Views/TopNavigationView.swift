import SwiftUI

struct TopNavigationView: View {
    @Binding var selection: RouterSection
    var body: some View {
        HStack(spacing: 4) {
            ForEach(RouterSection.allCases) { section in
                TopTabButton(section: section, selected: selection == section) { selection = section }
            }
        }
        .padding(3).frame(height: 36)
        .background(Color.primary.opacity(0.055), in: Capsule())
        .overlay(Capsule().strokeBorder(Color.primary.opacity(0.065), lineWidth: 1))
        .accessibilityElement(children: .contain)
        .accessibilityLabel("主导航")
    }
}

private struct TopTabButton: View {
    var section: RouterSection
    var selected: Bool
    var action: () -> Void
    @State private var hovered = false
    var body: some View {
        Button(action: action) {
            Text(section.rawValue)
                .font(.system(size: 13, weight: .semibold))
                .foregroundStyle(selected ? Color.black : Color.primary.opacity(hovered ? 0.86 : 0.55))
                .padding(.horizontal, 15).frame(height: 30)
                .background(selected ? Color.white : Color.primary.opacity(hovered ? 0.05 : 0), in: Capsule())
                .contentShape(Capsule())
        }
        .buttonStyle(.plain).onHover { hovered = $0 }
        .accessibilityAddTraits(selected ? .isSelected : [])
        .accessibilityIdentifier("router.tab.\(section.identifier)")
        .help("\(section.rawValue)（⌘\(section.shortcut)）")
    }
}
