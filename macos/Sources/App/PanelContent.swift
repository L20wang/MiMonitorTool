import AppKit
import SwiftUI

struct PanelContent: View {
    @ObservedObject var state: AppState
    @State private var selectedTab = 0
    @State private var showQuickSave = false
    @State private var quickSaveName = ""

    private let tabs: [GProTabItem] = [
        GProTabItem(0, title: "快捷"),
        GProTabItem(1, title: "画面"),
        GProTabItem(2, title: "游戏"),
        GProTabItem(3, title: "灯效·遥控"),
    ]

    var body: some View {
        VStack(alignment: .leading, spacing: 11) {
            headerBar

            if state.updateBannerVisible && !state.latestVersion.isEmpty {
                updateBanner
            }

            GProTabBar(items: tabs, selection: $selectedTab)

            Divider().opacity(0.6)

            Group {
                switch selectedTab {
                case 0:
                    quickTab
                case 1:
                    if state.monitor.effectiveHdr || state.monitor.colorTemp == 3 {
                        ScrollView(.vertical, showsIndicators: true) {
                            pictureTab
                                .padding(.trailing, 4)
                        }
                        .frame(height: 520)
                    } else {
                        pictureTab
                    }
                case 2:
                    gameTab
                default:
                    lightAndRemoteTab
                }
            }

            Divider().opacity(0.6)

            footerBar
        }
        .padding(16)
        .frame(width: 416)
        .fixedSize(horizontal: false, vertical: true)
        .onAppear {
            state.pollHostDisplay()
            if state.online { state.refresh(full: true) }
        }
    }

    // MARK: - Header & Update Banner

    private var headerSummary: String {
        guard state.online else { return state.statusSummary }
        var parts = [state.statusSummary, SourceItem.name(for: state.monitor.source)]
        if state.displayWidth > 0 && state.displayHeight > 0 {
            let hzPart = state.displayRefreshHz > 0 ? " \(state.displayRefreshHz)Hz" : ""
            parts.append("\(state.displayWidth)×\(state.displayHeight)\(hzPart)")
        }
        return parts.joined(separator: " · ")
    }

    private var headerBar: some View {
        HStack(spacing: 8) {
            Circle()
                .fill(state.online ? Color.green : Color.orange)
                .frame(width: 9, height: 9)

            Text(headerSummary)
                .font(.system(size: 13.5, weight: .semibold))
                .lineLimit(1)
                .help(state.monitorName)

            Spacer(minLength: 6)

            GProStatusPill(
                text: state.monitor.effectiveHdr ? "HDR" : "SDR",
                highlighted: state.monitor.effectiveHdr
            )
            .help("\(state.monitorName) · \(state.monitor.effectiveHdr ? "当前 HDR 槽位" : "当前 SDR 槽位")")
        }
    }

    private var updateBanner: some View {
        HStack(spacing: 8) {
            Image(systemName: "arrow.down.circle.fill")
                .font(.system(size: 13))
                .foregroundStyle(Color.accentColor)
            Text("发现新版本 v\(state.latestVersion)")
                .font(.system(size: 12.5, weight: .medium))
                .lineLimit(1)
            Spacer()
            Button("前往下载") {
                state.openUpdateReleasePage()
            }
            .buttonStyle(.borderedProminent)
            .controlSize(.small)
            Button("忽略") {
                state.ignoreAvailableUpdate()
            }
            .buttonStyle(.bordered)
            .controlSize(.small)
        }
        .padding(.horizontal, 10)
        .padding(.vertical, 7)
        .background(
            RoundedRectangle(cornerRadius: 8, style: .continuous)
                .fill(Color.accentColor.opacity(0.12))
        )
    }

    // MARK: - Tab 0: Quick

    private var visibleQuickPresets: [PresetGroup] {
        state.presets.filter { $0.showInQuickPanel != false }
    }

