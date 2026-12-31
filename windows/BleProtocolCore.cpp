#include "BleProtocolCore.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <utility>

namespace
{
    constexpr std::string_view kCommandNames[] = {
        "AUTH", "STATE", "FULLSTATE", "SOURCE", "VOLUME", "MUTE", "BACKLIGHT",
        "SET", "COLORGAINS", "LIGHT", "ATMOS", "KEY", "RESETPIC", "PRESET", "PING"
    };

    bool IsSafeAsciiToken(std::string_view s)
    {
        if (s.empty()) return false;
        for (unsigned char c : s)
        {
            bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                      (c >= '0' && c <= '9') || c == '_' || c == '-';
            if (!ok) return false;
        }
        return true;
    }

    // Lightweight JSON key extractor for flat BLE replies
    std::optional<std::string_view> FindJsonRawValue(std::string_view json, std::string_view key)
    {
        std::string pattern = "\"";
        pattern += key;
        pattern += "\"";
        size_t pos = 0;
        while ((pos = json.find(pattern, pos)) != std::string_view::npos)
        {
            size_t after = pos + pattern.size();
            while (after < json.size() && std::isspace(static_cast<unsigned char>(json[after]))) ++after;
            if (after < json.size() && json[after] == ':')
            {
                ++after;
                while (after < json.size() && std::isspace(static_cast<unsigned char>(json[after]))) ++after;
                if (after >= json.size()) return std::nullopt;
                if (json[after] == '"')
                {
                    size_t end = after + 1;
                    while (end < json.size())
                    {
                        if (json[end] == '\\') { end += 2; continue; }
                        if (json[end] == '"') return json.substr(after, end - after + 1);
                        ++end;
                    }
                    return std::nullopt;
                }
                if (json[after] == '[' || json[after] == '{')
                {
                    int depth = 0;
                    size_t end = after;
                    bool inStr = false;
                    while (end < json.size())
                    {
                        char ch = json[end];
                        if (inStr)
                        {
                            if (ch == '\\') { end += 2; continue; }
                            if (ch == '"') inStr = false;
                        }
                        else
                        {
                            if (ch == '"') inStr = true;
                            else if (ch == '[' || ch == '{') ++depth;
                            else if (ch == ']' || ch == '}')
                            {
                                --depth;
                                if (depth == 0) return json.substr(after, end - after + 1);
                            }
                        }
                        ++end;
                    }
                    return std::nullopt;
                }
                size_t end = after;
                while (end < json.size() && json[end] != ',' && json[end] != '}' &&
                       !std::isspace(static_cast<unsigned char>(json[end])))
                {
                    ++end;
                }
                return json.substr(after, end - after);
            }
            pos = after;
        }
        return std::nullopt;
    }

    std::optional<std::string> ParseJsonString(std::string_view json, std::string_view key)
    {
        auto raw = FindJsonRawValue(json, key);
        if (!raw || raw->size() < 2 || raw->front() != '"' || raw->back() != '"') return std::nullopt;
        return std::string(raw->substr(1, raw->size() - 2));
    }

    std::vector<std::string> ParseJsonStringArray(std::string_view json, std::string_view key)
    {
        std::vector<std::string> out;
        auto raw = FindJsonRawValue(json, key);
        if (!raw || raw->size() < 2 || raw->front() != '[' || raw->back() != ']') return out;
        size_t i = 1;
        size_t const end = raw->size() - 1;
        while (i < end)
        {
            while (i < end && ((*raw)[i] == ',' || std::isspace(static_cast<unsigned char>((*raw)[i])))) ++i;
            if (i >= end || (*raw)[i] != '"') break;
            ++i;
            std::string item;
            while (i < end)
            {
                char ch = (*raw)[i++];
                if (ch == '\\' && i < end)
                {
                    item.push_back((*raw)[i++]);
                    continue;
                }
                if (ch == '"') break;
                item.push_back(ch);
            }
            if (!item.empty()) out.push_back(std::move(item));
        }
        return out;
    }

