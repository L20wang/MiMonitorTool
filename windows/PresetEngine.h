#pragma once

#include "MonitorTypes.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace GPro
{
    // Modifier bitmask matching Win32 RegisterHotKey (MOD_ALT=1, MOD_CONTROL=2, MOD_SHIFT=4, MOD_WIN=8)
    inline constexpr uint32_t kModAlt     = 0x0001;
    inline constexpr uint32_t kModControl = 0x0002;
    inline constexpr uint32_t kModShift   = 0x0004;
    inline constexpr uint32_t kModWin     = 0x0008;

    inline constexpr char const* kBaselinePresetId = "__baseline__";

    struct HotkeyBinding
    {
        uint32_t modifiers{ 0 };
        uint32_t vkCode{ 0 };

        bool Empty() const { return vkCode == 0; }
        bool operator==(HotkeyBinding const& other) const
        {
            return modifiers == other.modifiers && vkCode == other.vkCode;
        }
        std::string FormatUtf8() const;
    };

    // Per-preset parameter group inclusion switches
    struct PresetOptions
    {
        bool picture{ true };
        bool displaySync{ false };
        bool gameTools{ false };
        bool screenLight{ false };
        bool audio{ false };
        bool inputSource{ false };
    };

    // Cross-platform OS HDR toggle action when applying a preset (Windows DisplayConfig / future macOS CoreDisplay)
    enum class SystemHdrAction : int
    {
        Unchanged = 0,
        ForceSdr  = 1,
        ForceHdr  = 2,
    };

    // Picture slot stored separately for SDR and HDR
    struct PictureSlot
    {
        bool populated{ false };
        std::map<std::string, int> values;
    };

    struct PresetGroup
    {
        std::string id;
        std::string name;
        std::string iconGlyph{ "\xEE\x9F\xB4" }; // Default Fluent glyph codepoint string or identifier
        PresetOptions options;
        SystemHdrAction systemHdr{ SystemHdrAction::Unchanged };
        PictureSlot sdrPicture;
        PictureSlot hdrPicture;
        std::map<std::string, int> sharedValues; // displaySync, gameTools, screenLight, audio, source
        HotkeyBinding hotkey;
        bool showInQuickPanel{ true };
    };

    // Key classification helpers
    bool IsPictureKey(std::string_view key);
    std::string_view KeyOptionGroup(std::string_view key);

    // Captures MonitorState into a PresetGroup's SDR/HDR picture slot + shared values
    PictureSlot CapturePictureSlot(MonitorState const& state, bool isHdr);
    std::map<std::string, int> CaptureSharedValues(MonitorState const& state);

    // Resolves the exact flat key->int map to send to hardware for a given SDR/HDR signal state
    std::map<std::string, int> ComposePresetPayload(PresetGroup const& preset, bool isHdr);

    // Resolves ONLY the SDR/HDR picture slot keys (never touching source, EDID/320Hz, FreeSync, or system HDR)
    std::map<std::string, int> ComposePictureSlotPayload(PresetGroup const& preset, bool isHdr);

    // Serializes resolved flat payload into compact BLE "PRESET {...}\n" JSON object (without trailing newline)
    std::string SerializePayloadJson(std::map<std::string, int> const& payload);

    // Returns canonical hardware write order for keys (source -> freesync -> mode_320 -> picture_mode -> ...)
    std::vector<std::string> CanonicalApplyOrder();

    class PresetStore
    {
    public:
        PresetStore();

        void LoadDefaults();
        bool LoadFromJson(std::string const& jsonText);
        std::string SaveToJson() const;

        bool LoadFromFile(std::string const& path);
        bool SaveToFile(std::string const& path) const;

        std::vector<PresetGroup> const& Presets() const { return m_presets; }
        std::vector<PresetGroup>& Presets() { return m_presets; }

        PresetGroup const* FindById(std::string_view id) const;
        PresetGroup* FindById(std::string_view id);
        PresetGroup const* FindByHotkey(HotkeyBinding const& hotkey) const;

        std::string CreateFromSnapshot(
            std::string const& name,
            MonitorState const& state,
            bool isHdr,
            PresetOptions const& options);

        bool UpdateSlotFromSnapshot(std::string_view id, MonitorState const& state, bool isHdr);
        bool AddOrUpdate(PresetGroup preset);
        std::optional<std::string> Clone(std::string_view id);
        bool Remove(std::string_view id);
        bool MoveUp(std::string_view id);
        bool MoveDown(std::string_view id);

        // Baseline ("无预设还原") snapshot when entering a preset for the first time
        std::optional<PresetGroup> const& Baseline() const { return m_baseline; }
        void CaptureBaselineIfUnset(MonitorState const& state, bool isHdr);
        void ClearBaseline() { m_baseline.reset(); }

        std::string const& ActivePresetId() const { return m_activePresetId; }
        void SetActivePresetId(std::string id);
        std::string NextPresetId() const;

    private:
        std::string GenerateUniqueId(std::string const& prefix = "preset") const;
        std::string MakeUniqueName(std::string const& baseName, std::string_view excludeId = {}) const;

        std::vector<PresetGroup> m_presets;
        std::optional<PresetGroup> m_baseline;
        std::string m_activePresetId;
    };
}
