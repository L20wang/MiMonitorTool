import AppKit
import SwiftUI

private struct ContentHeightKey: PreferenceKey {
    static var defaultValue: CGFloat = 300
    static func reduce(value: inout CGFloat, nextValue: () -> CGFloat) {
        value = nextValue()
    }
}

struct PanelContent: View {
    @ObservedObject var state: AppState
    @State private var selectedTab = 0
    @State private var contentHeight: CGFloat = 300
    @State private var showQuickSave = false
    @State private var quickSaveName = ""

    private let tabs: [GProTabItem] = [
        GProTabItem(0, title: "快捷", icon: "bolt.fill"),
        GProTabItem(1, title: "画面", icon: "slider.horizontal.3"),
        GProTabItem(2, title: "游戏", icon: "gamecontroller.fill"),
        GProTabItem(3, title: "灯效·遥控", icon: "lightbulb.fill"),
    ]

    var body: some View {
        VStack(spacing: 10) {
            headerBar

            if state.updateBannerVisible && !state.latestVersion.isEmpty {
                updateBanner
            }

            GProTabBar(items: tabs, selection: $selectedTab)

            ScrollView(.vertical, showsIndicators: true) {
                VStack(alignment: .leading, spacing: 10) {
                    switch selectedTab {
                    case 0: quickTab
                    case 1: pictureTab
                    case 2: gameTab
                    default: lightAndRemoteTab
                    }
                }
                .padding(.vertical, 1)
                .padding(.trailing, 2)
                .background(
                    GeometryReader { proxy in
                        Color.clear.preference(key: ContentHeightKey.self, value: proxy.size.height)
                    }
                )
            }
            .onPreferenceChange(ContentHeightKey.self) { h in
                guard h > 1 else { return }
                let clamped = min(max(h.rounded(), 140), 460)
                if abs(contentHeight - clamped) > 0.5 {
                    contentHeight = clamped
                }
            }
            .frame(height: contentHeight)

            Divider()
                .opacity(0.6)

            footerBar
        }
        .padding(14)
        .frame(width: 400)
        .onAppear {
            state.pollHostDisplay()
            if state.online { state.refresh(full: true) }
        }
    }

    // MARK: - Header & Update Banner

    private var headerSignalSummary: String {
        guard state.online else { return state.statusSummary }
        var parts = [state.statusSummary, SourceItem.name(for: state.monitor.source)]
        if state.displayWidth > 0 && state.displayHeight > 0 {
            let hzPart = state.displayRefreshHz > 0 ? " \(state.displayRefreshHz)Hz" : ""
            parts.append("\(state.displayWidth)×\(state.displayHeight)\(hzPart)")
        }
        return parts.joined(separator: " · ")
    }

    private var headerBar: some View {
        HStack(spacing: 9) {
            ZStack {
                Circle()
                    .fill((state.online ? Color.green : Color.orange).opacity(0.22))
                    .frame(width: 16, height: 16)
                Circle()
                    .fill(state.online ? Color.green : Color.orange)
                    .frame(width: 8, height: 8)
            }

            VStack(alignment: .leading, spacing: 1.5) {
                Text(state.monitorName)
                    .font(.system(size: 13.5, weight: .semibold))
                    .lineLimit(1)
                Text(headerSignalSummary)
                    .font(.system(size: 11))
                    .foregroundStyle(.secondary)
                    .lineLimit(1)
            }

            Spacer(minLength: 6)

            GProStatusPill(
                text: state.monitor.effectiveHdr ? "HDR" : "SDR",
                highlighted: state.monitor.effectiveHdr
            )
            .help(state.monitor.effectiveHdr ? "当前使用 HDR 槽位" : "当前使用 SDR 槽位")
        }
    }