    std::optional<bool> ParseJsonBool(std::string_view json, std::string_view key)
    {
        auto raw = FindJsonRawValue(json, key);
        if (!raw) return std::nullopt;
        if (*raw == "true") return true;
        if (*raw == "false") return false;
        return std::nullopt;
    }

    std::optional<int> ParseJsonInt(std::string_view json, std::string_view key, int lo, int hi)
    {
        auto raw = FindJsonRawValue(json, key);
        if (!raw || raw->empty() || *raw == "null") return std::nullopt;
        size_t i = ((*raw)[0] == '-') ? 1 : 0;
        if (i >= raw->size()) return std::nullopt;
        for (; i < raw->size(); ++i)
            if (!std::isdigit(static_cast<unsigned char>((*raw)[i]))) return std::nullopt;
        try
        {
            long long v = std::stoll(std::string(*raw));
            if (v < lo || v > hi) return std::nullopt;
            return static_cast<int>(v);
        }
        catch (...)
        {
            return std::nullopt;
        }
    }
}

wchar_t const* Ble::StatusText(Status status, bool isLan)
{
    if (isLan)
    {
        switch (status)
        {
        case Status::Unavailable: return L"局域网不可用";
        case Status::PoweredOff: return L"网络已断开";
        case Status::PermissionDenied: return L"网络权限受限";
        case Status::Scanning: return L"正在发现显示器";
        case Status::Connecting: return L"正在连接局域网";
        case Status::Authenticating: return L"正在验证 Token";
        case Status::Ready: return L"局域网已连接";
        case Status::Retrying: return L"等待局域网重连";
        case Status::AuthFailed: return L"Token 验证失败";
        case Status::InvalidToken: return L"Token 格式无效";
        default: return L"等待局域网连接";
        }
    }
    switch (status)
    {
    case Status::Unavailable: return L"蓝牙不可用";
    case Status::PoweredOff: return L"蓝牙已关闭";
    case Status::PermissionDenied: return L"未授权蓝牙访问";
    case Status::Scanning: return L"正在搜索显示器";
    case Status::Connecting: return L"正在连接显示器";
    case Status::Authenticating: return L"正在验证 Token";
    case Status::Ready: return L"蓝牙已连接";
    case Status::Retrying: return L"等待蓝牙重连";
    case Status::AuthFailed: return L"蓝牙 Token 验证失败";
    case Status::InvalidToken: return L"蓝牙 Token 格式无效";
    default: return L"等待蓝牙";
    }
}

std::wstring Ble::Detail(Status status, Error error, Command command, bool isLan)
{
    if (error == Error::Unsupported) return isLan ? L"显示器不支持此操作" : L"显示器不支持此蓝牙操作";
    if (error == Error::Unfinished) return isLan ? L"指令未完成" : L"蓝牙指令未完成";
    auto idx = static_cast<size_t>(command);
    auto name = idx < std::size(kCommandNames) ? kCommandNames[idx] : std::string_view("CMD");
    std::wstring wide(name.begin(), name.end());
    if (error == Error::NotApplied) return L"显示器未应用 " + wide;
    if (error == Error::Failed) return (isLan ? L"指令失败（" : L"蓝牙指令失败（") + wide + L"）";
    return StatusText(status, isLan);
}

std::optional<std::string> Ble::AuthLineUtf8(std::string_view tokenUtf8)
{
    if (tokenUtf8.empty() || tokenUtf8.size() > 113) return std::nullopt;
    for (unsigned char c : tokenUtf8)
        if (c < 32 || c == 127) return std::nullopt;
    return "AUTH " + std::string(tokenUtf8) + '\n';
}

