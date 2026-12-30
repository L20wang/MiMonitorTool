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
    @State private var modelOverride: MonitorModel = Config.monitorModelOverride
    @State private var errorMsg: String = ""
    @State private var newPresetName: String = ""
    @State private var newPresetOptions: PresetOptions = PresetOptions()
    @State private var expandedOptionsPresetId: String? = nil
    @State private var showShareImport: Bool = false
    @State private var shareCodeInput: String = ""
    @State private var presetFeedback: String = ""
    @State private var presetFeedbackIsError: Bool = false
    @State private var presetFeedbackIsWarning: Bool = false

    var body: some View {
        VStack(spacing: 12) {
            Picker("", selection: $selectedTab) {
                Text("连接设置").tag(0)
                Text("联动与系统").tag(1)
                Text("预设管理").tag(2)
            }
            .pickerStyle(.segmented)
            .labelsHidden()

            ScrollView {
                VStack(alignment: .leading, spacing: 14) {
                    switch selectedTab {
                    case 0: connectionTab
                    case 1: systemTab
                    default: presetsTab
                    }
                }
                .padding(.vertical, 4)
            }

            if !errorMsg.isEmpty {
                Text(errorMsg)
                    .font(.system(size: 12))
                    .foregroundStyle(.red)
                    .frame(maxWidth: .infinity, alignment: .leading)
            }

            HStack {
                Spacer()
                Button("关闭") { onClose() }
                if selectedTab == 0 {
                    Button("保存并重连") { saveConnection() }
                        .keyboardShortcut(.defaultAction)
                }
            }
        }
        .padding(16)
        .frame(width: 520, height: 560)
        .onAppear { syncFromConfig() }
        .onChange(of: state.settingsOpenNonce) { _ in syncFromConfig() }
    }

    private func syncFromConfig() {
        mode = Config.connectionMode
        lanAddress = Config.lanAddress ?? ""
        token = Config.bleToken
        adbAddress = Config.adbAddress ?? ""
        modelOverride = Config.monitorModelOverride
        let seed = !adbAddress.isEmpty ? adbAddress : lanAddress
        installIp = String(seed.split(separator: ":").first ?? "")
        presetFeedback = ""
        presetFeedbackIsError = false
        presetFeedbackIsWarning = false
        showShareImport = false
        expandedOptionsPresetId = nil
    }

    private var connectionTab: some View {
        VStack(alignment: .leading, spacing: 12) {
            VStack(alignment: .leading, spacing: 6) {
                Picker("显示器型号", selection: $modelOverride) {
                    ForEach(MonitorModel.allCases) { m in
                        Text(m.pickerLabel).tag(m)
                    }
                }
                .onChange(of: modelOverride) { newValue in
                    Config.monitorModelOverride = newValue
                    state.reloadSettings()
                }
                Text("当前自动识别：\(state.detectedModelDetail)")
                    .font(.system(size: 11))
                    .foregroundStyle(.secondary)
            }

            Divider()

            Picker("连接方式", selection: $mode) {
                ForEach(ConnectionMode.allCases) { m in
                    Text(m.label).tag(m)
                }
            }

            if mode == .lan {
                HStack {
                    TextField("显示器局域网 IP（如 192.168.1.100）", text: $lanAddress)
                        .textFieldStyle(.roundedBorder)
                    Button(state.scanningLan ? "搜索中..." : "自动发现") {
                        state.discoverLanDevices()
                    }
                    .disabled(state.scanningLan)
                }
                if !state.discoveredLan.isEmpty {
                    VStack(alignment: .leading, spacing: 4) {
                        ForEach(state.discoveredLan) { dev in
                            Button("选择 \(dev.model)（\(dev.endpoint)）") {
                                lanAddress = dev.endpoint
                                installIp = dev.ip
                            }
                            .buttonStyle(.link)
                        }
                    }
                }
            }

            if mode == .lan || mode == .bluetooth {
                VStack(alignment: .leading, spacing: 4) {
                    Text("伴侣 App 配对 Token").font(.system(size: 12, weight: .medium))
                    SecureField("在显示器伴侣 App 首页查看或由下方一键安装自动同步", text: $token)
                        .textFieldStyle(.roundedBorder)
                }

                GroupBox("首次使用 / 升级：通过 ADB 一键安装显示器伴侣 App") {
                    VStack(alignment: .leading, spacing: 8) {
                        Text("已内置官方 ADB，无需额外安装。在显示器「设置 → 关于 → 连续点击产品型号」开启开发者模式并打开「网络 ADB 调试」后，扫描或填入显示器 IP 点击一键安装即可。")
                            .font(.system(size: 11))
                            .foregroundStyle(.secondary)
                        HStack {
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
                            .disabled(state.installingCompanion || installIp.trimmingCharacters(in: .whitespaces).isEmpty)
                        }
                        if !state.discoveredAdb.isEmpty {
                            VStack(alignment: .leading, spacing: 4) {
                                ForEach(state.discoveredAdb, id: \.self) { addr in
                                    Button("选择 \(addr)") {
                                        installIp = String(addr.split(separator: ":").first ?? "")
                                    }
                                    .buttonStyle(.link)
                                    .font(.system(size: 11))
                                }
                            }
                        }
                        if !state.installStatus.isEmpty {
                            Text(state.installStatus)
                                .font(.system(size: 11))
                                .foregroundStyle(.secondary)
                        }
                    }
                    .padding(6)
                }
            }

            if mode == .adb {
                HStack {
                    TextField("显示器无线 ADB 地址（如 192.168.1.100:5555）", text: $adbAddress)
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
                    VStack(alignment: .leading, spacing: 4) {
                        ForEach(state.discoveredAdb, id: \.self) { addr in
                            Button("选择 \(addr)") {
                                adbAddress = addr
                            }
                            .buttonStyle(.link)
                        }
                    }
                }
            }
        }
    }

    private var systemTab: some View {
        VStack(alignment: .leading, spacing: 12) {
            Toggle("macOS 外接屏切换 SDR / HDR 时自动应用当前预设对应槽位", isOn: Binding(
                get: { Config.hdrAutoFollowPreset },
                set: { Config.hdrAutoFollowPreset = $0; state.objectWillChange.send() }
            ))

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

            Toggle("登录时自动启动 GProControl", isOn: Binding(
                get: { state.launchAtLogin },
                set: { state.setLaunchAtLogin($0) }
            ))

            Toggle("启动时自动检查新版本（仅正式版）", isOn: Binding(
                get: { Config.autoCheckUpdates },
                set: { Config.autoCheckUpdates = $0; state.objectWillChange.send() }
            ))

            Divider()

            VStack(alignment: .leading, spacing: 6) {
                HStack(spacing: 8) {
                    Text("当前版本 v\(state.currentVersion)")
                        .font(.system(size: 13))
                    Spacer()
                    if state.updateStatus == .available {
                        Button("前往下载") {
                            state.openUpdateReleasePage()
                        }
                    }
                    Button(state.updateStatus == .checking ? "检查中…" : "检查更新") {
                        state.checkForUpdates(manual: true)
                    }
                    .disabled(state.updateStatus == .checking)
                }
                if !state.updateMessage.isEmpty {
                    Text(state.updateMessage)
                        .font(.system(size: 11))
                        .foregroundStyle(state.updateStatus == .failed ? .red : .secondary)
                }
            }
        }
    }

    private var presetsTab: some View {
        VStack(alignment: .leading, spacing: 10) {
            if state.effectiveModel == .auto {
                HStack(spacing: 8) {
                    Text("暂未自动识别到显示器型号，建议先连接显示器或在「连接设置」中手动指定型号。")
                        .font(.system(size: 11))
                        .foregroundStyle(.secondary)
                    Spacer()
                    Button("前往连接设置") { selectedTab = 0 }
                }
                .padding(8)
                .background(RoundedRectangle(cornerRadius: 8).fill(Color.accentColor.opacity(0.08)))
            }

            VStack(alignment: .leading, spacing: 6) {
                HStack {
                    TextField("新预设名称（如 夜间编码）", text: $newPresetName)
                        .textFieldStyle(.roundedBorder)
                    Button("+ 保存当前状态") {
                        state.captureCurrentAsPreset(
                            name: newPresetName.trimmingCharacters(in: .whitespaces),
                            options: newPresetOptions
                        )
                        newPresetName = ""
                        showPresetFeedback("已保存新预设（包含：\(newPresetOptions.summaryText)）。")
                    }
                    .disabled(!state.online)
                }
                presetOptionsGrid(
                    picture: $newPresetOptions.picture,
                    displaySync: $newPresetOptions.displaySync,
                    gameTools: $newPresetOptions.gameTools,
                    screenLight: $newPresetOptions.screenLight,
                    audio: $newPresetOptions.audio,
                    inputSource: $newPresetOptions.inputSource
                )
            }
            .padding(10)
            .background(RoundedRectangle(cornerRadius: 8).fill(Color.primary.opacity(0.04)))

            HStack(spacing: 8) {
                Button("导入分享码") {
                    showShareImport.toggle()
                    if showShareImport && shareCodeInput.isEmpty,
                       let clip = NSPasteboard.general.string(forType: .string),
                       clip.range(of: "GPROU:", options: .caseInsensitive) != nil {
                        shareCodeInput = clip
                    }
                }
                Button("导入文件") { importPresetsFile() }
                Button("导出全部") { exportPresetsFile() }
                    .disabled(state.presets.isEmpty)
                Spacer()
            }

            if showShareImport {
                VStack(alignment: .leading, spacing: 6) {
                    Text("粘贴预设分享码（支持整段评论，也支持一次粘贴多条 GPROU:... 批量导入）")
                        .font(.system(size: 11))
                        .foregroundStyle(.secondary)
                    TextEditor(text: $shareCodeInput)
                        .font(.system(size: 11, design: .monospaced))
                        .frame(height: 64)
                        .overlay(RoundedRectangle(cornerRadius: 6).stroke(Color.primary.opacity(0.15)))
                    HStack(spacing: 8) {
                        Button("确认导入") { importShareCode() }
                            .buttonStyle(.borderedProminent)
                        Button("从剪贴板粘贴") {
                            if let clip = NSPasteboard.general.string(forType: .string), !clip.isEmpty {
                                shareCodeInput = clip
                            } else {
                                showPresetFeedback("剪贴板中没有文本内容。", isWarning: true)
                            }
                        }
                        Button("取消") {
                            shareCodeInput = ""
                            showShareImport = false
                        }
                        Spacer()
                    }
                }
                .padding(10)
                .background(RoundedRectangle(cornerRadius: 8).fill(Color.primary.opacity(0.05)))
            }

            if !presetFeedback.isEmpty {
                Text(presetFeedback)
                    .font(.system(size: 11))
                    .foregroundStyle(presetFeedbackIsError ? .red : (presetFeedbackIsWarning ? .orange : .green))
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .padding(.horizontal, 8)
                    .padding(.vertical, 6)
                    .background(
                        RoundedRectangle(cornerRadius: 6)
                            .fill((presetFeedbackIsError ? Color.red : (presetFeedbackIsWarning ? Color.orange : Color.green)).opacity(0.1))
                    )
            }

            ForEach(state.presets) { preset in
                VStack(alignment: .leading, spacing: 6) {
                    HStack {
                        VStack(alignment: .leading, spacing: 2) {
                            Text(preset.name).font(.system(size: 13, weight: .medium))
                            Text("分组：\(preset.options.summaryText)")
                                .font(.system(size: 11))
                                .foregroundStyle(.secondary)
                        }
                        Spacer()
                        Button("应用") { state.applyPreset(id: preset.id) }
                            .disabled(!state.online)
                        Button("分享码") { copyShareCode(for: preset) }
                        Button(expandedOptionsPresetId == preset.id ? "收起" : "分组") {
                            expandedOptionsPresetId = (expandedOptionsPresetId == preset.id) ? nil : preset.id
                        }
                        if !["office", "fps", "cinema", "night"].contains(preset.id) {
                            Button("删除", role: .destructive) {
                                if expandedOptionsPresetId == preset.id {
                                    expandedOptionsPresetId = nil
                                }
                                state.deletePreset(id: preset.id)
                            }
                        }
                    }
                    if expandedOptionsPresetId == preset.id {
                        presetOptionsGrid(
                            picture: presetOptionBinding(id: preset.id, keyPath: \.picture, fallback: true),
                            displaySync: presetOptionBinding(id: preset.id, keyPath: \.displaySync, fallback: false),
                            gameTools: presetOptionBinding(id: preset.id, keyPath: \.gameTools, fallback: false),
                            screenLight: presetOptionBinding(id: preset.id, keyPath: \.screenLight, fallback: false),
                            audio: presetOptionBinding(id: preset.id, keyPath: \.audio, fallback: false),
                            inputSource: presetOptionBinding(id: preset.id, keyPath: \.inputSource, fallback: false)
                        )
                        .padding(.top, 2)
                    }
                }
                .padding(.vertical, 6)
                .padding(.horizontal, 8)
                .background(RoundedRectangle(cornerRadius: 8).fill(Color.primary.opacity(0.03)))
            }
        }
    }

    private func presetOptionsGrid(
        picture: Binding<Bool>,
        displaySync: Binding<Bool>,
        gameTools: Binding<Bool>,
        screenLight: Binding<Bool>,
        audio: Binding<Bool>,
        inputSource: Binding<Bool>
    ) -> some View {
        LazyVGrid(columns: [GridItem(.flexible()), GridItem(.flexible()), GridItem(.flexible())], alignment: .leading, spacing: 4) {
            Toggle("画面参数", isOn: picture)
            Toggle("320Hz/同步", isOn: displaySync)
            Toggle("游戏工具", isOn: gameTools)
            Toggle("屏幕灯", isOn: screenLight)
            Toggle("音频设置", isOn: audio)
            Toggle("信号源", isOn: inputSource)
        }
        .font(.system(size: 11))
        .toggleStyle(.checkbox)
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
