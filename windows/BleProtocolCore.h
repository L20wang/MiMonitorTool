#pragma once

#include "MonitorTypes.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Ble
{
    enum class Status : uint8_t
    {
        Waiting, Unavailable, PoweredOff, PermissionDenied, Scanning, Connecting,
        Authenticating, Ready, Retrying, AuthFailed, InvalidToken
    };

    enum class Error : uint8_t { None, Unfinished, Unsupported, NotApplied, Failed };

    enum class Command : uint8_t
    {
        Auth, State, FullState, Source, Volume, Mute, Backlight,
        Set, ColorGains, Light, Atmos, Key, ResetPic, Preset, Ping
    };

    wchar_t const* StatusText(Status status, bool isLan = false);
    std::wstring Detail(Status status, Error error, Command command, bool isLan = false);

    std::optional<std::string> AuthLineUtf8(std::string_view tokenUtf8);
    std::optional<std::string> CommandLine(Command command, int value = 0);
    std::optional<std::string> SetParamLine(std::string_view key, int value);
    std::optional<std::string> ColorGainsLine(int r, int g, int b);
    std::optional<std::string> LightLine(int mode, int illumination, int colorTemp, int colorValue);
    std::optional<std::string> BackLightLine(int mode, int color);
    std::optional<std::string> KeyLine(std::string_view keycode);
    std::optional<std::string> PresetLine(std::string_view jsonPayload);

    struct Response
    {
        bool ok{};
        Command command{};
        Error error{};

        std::optional<int> source, volume, volumeMax, backlight;
        std::optional<bool> muted, screenOff, isHdr;
        std::optional<int> pictureMode, pictureScenario, localDimming;

        // Extended FULLSTATE fields
        std::optional<int> lightSensor, blackLevel, contrast, saturation, hue, sharpness;
        std::optional<int> colorTemp, redGain, greenGain, blueGain;
        std::optional<int> hdrToneMapping, dynamicDefinition, blackStretch, memc, responseTime, gamut;
        std::optional<int> freesync, mode320;
        std::optional<int> crosshair, dynamicCrosshair, sniperScope, sniperNight;
        std::optional<int> fpsCounter, fpsCounterLegacy, stopwatch, gameTimer;
        std::optional<int> lightMode, lightBrightness, lightTemp, lightColor;
        std::optional<int> backLightMode, backLightColor;
        std::optional<int> soundOutput;
        std::optional<int> osMajor;
        std::optional<int> appliedCount;
        std::vector<std::string> failed;
        std::optional<std::string> productModel, deviceCode, marketName, modelId;
    };

    std::optional<Response> Decode(std::string_view json);
    void ApplyResponseToState(Response const& resp, GPro::MonitorState& state);

    class LineBuffer
    {
    public:
        bool Append(uint8_t const* bytes, size_t size, std::vector<std::string>& lines);
        void Reset() { m_pending.clear(); }
    private:
        std::string m_pending;
    };
}