std::optional<std::string> Ble::CommandLine(Command command, int value)
{
    switch (command)
    {
    case Command::State:     return "STATE\n";
    case Command::FullState: return "FULLSTATE\n";
    case Command::Ping:      return "PING\n";
    case Command::Mute:      return "MUTE\n";
    case Command::ResetPic:  return "RESETPIC\n";
    case Command::Source:
        if (!GPro::IsValidSource(value)) return std::nullopt;
        return "SOURCE " + std::to_string(value) + '\n';
    case Command::Volume:
        if (value < 0 || value > 100) return std::nullopt;
        return "VOLUME " + std::to_string(value) + '\n';
    case Command::Backlight:
        if (value < 1 || value > 100) return std::nullopt;
        return "BACKLIGHT " + std::to_string(value) + '\n';
    default:
        return std::nullopt;
    }
}

std::optional<std::string> Ble::SetParamLine(std::string_view key, int value)
{
    if (!IsSafeAsciiToken(key)) return std::nullopt;
    return "SET " + std::string(key) + " " + std::to_string(value) + '\n';
}

std::optional<std::string> Ble::ColorGainsLine(int r, int g, int b)
{
    if (r < 524 || r > 1524 || g < 524 || g > 1524 || b < 524 || b > 1524) return std::nullopt;
    return "COLORGAINS " + std::to_string(r) + " " + std::to_string(g) + " " + std::to_string(b) + '\n';
}

std::optional<std::string> Ble::LightLine(int mode, int illumination, int colorTemp, int colorValue)
{
    if (mode < 0 || mode > 4 || illumination < 0 || illumination > 14 ||
        colorTemp < 0 || colorTemp > 2 || colorValue < 0 || colorValue > 4)
        return std::nullopt;
    return "LIGHT " + std::to_string(mode) + " " + std::to_string(illumination) + " " +
           std::to_string(colorTemp) + " " + std::to_string(colorValue) + '\n';
}

std::optional<std::string> Ble::BackLightLine(int mode, int color)
{
    if (mode < 0 || mode > 5 || color < 0 || color > 11)
        return std::nullopt;
    return "ATMOS " + std::to_string(mode) + " " + std::to_string(color) + '\n';
}

std::optional<std::string> Ble::KeyLine(std::string_view keycode)
{
    if (!IsSafeAsciiToken(keycode)) return std::nullopt;
    return "KEY " + std::string(keycode) + '\n';
}

std::optional<std::string> Ble::PresetLine(std::string_view jsonPayload)
{
    if (jsonPayload.empty() || jsonPayload.size() > 1900) return std::nullopt;
    for (unsigned char c : jsonPayload)
        if (c < 32 || c == 127) return std::nullopt;
    return "PRESET " + std::string(jsonPayload) + '\n';
}

