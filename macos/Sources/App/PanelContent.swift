import AppKit
import SwiftUI

struct PanelContent: View {
    @ObservedObject var state: AppState
    @State private var selectedTab = 0

    var body: some View {
        VStack(spacing: 10) {
            headerBar

            Picker("", selection: $selectedTab) {
                Text("快捷").tag(0)
                Text("画面").tag(1)
                Text("游戏").tag(2)
                Text("灯效与接口").tag(3)
            }
            .pickerStyle(.segmented)
            .labelsHidden()

            ScrollView {
                VStack(alignment: .leading, spacing: 12) {
                    switch selectedTab {
                    case 0: quickTab
                    case 1: pictureTab
                    case 2: gameTab
                    default: lightAndIoTab
                    }
                }
                .padding(.vertical, 2)
            }
            .frame(height: 360)

            Divider()
            footerBar
        }
        .padding(14)
        .frame(width: 376)
        .onAppear {
            state.pollHostDisplay()
            if state.online { state.refresh(full: true) }
        }
    }

    private var headerSignalSummary: String {
        guard state.online else { return state.statusSummary }
        var parts = [state.statusSummary, SourceItem.name(for: state.monitor.source)]
        if state.displayWidth > 0 && state.displayHeight > 0 {
            let hzPart = state.displayRefreshHz > 0 ? " \(state.displayRefreshHz)Hz" : ""
            parts.append("\(state.displayWidth)×\(state.displayHeight)\(hzPart)")
        }
        if state.monitor.effectiveHdr { parts.append("HDR") }
        return parts.joined(separator: " · ")
    }

    private var headerBar: some View {
        HStack(spacing: 8) {
            Circle()
                .fill(state.online ? Color.green : Color.orange)
                .frame(width: 8, height: 8)
            VStack(alignment: .leading, spacing: 1) {
                Text(state.monitorName)
                    .font(.system(size: 13, weight: .semibold))
                    .lineLimit(1)
                Text(headerSignalSummary)
                    .font(.system(size: 11))
                    .foregroundStyle(.secondary)
                    .lineLimit(1)
            }
            Spacer()
            Button {
                state.refresh(full: true)
            } label: {
                Image(systemName: "arrow.clockwise")
                    .font(.system(size: 12))
            }
            .buttonStyle(.borderless)
            .help("刷新显示器状态")
        }
    }

    // MARK: - Tab 0: Quick

    private var quickTab: some View {
        VStack(alignment: .leading, spacing: 12) {
            VStack(alignment: .leading, spacing: 6) {
                HStack {
                    Text("画质预设").font(.system(size: 12, weight: .semibold))
                    Spacer()
                    Text(state.monitor.effectiveHdr ? "当前 HDR 槽位" : "当前 SDR 槽位")
                        .font(.system(size: 11))
                        .foregroundStyle(.secondary)
                }
                LazyVGrid(columns: [GridItem(.flexible()), GridItem(.flexible())], spacing: 6) {
                    ForEach(state.presets) { preset in
                        Button {
                            state.applyPreset(id: preset.id)
                        } label: {
                            HStack {
                                Text(preset.name)
                                    .font(.system(size: 12, weight: .medium))
                                    .lineLimit(1)
                                Spacer()
                                if state.activePresetId == preset.id {
                                    Image(systemName: "checkmark.circle.fill")
                                        .font(.system(size: 11))
                                }
                            }
                            .padding(.horizontal, 10)
                            .padding(.vertical, 7)
                            .frame(maxWidth: .infinity)
                            .background(
                                RoundedRectangle(cornerRadius: 8, style: .continuous)
                                    .fill(state.activePresetId == preset.id ? Color.accentColor.opacity(0.22) : Color.primary.opacity(0.06))
                            )
                        }
                        .buttonStyle(.plain)
                        .disabled(!state.online)
                    }
                }
            }

            sliderRow(
                title: "背光亮度",
                icon: "sun.max.fill",
                value: Binding(
                    get: { Double(state.monitor.backlight) },
                    set: { state.setBacklight(Int($0.rounded())) }
                ),
                range: 1...100,
                display: "\(state.monitor.backlight)%"
            )

            HStack(spacing: 8) {
                Button {
                    state.toggleMute()
                } label: {
                    Image(systemName: state.monitor.muted || state.monitor.volume == 0 ? "speaker.slash.fill" : "speaker.wave.2.fill")
                        .frame(width: 22)
                }
                .buttonStyle(.borderless)
                .disabled(!state.online)

                Slider(
                    value: Binding(
                        get: { Double(state.monitor.volume) },
                        set: { state.setVolume(Int($0.rounded())) }
                    ),
                    in: 0...100
                )
                .disabled(!state.online)

                Text("\(state.monitor.volume)%")
                    .font(.system(size: 11).monospacedDigit())
                    .frame(width: 34, alignment: .trailing)
            }

            VStack(alignment: .leading, spacing: 6) {
                Text("信号源").font(.system(size: 12, weight: .semibold))
                HStack(spacing: 6) {
                    ForEach(visibleSources) { item in
                        optionButton(title: item.name, selected: state.monitor.source == item.id) {
                            state.switchSource(item.id)
                        }
                    }
                }
            }
        }
    }

