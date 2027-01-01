#pragma once

#include "BleProtocolCore.h"
#include "PresetEngine.h"

namespace GPro
{
    // A single, bounded transaction. Never replay an entire preset: it may
    // contain source, EDID, sound, lighting or other unrelated changes.
    struct FreeSyncPicture
    {
        int source, sync, dual;
        bool hdr;
        MonitorModel model;
        std::map<std::string, int> picture;

        // Compare Android's wake timestamp with the one sampled when the preset
        // matched. The age alone could describe a wake before the preset was applied.
        struct WakeReading
        {
            uint64_t stamp, age;
            bool NewWake(std::optional<uint64_t> previous) const
            {
                return stamp != 0 && stamp != previous && age <= (previous ? 30000u : 12000u);
            }
        };

        static std::optional<WakeReading> ReadWake(std::wstring_view line)
        {
            constexpr std::wstring_view key = L"mLastWakeTime=";
            auto pos = line.find(key);
            if (pos == line.npos) return std::nullopt;
            line.remove_prefix(pos + key.size());
            auto number = [&](std::wstring_view suffix, uint64_t& value) {
                auto count = line.find_first_not_of(L"0123456789");
                if (!count || count > 18 || line.substr(count, suffix.size()) != suffix) return false;
                for (auto c : line.substr(0, count)) value = value * 10 + (c - L'0');
                line.remove_prefix(count + suffix.size());
                return true;
            };
            WakeReading result{};
            if (!number(L" (", result.stamp) || !number(L" ms ago)", result.age)) return std::nullopt;
            return result;
        }

        enum class Observation { Wait, Matched, Game, Changed };
        Observation Observe(Ble::Response const& r) const
        {
            if (!r.ok || r.screenOff != false || !r.source || !r.pictureMode) return Observation::Wait;
            if (*r.source != source) return Observation::Changed;
            // During suspend the TV temporarily reports an unclassified mode
            // (e.g. 7), then Standard, then Game. Never consume a wake on that first frame.
            if (!PrimaryPictureMode(*r.pictureMode) || IsHdrPictureMode(*r.pictureMode) != hdr ||
                r.isHdr != hdr) return Observation::Wait;
            if (*r.pictureMode == picture.at("picture_mode")) return Observation::Matched;
            return *r.pictureMode == (hdr ? 16 : 10) ? Observation::Game : Observation::Changed;
        }

        // The active preset ID alone does not prove it was applied on this input.
        // Anchor wake recovery to a matching, live readback, never a saved source.
        static std::optional<FreeSyncPicture> VerifiedPreset(
            Ble::Response const& r, PresetGroup const& preset, MonitorModel model, bool hdr)
        {
            if (!r.source || !IsValidSource(*r.source) || !r.mode320 || r.freesync != 1 ||
                r.isHdr != hdr || !r.sharpness || !(hdr ? preset.hdrPicture : preset.sdrPicture).populated)
                return std::nullopt;
            auto payload = ComposePresetPayload(preset, hdr, model);
            auto matches = [&](char const* key, int value) {
                auto it = payload.find(key);
                return it == payload.end() || it->second == value;
            };
            if (!preset.options.picture || !matches("source", *r.source) || !matches("mode_320", *r.mode320) ||
                !matches("freesync", 1) || !payload.count("picture_mode") ||
                IsGamePictureMode(payload.at("picture_mode"))) return std::nullopt;
            FreeSyncPicture plan{ *r.source, 1, *r.mode320, hdr, model, ComposePictureSlotPayload(preset, hdr, model) };
            auto delta = plan.Difference(r);
            if (!delta || !delta->empty()) return std::nullopt;
            return plan;
        }

        // A wake signal is not a reason to undo a manual slider adjustment.
        // Only enter the repair phase on the firmware's standard game fallback.
        bool GameFallback(Ble::Response const& r) const
        {
            return r.isHdr == hdr && r.pictureMode == (hdr ? 16 : 10) && Difference(r).has_value();
        }

        static std::optional<FreeSyncPicture> Prepare(
            MonitorState const& before, MonitorModel model,
            std::map<std::string, int> const& request, bool hdr, bool fromPreset)
        {
            auto sync = request.find("freesync");
            if (!before.fullStateLoaded || before.screenOff || !IsValidSource(before.source) ||
                sync == request.end() || sync->second == before.freesync ||
                (sync->second != 0 && sync->second != 1)) return std::nullopt;
            auto changed = [&](char const* key, int oldValue) {
                auto it = request.find(key);
                return it != request.end() && it->second != oldValue;
            };
            if (changed("source", before.source) || changed("mode_320", before.mode320))
                return std::nullopt;

            FreeSyncPicture plan{ before.source, sync->second, before.mode320, hdr, model, {} };
            if (fromPreset)
            {
                for (auto const& [key, value] : request)
                    if (IsPictureKey(key) && IsKeySupportedByModel(key, value, model))
                        plan.picture[key] = value;
            }
            if (plan.picture.empty())
            {
                if (before.EffectiveHdr() != hdr || IsHdrPictureMode(before.pictureMode) != hdr)
                    return std::nullopt;
                plan.picture = CapturePictureSlot(before, hdr, model).values;
            }
            auto mode = plan.picture.find("picture_mode");
            if (mode == plan.picture.end() || !PrimaryPictureMode(mode->second) ||
                IsHdrPictureMode(mode->second) != hdr) return std::nullopt;
            return plan;
        }

        // A mode switch itself loads another parameter bank. Wait for another
        // full read before deciding which individual fields still need repair.
        std::optional<std::map<std::string, int>> Difference(Ble::Response const& reply) const
        {
            if (!reply.ok || reply.command != Ble::Command::FullState ||
                reply.source != source || reply.freesync != sync || reply.mode320 != dual ||
                reply.screenOff != false || !reply.pictureMode ||
                !PrimaryPictureMode(*reply.pictureMode) || IsHdrPictureMode(*reply.pictureMode) != hdr)
                return std::nullopt;
            std::map<std::string, int> delta;
            int mode = picture.at("picture_mode");
            if (*reply.pictureMode != mode)
            {
                delta["picture_mode"] = mode;
                return delta;
            }
            auto compare = [&](char const* key, std::optional<int> actual) {
                auto it = picture.find(key);
                if (actual && it != picture.end() && *actual != it->second)
                    delta[key] = it->second;
            };
            compare("light_sensor", reply.lightSensor);
            compare("backlight", reply.backlight);
            compare("black_level", reply.blackLevel);
            compare("contrast", reply.contrast);
            compare("saturation", reply.saturation);
            compare("hue", reply.hue);
            compare("sharpness", reply.sharpness);
            compare("color_temp", reply.colorTemp);
            if (picture.count("color_temp") && picture.at("color_temp") == 3)
            {
                compare("red_gain", reply.redGain);
                compare("green_gain", reply.greenGain);
                compare("blue_gain", reply.blueGain);
            }
            compare("local_dimming", reply.localDimming);
            if (hdr) compare("hdr_tone_mapping", reply.hdrToneMapping);
            compare("dynamic_definition", reply.dynamicDefinition);
            compare("memc", reply.memc);
            compare("response_time", reply.responseTime);
            compare("gamut", reply.gamut);
            return delta;
        }
    };
}
