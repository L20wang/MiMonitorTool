import AppKit
import SwiftUI
import UniformTypeIdentifiers

struct SettingsView: View {
    @ObservedObject var state: AppState
    let onClose: () -> Void

    @State private var selectedTab = 0
    @State private var mode: ConnectionMode = Config.connectionMode
    @State private var lanAddress: String = Config.lanAddress ?? ""
    @State private var token: String = Config.bleToken
    @State private var adbAddress: String = Config.adbAddress ?? ""
    @State private var installIp: String = ""
    @State private var tvAdbAddress: String = ""
    @State private var modelOverride: MonitorModel = Config.monitorModelOverride
    @State private var errorMsg: String = ""

    // Preset Manager state
    @State private var selectedPresetId: String = ""
    @State private var editingSlotTab: Int = 0 // 0 = SDR, 1 = HDR
    @State private var showNewPresetRow: Bool = false
    @State private var newPresetName: String = ""
    @State private var showShareImport: Bool = false
    @State private var shareCodeInput: String = ""
    @State private var presetFeedback: String = ""
    @State private var presetFeedbackIsError: Bool = false
    @State private var presetFeedbackIsWarning: Bool = false

    // TV Zone state
    @State private var isDropTargeted: Bool = false
    @State private var pending4kAction: Bool? = nil // true = enable 4K, false = reset 1080p

    private let tabs: [GProTabItem] = [
        GProTabItem(0, title: "连接设置", icon: "wifi"),
        GProTabItem(1, title: "预设组管理", icon: "sparkles"),
        GProTabItem(2, title: "联动与系统", icon: "gearshape"),
        GProTabItem(3, title: "TV 专区", icon: "tv"),
    ]

    var body: some View {
        VStack(spacing: 12) {
            GProTabBar(items: tabs, selection: $selectedTab)

            Group {
                if selectedTab == 1 {
                    presetsTab
                } else {
                    ScrollView(.vertical, showsIndicators: true) {
                        VStack(alignment: .leading, spacing: 12) {
                            switch selectedTab {
                            case 0: connectionTab
                            case 2: systemTab
                            default: tvZoneTab
                            }
                        }
                        .padding(.vertical, 2)
                        .padding(.trailing, 2)
                    }
                }
            }
            .frame(maxWidth: .infinity, maxHeight: .infinity)

            if !errorMsg.isEmpty {
                HStack(spacing: 6) {
                    Image(systemName: "exclamationmark.triangle.fill")
                        .font(.system(size: 11))
                    Text(errorMsg)
                        .font(.system(size: 11.5))
                }
                .foregroundStyle(.red)
                .frame(maxWidth: .infinity, alignment: .leading)
            }

            Divider().opacity(0.6)

            HStack {
                Text("GProControl v\(state.currentVersion)")
                    .font(.system(size: 11))
                    .foregroundStyle(.secondary)
                Spacer()
                Button("关闭") { onClose() }
                    .keyboardShortcut("w", modifiers: .command)
                if selectedTab == 0 {
                    Button("保存并重连") { saveConnection() }
                        .buttonStyle(.borderedProminent)
                        .keyboardShortcut(.defaultAction)
                }
            }
        }
        .padding(16)
        .frame(width: 620, height: 590)
        .onAppear { syncFromConfig() }
        .onChange(of: state.settingsOpenNonce) { _ in syncFromConfig() }
    }

    private func syncFromConfig() {
        selectedTab = state.settingsInitialTab
        mode = Config.connectionMode
        lanAddress = Config.lanAddress ?? ""
        token = Config.bleToken
        adbAddress = Config.adbAddress ?? ""
        modelOverride = Config.monitorModelOverride
        let seed = !adbAddress.isEmpty ? adbAddress : lanAddress
        let hostOnly = String(seed.split(separator: ":").first ?? "")
        installIp = hostOnly
        if tvAdbAddress.isEmpty {
            tvAdbAddress = !adbAddress.isEmpty ? adbAddress : hostOnly
        }
        if selectedPresetId.isEmpty || !state.presets.contains(where: { $0.id == selectedPresetId }) {
            selectedPresetId = state.presets.first(where: { $0.id == state.activePresetId })?.id ?? state.presets.first?.id ?? ""
        }
        presetFeedback = ""
        presetFeedbackIsError = false
        presetFeedbackIsWarning = false
        showShareImport = false
        showNewPresetRow = false
        pending4kAction = nil
    }

    // MARK: - Tab 0: Connection