    // MARK: - Tab 1: Picture

    private var pictureTab: some View {
        VStack(alignment: .leading, spacing: 10) {
            VStack(alignment: .leading, spacing: 6) {
                Text("画面模式").font(.system(size: 12, weight: .semibold))
                HStack(spacing: 6) {
                    optionButton(title: "标准", selected: state.monitor.pictureMode == 14 || state.monitor.pictureMode == 18) {
                        state.setParam("picture_mode", value: state.monitor.effectiveHdr ? 18 : 14)
                    }
                    optionButton(title: "游戏", selected: MonitorMappings.isGamePictureMode(state.monitor.pictureMode)) {
                        state.setParam("picture_mode", value: state.monitor.effectiveHdr ? 13 : 10)
                    }
                    optionButton(title: "电影", selected: state.monitor.pictureMode == 12 || state.monitor.pictureMode == 15) {
                        state.setParam("picture_mode", value: state.monitor.effectiveHdr ? 15 : 12)
                    }
                }
            }

            VStack(alignment: .leading, spacing: 6) {
                Text("精密控光（分区背光）").font(.system(size: 12, weight: .semibold))
                HStack(spacing: 6) {
                    ForEach([(0, "关"), (1, "低"), (2, "中"), (3, "高")], id: \.0) { val, name in
                        optionButton(title: name, selected: state.monitor.localDimming == val) {
                            state.setParam("local_dimming", value: val)
                        }
                    }
                }
            }

            VStack(alignment: .leading, spacing: 6) {
                Text("色温").font(.system(size: 12, weight: .semibold))
                HStack(spacing: 6) {
                    ForEach([(0, "冷"), (1, "标准"), (2, "暖"), (8, "原色")], id: \.0) { val, name in
                        optionButton(title: name, selected: state.monitor.colorTemp == val) {
                            state.setParam("color_temp", value: val)
                        }
                    }
                }
            }

            VStack(alignment: .leading, spacing: 6) {
                Text("灰阶响应时间").font(.system(size: 12, weight: .semibold))
                HStack(spacing: 6) {
                    ForEach([(1, "普通"), (2, "快速"), (3, "高速")], id: \.0) { val, name in
                        optionButton(title: name, selected: state.monitor.responseTime == val) {
                            state.setParam("response_time", value: val)
                        }
                    }
                }
            }

            if state.monitor.effectiveHdr {
                VStack(alignment: .leading, spacing: 6) {
                    Text("HDR 色调映射").font(.system(size: 12, weight: .semibold))
                    HStack(spacing: 6) {
                        ForEach([(0, "HGIG"), (1, "层次"), (2, "动态"), (3, "明亮")], id: \.0) { val, name in
                            optionButton(title: name, selected: state.monitor.hdrToneMapping == val) {
                                state.setParam("hdr_tone_mapping", value: val)
                            }
                        }
                    }
                }
            }

            sliderRow(
                title: "黑色级别", icon: "circle.lefthalf.filled",
                value: Binding(get: { Double(state.monitor.blackLevel) }, set: { state.setParam("black_level", value: Int($0.rounded())) }),
                range: 0...100, display: "\(state.monitor.blackLevel)"
            )
            sliderRow(
                title: "对比度", icon: "circle.righthalf.filled",
                value: Binding(get: { Double(state.monitor.contrast) }, set: { state.setParam("contrast", value: Int($0.rounded())) }),
                range: 0...100, display: "\(state.monitor.contrast)"
            )
            sliderRow(
                title: "饱和度", icon: "paintpalette",
                value: Binding(get: { Double(state.monitor.saturation) }, set: { state.setParam("saturation", value: Int($0.rounded())) }),
                range: 0...100, display: "\(state.monitor.saturation)"
            )

            Button("恢复当前画面模式默认") {
                state.resetPictureMode()
            }
            .disabled(!state.online || state.mode == .adb)
        }
    }

