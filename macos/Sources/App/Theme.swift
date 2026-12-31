import AppKit
import SwiftUI

enum GProTheme {
    static let cardCornerRadius: CGFloat = 10
    static let controlCornerRadius: CGFloat = 7
    static let pillCornerRadius: CGFloat = 6

    static var cardBackground: Color {
        Color(nsColor: .controlBackgroundColor).opacity(0.62)
    }

    static var cardBorder: Color {
        Color(nsColor: .separatorColor).opacity(0.55)
    }

    static var subtleFill: Color {
        Color.primary.opacity(0.055)
    }

    static var subtleHoverFill: Color {
        Color.primary.opacity(0.095)
    }

    static var activeFill: Color {
        Color.accentColor.opacity(0.18)
    }

    static var activeBorder: Color {
        Color.accentColor.opacity(0.55)
    }
}

struct GProCard<Content: View>: View {
    let padding: CGFloat
    let content: Content

    init(padding: CGFloat = 11, @ViewBuilder content: () -> Content) {
        self.padding = padding
        self.content = content()
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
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
    let icon: String?
    let trailing: Trailing

    init(_ title: String, icon: String? = nil, @ViewBuilder trailing: () -> Trailing) {
        self.title = title
        self.icon = icon
        self.trailing = trailing()
    }

    var body: some View {
        HStack(spacing: 6) {
            if let icon {
                Image(systemName: icon)
                    .font(.system(size: 11, weight: .semibold))
                    .foregroundStyle(.secondary)
            }
            Text(title)
                .font(.system(size: 12, weight: .semibold))
                .foregroundStyle(.primary)
            Spacer(minLength: 4)
            trailing
        }
    }
}

extension GProSectionHeader where Trailing == EmptyView {
    init(_ title: String, icon: String? = nil) {
        self.title = title
        self.icon = icon
        self.trailing = EmptyView()
    }
}

struct GProTabItem: Identifiable {
    let id: Int
    let title: String
    let icon: String?

    init(_ id: Int, title: String, icon: String? = nil) {
        self.id = id
        self.title = title
        self.icon = icon
    }
}

struct GProTabBar: View {
    let items: [GProTabItem]
    @Binding var selection: Int

    var body: some View {
        HStack(spacing: 3) {
            ForEach(items) { item in
                GProTabButton(item: item, selected: selection == item.id) {
                    withAnimation(.easeInOut(duration: 0.14)) {
                        selection = item.id
                    }
                }
            }
        }
        .padding(3)
        .background(
            RoundedRectangle(cornerRadius: 9, style: .continuous)
                .fill(Color.primary.opacity(0.06))
        )
        .overlay(
            RoundedRectangle(cornerRadius: 9, style: .continuous)
                .strokeBorder(GProTheme.cardBorder.opacity(0.7), lineWidth: 0.5)
        )
    }
}

private struct GProTabButton: View {
    let item: GProTabItem
    let selected: Bool
    let action: () -> Void
    @State private var isHovered = false