    private var connectionTab: some View {
        VStack(alignment: .leading, spacing: 12) {
            GProCard {
                GProSectionHeader("显示器型号", icon: "display")
                Picker("显示器型号", selection: $modelOverride) {
                    ForEach(MonitorModel.allCases) { m in
                        Text(m.pickerLabel).tag(m)
                    }
                }
                .labelsHidden()
                .onChange(of: modelOverride) { newValue in
                    Config.monitorModelOverride = newValue
                    state.reloadSettings()
                }
                Text("当前自动识别：\(state.detectedModelDetail)")
                    .font(.system(size: 11))
                    .foregroundStyle(.secondary)
            }

            GProCard {
                GProSectionHeader("连接方式与地址", icon: "network")
                Picker("连接方式", selection: $mode) {
                    ForEach(ConnectionMode.allCases) { m in
                        Text(m.label).tag(m)
                    }
                }
                .pickerStyle(.segmented)
                .labelsHidden()

                if mode == .lan {
                    VStack(alignment: .leading, spacing: 6) {
                        Text("显示器局域网地址").font(.system(size: 11.5, weight: .medium)).foregroundStyle(.secondary)
                        HStack(spacing: 8) {
                            TextField("IP 地址或 IP:端口（如 192.168.1.100）", text: $lanAddress)
                                .textFieldStyle(.roundedBorder)
                            Button(state.scanningLan ? "搜索中..." : "自动发现") {
                                state.discoverLanDevices()
                            }
                            .disabled(state.scanningLan)
                        }
                        if !state.discoveredLan.isEmpty {
                            HStack(spacing: 6) {
                                ForEach(state.discoveredLan) { dev in
                                    GProSmallPillButton("\(dev.model) (\(dev.endpoint))", icon: "checkmark.circle") {
                                        lanAddress = dev.endpoint
                                        installIp = dev.ip
                                        tvAdbAddress = dev.ip
                                    }
                                }
                            }
                        }
                    }
                }

                if mode == .lan || mode == .bluetooth {
                    VStack(alignment: .leading, spacing: 5) {
                        Text("伴侣 App 配对 Token").font(.system(size: 11.5, weight: .medium)).foregroundStyle(.secondary)
                        SecureField("在显示器伴侣 App 首页查看，或由下方一键安装自动同步", text: $token)
                            .textFieldStyle(.roundedBorder)
                    }
                }

                if mode == .adb {
                    VStack(alignment: .leading, spacing: 6) {
                        Text("显示器无线 ADB 地址").font(.system(size: 11.5, weight: .medium)).foregroundStyle(.secondary)
                        HStack(spacing: 8) {
                            TextField("如 192.168.1.100:5555", text: $adbAddress)
                                .textFieldStyle(.roundedBorder)
                            Button(state.scanningAdb ? "扫描中..." : "扫描局域网") {
                                state.scanAdbDevices { first in
                                    if let first, adbAddress.trimmingCharacters(in: .whitespaces).isEmpty {
                                        adbAddress = first
                                    }
                                }
                            }
                            .disabled(state.scanningAdb)
                        }
                        if !state.discoveredAdb.isEmpty {
                            HStack(spacing: 6) {
                                ForEach(state.discoveredAdb, id: \.self) { addr in
                                    GProSmallPillButton(addr, icon: "display") {
                                        adbAddress = addr
                                    }
                                }
                            }
                        }
                    }
                }
            }

            if mode == .lan || mode == .bluetooth {
                GProCard {
                    GProSectionHeader("首次使用 / 升级：通过 ADB 一键安装显示器伴侣 App", icon: "square.and.arrow.down")
                    Text("已内置官方 ADB。在显示器「设置 → 关于 → 连续点击产品型号」开启开发者模式并打开「网络 ADB 调试」后，扫描或填入 IP 一键安装并自动配对。")
                        .font(.system(size: 11))
                        .foregroundStyle(.secondary)
                    HStack(spacing: 8) {
                        TextField("显示器 IP（如 192.168.1.100）", text: $installIp)
                            .textFieldStyle(.roundedBorder)
                        Button(state.scanningAdb ? "扫描中..." : "扫描 ADB") {
                            state.scanAdbDevices { first in
                                if let first, installIp.trimmingCharacters(in: .whitespaces).isEmpty {
                                    installIp = String(first.split(separator: ":").first ?? "")
                                }
                            }
                        }
                        .disabled(state.scanningAdb || state.installingCompanion)
                        Button(state.installingCompanion ? "安装中..." : "一键安装 App") {
                            state.installCompanionApp(adbAddress: installIp)
                        }
                        .buttonStyle(.borderedProminent)
                        .disabled(state.installingCompanion || installIp.trimmingCharacters(in: .whitespaces).isEmpty)
                    }
                    if !state.discoveredAdb.isEmpty {
                        HStack(spacing: 6) {
                            ForEach(state.discoveredAdb, id: \.self) { addr in
                                let ipOnly = String(addr.split(separator: ":").first ?? "")
                                GProSmallPillButton("选择 \(addr)", icon: "display") {
                                    installIp = ipOnly
                                    tvAdbAddress = addr
                                }
                            }
                        }
                    }
                    if !state.installStatus.isEmpty {
                        Text(state.installStatus)
                            .font(.system(size: 11))
                            .foregroundStyle(.secondary)
                    }
                }
            }
        }
    }

    // MARK: - Tab 1: Preset Manager

    private var selectedPreset: PresetGroup? {
        state.presets.first(where: { $0.id == selectedPresetId })
    }

    private var selectedPresetIndex: Int? {
        state.presets.firstIndex(where: { $0.id == selectedPresetId })
    }