std::optional<Ble::Response> Ble::Decode(std::string_view json)
{
    if (json.size() < 2 || json.front() != '{') return std::nullopt;
    auto cmdStr = ParseJsonString(json, "cmd");
    auto ok = ParseJsonBool(json, "ok");
    if (!cmdStr || !ok) return std::nullopt;

    auto it = std::find(std::begin(kCommandNames), std::end(kCommandNames), *cmdStr);
    if (it == std::end(kCommandNames)) return std::nullopt;

    Response reply{};
    reply.command = static_cast<Command>(it - std::begin(kCommandNames));
    reply.ok = *ok;

    auto errStr = ParseJsonString(json, "err");
    if (reply.ok && errStr) return std::nullopt;
    if (!reply.ok && !errStr) return std::nullopt;
    if (errStr)
    {
        if (*errStr == "unsupported") reply.error = Error::Unsupported;
        else if (*errStr == "not_applied") reply.error = Error::NotApplied;
        else reply.error = Error::Failed;
    }

    reply.source = ParseJsonInt(json, "source", 23, 30);
    if (reply.source && !GPro::IsValidSource(*reply.source)) reply.source.reset();
    reply.volume = ParseJsonInt(json, "volume", 0, 100);
    reply.volumeMax = ParseJsonInt(json, "volumeMax", 1, 100);
    reply.backlight = ParseJsonInt(json, "backlight", 1, 100);
    reply.muted = ParseJsonBool(json, "muted");
    reply.screenOff = ParseJsonBool(json, "screenOff");
    reply.isHdr = ParseJsonBool(json, "isHdr");

    reply.pictureMode = ParseJsonInt(json, "pictureMode", 0, 100);
    reply.pictureScenario = ParseJsonInt(json, "pictureScenario", 0, 100);
    reply.localDimming = ParseJsonInt(json, "localDimming", 0, 3);

    reply.lightSensor = ParseJsonInt(json, "lightSensor", 0, 1);
    reply.blackLevel = ParseJsonInt(json, "blackLevel", 0, 100);
    reply.contrast = ParseJsonInt(json, "contrast", 0, 100);
    reply.saturation = ParseJsonInt(json, "saturation", 0, 100);
    reply.hue = ParseJsonInt(json, "hue", 0, 100);
    reply.sharpness = ParseJsonInt(json, "sharpness", 0, 100);
    reply.colorTemp = ParseJsonInt(json, "colorTemp", 0, 8);
    reply.redGain = ParseJsonInt(json, "redGain", 524, 1524);
    reply.greenGain = ParseJsonInt(json, "greenGain", 524, 1524);
    reply.blueGain = ParseJsonInt(json, "blueGain", 524, 1524);
    reply.hdrToneMapping = ParseJsonInt(json, "hdrToneMapping", 0, 3);
    reply.dynamicDefinition = ParseJsonInt(json, "dynamicDefinition", 0, 1);
    reply.blackStretch = ParseJsonInt(json, "blackStretch", 0, 3);
    reply.memc = ParseJsonInt(json, "memc", 0, 4);
    reply.responseTime = ParseJsonInt(json, "responseTime", 1, 3);
    reply.gamut = ParseJsonInt(json, "gamut", 0, 7);

    reply.freesync = ParseJsonInt(json, "freesync", 0, 1);
    reply.mode320 = ParseJsonInt(json, "mode320", 0, 1);

    reply.crosshair = ParseJsonInt(json, "crosshair", 0, 5);
    reply.dynamicCrosshair = ParseJsonInt(json, "dynamicCrosshair", 0, 1);
    reply.sniperScope = ParseJsonInt(json, "sniperScope", 0, 10);
    reply.sniperNight = ParseJsonInt(json, "sniperNight", 0, 1);
    reply.fpsCounter = ParseJsonInt(json, "fpsCounter", 0, 2);
    reply.fpsCounterLegacy = ParseJsonInt(json, "fpsCounterLegacy", 0, 1);
    reply.stopwatch = ParseJsonInt(json, "stopwatch", 0, 1);
    reply.gameTimer = ParseJsonInt(json, "gameTimer", 0, 3600);

    reply.lightMode = ParseJsonInt(json, "lightMode", 0, 4);
    reply.lightBrightness = ParseJsonInt(json, "lightBrightness", 0, 14);
    reply.lightTemp = ParseJsonInt(json, "lightTemp", 0, 2);
    reply.lightColor = ParseJsonInt(json, "lightColor", 0, 4);
    reply.backLightMode = ParseJsonInt(json, "backLightMode", 0, 5);
    reply.backLightColor = ParseJsonInt(json, "backLightColor", 0, 11);

    reply.soundOutput = ParseJsonInt(json, "soundOutput", 0, 16);
    reply.osMajor = ParseJsonInt(json, "osMajor", 0, 255);
    reply.appliedCount = ParseJsonInt(json, "applied", 0, 100);
    reply.failed = ParseJsonStringArray(json, "failed");
    reply.productModel = ParseJsonString(json, "productModel");
    reply.deviceCode = ParseJsonString(json, "deviceCode");
    reply.marketName = ParseJsonString(json, "marketName");
    reply.modelId = ParseJsonString(json, "modelId");
    return reply;
}

