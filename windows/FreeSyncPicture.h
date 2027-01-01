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