    private var presetsTab: some View {
        VStack(alignment: .leading, spacing: 9) {
            if state.effectiveModel == .auto {
                HStack(spacing: 8) {
                    Image(systemName: "info.circle.fill")
                        .foregroundStyle(Color.accentColor)
                    Text("暂未自动识别到显示器型号，建议先连接显示器或在「连接设置」中手动指定型号。")
                        .font(.system(size: 11))
                        .foregroundStyle(.secondary)
                    Spacer()
                    Button("前往连接设置") { selectedTab = 0 }
                        .controlSize(.small)
                }
                .padding(8)
                .background(RoundedRectangle(cornerRadius: 8, style: .continuous).fill(Color.accentColor.opacity(0.08)))
            }

            // 2-row Windows-aligned Toolbar
            GProCard(padding: 9) {
                HStack(spacing: 6) {
                    GProSmallPillButton(showNewPresetRow ? "取消新建" : "快照新建", icon: "plus", prominent: true, disabled: !state.online) {
                        withAnimation(.easeInOut(duration: 0.14)) { showNewPresetRow.toggle() }
                    }
                    GProSmallPillButton("覆盖当前槽位", icon: "camera.metering.center.weighted", disabled: !state.online || selectedPreset == nil) {
                        if let p = selectedPreset, state.overwritePresetSlot(id: p.id) {
                            let slotName = state.monitor.effectiveHdr ? "HDR" : "SDR"
                            showPresetFeedback("已用当前显示器状态覆盖「\(p.name)」的 \(slotName) 槽位。")
                        }
                    }
                    GProSmallPillButton("应用", icon: "play.fill", disabled: !state.online || selectedPreset == nil) {
                        if let p = selectedPreset { state.applyPreset(id: p.id) }
                    }
                    GProSmallPillButton("克隆", icon: "doc.on.doc", disabled: selectedPreset == nil) {
                        if let p = selectedPreset, let copy = state.clonePreset(id: p.id) {
                            selectedPresetId = copy.id
                            showPresetFeedback("已克隆为「\(copy.name)」。")
                        }
                    }
                    GProSmallPillButton("上移", icon: "arrow.up", disabled: (selectedPresetIndex ?? 0) <= 0) {
                        if let p = selectedPreset { state.movePreset(id: p.id, offset: -1) }
                    }
                    GProSmallPillButton("下移", icon: "arrow.down", disabled: selectedPresetIndex == nil || (selectedPresetIndex ?? 0) >= state.presets.count - 1) {
                        if let p = selectedPreset { state.movePreset(id: p.id, offset: 1) }
                    }
                    Spacer(minLength: 2)
                    GProSmallPillButton("删除", icon: "trash", disabled: selectedPreset == nil) {
                        if let p = selectedPreset {
                            let idx = selectedPresetIndex ?? 0
                            state.deletePreset(id: p.id)
                            if state.presets.isEmpty {
                                selectedPresetId = ""
                            } else {
                                let nextIdx = min(idx, state.presets.count - 1)
                                selectedPresetId = state.presets[nextIdx].id
                            }
                            showPresetFeedback("已删除预设「\(p.name)」。")
                        }
                    }
                }

                HStack(spacing: 6) {
                    GProSmallPillButton("复制分享码", icon: "square.and.arrow.up", disabled: selectedPreset == nil) {
                        if let p = selectedPreset { copyShareCode(for: p) }
                    }
                    GProSmallPillButton("导入分享码", icon: "square.and.arrow.down") {
                        showShareImport.toggle()
                        if showShareImport && shareCodeInput.isEmpty,
                           let clip = NSPasteboard.general.string(forType: .string),
                           clip.range(of: "GPROU:", options: .caseInsensitive) != nil {
                            shareCodeInput = clip
                        }
                    }
                    GProSmallPillButton("导出文件", icon: "doc.badge.arrow.up", disabled: state.presets.isEmpty) {
                        exportPresetsFile()
                    }
                    GProSmallPillButton("导入文件", icon: "folder") {
                        importPresetsFile()
                    }
                    Spacer()
                }

                if showNewPresetRow {
                    HStack(spacing: 8) {
                        TextField("输入新预设名称（留空自动命名）", text: $newPresetName)
                            .textFieldStyle(.roundedBorder)
                            .controlSize(.small)
                        Button("保存快照") {
                            let created = state.captureCurrentAsPreset(name: newPresetName.trimmingCharacters(in: .whitespacesAndNewlines))
                            selectedPresetId = created.id
                            newPresetName = ""
                            showNewPresetRow = false
                            showPresetFeedback("已新建预设「\(created.name)」。")
                        }
                        .buttonStyle(.borderedProminent)
                        .controlSize(.small)
                        .disabled(!state.online)
                    }
                    .padding(.top, 2)
                }

                if showShareImport {
                    VStack(alignment: .leading, spacing: 6) {
                        Text("粘贴预设分享码（支持整段评论，也支持一次粘贴多条 GPROU:... 批量导入）")
                            .font(.system(size: 11))
                            .foregroundStyle(.secondary)
                        TextEditor(text: $shareCodeInput)
                            .font(.system(size: 11, design: .monospaced))
                            .frame(height: 54)
                            .overlay(RoundedRectangle(cornerRadius: 6).stroke(Color.primary.opacity(0.15)))
                        HStack(spacing: 8) {
                            Button("确认导入") { importShareCode() }
                                .buttonStyle(.borderedProminent)
                                .controlSize(.small)
                            Button("从剪贴板粘贴") {
                                if let clip = NSPasteboard.general.string(forType: .string), !clip.isEmpty {
                                    shareCodeInput = clip
                                } else {
                                    showPresetFeedback("剪贴板中没有文本内容。", isWarning: true)
                                }
                            }
                            .controlSize(.small)
                            Button("取消") {
                                shareCodeInput = ""
                                showShareImport = false
                            }
                            .controlSize(.small)
                            Spacer()
                        }
                    }
                    .padding(.top, 4)
                }
            }

            if !presetFeedback.isEmpty {
                Text(presetFeedback)
                    .font(.system(size: 11))
                    .foregroundStyle(presetFeedbackIsError ? .red : (presetFeedbackIsWarning ? .orange : .green))
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .padding(.horizontal, 9)
                    .padding(.vertical, 6)
                    .background(
                        RoundedRectangle(cornerRadius: 7, style: .continuous)
                            .fill((presetFeedbackIsError ? Color.red : (presetFeedbackIsWarning ? Color.orange : Color.green)).opacity(0.10))
                    )
            }

            // Master-Detail Split: Left List + Right Editor
            HStack(alignment: .top, spacing: 10) {
                GProCard(padding: 6) {
                    if state.presets.isEmpty {
                        VStack(spacing: 6) {
                            Text("暂无预设")
                                .font(.system(size: 12, weight: .medium))
                                .foregroundStyle(.secondary)
                            Text("点击上方「快照新建」或「导入分享码」添加。")
                                .font(.system(size: 10.5))
                                .foregroundStyle(.secondary)
                                .multilineTextAlignment(.center)
                        }
                        .frame(maxWidth: .infinity, maxHeight: .infinity)
                        .padding(10)
                    } else {
                        ScrollView(.vertical, showsIndicators: true) {
                            VStack(spacing: 4) {
                                ForEach(state.presets) { preset in
                                    PresetListRow(
                                        preset: preset,
                                        selected: selectedPresetId == preset.id,
                                        isActive: state.activePresetId == preset.id
                                    ) {
                                        selectedPresetId = preset.id
                                    }
                                }
                            }
                        }
                    }
                }
                .frame(width: 176)
                .frame(maxHeight: .infinity)

                GProCard(padding: 11) {
                    if let preset = selectedPreset {
                        ScrollView(.vertical, showsIndicators: true) {
                            presetDetailEditor(preset)
                                .padding(.trailing, 2)
                        }
                    } else {
                        VStack {
                            Spacer()
                            Text("请在左侧选择一条预设进行编辑")
                                .font(.system(size: 12))
                                .foregroundStyle(.secondary)
                            Spacer()
                        }
                        .frame(maxWidth: .infinity, maxHeight: .infinity)
                    }
                }
                .frame(maxWidth: .infinity, maxHeight: .infinity)
            }
            .frame(maxHeight: .infinity)
        }
    }

