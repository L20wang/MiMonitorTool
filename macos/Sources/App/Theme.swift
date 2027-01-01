import AppKit
import SwiftUI

enum GProTheme {
    static let cardCornerRadius: CGFloat = 10
    static let controlCornerRadius: CGFloat = 7
    static let pillCornerRadius: CGFloat = 6

    static var cardBackground: Color {
        Color(nsColor: .controlBackgroundColor).opacity(0.68)
    }

    static var cardBorder: Color {
        Color(nsColor: .separatorColor).opacity(0.6)
    }

    static var subtleFill: Color {
        Color.primary.opacity(0.065)
    }

    static var subtleHoverFill: Color {
        Color.primary.opacity(0.11)
    }

    static var subtleBorder: Color {
        Color(nsColor: .separatorColor).opacity(0.55)
    }
}

struct GProCard<Content: View>: View {
    let padding: CGFloat
    let content: Content

    init(padding: CGFloat = 12, @ViewBuilder content: () -> Content) {
        self.padding = padding
        self.content = content()
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 9) {
            content
        }
        .padding(padding)
        .frame(maxWidth: .infinity, alignment: .leading)
        .background(
            RoundedRectangle(cornerRadius: GProTheme.cardCornerRadius, style: .continuous)
                .fill(GProTheme.cardBackground)
        )
        .overlay(
            RoundedRectangle(cornerRadius: GProTheme.cardCornerRadius, style: .continuous)
                .strokeBorder(GProTheme.cardBorder, lineWidth: 0.75)
        )
    }
}

struct GProSectionHeader<Trailing: View>: View {
    let title: String
    let trailing: Trailing

    init(_ title: String, @ViewBuilder trailing: () -> Trailing) {
        self.title = title
        self.trailing = trailing()
    }

    var body: some View {
        HStack(spacing: 6) {
            Text(title)
                .font(.system(size: 13, weight: .semibold))
                .foregroundStyle(.secondary)
            Spacer(minLength: 4)
            trailing
        }
    }
}

extension GProSectionHeader where Trailing == EmptyView {
    init(_ title: String) {
        self.title = title
        self.trailing = EmptyView()
    }
}

struct GProTabItem: Identifiable {
    let id: Int
    let title: String

    init(_ id: Int, title: String) {
        self.id = id
        self.title = title
    }
}

struct GProTabBar: View {
    let items: [GProTabItem]
    @Binding var selection: Int

    var body: some View {
        HStack(spacing: 6) {
            ForEach(items) { item in
                GProTabButton(item: item, selected: selection == item.id) {
                    withAnimation(.easeInOut(duration: 0.14)) {
                        selection = item.id
                    }
                }
            }
        }
    }
}

private struct GProTabButton: View {
    let item: GProTabItem
    let selected: Bool
    let action: () -> Void
    @State private var isHovered = false

    var body: some View {
        Button(action: action) {
            Text(item.title)
                .font(.system(size: 13, weight: selected ? .semibold : .medium))
                .foregroundStyle(selected ? Color.white : Color.primary)
                .lineLimit(1)
                .frame(maxWidth: .infinity)
                .padding(.vertical, 6.5)
                .padding(.horizontal, 6)
                .background(
                    RoundedRectangle(cornerRadius: GProTheme.controlCornerRadius, style: .continuous)
                        .fill(
                            selected
                                ? Color.accentColor
                                : (isHovered ? GProTheme.subtleHoverFill : GProTheme.subtleFill)
                        )
                )
                .overlay(
                    RoundedRectangle(cornerRadius: GProTheme.controlCornerRadius, style: .continuous)
                        .strokeBorder(selected ? Color.clear : GProTheme.subtleBorder, lineWidth: 0.6)
                )
                .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .onHover { isHovered = $0 }
    }
}

struct GProStatusPill: View {
    let text: String
    let highlighted: Bool