    // MARK: - Tab 2: Game

    private var gameTab: some View {
        VStack(alignment: .leading, spacing: 10) {
            Toggle("320Hz 竞技双模", isOn: Binding(
                get: { state.monitor.mode320 == 1 },
                set: { state.setParam("mode_320", value: $0 ? 1 : 0) }
            ))
            .disabled(!state.online)

            Toggle("FreeSync Premium Pro", isOn: Binding(
                get: { state.monitor.freesync == 1 },
                set: { state.setParam("freesync", value: $0 ? 1 : 0) }
            ))
            .disabled(!state.online)

            if state.capabilities.hasBlackStretch {
                HStack {
                    Text("暗场增强 Pro").font(.system(size: 12))
                    Spacer()
                    Picker("", selection: Binding(
                        get: { state.monitor.blackStretch },
                        set: { state.setParam("black_stretch", value: $0) }
                    )) {
                        Text("关闭").tag(0)
                        Text("低").tag(1)
                        Text("中").tag(2)
                        Text("高").tag(3)
                    }
                    .labelsHidden()
                    .frame(width: 120)
                    .disabled(!state.online)
                }
            }

            HStack {
                Text("游戏准星").font(.system(size: 12))
                Spacer()
                Picker("", selection: Binding(
                    get: { state.monitor.crosshair },
                    set: { state.setParam("crosshair", value: $0) }
                )) {
                    Text("关").tag(0)
                    Text("样式 1").tag(1)
                    Text("样式 2").tag(2)
                    Text("样式 3").tag(3)
                    Text("样式 4").tag(4)
                    Text("样式 5").tag(5)
                }
                .labelsHidden()
                .frame(width: 120)
                .disabled(!state.online)
            }

            if state.capabilities.fpsBinaryOnly {
                Toggle("FPS 帧率显示", isOn: Binding(
                    get: { state.monitor.fpsCounterLegacy == 1 },
                    set: { state.setParam("fps_counter_legacy", value: $0 ? 1 : 0) }
                ))
                .disabled(!state.online)
            } else {
                HStack {
                    Text("FPS 帧率显示").font(.system(size: 12))
                    Spacer()
                    Picker("", selection: Binding(
                        get: { state.monitor.fpsCounter },
                        set: { state.setParam("fps_counter", value: $0) }
                    )) {
                        Text("关").tag(0)
                        Text("刷新率").tag(1)
                        Text("柱状图").tag(2)
                    }
                    .labelsHidden()
                    .frame(width: 120)
                    .disabled(!state.online)
                }
            }

            if state.capabilities.hasStopwatch {
                Toggle("游戏秒表", isOn: Binding(
                    get: { state.monitor.stopwatch == 1 },
                    set: { state.setParam("stopwatch", value: $0 ? 1 : 0) }
                ))
                .disabled(!state.online)
            }
        }
    }

    // MARK: - Tab 3: Screen Light & Audio/Source

    private static let backLightSwatches: [(Int, Color, String)] = [
        (0,  Color(red: 0x1E/255.0, green: 0x64/255.0, blue: 0xFF/255.0), "深蓝"),
        (1,  Color(red: 0x20/255.0, green: 0x96/255.0, blue: 0xFF/255.0), "天蓝"),
        (2,  Color(red: 0x00/255.0, green: 0xE5/255.0, blue: 0xD0/255.0), "青色"),
        (3,  Color(red: 0x14/255.0, green: 0xE0/255.0, blue: 0x50/255.0), "绿色"),
        (4,  Color(red: 0xFF/255.0, green: 0xF2/255.0, blue: 0x75/255.0), "浅黄"),
        (5,  Color(red: 0xFF/255.0, green: 0xE0/255.0, blue: 0x1B/255.0), "黄色"),
        (6,  Color(red: 0xFF/255.0, green: 0xA5/255.0, blue: 0x1F/255.0), "橙黄"),
        (7,  Color(red: 0xFF/255.0, green: 0x5A/255.0, blue: 0x1F/255.0), "橙红"),
        (8,  Color(red: 0xFF/255.0, green: 0x20/255.0, blue: 0x20/255.0), "红色"),
        (9,  Color(red: 0xFF/255.0, green: 0x2A/255.0, blue: 0x85/255.0), "玫红"),
        (10, Color(red: 0xD9/255.0, green: 0x46/255.0, blue: 0xEF/255.0), "粉紫"),
        (11, Color(red: 0x8B/255.0, green: 0x3D/255.0, blue: 0xFF/255.0), "紫色"),
    ]