    private func presetDetailEditor(_ preset: PresetGroup) -> some View {
        let isHdrSlot = editingSlotTab == 1
        let slotMap = isHdrSlot ? preset.hdr : preset.sdr
        return VStack(alignment: .leading, spacing: 10) {
            HStack(spacing: 8) {
                Text("名称").font(.system(size: 11.5, weight: .medium)).foregroundStyle(.secondary)
                TextField("预设名称", text: Binding(
                    get: { preset.name },
                    set: { newName in
                        var copy = preset
                        copy.name = newName
                        state.updatePreset(copy)
                    }
                ))
                .textFieldStyle(.roundedBorder)
                .controlSize(.small)
            }

            Toggle("在菜单栏首页「快捷」面板显示", isOn: Binding(
                get: { preset.showInQuickPanel != false },
                set: { show in
                    var copy = preset
                    copy.showInQuickPanel = show
                    state.updatePreset(copy)
                }
            ))
            .font(.system(size: 11.5))
            .toggleStyle(.checkbox)

            VStack(alignment: .leading, spacing: 5) {
                Text("应用时覆盖的参数分组").font(.system(size: 11, weight: .semibold)).foregroundStyle(.secondary)
                LazyVGrid(columns: [GridItem(.flexible()), GridItem(.flexible()), GridItem(.flexible())], alignment: .leading, spacing: 4) {
                    Toggle("画面参数", isOn: presetOptionBinding(id: preset.id, keyPath: \.picture, fallback: true))
                    Toggle("320Hz/同步", isOn: presetOptionBinding(id: preset.id, keyPath: \.displaySync, fallback: false))
                    Toggle("游戏工具", isOn: presetOptionBinding(id: preset.id, keyPath: \.gameTools, fallback: false))
                    Toggle("屏幕灯", isOn: presetOptionBinding(id: preset.id, keyPath: \.screenLight, fallback: false))
                    Toggle("音频设置", isOn: presetOptionBinding(id: preset.id, keyPath: \.audio, fallback: false))
                    Toggle("信号源", isOn: presetOptionBinding(id: preset.id, keyPath: \.inputSource, fallback: false))
                }
                .font(.system(size: 11))
                .toggleStyle(.checkbox)
            }

            Divider().opacity(0.5)

            GProTabBar(
                items: [
                    GProTabItem(0, title: "SDR 画面槽位"),
                    GProTabItem(1, title: "HDR 画面槽位"),
                ],
                selection: $editingSlotTab
            )

            // Slot Parameters Editor
            VStack(alignment: .leading, spacing: 8) {
                HStack(spacing: 8) {
                    GProMenuPicker(
                        title: "画面模式",
                        selection: slotBinding(preset: preset, isHdr: isHdrSlot, key: "picture_mode", defaultValue: isHdrSlot ? 18 : 14),
                        options: isHdrSlot
                            ? [(18, "标准 (HDR)"), (16, "游戏 (HDR)"), (17, "电影 (HDR)")]
                            : [(14, "标准"), (10, "游戏"), (9, "电影")]
                    )
                    GProMenuPicker(
                        title: "精密控光",
                        selection: slotBinding(preset: preset, isHdr: isHdrSlot, key: "local_dimming", defaultValue: isHdrSlot ? 3 : 2),
                        options: [(0, "关"), (1, "低"), (2, "中"), (3, "高")]
                    )
                }

                HStack(spacing: 8) {
                    GProMenuPicker(
                        title: "色温",
                        selection: slotBinding(preset: preset, isHdr: isHdrSlot, key: "color_temp", defaultValue: 1),
                        options: [(0, "冷"), (1, "标准"), (2, "暖"), (8, "原色"), (3, "自定义")]
                    )
                    GProMenuPicker(
                        title: "色域",
                        selection: slotBinding(preset: preset, isHdr: isHdrSlot, key: "gamut", defaultValue: 0),
                        options: [(0, "自动"), (3, "sRGB"), (6, "DCI-P3"), (4, "AdobeRGB"), (5, "BT2020"), (7, "BT709")]
                    )
                }

                HStack(spacing: 8) {
                    GProMenuPicker(
                        title: "灰阶响应",
                        selection: slotBinding(preset: preset, isHdr: isHdrSlot, key: "response_time", defaultValue: 2),
                        options: [(1, "普通"), (2, "快速"), (3, "高速")]
                    )
                    GProMenuPicker(
                        title: "运动补偿",
                        selection: slotBinding(preset: preset, isHdr: isHdrSlot, key: "memc", defaultValue: 0),
                        options: [(0, "关"), (1, "低"), (2, "中"), (3, "高")]
                    )
                }

                if isHdrSlot {
                    GProMenuPicker(
                        title: "HDR 色调映射",
                        selection: slotBinding(preset: preset, isHdr: true, key: "hdr_tone_mapping", defaultValue: 0),
                        options: [(0, "HGIG"), (1, "层次"), (2, "动态"), (3, "明亮")]
                    )
                }

                GProSliderRow(
                    title: "背光亮度", icon: "sun.max.fill",
                    value: slotDoubleBinding(preset: preset, isHdr: isHdrSlot, key: "backlight", defaultValue: isHdrSlot ? 100 : 50),
                    range: 1...100, display: "\(slotMap["backlight"] ?? (isHdrSlot ? 100 : 50))%"
                )
                GProSliderRow(
                    title: "黑色级别", icon: "circle.lefthalf.filled",
                    value: slotDoubleBinding(preset: preset, isHdr: isHdrSlot, key: "black_level", defaultValue: 50),
                    range: 0...100, display: "\(slotMap["black_level"] ?? 50)"
                )
                GProSliderRow(
                    title: "对比度", icon: "circle.righthalf.filled",
                    value: slotDoubleBinding(preset: preset, isHdr: isHdrSlot, key: "contrast", defaultValue: 50),
                    range: 0...100, display: "\(slotMap["contrast"] ?? 50)"
                )
                GProSliderRow(
                    title: "饱和度", icon: "paintpalette",
                    value: slotDoubleBinding(preset: preset, isHdr: isHdrSlot, key: "saturation", defaultValue: 50),
                    range: 0...100, display: "\(slotMap["saturation"] ?? 50)"
                )
                GProSliderRow(
                    title: "锐度", icon: "sparkles",
                    value: slotDoubleBinding(preset: preset, isHdr: isHdrSlot, key: "sharpness", defaultValue: 0),
                    range: 0...100, display: "\(slotMap["sharpness"] ?? 0)"
                )
            }
            .disabled(!preset.options.picture)
            .opacity(preset.options.picture ? 1.0 : 0.45)
        }
    }

