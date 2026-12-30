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

    struct ShareCodeMetadata
    {
        MonitorModel sourceModel{ MonitorModel::Auto };
        int sourceOsMajor{ 0 };
        bool unknownSourceModel{ false };
    };

    struct PresetImportResult
    {
        bool ok{ false };
        std::string error;
        std::vector<std::string> importedIds;
        std::vector<std::string> importedNames;
        MonitorModel sourceModel{ MonitorModel::Auto };
        int sourceOsMajor{ 0 };
        bool modelMismatch{ false };
        bool osMismatch{ false };
        bool unknownSourceModel{ false };
        int droppedUnsupportedKeys{ 0 };
    };

    // Key classification & schema helpers
    bool IsPictureKey(std::string_view key);
    std::string_view KeyOptionGroup(std::string_view key);
    char const* SystemHdrToString(SystemHdrAction action);
    std::optional<SystemHdrAction> ParseSystemHdrString(std::string_view s);
    std::optional<int> SanitizePresetValue(std::string_view key, int rawValue);
    bool IsKeySupportedByModel(std::string_view key, int value, MonitorModel targetModel);
    PresetGroup SanitizePresetForExport(PresetGroup const& preset, MonitorModel sourceModel = MonitorModel::Auto);
    PresetOptions InferOptionsFromPreset(PresetGroup const& preset);
    std::map<std::string, int> DefaultPictureSlotValues(MonitorModel model, bool isHdr);
    std::map<std::string, int> DefaultSharedValues(MonitorModel model, PresetOptions const& options);

    // Captures MonitorState into a PresetGroup's SDR/HDR picture slot + shared values
    PictureSlot CapturePictureSlot(MonitorState const& state, bool isHdr, MonitorModel model = MonitorModel::Auto);
    std::map<std::string, int> CaptureSharedValues(MonitorState const& state, MonitorModel model = MonitorModel::Auto);

    // Resolves the exact flat key->int map to send to hardware for a given SDR/HDR signal state
    std::map<std::string, int> ComposePresetPayload(
        PresetGroup const& preset, bool isHdr, MonitorModel model = MonitorModel::Auto);

    // Resolves ONLY the SDR/HDR picture slot keys (never touching source, EDID/320Hz, FreeSync, or system HDR)
    std::map<std::string, int> ComposePictureSlotPayload(
        PresetGroup const& preset, bool isHdr, MonitorModel model = MonitorModel::Auto);

    // Serializes resolved flat payload into compact BLE "PRESET {...}\n" JSON object (without trailing newline)
    std::string SerializePayloadJson(std::map<std::string, int> const& payload);

    // Returns canonical hardware write order for keys (source -> freesync -> mode_320 -> picture_mode -> ...)
    std::vector<std::string> CanonicalApplyOrder();

    class PresetStore
    {
    public:
        PresetStore();

        void LoadDefaults(MonitorModel model = MonitorModel::Auto);
        bool LoadFromJson(std::string const& jsonText);
        std::string SaveToJson() const;

        bool LoadFromFile(std::string const& path);
        bool SaveToFile(std::string const& path) const;
        int LoadedVersion() const { return m_loadedVersion; }

        std::string ExportPresetsToJson(
            std::vector<std::string> const& ids, MonitorModel sourceModel, int sourceOsMajor = 0) const;
        std::string ExportShareCode(
            std::string_view id, MonitorModel sourceModel, int sourceOsMajor = 0) const;
        std::string ExportShareText(
            std::string_view id, MonitorModel sourceModel, int sourceOsMajor = 0) const;
        static std::string FormatShareText(
            std::string_view presetName, std::string_view shareCode, MonitorModel sourceModel);
        static std::string EncodeShareCode(
            PresetGroup const& preset, MonitorModel sourceModel, int sourceOsMajor = 0);
        static std::optional<std::pair<PresetGroup, ShareCodeMetadata>> DecodeShareCode(
            std::string_view text, std::string* outError = nullptr);
        static std::vector<std::pair<PresetGroup, ShareCodeMetadata>> DecodeShareCodes(
            std::string_view text, std::string* outError = nullptr);
        PresetImportResult ImportFromJson(
            std::string const& jsonText, MonitorModel targetModel, int targetOsMajor = 0);
        PresetImportResult ImportFromShareCode(
            std::string_view text, MonitorModel targetModel, int targetOsMajor = 0);

        std::vector<PresetGroup> const& Presets() const { return m_presets; }
        std::vector<PresetGroup>& Presets() { return m_presets; }

        PresetGroup const* FindById(std::string_view id) const;
        PresetGroup* FindById(std::string_view id);
        PresetGroup const* FindByHotkey(HotkeyBinding const& hotkey) const;

        std::string CreateFromSnapshot(
            std::string const& name,
            MonitorState const& state,
            bool isHdr,
            PresetOptions const& options,
            MonitorModel model = MonitorModel::Auto);

        bool UpdateSlotFromSnapshot(
            std::string_view id, MonitorState const& state, bool isHdr, MonitorModel model = MonitorModel::Auto);
        bool AddOrUpdate(PresetGroup preset);
        std::optional<std::string> Clone(std::string_view id);
        bool Remove(std::string_view id);
        bool MoveUp(std::string_view id);
        bool MoveDown(std::string_view id);

        // Baseline ("无预设还原") snapshot when entering a preset for the first time
        std::optional<PresetGroup> const& Baseline() const { return m_baseline; }
        void CaptureBaselineIfUnset(
            MonitorState const& state, bool isHdr, MonitorModel model = MonitorModel::Auto);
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
        int m_loadedVersion{ 2 };
    };
}