    private var lightAndIoTab: some View {
        VStack(alignment: .leading, spacing: 12) {
            if state.capabilities.hasBackRgbLight {
                VStack(alignment: .leading, spacing: 6) {
                    Text("背部氛围灯").font(.system(size: 12, weight: .semibold))
                    HStack(spacing: 6) {
                        ForEach([(0, "关"), (1, "常亮"), (2, "呼吸")], id: \.0) { lm, name in
                            optionButton(title: name, selected: state.monitor.backLightMode == lm) {
                                state.setBackLight(mode: lm, color: state.monitor.backLightColor)
                            }
                        }
                    }
                    HStack(spacing: 6) {
                        ForEach([(3, "七彩梦境"), (4, "七彩跑马灯"), (5, "屏幕同色")], id: \.0) { lm, name in
                            optionButton(title: name, selected: state.monitor.backLightMode == lm) {
                                state.setBackLight(mode: lm, color: state.monitor.backLightColor)
                            }
                        }
                    }
                    if state.monitor.backLightMode == 1 || state.monitor.backLightMode == 2 {
                        Text("预设颜色（12 色）").font(.system(size: 11)).foregroundStyle(.secondary)
                        ForEach(0..<2, id: \.self) { row in
                            HStack(spacing: 6) {
                                ForEach(0..<6, id: \.self) { col in
                                    let item = Self.backLightSwatches[row * 6 + col]
                                    let isSel = state.monitor.backLightColor == item.0
                                    Button {
                                        let targetMode = (state.monitor.backLightMode == 1 || state.monitor.backLightMode == 2)
                                            ? state.monitor.backLightMode : 1
                                        state.setBackLight(mode: targetMode, color: item.0)
                                    } label: {
                                        Circle()
                                            .fill(item.1)
                                            .frame(width: 16, height: 16)
                                            .padding(5)
                                            .frame(maxWidth: .infinity)
                                            .background(isSel ? Color.accentColor.opacity(0.25) : Color.secondary.opacity(0.1))
                                            .overlay(
                                                RoundedRectangle(cornerRadius: 6)
                                                    .stroke(isSel ? Color.accentColor : Color.clear, lineWidth: 1.5)
                                            )
                                            .clipShape(RoundedRectangle(cornerRadius: 6))
                                    }
                                    .buttonStyle(.plain)
                                    .help(item.2)
                                    .disabled(!state.online)
                                }
                            }
                        }
                    }
                }
            } else {
                VStack(alignment: .leading, spacing: 8) {
                    Text("屏幕炫彩灯").font(.system(size: 12, weight: .semibold))
                    HStack(spacing: 6) {
                        ForEach([(0, "照明"), (1, "氛围"), (2, "纯色"), (3, "七彩"), (4, "关")], id: \.0) { lm, name in
                            optionButton(title: name, selected: state.monitor.lightMode == lm) {
                                state.setScreenLight(
                                    mode: lm,
                                    brightness: state.monitor.lightBrightness,
                                    temp: state.monitor.lightTemp,
                                    color: state.monitor.lightColor
                                )
                            }
                        }
                    }
                    if state.monitor.lightMode == 0 || state.monitor.lightMode == 2 {
                        sliderRow(
                            title: "灯效亮度",
                            icon: "lightbulb.fill",
                            value: Binding(
                                get: { Double(state.monitor.lightBrightness + 1) },
                                set: {
                                    state.setScreenLight(
                                        mode: state.monitor.lightMode,
                                        brightness: Int($0.rounded()) - 1,
                                        temp: state.monitor.lightTemp,
                                        color: state.monitor.lightColor
                                    )
                                }
                            ),
                            range: 1...15,
                            display: "\(state.monitor.lightBrightness + 1)"
                        )
                    }
                    if state.monitor.lightMode == 0 {
                        VStack(alignment: .leading, spacing: 4) {
                            Text("照明色温").font(.system(size: 11)).foregroundStyle(.secondary)
                            HStack(spacing: 6) {
                                ForEach([(2, "冷白"), (1, "标准"), (0, "暖光")], id: \.0) { t, name in
                                    optionButton(title: name, selected: state.monitor.lightTemp == t) {
                                        state.setScreenLight(
                                            mode: 0,
                                            brightness: state.monitor.lightBrightness,
                                            temp: t,
                                            color: state.monitor.lightColor
                                        )
                                    }
                                }
                            }
                        }
                    }
                    if state.monitor.lightMode == 2 {
                        VStack(alignment: .leading, spacing: 4) {
                            Text("纯色预设").font(.system(size: 11)).foregroundStyle(.secondary)
                            HStack(spacing: 6) {
                                ForEach([(0, "青"), (1, "橙"), (2, "绿"), (3, "黄"), (4, "红")], id: \.0) { c, name in
                                    optionButton(title: name, selected: state.monitor.lightColor == c) {
                                        state.setScreenLight(
                                            mode: 2,
                                            brightness: state.monitor.lightBrightness,
                                            temp: state.monitor.lightTemp,
                                            color: c
                                        )
                                    }
                                }
                            }
                        }
                    }
                }
            }

            VStack(alignment: .leading, spacing: 6) {
                Text("声音输出").font(.system(size: 12, weight: .semibold))
                HStack(spacing: 6) {
                    ForEach(visibleSoundOutputs, id: \.0) { val, name in
                        optionButton(title: name, selected: state.monitor.soundOutput == val) {
                            state.setParam("sound_output", value: val)
                        }
                    }
                }
            }

            VStack(alignment: .leading, spacing: 6) {
                Text("信号源").font(.system(size: 12, weight: .semibold))
                HStack(spacing: 6) {
                    ForEach(visibleSources) { item in
                        optionButton(title: item.name, selected: state.monitor.source == item.id) {
                            state.switchSource(item.id)
                        }
                    }
                }
            }
        }
    }