    private func slotBinding(preset: PresetGroup, isHdr: Bool, key: String, defaultValue: Int) -> Binding<Int> {
        Binding(
            get: { (isHdr ? preset.hdr[key] : preset.sdr[key]) ?? defaultValue },
            set: { newVal in
                var copy = preset
                if isHdr {
                    copy.hdr[key] = newVal
                    copy.hdrPopulated = true
                } else {
                    copy.sdr[key] = newVal
                    copy.sdrPopulated = true
                }
                state.updatePreset(copy)
            }
        )
    }

    private func slotDoubleBinding(preset: PresetGroup, isHdr: Bool, key: String, defaultValue: Int) -> Binding<Double> {
        Binding(
            get: { Double((isHdr ? preset.hdr[key] : preset.sdr[key]) ?? defaultValue) },
            set: { newVal in
                var copy = preset
                let intVal = Int(newVal.rounded())
                if isHdr {
                    copy.hdr[key] = intVal
                    copy.hdrPopulated = true
                } else {
                    copy.sdr[key] = intVal
                    copy.sdrPopulated = true
                }
                state.updatePreset(copy)
            }
        )
    }

    // MARK: - Tab 2: Linkage & System

    private var systemTab: some View {
        VStack(alignment: .leading, spacing: 12) {
            GProCard {
                GProSectionHeader("显示与按键联动", icon: "link")
                Toggle("macOS 外接屏切换 SDR / HDR 时自动应用当前预设对应槽位", isOn: Binding(
                    get: { Config.hdrAutoFollowPreset },
                    set: { Config.hdrAutoFollowPreset = $0; state.objectWillChange.send() }
                ))
                .font(.system(size: 12))

                Divider().opacity(0.45)

                VStack(alignment: .leading, spacing: 5) {
                    Text("键盘音量键控制模式").font(.system(size: 12, weight: .medium))
                    Picker("键盘音量键控制模式", selection: Binding(
                        get: { Config.volumeKeyMode },
                        set: { mode in
                            if !state.setVolumeKeyMode(mode) && mode != .off {
                                errorMsg = "请在「系统设置 → 隐私与安全性 → 辅助功能」中授权 GProControl。"
                            } else {
                                errorMsg = ""
                            }
                        }
                    )) {
                        ForEach(VolumeKeyMode.allCases) { m in
                            Text(m.displayName).tag(m)
                        }
                    }
                    .labelsHidden()
                    Text("开启接管后，按住 Option 键可临时调节 Mac 系统音量。")
                        .font(.system(size: 11))
                        .foregroundStyle(.secondary)
                }
            }

            GProCard {
                GProSectionHeader("系统与更新", icon: "arrow.triangle.2.circlepath")
                Toggle("登录时自动启动 GProControl", isOn: Binding(
                    get: { state.launchAtLogin },
                    set: { state.setLaunchAtLogin($0) }
                ))
                .font(.system(size: 12))

                Toggle("启动时自动检查新版本（仅正式版）", isOn: Binding(
                    get: { Config.autoCheckUpdates },
                    set: { Config.autoCheckUpdates = $0; state.objectWillChange.send() }
                ))
                .font(.system(size: 12))

                Divider().opacity(0.45)

                HStack(spacing: 8) {
                    VStack(alignment: .leading, spacing: 2) {
                        Text("当前版本 v\(state.currentVersion)")
                            .font(.system(size: 12.5, weight: .medium))
                        if !state.updateMessage.isEmpty {
                            Text(state.updateMessage)
                                .font(.system(size: 11))
                                .foregroundStyle(state.updateStatus == .failed ? .red : .secondary)
                        }
                    }
                    Spacer()
                    if state.updateStatus == .available {
                        Button("前往下载") {
                            state.openUpdateReleasePage()
                        }
                        .buttonStyle(.borderedProminent)
                    }
                    Button(state.updateStatus == .checking ? "检查中…" : "检查更新") {
                        state.checkForUpdates(manual: true)
                    }
                    .disabled(state.updateStatus == .checking)
                }
            }
        }
    }