    private var quickTab: some View {
        VStack(alignment: .leading, spacing: 14) {
            VStack(alignment: .leading, spacing: 8) {
                GProSectionHeader("预设组") {
                    HStack(spacing: 5) {
                        GProSmallPillButton("还原", disabled: !state.canRestoreSnapshot || !state.online) {
                            state.restorePrePresetSnapshot()
                        }
                        .help("还原到上次切换预设前的画面状态")

                        GProSmallPillButton(showQuickSave ? "收起" : "+ 保存当前", disabled: !state.online) {
                            withAnimation(.easeInOut(duration: 0.14)) {
                                showQuickSave.toggle()
                                if !showQuickSave { quickSaveName = "" }
                            }
                        }

                        GProSmallPillButton("管理") {
                            FloatingWindows.shared.showSettings(state: state, tab: 1)
                        }
                    }
                }

                if showQuickSave {
                    HStack(spacing: 8) {
                        TextField("输入新预设名称（如 夜间编码）", text: $quickSaveName)
                            .textFieldStyle(.roundedBorder)
                        Button("保存") {
                            let name = quickSaveName.trimmingCharacters(in: .whitespacesAndNewlines)
                            _ = state.captureCurrentAsPreset(name: name)
                            quickSaveName = ""
                            withAnimation(.easeInOut(duration: 0.14)) {
                                showQuickSave = false
                            }
                        }
                        .buttonStyle(.borderedProminent)
                        .disabled(!state.online)
                    }
                }

                if visibleQuickPresets.isEmpty {
                    Text("暂无首页预设，可点击右上角「管理」新建或勾选显示。")
                        .font(.system(size: 12))
                        .foregroundStyle(.secondary)
                        .padding(.vertical, 8)
                } else {
                    LazyVGrid(columns: [GridItem(.flexible(), spacing: 8), GridItem(.flexible(), spacing: 8)], spacing: 8) {
                        ForEach(visibleQuickPresets) { preset in
                            QuickPresetTile(
                                preset: preset,
                                selected: state.activePresetId == preset.id,
                                disabled: !state.online
                            ) {
                                state.applyPreset(id: preset.id)
                            }
                        }
                    }
                }
            }

            VStack(alignment: .leading, spacing: 6) {
                Text("亮度")
                    .font(.system(size: 13, weight: .semibold))
                    .foregroundStyle(.secondary)
                HStack(spacing: 10) {
                    Image(systemName: "sun.max")
                        .font(.system(size: 14))
                        .foregroundStyle(.secondary)
                        .frame(width: 22)
                    Slider(
                        value: Binding(
                            get: { Double(state.monitor.backlight) },
                            set: { state.setBacklight(Int($0.rounded())) }
                        ),
                        in: 1...100
                    )
                    .disabled(!state.online)
                    Text("\(state.monitor.backlight)")
                        .font(.system(size: 13).monospacedDigit())
                        .foregroundStyle(.secondary)
                        .frame(width: 34, alignment: .trailing)
                }
            }

            VStack(alignment: .leading, spacing: 6) {
                Text("音量")
                    .font(.system(size: 13, weight: .semibold))
                    .foregroundStyle(.secondary)
                HStack(spacing: 10) {
                    Button {
                        state.toggleMute()
                    } label: {
                        Image(systemName: state.monitor.muted || state.monitor.volume == 0 ? "speaker.slash" : "speaker.wave.2")
                            .font(.system(size: 14))
                            .foregroundStyle(.secondary)
                            .frame(width: 22)
                    }
                    .buttonStyle(.plain)
                    .disabled(!state.online)
                    .help("点击静音 / 取消静音")

                    Slider(
                        value: Binding(
                            get: { Double(state.monitor.volume) },
                            set: { state.setVolume(Int($0.rounded())) }
                        ),
                        in: 0...100
                    )
                    .disabled(!state.online)
                    Text(state.monitor.muted ? "静音" : "\(state.monitor.volume)")
                        .font(.system(size: 13).monospacedDigit())
                        .foregroundStyle(.secondary)
                        .frame(width: 34, alignment: .trailing)
                }
            }
        }
    }

    // MARK: - Tab 1: Picture

    private var pictureModeTag: String {
        let pm = state.monitor.pictureMode
        let label: String
        if pm == 14 || pm == 18 { label = "标准" }
        else if MonitorMappings.isGamePictureMode(pm) { label = "游戏" }
        else if pm == 9 || pm == 17 { label = "电影" }
        else { label = "模式" }
        return "\(label) (#\(pm))"
    }