    // MARK: - Footer & Helpers

    private var footerBar: some View {
        HStack(spacing: 8) {
            Button("遥控器") {
                FloatingWindows.shared.showRemote(state: state)
            }
            Button("设置与预设...") {
                FloatingWindows.shared.showSettings(state: state)
            }
            Spacer()
            Button("退出") {
                NSApplication.shared.terminate(nil)
            }
            .foregroundStyle(.secondary)
        }
        .buttonStyle(.borderless)
        .font(.system(size: 12))
    }

    private var visibleSources: [SourceItem] {
        SourceItem.all.filter { $0.id != 30 || state.capabilities.hasUsbC }
    }

    private var visibleSoundOutputs: [(Int, String)] {
        var list: [(Int, String)] = [(0, "扬声器")]
        if state.capabilities.hasEarc { list.append((8, "HDMI eARC")) }
        list.append((5, "耳机孔"))
        return list
    }

    private func optionButton(title: String, selected: Bool, action: @escaping () -> Void) -> some View {
        Button(action: action) {
            Text(title)
                .font(.system(size: 11, weight: selected ? .semibold : .regular))
                .frame(maxWidth: .infinity)
                .padding(.vertical, 6)
                .background(
                    RoundedRectangle(cornerRadius: 7, style: .continuous)
                        .fill(selected ? Color.accentColor.opacity(0.24) : Color.primary.opacity(0.06))
                )
        }
        .buttonStyle(.plain)
        .disabled(!state.online)
    }

    private func sliderRow(title: String, icon: String, value: Binding<Double>, range: ClosedRange<Double>, display: String) -> some View {
        VStack(alignment: .leading, spacing: 2) {
            HStack(spacing: 6) {
                Image(systemName: icon).font(.system(size: 11)).foregroundStyle(.secondary)
                Text(title).font(.system(size: 12))
                Spacer()
                Text(display).font(.system(size: 11).monospacedDigit()).foregroundStyle(.secondary)
            }
            Slider(value: value, in: range).disabled(!state.online)
        }
    }
}