    // MARK: - Tab 3: TV Zone

    private var tvZoneTab: some View {
        VStack(alignment: .leading, spacing: 12) {
            GProCard {
                GProSectionHeader("TV 系统 ADB 连接", icon: "cable.connector.horizontal") {
                    GProStatusPill(
                        text: state.tvAdbOnline ? "已连接" : "未检测",
                        highlighted: state.tvAdbOnline
                    )
                }
                Text("TV 专区功能通过无线 ADB 直接与显示器 Android 系统通信，需先在显示器开启「网络 ADB 调试」。")
                    .font(.system(size: 11))
                    .foregroundStyle(.secondary)
                HStack(spacing: 8) {
                    TextField("显示器 IP 或 IP:5555（如 192.168.1.100）", text: $tvAdbAddress)
                        .textFieldStyle(.roundedBorder)
                    Button(state.scanningAdb ? "扫描中..." : "扫描") {
                        state.scanAdbDevices { first in
                            if let first, tvAdbAddress.trimmingCharacters(in: .whitespaces).isEmpty {
                                tvAdbAddress = first
                            }
                        }
                    }
                    .disabled(state.scanningAdb || state.tvAdbBusy)
                    Button(state.tvAdbBusy ? "检测中..." : "检测连接") {
                        state.probeTvAdb(address: tvAdbAddress)
                    }
                    .buttonStyle(.borderedProminent)
                    .disabled(state.tvAdbBusy || tvAdbAddress.trimmingCharacters(in: .whitespaces).isEmpty)
                }
                if !state.discoveredAdb.isEmpty {
                    HStack(spacing: 6) {
                        ForEach(state.discoveredAdb, id: \.self) { addr in
                            GProSmallPillButton(addr, icon: "display") {
                                tvAdbAddress = addr
                            }
                        }
                    }
                }
                if !state.tvAdbStatus.isEmpty {
                    Text(state.tvAdbStatus)
                        .font(.system(size: 11))
                        .foregroundStyle(state.tvAdbOnline ? .green : .secondary)
                }
            }

            GProCard {
                GProSectionHeader("安装第三方 APK 到显示器", icon: "shippingbox")
                VStack(spacing: 8) {
                    Image(systemName: isDropTargeted ? "arrow.down.circle.fill" : "arrow.down.doc")
                        .font(.system(size: 22))
                        .foregroundStyle(isDropTargeted ? Color.accentColor : .secondary)
                    Text(isDropTargeted ? "松开即可通过 ADB 安装此 APK" : "将 .apk 文件拖拽到此处，或点击下方按钮选择安装包")
                        .font(.system(size: 11.5, weight: .medium))
                        .foregroundStyle(isDropTargeted ? Color.accentColor : .primary)
                    Button("选择 .apk 文件...") {
                        pickApkFile()
                    }
                    .controlSize(.small)
                    .disabled(state.tvAdbBusy)
                }
                .frame(maxWidth: .infinity)
                .padding(.vertical, 14)
                .background(
                    RoundedRectangle(cornerRadius: 8, style: .continuous)
                        .fill(isDropTargeted ? Color.accentColor.opacity(0.12) : GProTheme.subtleFill)
                )
                .overlay(
                    RoundedRectangle(cornerRadius: 8, style: .continuous)
                        .strokeBorder(
                            isDropTargeted ? Color.accentColor : GProTheme.cardBorder,
                            style: StrokeStyle(lineWidth: isDropTargeted ? 1.5 : 1, dash: [5, 4])
                        )
                )
                .onDrop(of: [.fileURL], isTargeted: $isDropTargeted) { providers in
                    handleApkDrop(providers)
                }

                if !state.tvApkStatus.isEmpty {
                    Text(state.tvApkStatus)
                        .font(.system(size: 11))
                        .foregroundStyle(state.tvApkStatusIsError ? .red : .green)
                }
            }

            GProCard {
                GProSectionHeader("4K UI 模式", icon: "4k.tv") {
                    Text(state.tv4kStateText)
                        .font(.system(size: 11, weight: .medium))
                        .foregroundStyle(.secondary)
                }
                Text("实验性功能：设为 3840×2160 / DPI 640，会显著增加 TV 系统负载，可能导致卡顿、黑屏或死机（需重启）。")
                    .font(.system(size: 11))
                    .foregroundStyle(.secondary)

                HStack(spacing: 8) {
                    Button("开启 4K UI") {
                        withAnimation(.easeInOut(duration: 0.14)) { pending4kAction = true }
                    }
                    .disabled(state.tvAdbBusy || tvAdbAddress.trimmingCharacters(in: .whitespaces).isEmpty)

                    Button("恢复 1080p") {
                        withAnimation(.easeInOut(duration: 0.14)) { pending4kAction = false }
                    }
                    .disabled(state.tvAdbBusy || tvAdbAddress.trimmingCharacters(in: .whitespaces).isEmpty)

                    Spacer()
                }

                if let enable4k = pending4kAction {
                    VStack(alignment: .leading, spacing: 8) {
                        Text(enable4k
                             ? "风险提示与免责声明：开启 4K UI 属于实验性修改，可能因芯片/内存负载过高导致系统卡顿、应用异常、黑屏或死机（异常时需断电重启或通过「恢复 1080p」还原）。继续操作即表示你已明确知晓风险并自行承担后果，是否继续并重启显示器？"
                             : "将把显示器系统 UI 恢复为默认 1080p 分辨率与密度，并立即重启显示器，是否继续？")
                            .font(.system(size: 11))
                            .foregroundStyle(.orange)
                        HStack(spacing: 8) {
                            Button(enable4k ? "我已知晓风险，确认开启并重启" : "确认恢复并重启") {
                                let action = enable4k
                                pending4kAction = nil
                                state.setTv4kMode(address: tvAdbAddress, enable: action)
                            }
                            .buttonStyle(.borderedProminent)
                            .tint(.orange)
                            .controlSize(.small)
                            Button("取消") {
                                pending4kAction = nil
                            }
                            .controlSize(.small)
                            Spacer()
                        }
                    }
                    .padding(10)
                    .background(
                        RoundedRectangle(cornerRadius: 8, style: .continuous)
                            .fill(Color.orange.opacity(0.10))
                    )
                    .overlay(
                        RoundedRectangle(cornerRadius: 8, style: .continuous)
                            .strokeBorder(Color.orange.opacity(0.4), lineWidth: 0.8)
                    )
                }

                if !state.tv4kStatus.isEmpty {
                    Text(state.tv4kStatus)
                        .font(.system(size: 11))
                        .foregroundStyle(state.tv4kStatusIsError ? .red : .secondary)
                }
            }
        }
    }