    private var updateBanner: some View {
        HStack(spacing: 8) {
            Image(systemName: "arrow.down.circle.fill")
                .font(.system(size: 13))
                .foregroundStyle(Color.accentColor)
            Text("发现新版本 v\(state.latestVersion)")
                .font(.system(size: 11.5, weight: .medium))
                .lineLimit(1)
            Spacer()
            Button("前往下载") {
                state.openUpdateReleasePage()
            }
            .buttonStyle(.borderedProminent)
            .controlSize(.mini)
            Button("忽略") {
                state.ignoreAvailableUpdate()
            }
            .buttonStyle(.bordered)
            .controlSize(.mini)
        }
        .padding(.horizontal, 10)
        .padding(.vertical, 7)
        .background(
            RoundedRectangle(cornerRadius: 8, style: .continuous)
                .fill(Color.accentColor.opacity(0.12))
        )
        .overlay(
            RoundedRectangle(cornerRadius: 8, style: .continuous)
                .strokeBorder(Color.accentColor.opacity(0.3), lineWidth: 0.6)
        )
    }

    // MARK: - Tab 0: Quick

    private var visibleQuickPresets: [PresetGroup] {
        state.presets.filter { $0.showInQuickPanel != false }
    }

    private var quickTab: some View {
        VStack(alignment: .leading, spacing: 10) {
            GProCard {
                GProSectionHeader("预设组", icon: "sparkles") {
                    HStack(spacing: 4) {
                        if state.canRestoreSnapshot {
                            GProSmallPillButton("还原", icon: "arrow.uturn.backward", disabled: !state.online) {
                                state.restorePrePresetSnapshot()
                            }
                            .help("还原到上次切换预设前的画面状态")
                        }
                        GProSmallPillButton(showQuickSave ? "收起" : "保存当前", icon: showQuickSave ? "xmark" : "plus", disabled: !state.online) {
                            withAnimation(.easeInOut(duration: 0.14)) {
                                showQuickSave.toggle()
                                if !showQuickSave { quickSaveName = "" }
                            }
                        }
                        GProSmallPillButton("管理", icon: "slider.horizontal.3") {
                            FloatingWindows.shared.showSettings(state: state, tab: 1)
                        }
                    }
                }

                if showQuickSave {
                    HStack(spacing: 6) {
                        TextField("输入新预设名称（如 夜间编码）", text: $quickSaveName)
                            .textFieldStyle(.roundedBorder)
                            .controlSize(.small)
                        Button("保存") {
                            let name = quickSaveName.trimmingCharacters(in: .whitespacesAndNewlines)
                            _ = state.captureCurrentAsPreset(name: name)
                            quickSaveName = ""
                            withAnimation(.easeInOut(duration: 0.14)) {
                                showQuickSave = false
                            }
                        }
                        .buttonStyle(.borderedProminent)
                        .controlSize(.small)
                        .disabled(!state.online)
                    }
                    .padding(.top, 2)
                }

                if visibleQuickPresets.isEmpty {
                    HStack {
                        Text("暂无首页预设，可在「管理」中新建或勾选显示。")
                            .font(.system(size: 11))
                            .foregroundStyle(.secondary)
                        Spacer()
                    }
                    .padding(.vertical, 6)
                } else {
                    LazyVGrid(columns: [GridItem(.flexible(), spacing: 7), GridItem(.flexible(), spacing: 7)], spacing: 7) {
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

            GProCard {
                GProSliderRow(
                    title: "背光亮度",
                    icon: "sun.max.fill",
                    value: Binding(
                        get: { Double(state.monitor.backlight) },
                        set: { state.setBacklight(Int($0.rounded())) }
                    ),
                    range: 1...100,
                    display: "\(state.monitor.backlight)%",
                    disabled: !state.online
                )

                Divider().opacity(0.45)

                GProSliderRow(
                    title: "音量",
                    icon: state.monitor.muted || state.monitor.volume == 0 ? "speaker.slash.fill" : "speaker.wave.2.fill",
                    value: Binding(
                        get: { Double(state.monitor.volume) },
                        set: { state.setVolume(Int($0.rounded())) }
                    ),
                    range: 0...100,
                    display: state.monitor.muted ? "静音" : "\(state.monitor.volume)%",
                    disabled: !state.online,
                    iconAction: { state.toggleMute() }
                )
            }
        }
    }

    // MARK: - Tab 1: Picture

    private var pictureTab: some View {
        let companionOnlyDisabled = !state.online || state.mode == .adb
        return VStack(alignment: .leading, spacing: 10) {
            GProCard {
                GProSectionHeader("画面模式", icon: "display")
                HStack(spacing: 6) {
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

                GProSectionHeader("精密控光（分区背光）")
                    .padding(.top, 2)
                HStack(spacing: 6) {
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

                if state.monitor.effectiveHdr {
                    GProSectionHeader("HDR 色调映射")
                        .padding(.top, 2)
                    HStack(spacing: 6) {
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

            GProCard {
                GProSectionHeader("色彩与响应", icon: "paintpalette")
                HStack(spacing: 8) {
                    GProMenuPicker(
                        title: "色温",
                        selection: Binding(
                            get: { state.monitor.colorTemp },
                            set: { state.setParam("color_temp", value: $0) }
                        ),
                        options: [(0, "冷"), (1, "标准"), (2, "暖"), (8, "原色"), (3, "自定义")],
                        disabled: companionOnlyDisabled
                    )
                    GProMenuPicker(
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
                    VStack(alignment: .leading, spacing: 5) {
                        GProSliderRow(
                            title: "红增益 (R)",
                            icon: "r.circle.fill",
                            value: Binding(
                                get: { Double(state.monitor.redGain) },
                                set: { state.setColorGains(r: Int($0.rounded()), g: state.monitor.greenGain, b: state.monitor.blueGain) }
                            ),
                            range: 524...1524,
                            display: "\(state.monitor.redGain)",
                            disabled: companionOnlyDisabled
                        )
                        GProSliderRow(
                            title: "绿增益 (G)",
                            icon: "g.circle.fill",
                            value: Binding(
                                get: { Double(state.monitor.greenGain) },
                                set: { state.setColorGains(r: state.monitor.redGain, g: Int($0.rounded()), b: state.monitor.blueGain) }
                            ),
                            range: 524...1524,
                            display: "\(state.monitor.greenGain)",
                            disabled: companionOnlyDisabled
                        )
                        GProSliderRow(
                            title: "蓝增益 (B)",
                            icon: "b.circle.fill",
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
                    .background(
                        RoundedRectangle(cornerRadius: 8, style: .continuous)
                            .fill(GProTheme.subtleFill)
                    )
                }

                HStack(spacing: 8) {
                    GProMenuPicker(
                        title: "灰阶响应",
                        selection: Binding(
                            get: { state.monitor.responseTime },
                            set: { state.setParam("response_time", value: $0) }
                        ),
                        options: [(1, "普通"), (2, "快速"), (3, "高速")],
                        disabled: companionOnlyDisabled
                    )
                    GProMenuPicker(
                        title: "运动补偿 (MEMC)",
                        selection: Binding(
                            get: { state.monitor.memc },
                            set: { state.setParam("memc", value: $0) }
                        ),
                        options: [(0, "关"), (1, "低"), (2, "中"), (3, "高")],
                        disabled: companionOnlyDisabled
                    )
                }

                HStack(spacing: 8) {
                    GProToggleTile(
                        title: "自动光感",
                        isOn: Binding(
                            get: { state.monitor.lightSensor == 1 },
                            set: { state.setParam("light_sensor", value: $0 ? 1 : 0) }
                        ),
                        disabled: companionOnlyDisabled
                    )
                    if state.capabilities.hasDynamicDefinition {
                        GProToggleTile(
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
            }

            GProCard {
                GProSectionHeader("画面微调", icon: "dial.medium")
                GProSliderRow(
                    title: "黑色级别", icon: "circle.lefthalf.filled",
                    value: Binding(get: { Double(state.monitor.blackLevel) }, set: { state.setParam("black_level", value: Int($0.rounded())) }),
                    range: 0...100, display: "\(state.monitor.blackLevel)", disabled: !state.online
                )
                GProSliderRow(
                    title: "对比度", icon: "circle.righthalf.filled",
                    value: Binding(get: { Double(state.monitor.contrast) }, set: { state.setParam("contrast", value: Int($0.rounded())) }),
                    range: 0...100, display: "\(state.monitor.contrast)", disabled: !state.online
                )
                GProSliderRow(
                    title: "饱和度", icon: "paintpalette",
                    value: Binding(get: { Double(state.monitor.saturation) }, set: { state.setParam("saturation", value: Int($0.rounded())) }),
                    range: 0...100, display: "\(state.monitor.saturation)", disabled: !state.online
                )
                GProSliderRow(
                    title: "色调", icon: "eyedropper",
                    value: Binding(get: { Double(state.monitor.hue) }, set: { state.setParam("hue", value: Int($0.rounded())) }),
                    range: 0...100, display: "\(state.monitor.hue)", disabled: !state.online
                )
                GProSliderRow(
                    title: "锐度", icon: "sparkles",
                    value: Binding(get: { Double(state.monitor.sharpness) }, set: { state.setParam("sharpness", value: Int($0.rounded())) }),
                    range: 0...100, display: "\(state.monitor.sharpness)", disabled: !state.online
                )

                Button {
                    state.resetPictureMode()
                } label: {
                    Label("恢复当前画面模式默认", systemImage: "arrow.counterclockwise")
                        .font(.system(size: 11.5, weight: .medium))
                        .frame(maxWidth: .infinity)
                        .padding(.vertical, 5)
                }
                .buttonStyle(.bordered)
                .controlSize(.small)
                .disabled(companionOnlyDisabled)
                .padding(.top, 2)
            }

            if state.mode == .adb {
                Text("纯 ADB 模式下，灰显项需切换局域网或蓝牙伴侣模式控制")
                    .font(.system(size: 10.5))
                    .foregroundStyle(.secondary)
                    .padding(.horizontal, 2)
            }
        }
    }

    // MARK: - Tab 2: Game

    private var gameTab: some View {
        let companionOnlyDisabled = !state.online || state.mode == .adb
        return VStack(alignment: .leading, spacing: 10) {
            GProCard {
                GProSectionHeader("刷新率与同步", icon: "speedometer")
                HStack(spacing: 8) {
                    GProToggleTile(
                        title: "320Hz 竞技",
                        isOn: Binding(
                            get: { state.monitor.mode320 == 1 },
                            set: { state.setParam("mode_320", value: $0 ? 1 : 0) }
                        ),
                        disabled: companionOnlyDisabled
                    )
                    GProToggleTile(
                        title: "FreeSync Pro",
                        isOn: Binding(
                            get: { state.monitor.freesync == 1 },
                            set: { state.setParam("freesync", value: $0 ? 1 : 0) }
                        ),
                        disabled: companionOnlyDisabled
                    )
                }
            }

            GProCard {
                GProSectionHeader("准星与狙击", icon: "scope")
                HStack(alignment: .bottom, spacing: 8) {
                    GProMenuPicker(
                        title: "游戏准星",
                        selection: Binding(get: { state.monitor.crosshair }, set: { state.setParam("crosshair", value: $0) }),
                        options: [(0, "关"), (1, "准星 1"), (2, "准星 2"), (3, "准星 3"), (4, "准星 4"), (5, "准星 5")],
                        disabled: !state.online
                    )
                    GProToggleTile(
                        title: "动态准星",
                        isOn: Binding(
                            get: { state.monitor.dynamicCrosshair == 1 },
                            set: { state.setParam("dynamic_crosshair", value: $0 ? 1 : 0) }
                        ),
                        disabled: companionOnlyDisabled
                    )
                }

                HStack(alignment: .bottom, spacing: 8) {
                    GProMenuPicker(
                        title: "狙击镜",
                        selection: Binding(get: { state.monitor.sniperScope }, set: { state.setParam("sniper_scope", value: $0) }),
                        options: [(0, "关"), (1, "1.1x"), (3, "1.3x"), (5, "1.5x"), (7, "1.7x"), (10, "2.0x")],
                        disabled: companionOnlyDisabled
                    )
                    GProToggleTile(
                        title: "狙击夜视",
                        isOn: Binding(
                            get: { state.monitor.sniperNight == 1 },
                            set: { state.setParam("sniper_night", value: $0 ? 1 : 0) }
                        ),
                        disabled: companionOnlyDisabled
                    )
                }
            }

            GProCard {
                GProSectionHeader("辅助工具", icon: "wrench.and.screwdriver")
                HStack(alignment: .bottom, spacing: 8) {
                    if state.capabilities.fpsBinaryOnly {
                        GProToggleTile(
                            title: "FPS 帧率显示",
                            isOn: Binding(
                                get: { state.monitor.fpsCounterLegacy == 1 },
                                set: { state.setParam("fps_counter_legacy", value: $0 ? 1 : 0) }
                            ),
                            disabled: !state.online
                        )
                    } else {
                        GProMenuPicker(
                            title: "FPS 计数器",
                            selection: Binding(get: { state.monitor.fpsCounter }, set: { state.setParam("fps_counter", value: $0) }),
                            options: [(0, "关"), (1, "刷新率"), (2, "柱状图")],
                            disabled: !state.online
                        )
                    }

                    if state.capabilities.hasGameTimer {
                        GProMenuPicker(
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
                    HStack(alignment: .bottom, spacing: 8) {
                        if state.capabilities.hasBlackStretch {
                            GProMenuPicker(
                                title: "暗场增强 Pro",
                                selection: Binding(get: { state.monitor.blackStretch }, set: { state.setParam("black_stretch", value: $0) }),
                                options: [(0, "关闭"), (1, "低"), (2, "中"), (3, "高")],
                                disabled: !state.online
                            )
                        } else {
                            Spacer().frame(maxWidth: .infinity)
                        }

                        if state.capabilities.hasStopwatch {
                            GProToggleTile(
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
            }

            if state.mode == .adb {
                Text("纯 ADB 模式下，灰显项需切换局域网或蓝牙伴侣模式控制")
                    .font(.system(size: 10.5))
                    .foregroundStyle(.secondary)
                    .padding(.horizontal, 2)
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
        return VStack(alignment: .leading, spacing: 10) {
            GProCard {
                if state.capabilities.hasBackRgbLight {
                    GProSectionHeader("背部氛围灯", icon: "lightbulb.fill")
                    HStack(spacing: 6) {
                        ForEach([(0, "关"), (1, "常亮"), (2, "呼吸")], id: \.0) { lm, name in
                            GProOptionButton(title: name, selected: state.monitor.backLightMode == lm, disabled: !state.online) {
                                state.setBackLight(mode: lm, color: state.monitor.backLightColor)
                            }
                        }
                    }
                    HStack(spacing: 6) {
                        ForEach([(3, "七彩梦境"), (4, "七彩跑马灯"), (5, "屏幕同色")], id: \.0) { lm, name in
                            GProOptionButton(title: name, selected: state.monitor.backLightMode == lm, disabled: !state.online) {
                                state.setBackLight(mode: lm, color: state.monitor.backLightColor)
                            }
                        }
                    }
                    if state.monitor.backLightMode == 1 || state.monitor.backLightMode == 2 {
                        Text("预设颜色（12 色）")
                            .font(.system(size: 11))
                            .foregroundStyle(.secondary)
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
                                            .background(isSel ? GProTheme.activeFill : GProTheme.subtleFill)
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
                } else {
                    GProSectionHeader("屏幕炫彩灯", icon: "lightbulb.fill")
                    HStack(spacing: 6) {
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
                        GProSliderRow(
                            title: "灯效亮度",
                            icon: "sun.min.fill",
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
                        VStack(alignment: .leading, spacing: 4) {
                            Text("照明色温").font(.system(size: 11)).foregroundStyle(.secondary)
                            HStack(spacing: 6) {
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
                        VStack(alignment: .leading, spacing: 4) {
                            Text("纯色预设").font(.system(size: 11)).foregroundStyle(.secondary)
                            HStack(spacing: 6) {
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
                            .font(.system(size: 10.5))
                            .foregroundStyle(.secondary)
                    }
                }
            }

            GProCard {
                GProSectionHeader("信号源", icon: "cable.connector")
                HStack(spacing: 6) {
                    ForEach(visibleSources) { item in
                        GProOptionButton(title: item.name, selected: state.monitor.source == item.id, disabled: !state.online) {
                            state.switchSource(item.id)
                        }
                    }
                }

                GProSectionHeader("声音输出", icon: "hifispeaker")
                    .padding(.top, 2)
                HStack(spacing: 6) {
                    ForEach(visibleSoundOutputs, id: \.0) { val, name in
                        GProOptionButton(title: name, selected: state.monitor.soundOutput == val, disabled: !state.online) {
                            state.setParam("sound_output", value: val)
                        }
                    }
                }
            }

            RemoteLauncherCard {
                FloatingWindows.shared.showRemote(state: state)
            }
        }
    }

    // MARK: - Footer

    private var footerBar: some View {
        HStack(spacing: 8) {
            Button {
                FloatingWindows.shared.showSettings(state: state, tab: 0)
            } label: {
                Label("设置与预设...", systemImage: "gearshape")
                    .font(.system(size: 11.5, weight: .medium))
            }
            .buttonStyle(.bordered)
            .controlSize(.small)
            .keyboardShortcut(",", modifiers: .command)

            Button {
                state.refresh(full: true)
            } label: {
                Label("刷新", systemImage: "arrow.clockwise")
                    .font(.system(size: 11.5, weight: .medium))
            }
            .buttonStyle(.bordered)
            .controlSize(.small)
            .keyboardShortcut("r", modifiers: .command)
            .help("刷新显示器状态 (⌘R)")

            Spacer()

            Button("退出") {
                NSApplication.shared.terminate(nil)
            }
            .buttonStyle(.borderless)
            .foregroundStyle(.secondary)
            .font(.system(size: 11.5))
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
            HStack(spacing: 7) {
                Image(systemName: GProPresetIcons.sfSymbol(for: preset))
                    .font(.system(size: 12, weight: .semibold))
                    .foregroundStyle(selected ? Color.accentColor : Color.secondary)
                    .frame(width: 16)
                Text(preset.name)
                    .font(.system(size: 12, weight: selected ? .semibold : .medium))
                    .foregroundStyle(selected ? Color.accentColor : Color.primary)
                    .lineLimit(1)
                Spacer(minLength: 2)
                if selected {
                    Image(systemName: "checkmark.circle.fill")
                        .font(.system(size: 11.5))
                        .foregroundStyle(Color.accentColor)
                }
            }
            .padding(.horizontal, 10)
            .padding(.vertical, 8.5)
            .frame(maxWidth: .infinity)
            .background(
                RoundedRectangle(cornerRadius: 8, style: .continuous)
                    .fill(
                        selected
                            ? GProTheme.activeFill
                            : (isHovered && !disabled ? GProTheme.subtleHoverFill : GProTheme.subtleFill)
                    )
            )
            .overlay(
                RoundedRectangle(cornerRadius: 8, style: .continuous)
                    .strokeBorder(selected ? GProTheme.activeBorder : GProTheme.cardBorder.opacity(0.45), lineWidth: selected ? 1 : 0.6)
            )
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .disabled(disabled)
        .opacity(disabled ? 0.5 : 1.0)
        .onHover { isHovered = $0 }
    }
}

private struct RemoteLauncherCard: View {
    let action: () -> Void
    @State private var isHovered = false

    var body: some View {
        Button(action: action) {
            HStack(spacing: 10) {
                ZStack {
                    RoundedRectangle(cornerRadius: 8, style: .continuous)
                        .fill(Color.accentColor.opacity(0.16))
                        .frame(width: 34, height: 34)
                    Image(systemName: "dpad.fill")
                        .font(.system(size: 16, weight: .semibold))
                        .foregroundStyle(Color.accentColor)
                }
                VStack(alignment: .leading, spacing: 2) {
                    Text("打开独立遥控器窗口")
                        .font(.system(size: 12.5, weight: .semibold))
                        .foregroundStyle(.primary)
                    Text("可自由拖动置顶 · 聚焦后支持方向键 / 回车 / Esc")
                        .font(.system(size: 10.5))
                        .foregroundStyle(.secondary)
                        .lineLimit(1)
                }
                Spacer()
                Image(systemName: "arrow.up.right.square")
                    .font(.system(size: 13))
                    .foregroundStyle(.secondary)
            }
            .padding(11)
            .frame(maxWidth: .infinity)
            .background(
                RoundedRectangle(cornerRadius: GProTheme.cardCornerRadius, style: .continuous)
                    .fill(isHovered ? GProTheme.subtleHoverFill : GProTheme.cardBackground)
            )
            .overlay(
                RoundedRectangle(cornerRadius: GProTheme.cardCornerRadius, style: .continuous)
                    .strokeBorder(isHovered ? GProTheme.activeBorder : GProTheme.cardBorder, lineWidth: 0.75)
            )
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .onHover { isHovered = $0 }
    }
}