void Ble::ApplyResponseToState(Response const& r, GPro::MonitorState& s)
{
    if (r.source) s.source = *r.source;
    if (r.backlight) s.backlight = *r.backlight;
    if (r.volume) s.volume = *r.volume;
    if (r.volumeMax) s.volumeMax = *r.volumeMax;
    if (r.muted) s.muted = *r.muted;
    if (r.screenOff) s.screenOff = *r.screenOff;
    if (r.isHdr) s.monitorHdr = *r.isHdr;

    if (r.pictureMode) s.pictureMode = *r.pictureMode;
    if (r.pictureScenario) s.pictureScenario = *r.pictureScenario;
    if (r.localDimming) s.localDimming = *r.localDimming;
    if (r.lightSensor) s.lightSensor = *r.lightSensor;
    if (r.blackLevel) s.blackLevel = *r.blackLevel;
    if (r.contrast) s.contrast = *r.contrast;
    if (r.saturation) s.saturation = *r.saturation;
    if (r.hue) s.hue = *r.hue;
    if (r.sharpness) s.sharpness = *r.sharpness;
    if (r.colorTemp) s.colorTemp = *r.colorTemp;
    if (r.redGain) s.redGain = *r.redGain;
    if (r.greenGain) s.greenGain = *r.greenGain;
    if (r.blueGain) s.blueGain = *r.blueGain;
    if (r.hdrToneMapping) s.hdrToneMapping = *r.hdrToneMapping;
    if (r.dynamicDefinition) s.dynamicDefinition = *r.dynamicDefinition;
    if (r.blackStretch) s.blackStretch = *r.blackStretch;
    if (r.memc) s.memc = *r.memc;
    if (r.responseTime) s.responseTime = *r.responseTime;
    if (r.gamut) s.gamut = *r.gamut;

    if (r.freesync) s.freesync = *r.freesync;
    if (r.mode320) s.mode320 = *r.mode320;
    if (r.crosshair) s.crosshair = *r.crosshair;
    if (r.dynamicCrosshair) s.dynamicCrosshair = *r.dynamicCrosshair;
    if (r.sniperScope) s.sniperScope = *r.sniperScope;
    if (r.sniperNight) s.sniperNight = *r.sniperNight;
    if (r.fpsCounter) s.fpsCounter = *r.fpsCounter;
    if (r.fpsCounterLegacy) s.fpsCounterLegacy = *r.fpsCounterLegacy;
    if (r.stopwatch) s.stopwatch = *r.stopwatch;
    if (r.gameTimer) s.gameTimer = *r.gameTimer;

    if (r.lightMode) s.lightMode = *r.lightMode;
    if (r.lightBrightness) s.lightBrightness = *r.lightBrightness;
    if (r.lightTemp) s.lightTemp = *r.lightTemp;
    if (r.lightColor) s.lightColor = *r.lightColor;
    if (r.backLightMode) s.backLightMode = *r.backLightMode;
    if (r.backLightColor) s.backLightColor = *r.backLightColor;

    if (r.soundOutput) s.soundOutput = *r.soundOutput;
    if (r.osMajor && *r.osMajor > 0) s.osMajor = *r.osMajor;
    if (r.command == Command::FullState && r.ok) s.fullStateLoaded = true;
}

bool Ble::LineBuffer::Append(uint8_t const* bytes, size_t size, std::vector<std::string>& lines)
{
    for (size_t i = 0; i < size; ++i)
    {
        if (bytes[i] == '\n')
        {
            lines.emplace_back(std::exchange(m_pending, {}));
        }
        else if (m_pending.size() < 8192)
        {
            m_pending.push_back(static_cast<char>(bytes[i]));
        }
        else
        {
            m_pending.clear();
            return false;
        }
    }
    return true;
}