    // MARK: - Helpers

    private func pickApkFile() {
        let panel = NSOpenPanel()
        if let apkType = UTType(filenameExtension: "apk") {
            panel.allowedContentTypes = [apkType]
        }
        panel.allowsMultipleSelection = false
        panel.canChooseDirectories = false
        guard panel.runModal() == .OK, let url = panel.url else { return }
        state.installThirdPartyApk(address: tvAdbAddress, fileURL: url)
    }

    private func handleApkDrop(_ providers: [NSItemProvider]) -> Bool {
        guard let provider = providers.first(where: { $0.hasItemConformingToTypeIdentifier(UTType.fileURL.identifier) }) else {
            return false
        }
        provider.loadItem(forTypeIdentifier: UTType.fileURL.identifier, options: nil) { item, _ in
            var resolvedURL: URL?
            if let data = item as? Data {
                resolvedURL = URL(dataRepresentation: data, relativeTo: nil)
            } else if let url = item as? URL {
                resolvedURL = url
            }
            guard let url = resolvedURL else { return }
            DispatchQueue.main.async {
                state.installThirdPartyApk(address: tvAdbAddress, fileURL: url)
            }
        }
        return true
    }

    private func presetOptionBinding(
        id: String,
        keyPath: WritableKeyPath<PresetOptions, Bool>,
        fallback: Bool
    ) -> Binding<Bool> {
        Binding(
            get: { state.presets.first(where: { $0.id == id })?.options[keyPath: keyPath] ?? fallback },
            set: { newValue in
                guard var opts = state.presets.first(where: { $0.id == id })?.options else { return }
                opts[keyPath: keyPath] = newValue
                state.updatePresetOptions(id: id, options: opts)
            }
        )
    }

    private func showPresetFeedback(_ message: String, isError: Bool = false, isWarning: Bool = false) {
        presetFeedback = message
        presetFeedbackIsError = isError
        presetFeedbackIsWarning = isWarning
    }

    private func formatImportMessage(_ res: PresetImportResult) -> String {
        var msg = "已导入 \(res.importedIds.count) 条预设"
        if res.importedNames.count == 1 {
            msg += "「\(res.importedNames[0])」"
        }
        if res.modelMismatch || res.osMismatch {
            let modelLabel: String
            if res.unknownSourceModel {
                modelLabel = "未知新款机型"
            } else if res.sourceModel != .auto {
                modelLabel = res.sourceModel.displayName
            } else {
                modelLabel = ""
            }
            let osLabel = res.sourceOsMajor > 0 ? "OS\(res.sourceOsMajor)" : ""
            if !modelLabel.isEmpty && !osLabel.isEmpty {
                msg += "（来源：\(modelLabel) · \(osLabel)）"
            } else if !modelLabel.isEmpty {
                msg += "（来源机型：\(modelLabel)）"
            } else if !osLabel.isEmpty {
                msg += "（来源系统：\(osLabel)）"
            }
        }
        if res.droppedUnsupportedKeys > 0 {
            msg += "，已自动跳过 \(res.droppedUnsupportedKeys) 项当前机型不支持的参数"
        }
        return msg + "。"
    }