    private var pictureTab: some View {
        let companionOnlyDisabled = !state.online || state.mode == .adb
        return VStack(alignment: .leading, spacing: 11) {
            VStack(alignment: .leading, spacing: 6) {
                GProSectionHeader("画面模式") {
                    Text(pictureModeTag)
                        .font(.system(size: 12).monospacedDigit())
                        .foregroundStyle(.secondary)
                }
                HStack(spacing: 7) {
                    GProOptionButton(
                        title: "标准",
                        selected: state.monitor.pictureMode == 14 || state.monitor.pictureMode == 18,
                        disabled: !state.online
                    ) {
                        state.setParam("picture_mode", value: state.monitor.effectiveHdr ? 18 : 14)
                    }
                    GProOptionButton(
                        title: "游戏",
                        selected: MonitorMappings.isGamePictureMode(state.monitor.pictureMode),
                        disabled: !state.online
                    ) {
                        state.setParam("picture_mode", value: state.monitor.effectiveHdr ? 16 : 10)
                    }
                    GProOptionButton(
                        title: "电影",
                        selected: state.monitor.pictureMode == 9 || state.monitor.pictureMode == 17,
                        disabled: !state.online
                    ) {
                        state.setParam("picture_mode", value: state.monitor.effectiveHdr ? 17 : 9)
                    }
                }
            }

            VStack(alignment: .leading, spacing: 6) {
                GProSectionHeader("精密控光")
                HStack(spacing: 7) {
                    ForEach([(0, "关"), (1, "低"), (2, "中"), (3, "高")], id: \.0) { val, name in
                        GProOptionButton(
                            title: name,
                            selected: state.monitor.localDimming == val,
                            disabled: !state.online
                        ) {
                            state.setParam("local_dimming", value: val)
                        }
                    }
                }
            }

            if state.monitor.effectiveHdr {
                VStack(alignment: .leading, spacing: 6) {
                    GProSectionHeader("HDR 色调映射")
                    HStack(spacing: 7) {
                        ForEach([(0, "HGIG"), (1, "层次"), (2, "动态"), (3, "明亮")], id: \.0) { val, name in
                            GProOptionButton(
                                title: name,
                                selected: state.monitor.hdrToneMapping == val,
                                disabled: !state.online
                            ) {
                                state.setParam("hdr_tone_mapping", value: val)
                            }
                        }
                    }
                }
            }

            HStack(spacing: 12) {
                GProPickerColumn(
                    title: "色温",
                    selection: Binding(
                        get: { state.monitor.colorTemp },
                        set: { state.setParam("color_temp", value: $0) }
                    ),
                    options: [(0, "冷"), (1, "标准"), (2, "暖"), (8, "原色"), (3, "自定义")],
                    disabled: companionOnlyDisabled
                )
                GProPickerColumn(
                    title: "色域",
                    selection: Binding(
                        get: { state.monitor.gamut },
                        set: { state.setParam("gamut", value: $0) }
                    ),
                    options: [(0, "自动"), (3, "sRGB"), (6, "DCI-P3"), (4, "AdobeRGB"), (5, "BT2020"), (7, "BT709")],
                    disabled: companionOnlyDisabled
                )
            }

            if state.monitor.colorTemp == 3 {
                VStack(alignment: .leading, spacing: 6) {
                    GProInlineSliderRow(
                        title: "红增益",
                        value: Binding(
                            get: { Double(state.monitor.redGain) },
                            set: { state.setColorGains(r: Int($0.rounded()), g: state.monitor.greenGain, b: state.monitor.blueGain) }
                        ),
                        range: 524...1524,
                        display: "\(state.monitor.redGain)",
                        disabled: companionOnlyDisabled
                    )
                    GProInlineSliderRow(
                        title: "绿增益",
                        value: Binding(
                            get: { Double(state.monitor.greenGain) },
                            set: { state.setColorGains(r: state.monitor.redGain, g: Int($0.rounded()), b: state.monitor.blueGain) }
                        ),
                        range: 524...1524,
                        display: "\(state.monitor.greenGain)",
                        disabled: companionOnlyDisabled
                    )
                    GProInlineSliderRow(
                        title: "蓝增益",
                        value: Binding(
                            get: { Double(state.monitor.blueGain) },
                            set: { state.setColorGains(r: state.monitor.redGain, g: state.monitor.greenGain, b: Int($0.rounded())) }
                        ),
                        range: 524...1524,
                        display: "\(state.monitor.blueGain)",
                        disabled: companionOnlyDisabled
                    )
                }
                .padding(8)
                .background(RoundedRectangle(cornerRadius: 8, style: .continuous).fill(GProTheme.subtleFill))
            }

            HStack(spacing: 12) {
                GProPickerColumn(
                    title: "灰阶响应",
                    selection: Binding(
                        get: { state.monitor.responseTime },
                        set: { state.setParam("response_time", value: $0) }
                    ),
                    options: [(1, "普通"), (2, "快速"), (3, "高速")],
                    disabled: companionOnlyDisabled
                )
                GProPickerColumn(
                    title: "运动补偿",
                    selection: Binding(
                        get: { state.monitor.memc },
                        set: { state.setParam("memc", value: $0) }
                    ),
                    options: [(0, "关"), (1, "低"), (2, "中"), (3, "高")],
                    disabled: companionOnlyDisabled
                )
            }

            HStack(spacing: 12) {
                GProSwitchColumn(
                    title: "自动光感",
                    isOn: Binding(
                        get: { state.monitor.lightSensor == 1 },
                        set: { state.setParam("light_sensor", value: $0 ? 1 : 0) }
                    ),
                    disabled: companionOnlyDisabled
                )
                if state.capabilities.hasDynamicDefinition {
                    GProSwitchColumn(
                        title: "动态清晰度",
                        isOn: Binding(
                            get: { state.monitor.dynamicDefinition == 1 },
                            set: { state.setParam("dynamic_definition", value: $0 ? 1 : 0) }
                        ),
                        disabled: companionOnlyDisabled
                    )
                } else {
                    Spacer().frame(maxWidth: .infinity)
                }
            }

            VStack(alignment: .leading, spacing: 6) {
                GProInlineSliderRow(
                    title: "黑色级别",
                    value: Binding(get: { Double(state.monitor.blackLevel) }, set: { state.setParam("black_level", value: Int($0.rounded())) }),
                    range: 0...100, display: "\(state.monitor.blackLevel)", disabled: !state.online
                )
                GProInlineSliderRow(
                    title: "对比度",
                    value: Binding(get: { Double(state.monitor.contrast) }, set: { state.setParam("contrast", value: Int($0.rounded())) }),
                    range: 0...100, display: "\(state.monitor.contrast)", disabled: !state.online
                )
                GProInlineSliderRow(
                    title: "饱和度",
                    value: Binding(get: { Double(state.monitor.saturation) }, set: { state.setParam("saturation", value: Int($0.rounded())) }),
                    range: 0...100, display: "\(state.monitor.saturation)", disabled: !state.online
                )
                GProInlineSliderRow(
                    title: "色调",
                    value: Binding(get: { Double(state.monitor.hue) }, set: { state.setParam("hue", value: Int($0.rounded())) }),
                    range: 0...100, display: "\(state.monitor.hue)", disabled: !state.online
                )
                GProInlineSliderRow(
                    title: "锐度",
                    value: Binding(get: { Double(state.monitor.sharpness) }, set: { state.setParam("sharpness", value: Int($0.rounded())) }),
                    range: 0...100, display: "\(state.monitor.sharpness)", disabled: !state.online
                )
            }

            Button("恢复当前画面模式默认") {
                state.resetPictureMode()
            }
            .buttonStyle(.bordered)
            .frame(maxWidth: .infinity)
            .disabled(companionOnlyDisabled)

            if state.mode == .adb {
                Text("纯 ADB 模式下，灰显项需切换局域网或蓝牙伴侣模式控制")
                    .font(.system(size: 11.5))
                    .foregroundStyle(.secondary)
            }
        }
    }

