import Foundation

enum SystemHdrAction: String, Codable, CaseIterable, Identifiable {
    case unchanged = "unchanged"
    case forceSdr = "sdr"
    case forceHdr = "hdr"

    var id: String { rawValue }
    var label: String {
        switch self {
        case .unchanged: return "保持不变"
        case .forceSdr: return "关闭系统 HDR（切回 SDR）"
        case .forceHdr: return "开启系统 HDR"
        }
    }
}

struct PresetGroup: Codable, Identifiable, Equatable {
    var id: String
    var name: String
    var systemHdr: String = "unchanged"
    var sdr: [String: Int] = [:]
    var hdr: [String: Int] = [:]
    var shared: [String: Int] = [:]

    var systemHdrAction: SystemHdrAction {
        get { SystemHdrAction(rawValue: systemHdr) ?? .unchanged }
        set { systemHdr = newValue.rawValue }
    }

    func composePayload(isHdr: Bool) -> [String: Int] {
        var result = shared
        let slot = isHdr ? hdr : sdr
        for (k, v) in slot { result[k] = v }
        return result
    }

    func composePictureSlotPayload(isHdr: Bool) -> [String: Int] {
        isHdr ? hdr : sdr
    }
}

final class PresetStore {
    struct FileDocument: Codable {
        var version: Int = 1
        var activePresetId: String = ""
        var presets: [PresetGroup] = []
    }

    private(set) var presets: [PresetGroup] = []
    var activePresetId: String = ""

    init() {
        presets = Self.defaultPresets()
    }

    static func defaultPresets() -> [PresetGroup] {
        [
            PresetGroup(
                id: "office",
                name: "日常办公",
                systemHdr: "unchanged",
                sdr: [
                    "picture_mode": 14, "backlight": 45, "local_dimming": 0,
                    "color_temp": 1, "gamut": 3, "response_time": 2,
                ],
                hdr: [
                    "picture_mode": 18, "backlight": 60, "local_dimming": 2,
                    "color_temp": 1, "hdr_tone_mapping": 0,
                ],
                shared: ["crosshair": 0, "fps_counter": 0]
            ),
            PresetGroup(
                id: "fps",
                name: "FPS 竞技",
                systemHdr: "unchanged",
                sdr: [
                    "picture_mode": 10, "backlight": 85, "local_dimming": 0,
                    "color_temp": 1, "response_time": 3, "black_level": 56,
                ],
                hdr: [
                    "picture_mode": 13, "backlight": 100, "local_dimming": 2,
                    "response_time": 3, "hdr_tone_mapping": 1,
                ],
                shared: ["crosshair": 1, "fps_counter": 1]
            ),
            PresetGroup(
                id: "cinema",
                name: "HDR 影院",
                systemHdr: "hdr",
                sdr: [
                    "picture_mode": 12, "backlight": 75, "local_dimming": 3,
                    "color_temp": 2, "gamut": 6,
                ],
                hdr: [
                    "picture_mode": 15, "backlight": 100, "local_dimming": 3,
                    "color_temp": 2, "hdr_tone_mapping": 0,
                ],
                shared: ["crosshair": 0, "fps_counter": 0]
            ),
            PresetGroup(
                id: "night",
                name: "夜间护眼",
                systemHdr: "sdr",
                sdr: [
                    "picture_mode": 14, "backlight": 22, "local_dimming": 1,
                    "color_temp": 2, "gamut": 3,
                ],
                hdr: [
                    "picture_mode": 18, "backlight": 35, "local_dimming": 2,
                    "color_temp": 2,
                ],
                shared: ["crosshair": 0, "light_mode": 0, "light_brightness": 4, "light_temp": 2]
            ),
        ]
    }

    func load(from url: URL) {
        guard let data = try? Data(contentsOf: url),
              let doc = try? JSONDecoder().decode(FileDocument.self, from: data),
              !doc.presets.isEmpty else {
            presets = Self.defaultPresets()
            return
        }
        presets = doc.presets
        activePresetId = doc.activePresetId
    }

    func save(to url: URL) {
        let doc = FileDocument(version: 1, activePresetId: activePresetId, presets: presets)
        let encoder = JSONEncoder()
        encoder.outputFormatting = [.prettyPrinted, .sortedKeys]
        if let data = try? encoder.encode(doc) {
            try? data.write(to: url, options: .atomic)
        }
    }

    func find(id: String) -> PresetGroup? {
        presets.first(where: { $0.id == id })
    }

    func captureNew(name: String, from state: MonitorState) -> PresetGroup {
        let slot: [String: Int] = [
            "picture_mode": state.pictureMode,
            "backlight": state.backlight,
            "local_dimming": state.localDimming,
            "color_temp": state.colorTemp,
            "black_level": state.blackLevel,
            "contrast": state.contrast,
            "saturation": state.saturation,
            "sharpness": state.sharpness,
            "gamut": state.gamut,
            "response_time": state.responseTime,
        ]
        let shared: [String: Int] = [
            "crosshair": state.crosshair,
            "fps_counter": state.fpsCounter,
            "light_mode": state.lightMode,
            "light_brightness": state.lightBrightness,
            "light_temp": state.lightTemp,
            "light_color": state.lightColor,
            "sound_output": state.soundOutput,
        ]
        let group = PresetGroup(
            id: "custom_\(Int(Date().timeIntervalSince1970))",
            name: name.isEmpty ? "自定义预设" : name,
            systemHdr: "unchanged",
            sdr: state.effectiveHdr ? [:] : slot,
            hdr: state.effectiveHdr ? slot : [:],
            shared: shared
        )
        presets.append(group)
        activePresetId = group.id
        return group
    }

    func delete(id: String) {
        presets.removeAll(where: { $0.id == id })
        if activePresetId == id { activePresetId = "" }
    }

    static func encodePayloadJson(_ payload: [String: Int]) -> String? {
        guard let data = try? JSONSerialization.data(withJSONObject: payload, options: [.sortedKeys]),
              let str = String(data: data, encoding: .utf8) else { return nil }
        return str
    }
}