    private func copyShareCode(for preset: PresetGroup) {
        guard let text = state.exportShareText(id: preset.id), !text.isEmpty else {
            showPresetFeedback("生成分享码失败。", isError: true)
            return
        }
        let pb = NSPasteboard.general
        pb.clearContents()
        pb.setString(text, forType: .string)
        showPresetFeedback("已复制「\(preset.name)」分享码（\(text.count) 字），可直接粘贴到评论区或群聊。")
    }

    private func importShareCode() {
        let res = state.importPresetFromShareCode(shareCodeInput)
        guard res.ok else {
            showPresetFeedback(res.error, isError: true)
            return
        }
        if let firstId = res.importedIds.first { selectedPresetId = firstId }
        shareCodeInput = ""
        showShareImport = false
        showPresetFeedback(formatImportMessage(res), isWarning: res.modelMismatch || res.osMismatch || res.droppedUnsupportedKeys > 0)
    }

    private func exportPresetsFile() {
        let panel = NSSavePanel()
        panel.allowedContentTypes = [.json]
        panel.nameFieldStringValue = "gpro-presets.json"
        panel.canCreateDirectories = true
        guard panel.runModal() == .OK, let url = panel.url else { return }
        let json = state.exportPresetsJson()
        do {
            try Data(json.utf8).write(to: url, options: .atomic)
            showPresetFeedback("已导出 \(state.presets.count) 条预设至：\(url.lastPathComponent)")
        } catch {
            showPresetFeedback("写入导出文件失败：\(error.localizedDescription)", isError: true)
        }
    }

    private func importPresetsFile() {
        let panel = NSOpenPanel()
        panel.allowedContentTypes = [.json]
        panel.allowsMultipleSelection = false
        panel.canChooseDirectories = false
        guard panel.runModal() == .OK, let url = panel.url else { return }
        do {
            let attrs = try FileManager.default.attributesOfItem(atPath: url.path)
            if let size = attrs[.size] as? NSNumber, size.intValue > 1_048_576 {
                showPresetFeedback("文件过大（上限 1 MB），请选择有效的预设 JSON 文件。", isError: true)
                return
            }
            let data = try Data(contentsOf: url)
            guard let text = String(data: data, encoding: .utf8) else {
                showPresetFeedback("预设文件不是有效的 UTF-8 文本。", isError: true)
                return
            }
            let res = state.importPresetsFromJson(text)
            guard res.ok else {
                showPresetFeedback(res.error, isError: true)
                return
            }
            if let firstId = res.importedIds.first { selectedPresetId = firstId }
            showPresetFeedback(formatImportMessage(res), isWarning: res.modelMismatch || res.osMismatch || res.droppedUnsupportedKeys > 0)
        } catch {
            showPresetFeedback("无法读取预设文件：\(error.localizedDescription)", isError: true)
        }
    }

    private func saveConnection() {
        errorMsg = ""
        switch mode {
        case .lan:
            guard let ep = Config.normalizeLan(lanAddress) else {
                errorMsg = "请输入有效的局域网 IPv4 地址（端口默认 27892）。"
                return
            }
            guard CompanionProtocol.Command.auth(token).encodeLine() != nil else {
                errorMsg = "Token 需为 1–113 字节且不含控制字符。"
                return
            }
            Config.lanAddress = ep
            Config.bleToken = token
            Config.connectionMode = .lan
        case .bluetooth:
            guard CompanionProtocol.Command.auth(token).encodeLine() != nil else {
                errorMsg = "Token 需为 1–113 字节且不含控制字符。"
                return
            }
            Config.bleToken = token
            Config.connectionMode = .bluetooth
        case .adb:
            guard let ep = Config.normalizeAdb(adbAddress) else {
                errorMsg = "请输入有效的 IPv4 地址，端口 1–65535。"
                return
            }
            Config.adbAddress = ep
            Config.connectionMode = .adb
        }
        state.reconnect()
        onClose()
    }
}

private struct PresetListRow: View {
    let preset: PresetGroup
    let selected: Bool
    let isActive: Bool
    let action: () -> Void
    @State private var isHovered = false

    var body: some View {
        Button(action: action) {
            HStack(spacing: 7) {
                Image(systemName: GProPresetIcons.sfSymbol(for: preset))
                    .font(.system(size: 11.5, weight: .semibold))
                    .foregroundStyle(selected ? Color.accentColor : .secondary)
                    .frame(width: 15)
                Text(preset.name)
                    .font(.system(size: 12, weight: selected ? .semibold : .regular))
                    .foregroundStyle(selected ? Color.accentColor : .primary)
                    .lineLimit(1)
                Spacer(minLength: 2)
                if isActive {
                    Circle()
                        .fill(Color.green)
                        .frame(width: 6, height: 6)
                        .help("当前激活预设")
                }
            }
            .padding(.horizontal, 8)
            .padding(.vertical, 7)
            .frame(maxWidth: .infinity, alignment: .leading)
            .background(
                RoundedRectangle(cornerRadius: 7, style: .continuous)
                    .fill(selected ? GProTheme.activeFill : (isHovered ? GProTheme.subtleHoverFill : Color.clear))
            )
            .overlay(
                RoundedRectangle(cornerRadius: 7, style: .continuous)
                    .strokeBorder(selected ? GProTheme.activeBorder : Color.clear, lineWidth: 0.8)
            )
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .onHover { isHovered = $0 }
    }
}