    // MARK: - Tab 2: Game

    private var gameTab: some View {
        let companionOnlyDisabled = !state.online || state.mode == .adb
        return VStack(alignment: .leading, spacing: 12) {
            HStack(spacing: 12) {
                GProSwitchColumn(
                    title: "320Hz 竞技模式",
                    isOn: Binding(
                        get: { state.monitor.mode320 == 1 },
                        set: { state.setParam("mode_320", value: $0 ? 1 : 0) }
                    ),
                    disabled: companionOnlyDisabled
                )
                GProSwitchColumn(
                    title: "FreeSync Pro",
                    isOn: Binding(
                        get: { state.monitor.freesync == 1 },
                        set: { state.setParam("freesync", value: $0 ? 1 : 0) }
                    ),
                    disabled: companionOnlyDisabled
                )
            }

            HStack(spacing: 12) {
                GProPickerColumn(
                    title: "游戏准星",
                    selection: Binding(get: { state.monitor.crosshair }, set: { state.setParam("crosshair", value: $0) }),
                    options: [(0, "关"), (1, "准星 1"), (2, "准星 2"), (3, "准星 3"), (4, "准星 4"), (5, "准星 5")],
                    disabled: !state.online
                )
                GProSwitchColumn(
                    title: "动态准星",
                    isOn: Binding(
                        get: { state.monitor.dynamicCrosshair == 1 },
                        set: { state.setParam("dynamic_crosshair", value: $0 ? 1 : 0) }
                    ),
                    disabled: companionOnlyDisabled
                )
            }

            HStack(spacing: 12) {
                GProPickerColumn(
                    title: "狙击镜",
                    selection: Binding(get: { state.monitor.sniperScope }, set: { state.setParam("sniper_scope", value: $0) }),
                    options: [(0, "关"), (1, "1.1x"), (3, "1.3x"), (5, "1.5x"), (7, "1.7x"), (10, "2.0x")],
                    disabled: companionOnlyDisabled
                )
                GProSwitchColumn(
                    title: "狙击夜视",
                    isOn: Binding(
                        get: { state.monitor.sniperNight == 1 },
                        set: { state.setParam("sniper_night", value: $0 ? 1 : 0) }
                    ),
                    disabled: companionOnlyDisabled
                )
            }

            HStack(spacing: 12) {
                if state.capabilities.fpsBinaryOnly {
                    GProSwitchColumn(
                        title: "FPS 帧率显示",
                        isOn: Binding(
                            get: { state.monitor.fpsCounterLegacy == 1 },
                            set: { state.setParam("fps_counter_legacy", value: $0 ? 1 : 0) }
                        ),
                        disabled: !state.online
                    )
                } else {
                    GProPickerColumn(
                        title: "FPS 计数器",
                        selection: Binding(get: { state.monitor.fpsCounter }, set: { state.setParam("fps_counter", value: $0) }),
                        options: [(0, "关"), (1, "刷新率"), (2, "柱状图")],
                        disabled: !state.online
                    )
                }

                if state.capabilities.hasGameTimer {
                    GProPickerColumn(
                        title: "游戏定时器",
                        selection: Binding(get: { state.monitor.gameTimer }, set: { state.setParam("game_timer", value: $0) }),
                        options: [(0, "关"), (60, "1 分钟"), (300, "5 分钟"), (1800, "30 分钟"), (3600, "60 分钟")],
                        disabled: companionOnlyDisabled
                    )
                } else {
                    Spacer().frame(maxWidth: .infinity)
                }
            }

            if state.capabilities.hasBlackStretch || state.capabilities.hasStopwatch {
                HStack(spacing: 12) {
                    if state.capabilities.hasBlackStretch {
                        GProPickerColumn(
                            title: "暗场增强 Pro",
                            selection: Binding(get: { state.monitor.blackStretch }, set: { state.setParam("black_stretch", value: $0) }),
                            options: [(0, "关闭"), (1, "低"), (2, "中"), (3, "高")],
                            disabled: !state.online
                        )
                    } else {
                        Spacer().frame(maxWidth: .infinity)
                    }

                    if state.capabilities.hasStopwatch {
                        GProSwitchColumn(
                            title: "屏幕秒表",
                            isOn: Binding(
                                get: { state.monitor.stopwatch == 1 },
                                set: { state.setParam("stopwatch", value: $0 ? 1 : 0) }
                            ),
                            disabled: companionOnlyDisabled
                        )
                    } else {
                        Spacer().frame(maxWidth: .infinity)
                    }
                }
            }

            if state.mode == .adb {
                Text("纯 ADB 模式下，灰显项需切换局域网或蓝牙伴侣模式控制")
                    .font(.system(size: 11.5))
                    .foregroundStyle(.secondary)
            }
        }
    }

