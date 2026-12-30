#include "PresetEngine.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <unordered_set>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace GPro
{
    namespace
    {
        std::string EscapeJson(std::string_view s)
        {
            std::string out;
            out.reserve(s.size() + 8);
            for (unsigned char c : s)
            {
                switch (c)
                {
                case '"':  out += "\\\""; break;
                case '\\': out += "\\\\"; break;
                case '\b': out += "\\b";  break;
                case '\f': out += "\\f";  break;
                case '\n': out += "\\n";  break;
                case '\r': out += "\\r";  break;
                case '\t': out += "\\t";  break;
                default:
                    if (c < 0x20)
                    {
                        char buf[8];
                        std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                        out += buf;
                    }
                    else
                    {
                        out.push_back(static_cast<char>(c));
                    }
                    break;
                }
            }
            return out;
        }

        // Minimal, strict, dependency-free JSON DOM parser for preset persistence & BLE replies
        struct JsonVal
        {
            enum class Type { Null, Bool, Int, String, Array, Object };
            Type type{ Type::Null };
            bool boolVal{};
            int64_t intVal{};
            std::string strVal;
            std::vector<JsonVal> arrVal;
            std::map<std::string, JsonVal> objVal;

            JsonVal const* Get(std::string const& key) const
            {
                if (type != Type::Object) return nullptr;
                auto it = objVal.find(key);
                return it == objVal.end() ? nullptr : &it->second;
            }
        };

        class JsonParser
        {
        public:
            explicit JsonParser(std::string_view src) : m_src(src) {}

            std::optional<JsonVal> Parse()
            {
                SkipWs();
                auto val = ParseValue();
                if (!val) return std::nullopt;
                SkipWs();
                if (m_pos != m_src.size()) return std::nullopt;
                return val;
            }

        private:
            void SkipWs()
            {
                while (m_pos < m_src.size() && std::isspace(static_cast<unsigned char>(m_src[m_pos])))
                    ++m_pos;
            }

            bool Match(std::string_view lit)
            {
                if (m_src.substr(m_pos, lit.size()) == lit)
                {
                    m_pos += lit.size();
                    return true;
                }
                return false;
            }

            std::optional<JsonVal> ParseValue()
            {
                SkipWs();
                if (m_pos >= m_src.size()) return std::nullopt;
                char c = m_src[m_pos];
                if (c == '{') return ParseObject();
                if (c == '[') return ParseArray();
                if (c == '"')
                {
                    auto s = ParseString();
                    if (!s) return std::nullopt;
                    JsonVal v;
                    v.type = JsonVal::Type::String;
                    v.strVal = std::move(*s);
                    return v;
                }
                if (Match("true"))
                {
                    JsonVal v;
                    v.type = JsonVal::Type::Bool;
                    v.boolVal = true;
                    return v;
                }
                if (Match("false"))
                {
                    JsonVal v;
                    v.type = JsonVal::Type::Bool;
                    v.boolVal = false;
                    return v;
                }
                if (Match("null"))
                {
                    return JsonVal{};
                }
                if (c == '-' || std::isdigit(static_cast<unsigned char>(c)))
                {
                    return ParseNumber();
                }
                return std::nullopt;
            }

            std::optional<std::string> ParseString()
            {
                if (m_pos >= m_src.size() || m_src[m_pos] != '"') return std::nullopt;
                ++m_pos;
                std::string out;
                while (m_pos < m_src.size())
                {
                    char c = m_src[m_pos++];
                    if (c == '"') return out;
                    if (c == '\\')
                    {
                        if (m_pos >= m_src.size()) return std::nullopt;
                        char esc = m_src[m_pos++];
                        switch (esc)
                        {
                        case '"':  out.push_back('"'); break;
                        case '\\': out.push_back('\\'); break;
                        case '/':  out.push_back('/'); break;
                        case 'b':  out.push_back('\b'); break;
                        case 'f':  out.push_back('\f'); break;
                        case 'n':  out.push_back('\n'); break;
                        case 'r':  out.push_back('\r'); break;
                        case 't':  out.push_back('\t'); break;
                        case 'u':
                        {
                            if (m_pos + 4 > m_src.size()) return std::nullopt;
                            uint32_t cp = 0;
                            for (int i = 0; i < 4; ++i)
                            {
                                char h = m_src[m_pos++];
                                cp <<= 4;
                                if (h >= '0' && h <= '9') cp |= (h - '0');
                                else if (h >= 'a' && h <= 'f') cp |= (h - 'a' + 10);
                                else if (h >= 'A' && h <= 'F') cp |= (h - 'A' + 10);
                                else return std::nullopt;
                            }
                            if (cp <= 0x7F)
                            {
                                out.push_back(static_cast<char>(cp));
                            }
                            else if (cp <= 0x7FF)
                            {
                                out.push_back(static_cast<char>(0xC0 | ((cp >> 6) & 0x1F)));
                                out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
                            }
                            else
                            {
                                out.push_back(static_cast<char>(0xE0 | ((cp >> 12) & 0x0F)));
                                out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
                                out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
                            }
                            break;
                        }
                        default:
                            return std::nullopt;
                        }
                    }
                    else
                    {
                        out.push_back(c);
                    }
                }
                return std::nullopt;
            }

            std::optional<JsonVal> ParseNumber()
            {
                size_t start = m_pos;
                if (m_src[m_pos] == '-') ++m_pos;
                if (m_pos >= m_src.size() || !std::isdigit(static_cast<unsigned char>(m_src[m_pos])))
                    return std::nullopt;
                while (m_pos < m_src.size() && std::isdigit(static_cast<unsigned char>(m_src[m_pos])))
                    ++m_pos;
                bool isFloat = false;
                if (m_pos < m_src.size() && m_src[m_pos] == '.')
                {
                    isFloat = true;
                    ++m_pos;
                    while (m_pos < m_src.size() && std::isdigit(static_cast<unsigned char>(m_src[m_pos])))
                        ++m_pos;
                }
                if (m_pos < m_src.size() && (m_src[m_pos] == 'e' || m_src[m_pos] == 'E'))
                {
                    isFloat = true;
                    ++m_pos;
                    if (m_pos < m_src.size() && (m_src[m_pos] == '+' || m_src[m_pos] == '-')) ++m_pos;
                    while (m_pos < m_src.size() && std::isdigit(static_cast<unsigned char>(m_src[m_pos])))
                        ++m_pos;
                }
                std::string numStr(m_src.substr(start, m_pos - start));
                JsonVal v;
                v.type = JsonVal::Type::Int;
                try
                {
                    v.intVal = isFloat ? static_cast<int64_t>(std::stod(numStr)) : std::stoll(numStr);
                }
                catch (...)
                {
                    return std::nullopt;
                }
                return v;
            }

            std::optional<JsonVal> ParseArray()
            {
                ++m_pos; // '['
                JsonVal arr;
                arr.type = JsonVal::Type::Array;
                SkipWs();
                if (m_pos < m_src.size() && m_src[m_pos] == ']')
                {
                    ++m_pos;
                    return arr;
                }
                while (m_pos < m_src.size())
                {
                    auto item = ParseValue();
                    if (!item) return std::nullopt;
                    arr.arrVal.push_back(std::move(*item));
                    SkipWs();
                    if (m_pos < m_src.size() && m_src[m_pos] == ',')
                    {
                        ++m_pos;
                        continue;
                    }
                    if (m_pos < m_src.size() && m_src[m_pos] == ']')
                    {
                        ++m_pos;
                        return arr;
                    }
                    return std::nullopt;
                }
                return std::nullopt;
            }

            std::optional<JsonVal> ParseObject()
            {
                ++m_pos; // '{'
                JsonVal obj;
                obj.type = JsonVal::Type::Object;
                SkipWs();
                if (m_pos < m_src.size() && m_src[m_pos] == '}')
                {
                    ++m_pos;
                    return obj;
                }
                while (m_pos < m_src.size())
                {
                    SkipWs();
                    auto key = ParseString();
                    if (!key) return std::nullopt;
                    SkipWs();
                    if (m_pos >= m_src.size() || m_src[m_pos] != ':') return std::nullopt;
                    ++m_pos;
                    auto val = ParseValue();
                    if (!val) return std::nullopt;
                    obj.objVal[std::move(*key)] = std::move(*val);
                    SkipWs();
                    if (m_pos < m_src.size() && m_src[m_pos] == ',')
                    {
                        ++m_pos;
                        continue;
                    }
                    if (m_pos < m_src.size() && m_src[m_pos] == '}')
                    {
                        ++m_pos;
                        return obj;
                    }
                    return std::nullopt;
                }
                return std::nullopt;
            }

            std::string_view m_src;
            size_t m_pos{ 0 };
        };

        void WriteIntMap(std::ostringstream& os, std::map<std::string, int> const& m)
        {
            os << "{";
            bool first = true;
            for (auto const& [k, v] : m)
            {
                if (!first) os << ",";
                first = false;
                os << "\"" << EscapeJson(k) << "\":" << v;
            }
            os << "}";
        }

        void ReadIntMap(JsonVal const* node, std::map<std::string, int>& out)
        {
            if (!node || node->type != JsonVal::Type::Object) return;
            for (auto const& [k, v] : node->objVal)
            {
                if (v.type == JsonVal::Type::Int)
                    out[k] = static_cast<int>(v.intVal);
                else if (v.type == JsonVal::Type::Bool)
                    out[k] = v.boolVal ? 1 : 0;
            }
        }

        bool OptionEnabled(PresetOptions const& opts, std::string_view group)
        {
            if (group == "picture") return opts.picture;
            if (group == "display_sync") return opts.displaySync;
            if (group == "game_tools") return opts.gameTools;
            if (group == "screen_light") return opts.screenLight;
            if (group == "audio") return opts.audio;
            if (group == "input_source") return opts.inputSource;
            return true;
        }

        void WritePreset(std::ostringstream& os, PresetGroup const& p, bool forExport = false)
        {
            os << "{";
            if (!forExport)
            {
                os << "\"id\":\"" << EscapeJson(p.id) << "\",";
            }
            os << "\"name\":\"" << EscapeJson(p.name) << "\","
               << "\"icon\":\"" << EscapeJson(p.iconGlyph) << "\",";
            if (!forExport)
            {
                os << "\"showInQuickPanel\":" << (p.showInQuickPanel ? "true" : "false") << ",";
            }
            os << "\"systemHdr\":\"" << SystemHdrToString(p.systemHdr) << "\","
               << "\"options\":{"
               << "\"picture\":" << (p.options.picture ? "true" : "false") << ","
               << "\"displaySync\":" << (p.options.displaySync ? "true" : "false") << ","
               << "\"gameTools\":" << (p.options.gameTools ? "true" : "false") << ","
               << "\"screenLight\":" << (p.options.screenLight ? "true" : "false") << ","
               << "\"audio\":" << (p.options.audio ? "true" : "false") << ","
               << "\"inputSource\":" << (p.options.inputSource ? "true" : "false")
               << "}";
            if (!forExport)
            {
                os << ",\"hotkey\":{\"modifiers\":" << p.hotkey.modifiers << ",\"vk\":" << p.hotkey.vkCode << "}";
            }
            os << ",\"sdr\":";
            WriteIntMap(os, p.sdrPicture.values);
            os << ",\"hdr\":";
            WriteIntMap(os, p.hdrPicture.values);
            os << ",\"shared\":";
            WriteIntMap(os, p.sharedValues);
            os << "}";
        }

        std::optional<PresetGroup> ReadPreset(JsonVal const& node, bool requireId = true)
        {
            if (node.type != JsonVal::Type::Object) return std::nullopt;
            PresetGroup p;

            auto id = node.Get("id");
            if (requireId)
            {
                if (!id || id->type != JsonVal::Type::String || id->strVal.empty()) return std::nullopt;
                p.id = id->strVal;
            }
            else if (id && id->type == JsonVal::Type::String)
            {
                p.id = id->strVal;
            }

            auto name = node.Get("name");
            if (requireId)
            {
                if (!name || name->type != JsonVal::Type::String || name->strVal.empty()) return std::nullopt;
                p.name = name->strVal;
            }
            else
            {
                p.name = (name && name->type == JsonVal::Type::String && !name->strVal.empty())
                    ? name->strVal : "导入预设";
            }

            if (auto icon = node.Get("icon"); icon && icon->type == JsonVal::Type::String && !icon->strVal.empty())
                p.iconGlyph = icon->strVal;
            if (auto quick = node.Get("showInQuickPanel"); quick && quick->type == JsonVal::Type::Bool)
                p.showInQuickPanel = quick->boolVal;

            if (auto sh = node.Get("systemHdr"))
            {
                if (sh->type == JsonVal::Type::String)
                {
                    if (auto parsed = ParseSystemHdrString(sh->strVal))
                        p.systemHdr = *parsed;
                }
                else if (sh->type == JsonVal::Type::Int)
                {
                    int v = static_cast<int>(sh->intVal);
                    if (v >= 0 && v <= 2) p.systemHdr = static_cast<SystemHdrAction>(v);
                }
            }

            if (auto hk = node.Get("hotkey"); hk && hk->type == JsonVal::Type::Object)
            {
                if (auto m = hk->Get("modifiers"); m && m->type == JsonVal::Type::Int)
                    p.hotkey.modifiers = static_cast<uint32_t>(m->intVal);
                if (auto vk = hk->Get("vk"); vk && vk->type == JsonVal::Type::Int)
                    p.hotkey.vkCode = static_cast<uint32_t>(vk->intVal);
            }

            // Read v2 ("sdr"/"hdr") with seamless fallback to v1-Windows ("sdrPicture"/"hdrPicture")
            if (auto sdr = node.Get("sdr"))
                ReadIntMap(sdr, p.sdrPicture.values);
            else
                ReadIntMap(node.Get("sdrPicture"), p.sdrPicture.values);

            if (auto pop = node.Get("sdrPopulated"); pop && pop->type == JsonVal::Type::Bool)
                p.sdrPicture.populated = pop->boolVal;
            else
                p.sdrPicture.populated = !p.sdrPicture.values.empty();

            if (auto hdr = node.Get("hdr"))
                ReadIntMap(hdr, p.hdrPicture.values);
            else
                ReadIntMap(node.Get("hdrPicture"), p.hdrPicture.values);

            if (auto pop = node.Get("hdrPopulated"); pop && pop->type == JsonVal::Type::Bool)
                p.hdrPicture.populated = pop->boolVal;
            else
                p.hdrPicture.populated = !p.hdrPicture.values.empty();

            ReadIntMap(node.Get("shared"), p.sharedValues);

            if (auto opts = node.Get("options"); opts && opts->type == JsonVal::Type::Object)
            {
                auto getBool = [&](char const* k, bool def) {
                    auto v = opts->Get(k);
                    return (v && v->type == JsonVal::Type::Bool) ? v->boolVal : def;
                };
                p.options.picture     = getBool("picture", true);
                p.options.displaySync = getBool("displaySync", false);
                p.options.gameTools   = getBool("gameTools", false);
                p.options.screenLight = getBool("screenLight", false);
                p.options.audio       = getBool("audio", false);
                p.options.inputSource = getBool("inputSource", false);
            }
            else
            {
                p.options = InferOptionsFromPreset(p);
            }
            return p;
        }

        void SanitizePictureSlotMap(
            std::map<std::string, int> const& src,
            bool isHdr,
            std::map<std::string, int>& dst,
            MonitorModel sourceModel = MonitorModel::Auto)
        {
            dst.clear();
            for (auto const& [k, v] : src)
            {
                if (!IsPictureKey(k)) continue;
                if (auto clamped = SanitizePresetValue(k, v))
                {
                    if (!IsKeySupportedByModel(k, *clamped, sourceModel)) continue;
                    dst[k] = *clamped;
                }
            }
            if (!isHdr)
                dst.erase("hdr_tone_mapping");
            auto ctIt = dst.find("color_temp");
            if (ctIt == dst.end() || ctIt->second != 3)
            {
                dst.erase("red_gain");
                dst.erase("green_gain");
                dst.erase("blue_gain");
            }
        }

        struct ShareKeyDef { uint8_t id; char const* name; };
        constexpr ShareKeyDef kShareKeyTable[] = {
            { 1,  "picture_mode" },
            { 2,  "light_sensor" },
            { 3,  "backlight" },
            { 4,  "black_level" },
            { 5,  "contrast" },
            { 6,  "saturation" },
            { 7,  "hue" },
            { 8,  "sharpness" },
            { 9,  "color_temp" },
            { 10, "red_gain" },
            { 11, "green_gain" },
            { 12, "blue_gain" },
            { 13, "local_dimming" },
            { 14, "hdr_tone_mapping" },
            { 15, "dynamic_definition" },
            { 16, "black_stretch" },
            { 17, "memc" },
            { 18, "response_time" },
            { 19, "gamut" },
            { 32, "source" },
            { 33, "freesync" },
            { 34, "mode_320" },
            { 35, "crosshair" },
            { 36, "dynamic_crosshair" },
            { 37, "sniper_scope" },
            { 38, "sniper_night" },
            { 39, "fps_counter" },
            { 40, "fps_counter_legacy" },
            { 41, "stopwatch" },
            { 42, "game_timer" },
            { 43, "light_mode" },
            { 44, "light_brightness" },
            { 45, "light_temp" },
            { 46, "light_color" },
            { 47, "back_light_mode" },
            { 48, "back_light_color" },
            { 49, "sound_output" },
            { 50, "volume" },
            { 51, "muted" },
        };

        uint8_t LookupShareKeyId(std::string_view key)
        {
            for (auto const& e : kShareKeyTable)
                if (key == e.name) return e.id;
            return 0xFF;
        }

        char const* LookupShareKeyName(uint8_t id)
        {
            for (auto const& e : kShareKeyTable)
                if (e.id == id) return e.name;
            return nullptr;
        }

        uint8_t ModelToShareCode(MonitorModel model)
        {
            switch (model)
            {
            case MonitorModel::RedmiGPro27U_2025: return 1;
            case MonitorModel::RedmiGPro27U_2026: return 2;
            case MonitorModel::RedmiGPro32U_2026: return 3;
            case MonitorModel::Auto:
            default: return 0;
            }
        }

        MonitorModel ShareCodeToModel(uint8_t code, bool& unknownModel)
        {
            unknownModel = false;
            switch (code)
            {
            case 0: return MonitorModel::Auto;
            case 1: return MonitorModel::RedmiGPro27U_2025;
            case 2: return MonitorModel::RedmiGPro27U_2026;
            case 3: return MonitorModel::RedmiGPro32U_2026;
            default:
                if (code != 255) unknownModel = true;
                return MonitorModel::Auto;
            }
        }

        std::string TruncateUtf8Bytes(std::string_view s, size_t maxBytes)
        {
            if (s.size() <= maxBytes) return std::string(s);
            size_t len = maxBytes;
            while (len > 0 && (static_cast<unsigned char>(s[len]) & 0xC0) == 0x80)
                --len;
            return std::string(s.substr(0, len));
        }

        uint16_t Crc16CcittFalse(std::vector<uint8_t> const& data, size_t len)
        {
            uint16_t crc = 0xFFFF;
            for (size_t i = 0; i < len; ++i)
            {
                crc ^= static_cast<uint16_t>(data[i]) << 8;
                for (int b = 0; b < 8; ++b)
                {
                    if (crc & 0x8000)
                        crc = static_cast<uint16_t>((crc << 1) ^ 0x1021);
                    else
                        crc = static_cast<uint16_t>(crc << 1);
                }
            }
            return crc;
        }

        void AppendVarint(std::vector<uint8_t>& out, uint32_t value)
        {
            while (value >= 0x80)
            {
                out.push_back(static_cast<uint8_t>((value & 0x7F) | 0x80));
                value >>= 7;
            }
            out.push_back(static_cast<uint8_t>(value));
        }

        bool ReadVarint(std::vector<uint8_t> const& data, size_t& pos, size_t end, uint32_t& out)
        {
            out = 0;
            uint32_t shift = 0;
            for (int i = 0; i < 5; ++i)
            {
                if (pos >= end) return false;
                uint8_t b = data[pos++];
                if (shift == 28 && (b & 0xF0) != 0) return false;
                out |= static_cast<uint32_t>(b & 0x7F) << shift;
                if ((b & 0x80) == 0) return true;
                shift += 7;
            }
            return false;
        }

        std::string Base64UrlEncode(std::vector<uint8_t> const& data)
        {
            static constexpr char kAlphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
            std::string out;
            out.reserve((data.size() * 4 + 2) / 3);
            size_t i = 0;
            while (i + 3 <= data.size())
            {
                uint32_t triple = (static_cast<uint32_t>(data[i]) << 16) |
                                  (static_cast<uint32_t>(data[i + 1]) << 8) |
                                  static_cast<uint32_t>(data[i + 2]);
                out.push_back(kAlphabet[(triple >> 18) & 0x3F]);
                out.push_back(kAlphabet[(triple >> 12) & 0x3F]);
                out.push_back(kAlphabet[(triple >> 6) & 0x3F]);
                out.push_back(kAlphabet[triple & 0x3F]);
                i += 3;
            }
            size_t rem = data.size() - i;
            if (rem == 1)
            {
                uint32_t triple = static_cast<uint32_t>(data[i]) << 16;
                out.push_back(kAlphabet[(triple >> 18) & 0x3F]);
                out.push_back(kAlphabet[(triple >> 12) & 0x3F]);
            }
            else if (rem == 2)
            {
                uint32_t triple = (static_cast<uint32_t>(data[i]) << 16) |
                                  (static_cast<uint32_t>(data[i + 1]) << 8);
                out.push_back(kAlphabet[(triple >> 18) & 0x3F]);
                out.push_back(kAlphabet[(triple >> 12) & 0x3F]);
                out.push_back(kAlphabet[(triple >> 6) & 0x3F]);
            }
            return out;
        }

        int Base64UrlCharValue(char c)
        {
            if (c >= 'A' && c <= 'Z') return c - 'A';
            if (c >= 'a' && c <= 'z') return c - 'a' + 26;
            if (c >= '0' && c <= '9') return c - '0' + 52;
            if (c == '-') return 62;
            if (c == '_') return 63;
            return -1;
        }

        bool IsBase64UrlOrPadChar(char c)
        {
            return Base64UrlCharValue(c) >= 0 || c == '=';
        }

        std::optional<std::vector<uint8_t>> Base64UrlDecode(std::string_view input)
        {
            // Strip optional trailing '=' padding
            while (!input.empty() && input.back() == '=')
                input.remove_suffix(1);
            if (input.empty() || (input.size() % 4) == 1)
                return std::nullopt;

            std::vector<uint8_t> out;
            out.reserve((input.size() * 3) / 4);
            size_t i = 0;
            while (i + 4 <= input.size())
            {
                int a = Base64UrlCharValue(input[i]);
                int b = Base64UrlCharValue(input[i + 1]);
                int c = Base64UrlCharValue(input[i + 2]);
                int d = Base64UrlCharValue(input[i + 3]);
                if (a < 0 || b < 0 || c < 0 || d < 0) return std::nullopt;
                uint32_t triple = (static_cast<uint32_t>(a) << 18) |
                                  (static_cast<uint32_t>(b) << 12) |
                                  (static_cast<uint32_t>(c) << 6) |
                                  static_cast<uint32_t>(d);
                out.push_back(static_cast<uint8_t>((triple >> 16) & 0xFF));
                out.push_back(static_cast<uint8_t>((triple >> 8) & 0xFF));
                out.push_back(static_cast<uint8_t>(triple & 0xFF));
                i += 4;
            }
            size_t rem = input.size() - i;
            if (rem == 2)
            {
                int a = Base64UrlCharValue(input[i]);
                int b = Base64UrlCharValue(input[i + 1]);
                if (a < 0 || b < 0) return std::nullopt;
                uint32_t triple = (static_cast<uint32_t>(a) << 18) | (static_cast<uint32_t>(b) << 12);
                out.push_back(static_cast<uint8_t>((triple >> 16) & 0xFF));
            }
            else if (rem == 3)
            {
                int a = Base64UrlCharValue(input[i]);
                int b = Base64UrlCharValue(input[i + 1]);
                int c = Base64UrlCharValue(input[i + 2]);
                if (a < 0 || b < 0 || c < 0) return std::nullopt;
                uint32_t triple = (static_cast<uint32_t>(a) << 18) |
                                  (static_cast<uint32_t>(b) << 12) |
                                  (static_cast<uint32_t>(c) << 6);
                out.push_back(static_cast<uint8_t>((triple >> 16) & 0xFF));
                out.push_back(static_cast<uint8_t>((triple >> 8) & 0xFF));
            }
            return out;
        }

        void WriteShareSection(std::vector<uint8_t>& out, std::map<std::string, int> const& m)
        {
            struct Entry { uint8_t keyId; std::string keyName; uint32_t value; };
            std::vector<Entry> entries;
            entries.reserve(m.size());
            for (auto const& [k, v] : m)
            {
                if (v < 0) continue;
                uint8_t kid = LookupShareKeyId(k);
                entries.push_back({ kid, k, static_cast<uint32_t>(v) });
            }
            std::sort(entries.begin(), entries.end(), [](Entry const& a, Entry const& b) {
                if (a.keyId != b.keyId) return a.keyId < b.keyId;
                return a.keyName < b.keyName;
            });
            if (entries.size() > 64) entries.resize(64);
            out.push_back(static_cast<uint8_t>(entries.size()));
            for (auto const& e : entries)
            {
                out.push_back(e.keyId);
                if (e.keyId == 0xFF)
                {
                    std::string truncKey = TruncateUtf8Bytes(e.keyName, 255);
                    out.push_back(static_cast<uint8_t>(truncKey.size()));
                    out.insert(out.end(), truncKey.begin(), truncKey.end());
                }
                AppendVarint(out, e.value);
            }
        }

        bool ReadShareSection(std::vector<uint8_t> const& data, size_t& pos, size_t end, std::map<std::string, int>& out)
        {
            if (pos >= end) return false;
            uint8_t count = data[pos++];
            if (count > 64) return false;
            for (uint8_t i = 0; i < count; ++i)
            {
                if (pos >= end) return false;
                uint8_t keyId = data[pos++];
                std::string keyName;
                if (keyId == 0xFF)
                {
                    if (pos >= end) return false;
                    uint8_t keyLen = data[pos++];
                    if (pos + keyLen > end) return false;
                    keyName.assign(reinterpret_cast<char const*>(data.data() + pos), keyLen);
                    pos += keyLen;
                }
                else if (char const* known = LookupShareKeyName(keyId))
                {
                    keyName = known;
                }
                uint32_t val = 0;
                if (!ReadVarint(data, pos, end, val)) return false;
                if (!keyName.empty() && val <= 0x7FFFFFFFu)
                {
                    out[keyName] = static_cast<int>(val);
                }
            }
            return true;
        }

        enum class BinaryDecodeStatus { Ok, Corrupt, FutureVersion };

        BinaryDecodeStatus DecodeShareBinary(
            std::vector<uint8_t> const& data,
            PresetGroup& outPreset,
            ShareCodeMetadata& outMeta)
        {
            if (data.size() < 10) return BinaryDecodeStatus::Corrupt;
            size_t end = data.size() - 2;
            uint16_t expectedCrc = static_cast<uint16_t>((static_cast<uint16_t>(data[end]) << 8) | data[end + 1]);
            uint16_t actualCrc = Crc16CcittFalse(data, end);
            if (actualCrc != expectedCrc) return BinaryDecodeStatus::Corrupt;

            size_t pos = 0;
            uint8_t header = data[pos++];
            uint8_t version = static_cast<uint8_t>((header >> 4) & 0x0F);
            if (version == 0) return BinaryDecodeStatus::Corrupt;
            if (version > 1) return BinaryDecodeStatus::FutureVersion;

            bool hasExt = (header & 0x08) != 0;
            uint8_t sysHdr = static_cast<uint8_t>(header & 0x03);
            if (sysHdr > 2) return BinaryDecodeStatus::Corrupt;

            uint8_t modelCode = data[pos++];
            uint8_t osMajor = data[pos++];
            uint8_t optMask = data[pos++];
            uint8_t nameLen = data[pos++];
            if (nameLen > 60 || pos + nameLen > end) return BinaryDecodeStatus::Corrupt;

            PresetGroup p;
            p.systemHdr = static_cast<SystemHdrAction>(sysHdr);
            p.options.picture     = (optMask & 0x01) != 0;
            p.options.displaySync = (optMask & 0x02) != 0;
            p.options.gameTools   = (optMask & 0x04) != 0;
            p.options.screenLight = (optMask & 0x08) != 0;
            p.options.audio       = (optMask & 0x10) != 0;
            p.options.inputSource = (optMask & 0x20) != 0;
            p.name.assign(reinterpret_cast<char const*>(data.data() + pos), nameLen);
            pos += nameLen;
            if (p.name.empty()) p.name = "导入预设";

            std::map<std::string, int> sdrDiff;
            std::map<std::string, int> hdrDiff;
            std::map<std::string, int> sharedDiff;
            if (!ReadShareSection(data, pos, end, sdrDiff)) return BinaryDecodeStatus::Corrupt;
            if (!ReadShareSection(data, pos, end, hdrDiff)) return BinaryDecodeStatus::Corrupt;
            if (!ReadShareSection(data, pos, end, sharedDiff)) return BinaryDecodeStatus::Corrupt;

            if (hasExt)
            {
                while (pos < end)
                {
                    ++pos; // TLV tag (unknown tags safely skipped)
                    uint32_t extLen = 0;
                    if (!ReadVarint(data, pos, end, extLen)) return BinaryDecodeStatus::Corrupt;
                    if (extLen > end - pos) return BinaryDecodeStatus::Corrupt;
                    pos += extLen;
                }
            }
            else if (pos != end)
            {
                return BinaryDecodeStatus::Corrupt;
            }

            bool unknownModel = false;
            MonitorModel sourceModel = ShareCodeToModel(modelCode, unknownModel);
            if (p.options.picture)
            {
                p.sdrPicture.values = DefaultPictureSlotValues(sourceModel, false);
                for (auto const& [k, v] : sdrDiff) p.sdrPicture.values[k] = v;
                p.sdrPicture.populated = true;

                p.hdrPicture.values = DefaultPictureSlotValues(sourceModel, true);
                for (auto const& [k, v] : hdrDiff) p.hdrPicture.values[k] = v;
                p.hdrPicture.populated = true;
            }
            else
            {
                p.sdrPicture.values.clear();
                p.sdrPicture.populated = false;
                p.hdrPicture.values.clear();
                p.hdrPicture.populated = false;
            }

            p.sharedValues = DefaultSharedValues(sourceModel, p.options);
            for (auto const& [k, v] : sharedDiff) p.sharedValues[k] = v;

            outPreset = std::move(p);
            outMeta.sourceModel = sourceModel;
            outMeta.sourceOsMajor = static_cast<int>(osMajor);
            outMeta.unknownSourceModel = unknownModel;
            return BinaryDecodeStatus::Ok;
        }

        void PruneInactiveSharedSubkeys(std::map<std::string, int>& shared)
        {
            if (auto it = shared.find("light_mode"); it != shared.end())
            {
                int lm = it->second;
                if (lm != 0 && lm != 2) shared.erase("light_brightness");
                if (lm != 0) shared.erase("light_temp");
                if (lm != 2) shared.erase("light_color");
            }
            else
            {
                shared.erase("light_brightness");
                shared.erase("light_temp");
                shared.erase("light_color");
            }

            if (auto it = shared.find("back_light_mode"); it != shared.end())
            {
                int blm = it->second;
                if (blm != 1 && blm != 2) shared.erase("back_light_color");
            }
            else
            {
                shared.erase("back_light_color");
            }
        }

        std::map<std::string, int> DiffFromDefaults(
            std::map<std::string, int> const& full,
            std::map<std::string, int> const& defaults)
        {
            std::map<std::string, int> diff;
            for (auto const& [k, v] : full)
            {
                auto it = defaults.find(k);
                if (it == defaults.end() || it->second != v)
                    diff[k] = v;
            }
            return diff;
        }

        size_t FindPrefixCaseInsensitive(std::string_view text, size_t from)
        {
            static constexpr char kPrefixLower[] = "gprou:";
            constexpr size_t kLen = 6;
            if (text.size() < kLen || from + kLen > text.size()) return std::string_view::npos;
            for (size_t i = from; i + kLen <= text.size(); ++i)
            {
                bool match = true;
                for (size_t j = 0; j < kLen; ++j)
                {
                    if (std::tolower(static_cast<unsigned char>(text[i + j])) != kPrefixLower[j])
                    {
                        match = false;
                        break;
                    }
                }
                if (match) return i;
            }
            return std::string_view::npos;
        }

        bool FilterPresetForImport(
            PresetGroup const& rawPreset,
            MonitorModel targetModel,
            PresetGroup& outClean,
            int& outDroppedUnsupported,
            std::string& outError)
        {
            size_t originalCount = rawPreset.sdrPicture.values.size() +
                                   rawPreset.hdrPicture.values.size() +
                                   rawPreset.sharedValues.size();
            if (originalCount == 0)
            {
                outError = "预设不包含有效参数";
                return false;
            }

            PresetGroup clean;
            clean.name = rawPreset.name.empty() ? "导入预设" : rawPreset.name;
            clean.iconGlyph = rawPreset.iconGlyph.empty() ? "E7F4" : rawPreset.iconGlyph;
            clean.showInQuickPanel = true;
            clean.systemHdr = rawPreset.systemHdr;
            clean.options = rawPreset.options;
            clean.hotkey = {};

            int droppedUnsupported = 0;

            auto filterSlot = [&](std::map<std::string, int> const& src, bool isHdr, std::map<std::string, int>& dst) {
                for (auto const& [k, v] : src)
                {
                    if (!IsPictureKey(k)) continue;
                    auto clamped = SanitizePresetValue(k, v);
                    if (!clamped) continue;
                    if (clean.options.picture && !IsKeySupportedByModel(k, *clamped, targetModel))
                    {
                        ++droppedUnsupported;
                        continue;
                    }
                    if (!clean.options.picture) continue;
                    dst[k] = *clamped;
                }
                if (!isHdr)
                    dst.erase("hdr_tone_mapping");
                auto ctIt = dst.find("color_temp");
                if (ctIt == dst.end() || ctIt->second != 3)
                {
                    dst.erase("red_gain");
                    dst.erase("green_gain");
                    dst.erase("blue_gain");
                }
            };

            filterSlot(rawPreset.sdrPicture.values, false, clean.sdrPicture.values);
            filterSlot(rawPreset.hdrPicture.values, true, clean.hdrPicture.values);
            clean.sdrPicture.populated = !clean.sdrPicture.values.empty();
            clean.hdrPicture.populated = !clean.hdrPicture.values.empty();

            for (auto const& [k, v] : rawPreset.sharedValues)
            {
                auto group = KeyOptionGroup(k);
                if (group == "picture") continue;
                if (!OptionEnabled(clean.options, group)) continue;
                auto clamped = SanitizePresetValue(k, v);
                if (!clamped) continue;
                if (!IsKeySupportedByModel(k, *clamped, targetModel))
                {
                    ++droppedUnsupported;
                    continue;
                }
                clean.sharedValues[k] = *clamped;
            }
            PruneInactiveSharedSubkeys(clean.sharedValues);

            size_t keptCount = clean.sdrPicture.values.size() +
                               clean.hdrPicture.values.size() +
                               clean.sharedValues.size();
            if (keptCount == 0)
            {
                outError = (droppedUnsupported > 0)
                    ? "当前机型不支持该预设中的任何参数"
                    : "预设不包含有效参数";
                return false;
            }

            outClean = std::move(clean);
            outDroppedUnsupported = droppedUnsupported;
            return true;
        }
    }

    std::string HotkeyBinding::FormatUtf8() const
    {
        if (Empty()) return "未绑定";
        std::string out;
        if (modifiers & kModControl) out += "Ctrl+";
        if (modifiers & kModAlt) out += "Alt+";
        if (modifiers & kModShift) out += "Shift+";
        if (modifiers & kModWin) out += "Win+";
        if (vkCode >= '0' && vkCode <= '9')
            out.push_back(static_cast<char>(vkCode));
        else if (vkCode >= 'A' && vkCode <= 'Z')
            out.push_back(static_cast<char>(vkCode));
        else if (vkCode >= 0x70 && vkCode <= 0x7B)
            out += "F" + std::to_string(vkCode - 0x70 + 1);
        else
            out += "VK" + std::to_string(vkCode);
        return out;
    }

    std::string_view KeyOptionGroup(std::string_view key)
    {
        if (key == "source") return "input_source";
        if (key == "freesync" || key == "mode_320") return "display_sync";
        if (key == "crosshair" || key == "dynamic_crosshair" || key == "sniper_scope" ||
            key == "sniper_night" || key == "fps_counter" || key == "fps_counter_legacy" ||
            key == "black_stretch" || key == "stopwatch" || key == "game_timer")
            return "game_tools";
        if (key == "light_mode" || key == "light_brightness" || key == "light_temp" ||
            key == "light_color" || key == "back_light_mode" || key == "back_light_color")
            return "screen_light";
        if (key == "sound_output" || key == "volume" || key == "muted")
            return "audio";
        return "picture";
    }

    bool IsPictureKey(std::string_view key)
    {
        return KeyOptionGroup(key) == "picture";
    }

    char const* SystemHdrToString(SystemHdrAction action)
    {
        switch (action)
        {
        case SystemHdrAction::ForceSdr: return "sdr";
        case SystemHdrAction::ForceHdr: return "hdr";
        case SystemHdrAction::Unchanged:
        default: return "unchanged";
        }
    }

    std::optional<SystemHdrAction> ParseSystemHdrString(std::string_view s)
    {
        if (s == "unchanged") return SystemHdrAction::Unchanged;
        if (s == "sdr") return SystemHdrAction::ForceSdr;
        if (s == "hdr") return SystemHdrAction::ForceHdr;
        return std::nullopt;
    }

    std::optional<int> SanitizePresetValue(std::string_view key, int rawValue)
    {
        if (key == "picture_mode")
            return (rawValue >= 0 && rawValue <= 76) ? std::optional<int>(rawValue) : std::nullopt;
        if (key == "light_sensor" || key == "dynamic_definition" || key == "freesync" ||
            key == "mode_320" || key == "dynamic_crosshair" || key == "sniper_night" ||
            key == "fps_counter_legacy" || key == "stopwatch" || key == "muted")
            return std::clamp(rawValue, 0, 1);
        if (key == "backlight")
            return std::clamp(rawValue, 1, 100);
        if (key == "black_level" || key == "contrast" || key == "saturation" ||
            key == "hue" || key == "sharpness" || key == "volume")
            return std::clamp(rawValue, 0, 100);
        if (key == "color_temp")
        {
            switch (rawValue)
            {
            case 0: case 1: case 2: case 3: case 4: case 5: case 8:
                return rawValue;
            default:
                return std::nullopt;
            }
        }
        if (key == "red_gain" || key == "green_gain" || key == "blue_gain")
            return std::clamp(rawValue, 524, 1524);
        if (key == "local_dimming" || key == "hdr_tone_mapping" || key == "black_stretch")
            return std::clamp(rawValue, 0, 3);
        if (key == "memc" || key == "light_mode" || key == "light_color")
            return std::clamp(rawValue, 0, 4);
        if (key == "response_time")
            return std::clamp(rawValue, 1, 3);
        if (key == "gamut")
            return std::clamp(rawValue, 0, 7);
        if (key == "source")
            return IsValidSource(rawValue) ? std::optional<int>(rawValue) : std::nullopt;
        if (key == "crosshair" || key == "back_light_mode")
            return std::clamp(rawValue, 0, 5);
        if (key == "sniper_scope")
        {
            switch (rawValue)
            {
            case 0: case 1: case 3: case 5: case 7: case 10:
                return rawValue;
            default:
                return std::nullopt;
            }
        }
        if (key == "fps_counter" || key == "light_temp")
            return std::clamp(rawValue, 0, 2);
        if (key == "game_timer")
        {
            switch (rawValue)
            {
            case 0: case 60: case 300: case 1800: case 3600:
                return rawValue;
            default:
                return std::nullopt;
            }
        }
        if (key == "light_brightness")
            return std::clamp(rawValue, 0, 14);
        if (key == "back_light_color")
            return std::clamp(rawValue, 0, 11);
        if (key == "sound_output")
        {
            switch (rawValue)
            {
            case 0: case 5: case 8:
                return rawValue;
            default:
                return std::nullopt;
            }
        }
        return std::nullopt;
    }

    bool IsKeySupportedByModel(std::string_view key, int value, MonitorModel targetModel)
    {
        if (targetModel == MonitorModel::Auto) return true;
        auto caps = CapabilitiesFor(targetModel);
        if (key == "dynamic_definition") return caps.hasDynamicDefinition;
        if (key == "black_stretch") return caps.hasBlackStretch;
        if (key == "game_timer") return caps.hasGameTimer;
        if (key == "stopwatch") return caps.hasStopwatch;
        if (key == "fps_counter") return !caps.fpsBinaryOnly;
        if (key == "fps_counter_legacy") return caps.fpsBinaryOnly;
        if (key == "light_mode" || key == "light_brightness" || key == "light_temp" || key == "light_color")
            return !caps.hasBackRgbLight;
        if (key == "back_light_mode" || key == "back_light_color")
            return caps.hasBackRgbLight;
        if (key == "source" && value == 30) return caps.hasUsbC;
        if (key == "sound_output" && value == 8) return caps.hasEarc;
        return true;
    }

    PresetOptions InferOptionsFromPreset(PresetGroup const& preset)
    {
        PresetOptions opts{ false, false, false, false, false, false };
        opts.picture = !preset.sdrPicture.values.empty() || !preset.hdrPicture.values.empty();
        for (auto const& [k, v] : preset.sharedValues)
        {
            (void)v;
            auto group = KeyOptionGroup(k);
            if (group == "display_sync") opts.displaySync = true;
            else if (group == "game_tools") opts.gameTools = true;
            else if (group == "screen_light") opts.screenLight = true;
            else if (group == "audio") opts.audio = true;
            else if (group == "input_source") opts.inputSource = true;
        }
        if (!opts.picture && !opts.displaySync && !opts.gameTools &&
            !opts.screenLight && !opts.audio && !opts.inputSource)
        {
            opts.picture = true;
        }
        return opts;
    }

    std::map<std::string, int> DefaultPictureSlotValues(MonitorModel model, bool isHdr)
    {
        std::map<std::string, int> out = {
            { "picture_mode", isHdr ? 18 : 14 },
            { "light_sensor", 0 },
            { "backlight", isHdr ? 80 : 50 },
            { "black_level", 50 },
            { "contrast", 50 },
            { "saturation", 50 },
            { "hue", 50 },
            { "sharpness", 0 },
            { "color_temp", 1 },
            { "local_dimming", isHdr ? 2 : 0 },
            { "memc", 0 },
            { "response_time", 2 },
            { "gamut", 0 },
        };
        if (isHdr)
            out["hdr_tone_mapping"] = 0;
        if (model != MonitorModel::Auto && CapabilitiesFor(model).hasDynamicDefinition)
            out["dynamic_definition"] = 0;
        return out;
    }

    std::map<std::string, int> DefaultSharedValues(MonitorModel model, PresetOptions const& options)
    {
        std::map<std::string, int> out;
        if (options.displaySync)
        {
            out["freesync"] = 0;
            out["mode_320"] = 0;
        }
        if (options.gameTools)
        {
            out["crosshair"] = 0;
            out["dynamic_crosshair"] = 0;
            out["sniper_scope"] = 0;
            out["sniper_night"] = 0;
            if (model != MonitorModel::Auto)
            {
                auto caps = CapabilitiesFor(model);
                if (!caps.fpsBinaryOnly) out["fps_counter"] = 0;
                if (caps.fpsBinaryOnly) out["fps_counter_legacy"] = 0;
                if (caps.hasGameTimer) out["game_timer"] = 0;
                if (caps.hasBlackStretch) out["black_stretch"] = 0;
                if (caps.hasStopwatch) out["stopwatch"] = 0;
            }
        }
        if (options.screenLight && model != MonitorModel::Auto)
        {
            if (CapabilitiesFor(model).hasBackRgbLight)
                out["back_light_mode"] = 0;
            else
                out["light_mode"] = 4;
        }
        if (options.audio)
        {
            out["sound_output"] = 0;
            out["volume"] = 20;
            out["muted"] = 0;
        }
        if (options.inputSource)
        {
            out["source"] = 29;
        }
        return out;
    }

    PresetGroup SanitizePresetForExport(PresetGroup const& preset, MonitorModel sourceModel)
    {
        PresetGroup out = preset;
        out.id.clear();
        out.hotkey = {};
        if (!out.options.picture)
        {
            out.sdrPicture.values.clear();
            out.sdrPicture.populated = false;
            out.hdrPicture.values.clear();
            out.hdrPicture.populated = false;
        }
        else
        {
            std::map<std::string, int> sdrClean;
            std::map<std::string, int> hdrClean;
            SanitizePictureSlotMap(out.sdrPicture.values, false, sdrClean, sourceModel);
            SanitizePictureSlotMap(out.hdrPicture.values, true, hdrClean, sourceModel);
            out.sdrPicture.values = std::move(sdrClean);
            out.sdrPicture.populated = !out.sdrPicture.values.empty();
            out.hdrPicture.values = std::move(hdrClean);
            out.hdrPicture.populated = !out.hdrPicture.values.empty();
        }

        std::map<std::string, int> sharedClean;
        for (auto const& [k, v] : out.sharedValues)
        {
            auto group = KeyOptionGroup(k);
            if (group == "picture" || !OptionEnabled(out.options, group)) continue;
            if (auto clamped = SanitizePresetValue(k, v))
            {
                if (!IsKeySupportedByModel(k, *clamped, sourceModel)) continue;
                sharedClean[k] = *clamped;
            }
        }
        PruneInactiveSharedSubkeys(sharedClean);
        out.sharedValues = std::move(sharedClean);
        return out;
    }

    PictureSlot CapturePictureSlot(MonitorState const& state, bool isHdr, MonitorModel model)
    {
        PictureSlot slot;
        slot.populated = true;
        int mode = ResolveTargetPictureMode(state.pictureMode, isHdr);
        slot.values["picture_mode"] = mode;
        slot.values["light_sensor"] = state.lightSensor ? 1 : 0;
        slot.values["backlight"] = std::clamp(state.backlight > 0 ? state.backlight : 50, 1, 100);
        slot.values["black_level"] = std::clamp(state.blackLevel, 0, 100);
        slot.values["contrast"] = std::clamp(state.contrast, 0, 100);
        slot.values["saturation"] = std::clamp(state.saturation, 0, 100);
        slot.values["hue"] = std::clamp(state.hue, 0, 100);
        slot.values["sharpness"] = std::clamp(state.sharpness, 0, 100);
        slot.values["color_temp"] = state.colorTemp;
        if (state.colorTemp == 3)
        {
            slot.values["red_gain"] = std::clamp(state.redGain, 524, 1524);
            slot.values["green_gain"] = std::clamp(state.greenGain, 524, 1524);
            slot.values["blue_gain"] = std::clamp(state.blueGain, 524, 1524);
        }
        slot.values["local_dimming"] = std::clamp(state.localDimming, 0, 3);
        if (isHdr || IsHdrPictureMode(mode))
            slot.values["hdr_tone_mapping"] = std::clamp(state.hdrToneMapping, 0, 3);
        slot.values["dynamic_definition"] = state.dynamicDefinition ? 1 : 0;
        slot.values["memc"] = std::clamp(state.memc, 0, 4);
        slot.values["response_time"] = std::clamp(state.responseTime, 1, 3);
        slot.values["gamut"] = std::clamp(state.gamut, 0, 7);
        if (model != MonitorModel::Auto)
        {
            for (auto it = slot.values.begin(); it != slot.values.end(); )
            {
                if (!IsKeySupportedByModel(it->first, it->second, model))
                    it = slot.values.erase(it);
                else
                    ++it;
            }
        }
        return slot;
    }

    std::map<std::string, int> CaptureSharedValues(MonitorState const& state, MonitorModel model)
    {
        std::map<std::string, int> shared;
        if (IsValidSource(state.source))
            shared["source"] = state.source;
        shared["freesync"] = state.freesync ? 1 : 0;
        shared["mode_320"] = state.mode320 ? 1 : 0;
        shared["crosshair"] = std::clamp(state.crosshair, 0, 5);
        shared["dynamic_crosshair"] = state.dynamicCrosshair ? 1 : 0;
        shared["sniper_scope"] = state.sniperScope;
        shared["sniper_night"] = state.sniperNight ? 1 : 0;
        shared["fps_counter"] = std::clamp(state.fpsCounter, 0, 2);
        if (state.fpsCounterLegacy >= 0)
            shared["fps_counter_legacy"] = state.fpsCounterLegacy ? 1 : 0;
        if (state.blackStretch >= 0)
            shared["black_stretch"] = std::clamp(state.blackStretch, 0, 3);
        shared["stopwatch"] = state.stopwatch ? 1 : 0;
        shared["game_timer"] = state.gameTimer;
        shared["light_mode"] = std::clamp(state.lightMode, 0, 4);
        shared["light_brightness"] = std::clamp(state.lightBrightness, 0, 14);
        shared["light_temp"] = std::clamp(state.lightTemp, 0, 2);
        shared["light_color"] = std::clamp(state.lightColor, 0, 4);
        if (state.backLightMode >= 0)
            shared["back_light_mode"] = std::clamp(state.backLightMode, 0, 5);
        if (state.backLightColor >= 0)
            shared["back_light_color"] = std::clamp(state.backLightColor, 0, 11);
        shared["sound_output"] = state.soundOutput;
        shared["volume"] = std::clamp(state.volume, 0, 100);
        shared["muted"] = state.muted ? 1 : 0;
        if (model != MonitorModel::Auto)
        {
            for (auto it = shared.begin(); it != shared.end(); )
            {
                if (!IsKeySupportedByModel(it->first, it->second, model))
                    it = shared.erase(it);
                else
                    ++it;
            }
        }
        PruneInactiveSharedSubkeys(shared);
        return shared;
    }

    std::map<std::string, int> ComposePresetPayload(PresetGroup const& preset, bool isHdr, MonitorModel model)
    {
        std::map<std::string, int> out;

        // 1. Include enabled shared groups
        for (auto const& [key, value] : preset.sharedValues)
        {
            auto group = KeyOptionGroup(key);
            if (group != "picture" && OptionEnabled(preset.options, group))
            {
                out[key] = value;
            }
        }

        // 2. Include SDR or HDR picture slot strictly isolated (never leaking SDR backlight into HDR!)
        if (preset.options.picture)
        {
            auto const& preferred = isHdr ? preset.hdrPicture : preset.sdrPicture;
            auto const& fallback  = isHdr ? preset.sdrPicture : preset.hdrPicture;

            if (preferred.populated && !preferred.values.empty())
            {
                for (auto const& [k, v] : preferred.values)
                {
                    if (IsPictureKey(k))
                        out[k] = (k == "picture_mode") ? ResolveTargetPictureMode(v, isHdr) : v;
                }
            }
            else if (fallback.populated && !fallback.values.empty())
            {
                // Cross-slot fallback: route ONLY picture_mode to the active SDR/HDR pool
                auto it = fallback.values.find("picture_mode");
                if (it != fallback.values.end())
                    out["picture_mode"] = ResolveTargetPictureMode(it->second, isHdr);
            }
        }

        // Ensure color_gains only apply when color_temp == 3 (custom)
        auto ctIt = out.find("color_temp");
        if (ctIt == out.end() || ctIt->second != 3)
        {
            out.erase("red_gain");
            out.erase("green_gain");
            out.erase("blue_gain");
        }

        // Ensure hdr_tone_mapping only applies in HDR mode
        auto pmIt = out.find("picture_mode");
        int effectiveMode = pmIt != out.end() ? pmIt->second : (isHdr ? 18 : 14);
        if (!IsHdrPictureMode(effectiveMode))
        {
            out.erase("hdr_tone_mapping");
        }

        if (model != MonitorModel::Auto)
        {
            for (auto it = out.begin(); it != out.end(); )
            {
                if (!IsKeySupportedByModel(it->first, it->second, model))
                    it = out.erase(it);
                else
                    ++it;
            }
        }

        return out;
    }

    std::map<std::string, int> ComposePictureSlotPayload(PresetGroup const& preset, bool isHdr, MonitorModel model)
    {
        PresetGroup picOnly = preset;
        picOnly.options.displaySync = false;
        picOnly.options.gameTools = false;
        picOnly.options.screenLight = false;
        picOnly.options.audio = false;
        picOnly.options.inputSource = false;
        return ComposePresetPayload(picOnly, isHdr, model);
    }

    std::string SerializePayloadJson(std::map<std::string, int> const& payload)
    {
        std::ostringstream os;
        WriteIntMap(os, payload);
        return os.str();
    }

    std::vector<std::string> CanonicalApplyOrder()
    {
        return {
            "source",
            "freesync",
            "mode_320",
            "picture_mode",
            "light_sensor",
            "backlight",
            "black_level",
            "contrast",
            "saturation",
            "hue",
            "sharpness",
            "color_temp",
            "red_gain",
            "green_gain",
            "blue_gain",
            "local_dimming",
            "hdr_tone_mapping",
            "dynamic_definition",
            "black_stretch",
            "memc",
            "response_time",
            "gamut",
            "crosshair",
            "dynamic_crosshair",
            "sniper_scope",
            "sniper_night",
            "fps_counter",
            "stopwatch",
            "game_timer",
            "light_mode",
            "sound_output",
            "volume",
            "muted",
        };
    }

    PresetStore::PresetStore()
    {
        LoadDefaults();
    }

    void PresetStore::LoadDefaults(MonitorModel model)
    {
        m_presets.clear();
        m_baseline.reset();
        m_activePresetId.clear();

        auto makePreset = [model](
            char const* id,
            char const* name,
            char const* iconGlyph,
            SystemHdrAction systemHdr,
            PresetOptions const& opts,
            HotkeyBinding const& hotkey,
            std::initializer_list<std::pair<char const*, int>> sdrOverrides,
            std::initializer_list<std::pair<char const*, int>> hdrOverrides,
            std::initializer_list<std::pair<char const*, int>> sharedOverrides)
        {
            PresetGroup p;
            p.id = id;
            p.name = name;
            p.iconGlyph = iconGlyph;
            p.systemHdr = systemHdr;
            p.options = opts;
            p.hotkey = hotkey;
            p.sdrPicture.populated = true;
            p.sdrPicture.values = DefaultPictureSlotValues(model, false);
            for (auto const& [k, v] : sdrOverrides) p.sdrPicture.values[k] = v;
            p.hdrPicture.populated = true;
            p.hdrPicture.values = DefaultPictureSlotValues(model, true);
            for (auto const& [k, v] : hdrOverrides) p.hdrPicture.values[k] = v;
            p.sharedValues = DefaultSharedValues(model, opts);
            for (auto const& [k, v] : sharedOverrides) p.sharedValues[k] = v;
            PruneInactiveSharedSubkeys(p.sharedValues);
            return p;
        };

        auto caps = CapabilitiesFor(model);
        bool knownModel = (model != MonitorModel::Auto);

        // 1. 日常办公 (Office / Coding)
        {
            PresetOptions opts{ true, true, true, true, false, false };
            auto p = makePreset(
                "office", "日常办公", "E7F4", SystemHdrAction::Unchanged, opts, { kModControl | kModAlt, '1' },
                { { "backlight", 45 }, { "gamut", 3 } },
                { { "backlight", 65 } },
                {});
            if (knownModel && !caps.hasBackRgbLight)
            {
                p.sharedValues["light_mode"] = 0;
                p.sharedValues["light_brightness"] = 8;
                p.sharedValues["light_temp"] = 1;
            }
            PruneInactiveSharedSubkeys(p.sharedValues);
            m_presets.push_back(std::move(p));
        }

        // 2. FPS 竞技 (Competitive Gaming)
        {
            PresetOptions opts{ true, true, true, true, false, false };
            auto p = makePreset(
                "fps_game", "FPS 竞技", "E7FC", SystemHdrAction::Unchanged, opts, { kModControl | kModAlt, '2' },
                {
                    { "picture_mode", 10 }, { "backlight", 80 }, { "local_dimming", 1 },
                    { "color_temp", 0 }, { "response_time", 3 },
                    { "black_level", 55 }, { "contrast", 55 }, { "saturation", 55 }
                },
                {
                    { "picture_mode", 16 }, { "backlight", 100 }, { "local_dimming", 3 },
                    { "response_time", 3 }, { "hdr_tone_mapping", 1 }
                },
                { { "freesync", 1 }, { "crosshair", 1 }, { "dynamic_crosshair", 1 } });
            if (knownModel)
            {
                if (caps.fpsBinaryOnly) p.sharedValues["fps_counter_legacy"] = 1;
                else p.sharedValues["fps_counter"] = 1;
                if (caps.hasBackRgbLight) p.sharedValues["back_light_mode"] = 5;
                else p.sharedValues["light_mode"] = 1;
            }
            PruneInactiveSharedSubkeys(p.sharedValues);
            m_presets.push_back(std::move(p));
        }

        // 3. HDR 影院 (Cinema / HDR Media)
        {
            PresetOptions opts{ true, true, true, true, false, false };
            auto p = makePreset(
                "cinema", "HDR 影院", "E714", SystemHdrAction::ForceHdr, opts, { kModControl | kModAlt, '3' },
                {
                    { "picture_mode", 9 }, { "backlight", 65 }, { "local_dimming", 3 },
                    { "color_temp", 2 }, { "gamut", 6 }, { "memc", 1 }
                },
                { { "picture_mode", 17 }, { "backlight", 100 }, { "local_dimming", 3 }, { "color_temp", 2 } },
                {});
            if (knownModel)
            {
                if (caps.hasBackRgbLight) p.sharedValues["back_light_mode"] = 5;
                else p.sharedValues["light_mode"] = 1;
            }
            PruneInactiveSharedSubkeys(p.sharedValues);
            m_presets.push_back(std::move(p));
        }

        // 4. 夜间护眼 (Night Reading)
        {
            PresetOptions opts{ true, false, false, true, false, false };
            auto p = makePreset(
                "night", "夜间护眼", "E708", SystemHdrAction::Unchanged, opts, { kModControl | kModAlt, '4' },
                {
                    { "backlight", 18 }, { "local_dimming", 1 }, { "color_temp", 2 },
                    { "gamut", 3 }, { "black_level", 48 }, { "contrast", 48 }
                },
                { { "backlight", 30 }, { "color_temp", 2 } },
                {});
            if (knownModel)
            {
                if (!caps.hasBackRgbLight)
                {
                    p.sharedValues["light_mode"] = 0;
                    p.sharedValues["light_brightness"] = 4;
                    p.sharedValues["light_temp"] = 2;
                }
                else
                {
                    p.sharedValues["back_light_mode"] = 1;
                    p.sharedValues["back_light_color"] = 6;
                }
            }
            PruneInactiveSharedSubkeys(p.sharedValues);
            m_presets.push_back(std::move(p));
        }
    }

    std::string PresetStore::SaveToJson() const
    {
        std::ostringstream os;
        os << "{\"version\":2,"
           << "\"activePresetId\":\"" << EscapeJson(m_activePresetId) << "\",";
        if (m_baseline)
        {
            os << "\"baseline\":";
            WritePreset(os, *m_baseline, false);
            os << ",";
        }
        os << "\"presets\":[";
        for (size_t i = 0; i < m_presets.size(); ++i)
        {
            if (i > 0) os << ",";
            WritePreset(os, m_presets[i], false);
        }
        os << "]}";
        return os.str();
    }

    bool PresetStore::LoadFromJson(std::string const& jsonText)
    {
        JsonParser parser(jsonText);
        auto root = parser.Parse();
        if (!root || root->type != JsonVal::Type::Object) return false;

        auto list = root->Get("presets");
        if (!list || list->type != JsonVal::Type::Array) return false;

        int version = 1;
        if (auto ver = root->Get("version"); ver && ver->type == JsonVal::Type::Int)
            version = static_cast<int>(ver->intVal);

        std::vector<PresetGroup> parsed;
        std::unordered_set<std::string> seenIds;
        for (auto const& item : list->arrVal)
        {
            auto p = ReadPreset(item, true);
            if (p && seenIds.insert(p->id).second)
                parsed.push_back(std::move(*p));
        }

        m_presets = std::move(parsed);
        m_baseline.reset();
        if (auto base = root->Get("baseline"))
            m_baseline = ReadPreset(*base, true);

        m_activePresetId.clear();
        if (auto act = root->Get("activePresetId"); act && act->type == JsonVal::Type::String)
        {
            if (FindById(act->strVal))
                m_activePresetId = act->strVal;
        }
        m_loadedVersion = version;
        return true;
    }

    bool PresetStore::LoadFromFile(std::string const& path)
    {
        auto fsPath = std::filesystem::u8path(path);
        std::ifstream file(fsPath, std::ios::binary);
        if (!file) return false;
        std::ostringstream ss;
        ss << file.rdbuf();
        file.close();
        std::string rawText = ss.str();
        if (!LoadFromJson(rawText)) return false;

        if (m_loadedVersion < 2)
        {
            std::error_code ec;
            std::string bakName = fsPath.stem().u8string() + ".v1.bak" + fsPath.extension().u8string();
            auto bakPath = fsPath.parent_path() / std::filesystem::u8path(bakName);
            if (!std::filesystem::exists(bakPath, ec))
            {
                std::ofstream bak(bakPath, std::ios::binary | std::ios::trunc);
                if (bak)
                {
                    bak.write(rawText.data(), static_cast<std::streamsize>(rawText.size()));
                    bak.flush();
                }
            }
            if (SaveToFile(path))
                m_loadedVersion = 2;
        }
        return true;
    }

    bool PresetStore::SaveToFile(std::string const& path) const
    {
        auto dstPath = std::filesystem::u8path(path);
        auto tmpPath = std::filesystem::u8path(path + ".tmp");
        {
            std::ofstream file(tmpPath, std::ios::binary | std::ios::trunc);
            if (!file) return false;
            auto text = SaveToJson();
            file.write(text.data(), static_cast<std::streamsize>(text.size()));
            file.flush();
            if (!file.good()) return false;
        }
#ifdef _WIN32
        return MoveFileExW(tmpPath.c_str(), dstPath.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
        std::error_code ec;
        std::filesystem::rename(tmpPath, dstPath, ec);
        return !ec;
#endif
    }

    std::string PresetStore::ExportPresetsToJson(
        std::vector<std::string> const& ids, MonitorModel sourceModel, int sourceOsMajor) const
    {
        std::vector<PresetGroup> items;
        if (ids.empty())
        {
            items.reserve(m_presets.size());
            for (auto const& p : m_presets)
                items.push_back(SanitizePresetForExport(p, sourceModel));
        }
        else
        {
            items.reserve(ids.size());
            for (auto const& id : ids)
            {
                if (auto const* p = FindById(id))
                    items.push_back(SanitizePresetForExport(*p, sourceModel));
            }
        }

        std::ostringstream os;
        os << "{\"format\":\"gpro-presets\",\"version\":2,"
           << "\"sourceModel\":\"" << EscapeJson(MonitorModelKey(sourceModel)) << "\",";
        if (sourceOsMajor > 0)
        {
            int clampedOs = std::clamp(sourceOsMajor, 1, 255);
            os << "\"sourceOs\":\"OS" << clampedOs << "\",";
        }
        os << "\"presets\":[";
        for (size_t i = 0; i < items.size(); ++i)
        {
            if (i > 0) os << ",";
            WritePreset(os, items[i], true);
        }
        os << "]}";
        return os.str();
    }

    std::string PresetStore::EncodeShareCode(
        PresetGroup const& preset, MonitorModel sourceModel, int sourceOsMajor)
    {
        PresetGroup clean = SanitizePresetForExport(preset, sourceModel);
        std::vector<uint8_t> bin;
        bin.reserve(128);

        // Byte 0: [version:4=1][hasExt:1=0][reserved:1=0][sysHdr:2]
        uint8_t sysHdr = static_cast<uint8_t>(static_cast<int>(clean.systemHdr) & 0x03);
        uint8_t header = static_cast<uint8_t>((1 << 4) | sysHdr);
        bin.push_back(header);

        // Byte 1: modelCode (0..255), Byte 2: osMajor (0..255)
        bin.push_back(ModelToShareCode(sourceModel));
        bin.push_back(static_cast<uint8_t>(std::clamp(sourceOsMajor, 0, 255)));

        // Byte 3: optionsMask
        uint8_t optMask = 0;
        if (clean.options.picture)     optMask |= 0x01;
        if (clean.options.displaySync) optMask |= 0x02;
        if (clean.options.gameTools)   optMask |= 0x04;
        if (clean.options.screenLight) optMask |= 0x08;
        if (clean.options.audio)       optMask |= 0x10;
        if (clean.options.inputSource) optMask |= 0x20;
        bin.push_back(optMask);

        std::string truncName = TruncateUtf8Bytes(clean.name, 60);
        bin.push_back(static_cast<uint8_t>(truncName.size()));
        bin.insert(bin.end(), truncName.begin(), truncName.end());

        std::map<std::string, int> sdrDiff;
        std::map<std::string, int> hdrDiff;
        if (clean.options.picture)
        {
            sdrDiff = DiffFromDefaults(clean.sdrPicture.values, DefaultPictureSlotValues(sourceModel, false));
            hdrDiff = DiffFromDefaults(clean.hdrPicture.values, DefaultPictureSlotValues(sourceModel, true));
        }
        auto sharedDiff = DiffFromDefaults(clean.sharedValues, DefaultSharedValues(sourceModel, clean.options));

        WriteShareSection(bin, sdrDiff);
        WriteShareSection(bin, hdrDiff);
        WriteShareSection(bin, sharedDiff);

        uint16_t crc = Crc16CcittFalse(bin, bin.size());
        bin.push_back(static_cast<uint8_t>((crc >> 8) & 0xFF));
        bin.push_back(static_cast<uint8_t>(crc & 0xFF));

        return "GPROU:" + Base64UrlEncode(bin);
    }

    std::string PresetStore::ExportShareCode(
        std::string_view id, MonitorModel sourceModel, int sourceOsMajor) const
    {
        auto const* p = FindById(id);
        if (!p) return {};
        return EncodeShareCode(*p, sourceModel, sourceOsMajor);
    }

    std::string PresetStore::FormatShareText(
        std::string_view presetName, std::string_view shareCode, MonitorModel sourceModel)
    {
        if (shareCode.empty()) return {};
        std::string cleanName;
        cleanName.reserve(presetName.size());
        for (char c : presetName)
            cleanName.push_back((c == '\r' || c == '\n') ? ' ' : c);
        size_t first = cleanName.find_first_not_of(" \t");
        if (first == std::string::npos)
        {
            cleanName = "未命名预设";
        }
        else
        {
            size_t last = cleanName.find_last_not_of(" \t");
            cleanName = cleanName.substr(first, last - first + 1);
        }
        if (sourceModel != MonitorModel::Auto)
        {
            return "【" + std::string(MonitorModelDisplayNameUtf8(sourceModel)) +
                " · " + cleanName + "】 " + std::string(shareCode);
        }
        return "【" + cleanName + "】 " + std::string(shareCode);
    }

    std::string PresetStore::ExportShareText(
        std::string_view id, MonitorModel sourceModel, int sourceOsMajor) const
    {
        auto const* p = FindById(id);
        if (!p) return {};
        std::string code = EncodeShareCode(*p, sourceModel, sourceOsMajor);
        return FormatShareText(p->name, code, sourceModel);
    }

    std::vector<std::pair<PresetGroup, ShareCodeMetadata>> PresetStore::DecodeShareCodes(
        std::string_view text, std::string* outError)
    {
        std::vector<std::pair<PresetGroup, ShareCodeMetadata>> results;
        bool foundPrefix = false;
        bool sawFutureVersion = false;

        size_t searchPos = 0;
        while (searchPos < text.size())
        {
            size_t pos = FindPrefixCaseInsensitive(text, searchPos);
            if (pos == std::string_view::npos) break;
            foundPrefix = true;
            size_t payloadStart = pos + 6;
            searchPos = payloadStart;

            auto tryCandidate = [&](std::string const& candidate) -> std::optional<std::pair<PresetGroup, ShareCodeMetadata>> {
                if (candidate.empty()) return std::nullopt;
                auto bytes = Base64UrlDecode(candidate);
                if (!bytes) return std::nullopt;
                PresetGroup preset;
                ShareCodeMetadata meta;
                auto status = DecodeShareBinary(*bytes, preset, meta);
                if (status == BinaryDecodeStatus::Ok)
                    return std::make_pair(std::move(preset), meta);
                if (status == BinaryDecodeStatus::FutureVersion)
                    sawFutureVersion = true;
                return std::nullopt;
            };

            // Candidate 1: contiguous base64url token immediately after "GPROU:"
            std::string contiguous;
            size_t c1End = payloadStart;
            while (c1End < text.size() && IsBase64UrlOrPadChar(text[c1End]))
                contiguous.push_back(text[c1End++]);
            if (auto decoded = tryCandidate(contiguous))
            {
                results.push_back(std::move(*decoded));
                searchPos = c1End;
                continue;
            }

            // Candidate 2: tolerate line wraps / whitespace inside pasted share code, stopping before the next prefix
            std::string wrapped;
            size_t c2End = payloadStart;
            for (size_t i = payloadStart; i < text.size(); ++i)
            {
                char c = text[i];
                if (c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;
                if (FindPrefixCaseInsensitive(text, i) == i) break;
                if (!IsBase64UrlOrPadChar(c)) break;
                wrapped.push_back(c);
                c2End = i + 1;
            }
            if (wrapped != contiguous)
            {
                if (auto decoded = tryCandidate(wrapped))
                {
                    results.push_back(std::move(*decoded));
                    searchPos = c2End;
                    continue;
                }
            }
        }

        if (results.empty() && outError)
        {
            if (!foundPrefix)
                *outError = "未找到 GPROU: 分享码";
            else if (sawFutureVersion)
                *outError = "分享码版本较新，请升级 GProControl 后导入";
            else
                *outError = "分享码不完整或已损坏，请检查是否复制完整";
        }
        return results;
    }

    std::optional<std::pair<PresetGroup, ShareCodeMetadata>> PresetStore::DecodeShareCode(
        std::string_view text, std::string* outError)
    {
        auto all = DecodeShareCodes(text, outError);
        if (all.empty()) return std::nullopt;
        return std::move(all.front());
    }

    PresetImportResult PresetStore::ImportFromJson(
        std::string const& jsonText, MonitorModel targetModel, int targetOsMajor)
    {
        PresetImportResult result;
        JsonParser parser(jsonText);
        auto root = parser.Parse();
        if (!root || root->type != JsonVal::Type::Object)
        {
            result.error = "JSON 格式无效，无法解析预设文件";
            return result;
        }

        if (auto sm = root->Get("sourceModel"); sm && sm->type == JsonVal::Type::String && !sm->strVal.empty())
        {
            result.sourceModel = ParseMonitorModel(sm->strVal);
            if (result.sourceModel == MonitorModel::Auto && sm->strVal != "auto")
                result.unknownSourceModel = true;
        }
        if (auto so = root->Get("sourceOs"))
        {
            if (so->type == JsonVal::Type::String)
                result.sourceOsMajor = ParseOsMajorVersion(so->strVal);
            else if (so->type == JsonVal::Type::Int)
                result.sourceOsMajor = std::clamp(static_cast<int>(so->intVal), 0, 255);
        }

        std::vector<PresetGroup> rawPresets;
        if (auto list = root->Get("presets"))
        {
            if (list->type != JsonVal::Type::Array)
            {
                result.error = "JSON 格式无效：presets 字段不是数组";
                return result;
            }
            for (auto const& item : list->arrVal)
            {
                if (auto p = ReadPreset(item, false))
                    rawPresets.push_back(std::move(*p));
            }
        }
        else if (root->Get("sdr") || root->Get("sdrPicture") ||
                 root->Get("hdr") || root->Get("hdrPicture") ||
                 root->Get("shared"))
        {
            if (auto p = ReadPreset(*root, false))
                rawPresets.push_back(std::move(*p));
        }

        if (rawPresets.empty())
        {
            result.error = "文件中未找到有效的预设数据";
            return result;
        }

        result.modelMismatch = (result.unknownSourceModel && targetModel != MonitorModel::Auto) ||
                               (result.sourceModel != MonitorModel::Auto &&
                                targetModel != MonitorModel::Auto &&
                                result.sourceModel != targetModel);
        result.osMismatch = (result.sourceOsMajor > 0 &&
                             targetOsMajor > 0 &&
                             result.sourceOsMajor != targetOsMajor);

        std::string lastError;
        for (auto const& raw : rawPresets)
        {
            PresetGroup clean;
            int dropped = 0;
            std::string err;
            if (!FilterPresetForImport(raw, targetModel, clean, dropped, err))
            {
                result.droppedUnsupportedKeys += dropped;
                lastError = std::move(err);
                continue;
            }
            result.droppedUnsupportedKeys += dropped;
            clean.id = GenerateUniqueId("preset");
            clean.name = MakeUniqueName(clean.name);
            result.importedIds.push_back(clean.id);
            result.importedNames.push_back(clean.name);
            m_presets.push_back(std::move(clean));
        }

        if (result.importedIds.empty())
        {
            result.error = lastError.empty() ? "文件中未找到有效的预设数据" : lastError;
            return result;
        }
        result.ok = true;
        return result;
    }

    PresetImportResult PresetStore::ImportFromShareCode(
        std::string_view text, MonitorModel targetModel, int targetOsMajor)
    {
        PresetImportResult result;
        auto decodedList = DecodeShareCodes(text, &result.error);
        if (decodedList.empty()) return result;

        MonitorModel firstNonAutoModel = MonitorModel::Auto;
        MonitorModel firstMismatchModel = MonitorModel::Auto;
        bool anyUnknownModel = false;
        int firstNonZeroOs = 0;
        int firstMismatchOs = 0;
        std::string lastError;

        for (auto const& [rawPreset, meta] : decodedList)
        {
            if (meta.unknownSourceModel)
            {
                anyUnknownModel = true;
                if (targetModel != MonitorModel::Auto)
                    result.modelMismatch = true;
            }
            if (meta.sourceModel != MonitorModel::Auto && firstNonAutoModel == MonitorModel::Auto)
                firstNonAutoModel = meta.sourceModel;
            if (meta.sourceModel != MonitorModel::Auto && targetModel != MonitorModel::Auto && meta.sourceModel != targetModel)
            {
                result.modelMismatch = true;
                if (firstMismatchModel == MonitorModel::Auto)
                    firstMismatchModel = meta.sourceModel;
            }
            if (meta.sourceOsMajor > 0 && firstNonZeroOs == 0)
                firstNonZeroOs = meta.sourceOsMajor;
            if (meta.sourceOsMajor > 0 && targetOsMajor > 0 && meta.sourceOsMajor != targetOsMajor)
            {
                result.osMismatch = true;
                if (firstMismatchOs == 0)
                    firstMismatchOs = meta.sourceOsMajor;
            }

            PresetGroup clean;
            int dropped = 0;
            std::string err;
            if (!FilterPresetForImport(rawPreset, targetModel, clean, dropped, err))
            {
                result.droppedUnsupportedKeys += dropped;
                lastError = std::move(err);
                continue;
            }

            result.droppedUnsupportedKeys += dropped;
            clean.id = GenerateUniqueId("preset");
            clean.name = MakeUniqueName(clean.name);
            result.importedIds.push_back(clean.id);
            result.importedNames.push_back(clean.name);
            m_presets.push_back(std::move(clean));
        }

        result.unknownSourceModel = anyUnknownModel && (firstMismatchModel == MonitorModel::Auto);
        result.sourceModel = (firstMismatchModel != MonitorModel::Auto) ? firstMismatchModel : firstNonAutoModel;
        result.sourceOsMajor = (firstMismatchOs > 0) ? firstMismatchOs : firstNonZeroOs;
        if (result.importedIds.empty())
        {
            result.error = lastError.empty() ? "未找到有效的分享码预设" : lastError;
            return result;
        }
        result.ok = true;
        return result;
    }

    PresetGroup const* PresetStore::FindById(std::string_view id) const
    {
        for (auto const& p : m_presets)
            if (p.id == id) return &p;
        return nullptr;
    }

    PresetGroup* PresetStore::FindById(std::string_view id)
    {
        for (auto& p : m_presets)
            if (p.id == id) return &p;
        return nullptr;
    }

    PresetGroup const* PresetStore::FindByHotkey(HotkeyBinding const& hotkey) const
    {
        if (hotkey.Empty()) return nullptr;
        for (auto const& p : m_presets)
            if (p.hotkey == hotkey) return &p;
        return nullptr;
    }

    std::string PresetStore::GenerateUniqueId(std::string const& prefix) const
    {
        for (int i = 1; i < 10000; ++i)
        {
            std::string candidate = prefix + "_" + std::to_string(i);
            if (!FindById(candidate)) return candidate;
        }
        return prefix + "_custom";
    }

    std::string PresetStore::MakeUniqueName(std::string const& baseName, std::string_view excludeId) const
    {
        auto exists = [&](std::string const& candidate) {
            for (auto const& p : m_presets)
                if (p.id != excludeId && p.name == candidate) return true;
            return false;
        };
        if (!exists(baseName)) return baseName;
        for (int i = 2; i < 1000; ++i)
        {
            std::string candidate = baseName + " (" + std::to_string(i) + ")";
            if (!exists(candidate)) return candidate;
        }
        return baseName + " (新)";
    }

    std::string PresetStore::CreateFromSnapshot(
        std::string const& name,
        MonitorState const& state,
        bool isHdr,
        PresetOptions const& options,
        MonitorModel model)
    {
        PresetGroup p;
        p.id = GenerateUniqueId("preset");
        p.name = MakeUniqueName(name.empty() ? "自定义预设" : name);
        p.options = options;
        if (isHdr)
        {
            p.hdrPicture = CapturePictureSlot(state, true, model);
            p.sdrPicture.values = DefaultPictureSlotValues(model, false);
            p.sdrPicture.populated = true;
        }
        else
        {
            p.sdrPicture = CapturePictureSlot(state, false, model);
            p.hdrPicture.values = DefaultPictureSlotValues(model, true);
            p.hdrPicture.populated = true;
        }
        p.sharedValues = CaptureSharedValues(state, model);
        p.showInQuickPanel = true;
        std::string id = p.id;
        m_presets.push_back(std::move(p));
        return id;
    }

    bool PresetStore::UpdateSlotFromSnapshot(
        std::string_view id, MonitorState const& state, bool isHdr, MonitorModel model)
    {
        auto* preset = FindById(id);
        if (!preset) return false;
        if (isHdr)
            preset->hdrPicture = CapturePictureSlot(state, true, model);
        else
            preset->sdrPicture = CapturePictureSlot(state, false, model);
        preset->sharedValues = CaptureSharedValues(state, model);
        return true;
    }

    bool PresetStore::AddOrUpdate(PresetGroup preset)
    {
        if (preset.name.empty()) return false;
        if (preset.id.empty()) preset.id = GenerateUniqueId("preset");
        if (auto* existing = FindById(preset.id))
        {
            *existing = std::move(preset);
            return true;
        }
        m_presets.push_back(std::move(preset));
        return true;
    }

    std::optional<std::string> PresetStore::Clone(std::string_view id)
    {
        auto const* orig = FindById(id);
        if (!orig) return std::nullopt;
        PresetGroup copy = *orig;
        copy.id = GenerateUniqueId("preset");
        copy.name = MakeUniqueName(orig->name + " 副本");
        copy.hotkey = {};
        std::string newId = copy.id;
        m_presets.push_back(std::move(copy));
        return newId;
    }

    bool PresetStore::Remove(std::string_view id)
    {
        auto it = std::find_if(m_presets.begin(), m_presets.end(),
            [&](PresetGroup const& p) { return p.id == id; });
        if (it == m_presets.end()) return false;
        m_presets.erase(it);
        if (m_activePresetId == id) m_activePresetId.clear();
        return true;
    }

    bool PresetStore::MoveUp(std::string_view id)
    {
        for (size_t i = 1; i < m_presets.size(); ++i)
        {
            if (m_presets[i].id == id)
            {
                std::swap(m_presets[i - 1], m_presets[i]);
                return true;
            }
        }
        return false;
    }

    bool PresetStore::MoveDown(std::string_view id)
    {
        for (size_t i = 0; i + 1 < m_presets.size(); ++i)
        {
            if (m_presets[i].id == id)
            {
                std::swap(m_presets[i], m_presets[i + 1]);
                return true;
            }
        }
        return false;
    }

    void PresetStore::CaptureBaselineIfUnset(MonitorState const& state, bool isHdr, MonitorModel model)
    {
        if (m_baseline) return;
        PresetGroup base;
        base.id = kBaselinePresetId;
        base.name = "无预设 (切换前快照)";
        base.options = { true, true, true, true, true, false };
        if (isHdr)
            base.hdrPicture = CapturePictureSlot(state, true, model);
        else
            base.sdrPicture = CapturePictureSlot(state, false, model);
        base.sharedValues = CaptureSharedValues(state, model);
        m_baseline = std::move(base);
    }

    void PresetStore::SetActivePresetId(std::string id)
    {
        if (id.empty() || id == kBaselinePresetId)
        {
            m_activePresetId.clear();
            return;
        }
        if (FindById(id))
            m_activePresetId = std::move(id);
    }

    std::string PresetStore::NextPresetId() const
    {
        if (m_presets.empty()) return {};
        if (m_activePresetId.empty()) return m_presets.front().id;
        for (size_t i = 0; i < m_presets.size(); ++i)
        {
            if (m_presets[i].id == m_activePresetId)
                return m_presets[(i + 1) % m_presets.size()].id;
        }
        return m_presets.front().id;
    }
}