    var body: some View {
        Text(text)
            .font(.system(size: 11.5, weight: .bold, design: .rounded))
            .tracking(0.3)
            .foregroundStyle(highlighted ? Color.orange : Color.accentColor)
            .padding(.horizontal, 8)
            .padding(.vertical, 3)
            .background(
                RoundedRectangle(cornerRadius: 6, style: .continuous)
                    .fill(highlighted ? Color.orange.opacity(0.16) : Color.accentColor.opacity(0.14))
            )
            .overlay(
                RoundedRectangle(cornerRadius: 6, style: .continuous)
                    .strokeBorder(highlighted ? Color.orange.opacity(0.4) : Color.accentColor.opacity(0.35), lineWidth: 0.6)
            )
    }
}

struct GProOptionButton: View {
    let title: String
    let selected: Bool
    let disabled: Bool
    let action: () -> Void
    @State private var isHovered = false

    init(title: String, selected: Bool, disabled: Bool = false, action: @escaping () -> Void) {
        self.title = title
        self.selected = selected
        self.disabled = disabled
        self.action = action
    }

    var body: some View {
        Button(action: action) {
            Text(title)
                .font(.system(size: 13, weight: selected ? .semibold : .regular))
                .foregroundStyle(selected ? Color.white : Color.primary)
                .lineLimit(1)
                .minimumScaleFactor(0.85)
                .frame(maxWidth: .infinity)
                .padding(.vertical, 6.5)
                .padding(.horizontal, 4)
                .background(
                    RoundedRectangle(cornerRadius: GProTheme.controlCornerRadius, style: .continuous)
                        .fill(
                            selected
                                ? Color.accentColor
                                : (isHovered && !disabled ? GProTheme.subtleHoverFill : GProTheme.subtleFill)
                        )
                )
                .overlay(
                    RoundedRectangle(cornerRadius: GProTheme.controlCornerRadius, style: .continuous)
                        .strokeBorder(selected ? Color.clear : GProTheme.subtleBorder, lineWidth: 0.6)
                )
                .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .disabled(disabled)
        .opacity(disabled ? 0.45 : 1.0)
        .onHover { isHovered = $0 }
    }
}

struct GProSmallPillButton: View {
    let title: String
    let icon: String?
    let prominent: Bool
    let destructive: Bool
    let disabled: Bool
    let action: () -> Void
    @State private var isHovered = false

    init(
        _ title: String,
        icon: String? = nil,
        prominent: Bool = false,
        destructive: Bool = false,
        disabled: Bool = false,
        action: @escaping () -> Void
    ) {
        self.title = title
        self.icon = icon
        self.prominent = prominent
        self.destructive = destructive
        self.disabled = disabled
        self.action = action
    }

    var body: some View {
        Button(action: action) {
            HStack(spacing: 4) {
                if let icon {
                    Image(systemName: icon)
                        .font(.system(size: 11, weight: .semibold))
                }
                Text(title)
                    .font(.system(size: 12, weight: .medium))
                    .lineLimit(1)
            }
            .foregroundStyle(
                prominent ? Color.white : (destructive ? Color.red : Color.primary)
            )
            .padding(.horizontal, 9)
            .padding(.vertical, 5)
            .background(
                RoundedRectangle(cornerRadius: GProTheme.pillCornerRadius, style: .continuous)
                    .fill(
                        prominent
                            ? Color.accentColor
                            : (isHovered && !disabled ? GProTheme.subtleHoverFill : GProTheme.subtleFill)
                    )
            )
            .overlay(
                RoundedRectangle(cornerRadius: GProTheme.pillCornerRadius, style: .continuous)
                    .strokeBorder(
                        prominent ? Color.clear : (destructive ? Color.red.opacity(0.35) : GProTheme.subtleBorder),
                        lineWidth: 0.6
                    )
            )
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .disabled(disabled)
        .opacity(disabled ? 0.42 : 1.0)
        .onHover { isHovered = $0 }
    }
}

/// Single-line horizontal slider matching Windows Picture fine-tune & Quick rows:
/// `[Title]  [Slider]  [Value]`
struct GProInlineSliderRow: View {
    let title: String
    @Binding var value: Double
    let range: ClosedRange<Double>
    let display: String
    let labelWidth: CGFloat
    let disabled: Bool