    var body: some View {
        Button(action: action) {
            HStack(spacing: 4) {
                if let icon = item.icon {
                    Image(systemName: icon)
                        .font(.system(size: 10.5, weight: selected ? .semibold : .medium))
                }
                Text(item.title)
                    .font(.system(size: 11.5, weight: selected ? .semibold : .medium))
                    .lineLimit(1)
            }
            .foregroundStyle(selected ? Color.primary : Color.secondary)
            .frame(maxWidth: .infinity)
            .padding(.vertical, 5.5)
            .padding(.horizontal, 6)
            .background(
                RoundedRectangle(cornerRadius: 6.5, style: .continuous)
                    .fill(
                        selected
                            ? Color(nsColor: .controlBackgroundColor)
                            : (isHovered ? Color.primary.opacity(0.05) : Color.clear)
                    )
                    .shadow(color: selected ? Color.black.opacity(0.10) : Color.clear, radius: 1.5, y: 0.5)
            )
            .overlay(
                RoundedRectangle(cornerRadius: 6.5, style: .continuous)
                    .strokeBorder(selected ? GProTheme.cardBorder : Color.clear, lineWidth: 0.6)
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
            .font(.system(size: 10, weight: .bold, design: .rounded))
            .tracking(0.4)
            .foregroundStyle(highlighted ? Color.orange : Color.secondary)
            .padding(.horizontal, 7)
            .padding(.vertical, 2.5)
            .background(
                Capsule(style: .continuous)
                    .fill(highlighted ? Color.orange.opacity(0.16) : Color.primary.opacity(0.07))
            )
            .overlay(
                Capsule(style: .continuous)
                    .strokeBorder(highlighted ? Color.orange.opacity(0.45) : GProTheme.cardBorder, lineWidth: 0.6)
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
                .font(.system(size: 11.5, weight: selected ? .semibold : .regular))
                .foregroundStyle(selected ? Color.accentColor : Color.primary)
                .lineLimit(1)
                .minimumScaleFactor(0.85)
                .frame(maxWidth: .infinity)
                .padding(.vertical, 6)
                .padding(.horizontal, 4)
                .background(
                    RoundedRectangle(cornerRadius: GProTheme.controlCornerRadius, style: .continuous)
                        .fill(
                            selected
                                ? GProTheme.activeFill
                                : (isHovered && !disabled ? GProTheme.subtleHoverFill : GProTheme.subtleFill)
                        )
                )
                .overlay(
                    RoundedRectangle(cornerRadius: GProTheme.controlCornerRadius, style: .continuous)
                        .strokeBorder(selected ? GProTheme.activeBorder : Color.clear, lineWidth: 1)
                )
                .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .disabled(disabled)
        .opacity(disabled ? 0.5 : 1.0)
        .onHover { isHovered = $0 }
    }
}

struct GProSmallPillButton: View {
    let title: String
    let icon: String?
    let prominent: Bool
    let disabled: Bool
    let action: () -> Void
    @State private var isHovered = false

    init(
        _ title: String,
        icon: String? = nil,
        prominent: Bool = false,
        disabled: Bool = false,
        action: @escaping () -> Void
    ) {
        self.title = title
        self.icon = icon
        self.prominent = prominent
        self.disabled = disabled
        self.action = action
    }

    var body: some View {
        Button(action: action) {
            HStack(spacing: 3.5) {
                if let icon {
                    Image(systemName: icon)
                        .font(.system(size: 10, weight: .semibold))
                }
                Text(title)
                    .font(.system(size: 11, weight: .medium))
                    .lineLimit(1)
            }
            .foregroundStyle(prominent ? Color.accentColor : Color.primary)
            .padding(.horizontal, 7.5)
            .padding(.vertical, 3.5)
            .background(
                RoundedRectangle(cornerRadius: GProTheme.pillCornerRadius, style: .continuous)
                    .fill(
                        prominent
                            ? GProTheme.activeFill
                            : (isHovered && !disabled ? GProTheme.subtleHoverFill : GProTheme.subtleFill)
                    )
            )
            .overlay(
                RoundedRectangle(cornerRadius: GProTheme.pillCornerRadius, style: .continuous)
                    .strokeBorder(prominent ? GProTheme.activeBorder : GProTheme.cardBorder.opacity(0.6), lineWidth: 0.6)
            )
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .disabled(disabled)
        .opacity(disabled ? 0.48 : 1.0)
        .onHover { isHovered = $0 }
    }
}

struct GProSliderRow: View {
    let title: String
    let icon: String
    @Binding var value: Double
    let range: ClosedRange<Double>
    let display: String
    let disabled: Bool
    let iconAction: (() -> Void)?

    init(
        title: String,
        icon: String,
        value: Binding<Double>,
        range: ClosedRange<Double>,
        display: String,
        disabled: Bool = false,
        iconAction: (() -> Void)? = nil
    ) {
        self.title = title
        self.icon = icon
        self._value = value
        self.range = range
        self.display = display
        self.disabled = disabled
        self.iconAction = iconAction
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 3) {
            HStack(spacing: 6) {
                if let iconAction {
                    Button(action: iconAction) {
                        Image(systemName: icon)
                            .font(.system(size: 11.5))
                            .foregroundStyle(.secondary)
                            .frame(width: 16)
                    }
                    .buttonStyle(.plain)
                    .disabled(disabled)
                } else {
                    Image(systemName: icon)
                        .font(.system(size: 11.5))
                        .foregroundStyle(.secondary)
                        .frame(width: 16)
                }
                Text(title)
                    .font(.system(size: 12))
                Spacer()
                Text(display)
                    .font(.system(size: 11, weight: .medium).monospacedDigit())
                    .foregroundStyle(.secondary)
                    .frame(minWidth: 32, alignment: .trailing)
            }
            Slider(value: $value, in: range)
                .controlSize(.small)
                .disabled(disabled)
        }
        .opacity(disabled ? 0.55 : 1.0)
    }
}

struct GProMenuPicker: View {
    let title: String
    @Binding var selection: Int
    let options: [(Int, String)]
    let disabled: Bool
    @State private var isHovered = false

    init(title: String, selection: Binding<Int>, options: [(Int, String)], disabled: Bool = false) {
        self.title = title
        self._selection = selection
        self.options = options
        self.disabled = disabled
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 4) {
            Text(title)
                .font(.system(size: 11, weight: .medium))
                .foregroundStyle(.secondary)
                .lineLimit(1)
            Menu {
                ForEach(options, id: \.0) { val, name in
                    Button {
                        selection = val
                    } label: {
                        if selection == val {
                            Label(name, systemImage: "checkmark")
                        } else {
                            Text(name)
                        }
                    }
                }
            } label: {
                HStack(spacing: 4) {
                    Text(options.first(where: { $0.0 == selection })?.1 ?? "—")
                        .font(.system(size: 11.5, weight: .medium))
                        .foregroundStyle(.primary)
                        .lineLimit(1)
                    Spacer(minLength: 2)
                    Image(systemName: "chevron.up.chevron.down")
                        .font(.system(size: 9, weight: .semibold))
                        .foregroundStyle(.secondary)
                }
                .padding(.horizontal, 8)
                .padding(.vertical, 5.5)
                .frame(maxWidth: .infinity)
                .background(
                    RoundedRectangle(cornerRadius: GProTheme.controlCornerRadius, style: .continuous)
                        .fill(isHovered && !disabled ? GProTheme.subtleHoverFill : GProTheme.subtleFill)
                )
                .overlay(
                    RoundedRectangle(cornerRadius: GProTheme.controlCornerRadius, style: .continuous)
                        .strokeBorder(GProTheme.cardBorder.opacity(0.65), lineWidth: 0.6)
                )
            }
            .menuStyle(.borderlessButton)
            .menuIndicator(.hidden)
            .disabled(disabled)
            .onHover { isHovered = $0 }
        }
        .opacity(disabled ? 0.5 : 1.0)
    }
}

struct GProToggleTile: View {
    let title: String
    @Binding var isOn: Bool
    let disabled: Bool

    init(title: String, isOn: Binding<Bool>, disabled: Bool = false) {
        self.title = title
        self._isOn = isOn
        self.disabled = disabled
    }

    var body: some View {
        HStack(spacing: 6) {
            Text(title)
                .font(.system(size: 11.5, weight: .medium))
                .foregroundStyle(.primary)
                .lineLimit(1)
                .minimumScaleFactor(0.85)
            Spacer(minLength: 4)
            Toggle("", isOn: $isOn)
                .labelsHidden()
                .toggleStyle(.switch)
                .controlSize(.mini)
                .disabled(disabled)
        }
        .padding(.horizontal, 9)
        .padding(.vertical, 7)
        .frame(maxWidth: .infinity, minHeight: 34)
        .background(
            RoundedRectangle(cornerRadius: GProTheme.controlCornerRadius, style: .continuous)
                .fill(isOn && !disabled ? GProTheme.activeFill.opacity(0.65) : GProTheme.subtleFill)
        )
        .overlay(
            RoundedRectangle(cornerRadius: GProTheme.controlCornerRadius, style: .continuous)
                .strokeBorder(isOn && !disabled ? GProTheme.activeBorder.opacity(0.7) : GProTheme.cardBorder.opacity(0.5), lineWidth: 0.6)
        )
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