    // MARK: - Tab 3: Light, IO & Remote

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

    private var lightAndRemoteTab: some View {
        let companionOnlyDisabled = !state.online || state.mode == .adb
        return VStack(alignment: .leading, spacing: 12) {
            if state.capabilities.hasBackRgbLight {
                VStack(alignment: .leading, spacing: 7) {
                    GProSectionHeader("背部氛围灯模式")
                    HStack(spacing: 7) {
                        ForEach([(0, "关"), (1, "常亮"), (2, "呼吸")], id: \.0) { lm, name in
                            GProOptionButton(title: name, selected: state.monitor.backLightMode == lm, disabled: !state.online) {
                                state.setBackLight(mode: lm, color: state.monitor.backLightColor)
                            }
                        }
                    }
                    HStack(spacing: 7) {
                        ForEach([(3, "七彩梦境"), (4, "七彩跑马灯"), (5, "屏幕同色")], id: \.0) { lm, name in
                            GProOptionButton(title: name, selected: state.monitor.backLightMode == lm, disabled: !state.online) {
                                state.setBackLight(mode: lm, color: state.monitor.backLightColor)
                            }
                        }
                    }
                    if state.monitor.backLightMode == 1 || state.monitor.backLightMode == 2 {
                        Text("预设颜色（12 色）").font(.system(size: 12)).foregroundStyle(.secondary)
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
                                            .frame(width: 17, height: 17)
                                            .padding(5)
                                            .frame(maxWidth: .infinity)
                                            .background(isSel ? Color.accentColor.opacity(0.22) : GProTheme.subtleFill)
                                            .overlay(
                                                RoundedRectangle(cornerRadius: 6, style: .continuous)
                                                    .strokeBorder(isSel ? Color.accentColor : Color.clear, lineWidth: 1.5)
                                            )
                                            .clipShape(RoundedRectangle(cornerRadius: 6, style: .continuous))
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
                    GProSectionHeader("屏幕炫彩灯模式")
                    HStack(spacing: 7) {
                        ForEach([(0, "照明"), (1, "氛围"), (2, "纯色"), (3, "七彩"), (4, "关")], id: \.0) { lm, name in
                            GProOptionButton(title: name, selected: state.monitor.lightMode == lm, disabled: companionOnlyDisabled) {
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
                        GProInlineSliderRow(
                            title: "灯效亮度",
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
                            display: "\(state.monitor.lightBrightness + 1)",
                            disabled: companionOnlyDisabled
                        )
                    }
                    if state.monitor.lightMode == 0 {
                        VStack(alignment: .leading, spacing: 5) {
                            Text("照明色温").font(.system(size: 12)).foregroundStyle(.secondary)
                            HStack(spacing: 7) {
                                ForEach([(2, "冷白"), (1, "标准"), (0, "暖光")], id: \.0) { t, name in
                                    GProOptionButton(title: name, selected: state.monitor.lightTemp == t, disabled: companionOnlyDisabled) {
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
                        VStack(alignment: .leading, spacing: 5) {
                            Text("纯色预设").font(.system(size: 12)).foregroundStyle(.secondary)
                            HStack(spacing: 7) {
                                ForEach([(0, "青"), (1, "橙"), (2, "绿"), (3, "黄"), (4, "红")], id: \.0) { c, name in
                                    GProOptionButton(title: name, selected: state.monitor.lightColor == c, disabled: companionOnlyDisabled) {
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
                    if state.mode == .adb {
                        Text("屏幕炫彩灯仅支持局域网或蓝牙伴侣模式控制")
                            .font(.system(size: 11.5))
                            .foregroundStyle(.secondary)
                    }
                }
            }

            VStack(alignment: .leading, spacing: 6) {
                GProSectionHeader("信号源")
                HStack(spacing: 7) {
                    ForEach(visibleSources) { item in
                        GProOptionButton(title: item.name, selected: state.monitor.source == item.id, disabled: !state.online) {
                            state.switchSource(item.id)
                        }
                    }
                }
            }

            VStack(alignment: .leading, spacing: 6) {
                GProSectionHeader("声音输出设备")
                HStack(spacing: 7) {
                    ForEach(visibleSoundOutputs, id: \.0) { val, name in
                        GProOptionButton(title: name, selected: state.monitor.soundOutput == val, disabled: !state.online) {
                            state.setParam("sound_output", value: val)
                        }
                    }
                }
            }

            VStack(alignment: .leading, spacing: 6) {
                GProSectionHeader("虚拟遥控器")
                RemoteLauncherButton {
                    FloatingWindows.shared.showRemote(state: state)
                }
                Text("独立窗口可自由拖动置顶；聚焦后支持键盘方向键、回车与 Esc 操作。")
                    .font(.system(size: 11.5))
                    .foregroundStyle(.secondary)
            }
        }
    }

    // MARK: - Footer

    private var footerBar: some View {
        HStack(spacing: 8) {
            Button("设置与预设...") {
                FloatingWindows.shared.showSettings(state: state, tab: 0)
            }
            .buttonStyle(.bordered)
            .keyboardShortcut(",", modifiers: .command)

            Button("刷新") {
                state.refresh(full: true)
            }
            .buttonStyle(.bordered)
            .keyboardShortcut("r", modifiers: .command)
            .help("刷新显示器状态 (⌘R)")

            Spacer()

            Button("退出") {
                NSApplication.shared.terminate(nil)
            }
            .buttonStyle(.bordered)
            .keyboardShortcut("q", modifiers: .command)
        }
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
}

private struct QuickPresetTile: View {
    let preset: PresetGroup
    let selected: Bool
    let disabled: Bool
    let action: () -> Void
    @State private var isHovered = false

    var body: some View {
        Button(action: action) {
            HStack(spacing: 8) {
                Image(systemName: GProPresetIcons.sfSymbol(for: preset))
                    .font(.system(size: 13.5, weight: .semibold))
                    .foregroundStyle(selected ? Color.white : Color.secondary)
                    .frame(width: 18)
                Text(preset.name)
                    .font(.system(size: 13, weight: selected ? .semibold : .medium))
                    .foregroundStyle(selected ? Color.white : Color.primary)
                    .lineLimit(1)
                Spacer(minLength: 2)
            }
            .padding(.horizontal, 12)
            .padding(.vertical, 10)
            .frame(maxWidth: .infinity)
            .background(
                RoundedRectangle(cornerRadius: 8, style: .continuous)
                    .fill(
                        selected
                            ? Color.accentColor
                            : (isHovered && !disabled ? GProTheme.subtleHoverFill : GProTheme.subtleFill)
                    )
            )
            .overlay(
                RoundedRectangle(cornerRadius: 8, style: .continuous)
                    .strokeBorder(selected ? Color.clear : GProTheme.subtleBorder, lineWidth: 0.6)
            )
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .disabled(disabled)
        .opacity(disabled ? 0.48 : 1.0)
        .onHover { isHovered = $0 }
    }
}

private struct RemoteLauncherButton: View {
    let action: () -> Void
    @State private var isHovered = false

    var body: some View {
        Button(action: action) {
            Text("打开独立遥控器窗口（可拖动置顶）")
                .font(.system(size: 13, weight: .semibold))
                .foregroundStyle(.primary)
                .frame(maxWidth: .infinity)
                .padding(.vertical, 9)
                .background(
                    RoundedRectangle(cornerRadius: 8, style: .continuous)
                        .fill(isHovered ? GProTheme.subtleHoverFill : GProTheme.subtleFill)
                )
                .overlay(
                    RoundedRectangle(cornerRadius: 8, style: .continuous)
                        .strokeBorder(GProTheme.subtleBorder, lineWidth: 0.7)
                )
                .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .onHover { isHovered = $0 }
    }
}