    init(
        title: String,
        value: Binding<Double>,
        range: ClosedRange<Double>,
        display: String,
        labelWidth: CGFloat = 68,
        disabled: Bool = false
    ) {
        self.title = title
        self._value = value
        self.range = range
        self.display = display
        self.labelWidth = labelWidth
        self.disabled = disabled
    }

    var body: some View {
        HStack(spacing: 10) {
            Text(title)
                .font(.system(size: 13))
                .foregroundStyle(.secondary)
                .frame(width: labelWidth, alignment: .leading)
                .lineLimit(1)
            Slider(value: $value, in: range)
                .disabled(disabled)
            Text(display)
                .font(.system(size: 12.5).monospacedDigit())
                .foregroundStyle(.secondary)
                .frame(width: 38, alignment: .trailing)
        }
        .opacity(disabled ? 0.5 : 1.0)
    }
}

/// Native full-width macOS Picker column — never collapses under SwiftUI macOS layout.
struct GProPickerColumn: View {
    let title: String
    @Binding var selection: Int
    let options: [(Int, String)]
    let disabled: Bool

    init(title: String, selection: Binding<Int>, options: [(Int, String)], disabled: Bool = false) {
        self.title = title
        self._selection = selection
        self.options = options
        self.disabled = disabled
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 5) {
            Text(title)
                .font(.system(size: 13, weight: .medium))
                .foregroundStyle(.primary)
                .lineLimit(1)
            Picker("", selection: $selection) {
                ForEach(options, id: \.0) { val, name in
                    Text(name).tag(val)
                }
            }
            .pickerStyle(.menu)
            .labelsHidden()
            .frame(maxWidth: .infinity)
            .disabled(disabled)
        }
        .frame(maxWidth: .infinity, alignment: .leading)
        .opacity(disabled ? 0.5 : 1.0)
    }
}

/// Clean 2-column switch block matching Windows: title on top, switch + 开/关 on bottom.
struct GProSwitchColumn: View {
    let title: String
    @Binding var isOn: Bool
    let disabled: Bool

    init(title: String, isOn: Binding<Bool>, disabled: Bool = false) {
        self.title = title
        self._isOn = isOn
        self.disabled = disabled
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 5) {
            Text(title)
                .font(.system(size: 13, weight: .medium))
                .foregroundStyle(.primary)
                .lineLimit(1)
            HStack(spacing: 8) {
                Toggle("", isOn: $isOn)
                    .labelsHidden()
                    .toggleStyle(.switch)
                    .controlSize(.small)
                    .disabled(disabled)
                Text(isOn ? "开" : "关")
                    .font(.system(size: 13))
                    .foregroundStyle(.secondary)
                Spacer(minLength: 0)
            }
            .frame(height: 22)
        }
        .frame(maxWidth: .infinity, alignment: .leading)
        .opacity(disabled ? 0.5 : 1.0)
    }
}

enum GProPresetIcons {
    /// Maps Windows Segoe Fluent icon hex codes or preset IDs to native macOS SF Symbols.
    static func sfSymbol(for preset: PresetGroup) -> String {
        switch preset.id {
        case "office": return "desktopcomputer"
        case "fps": return "gamecontroller.fill"
        case "cinema": return "film.fill"
        case "night": return "moon.stars.fill"
        default: break
        }
        if let code = preset.icon?.uppercased() {
            switch code {
            case "E7F4", "E977": return "display"
            case "E7FC": return "gamecontroller.fill"
            case "E714", "E8B2": return "film.fill"
            case "E708": return "moon.stars.fill"
            case "E706": return "sun.max.fill"
            case "E790": return "paintpalette.fill"
            default: break
            }
        }
        return "slider.horizontal.3"
    }
}
