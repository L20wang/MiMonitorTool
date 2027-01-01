#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

namespace Dolby
{
    using Bytes = std::vector<uint8_t>;
    enum class State { Unsupported, Available, Native, Managed, Conflict };

    struct Plan
    {
        State state{ State::Unsupported };
        size_t block{};
        Bytes replacement;
    };

    // Only handle the V2 Standard + Low Latency interface. Never create a
    // Dolby block or change primaries, luminance, timings or other formats.
    inline Plan Inspect(Bytes const& edid)
    {
        constexpr uint8_t header[]{ 0, 255, 255, 255, 255, 255, 255, 0 };
        if (edid.size() < 256 || edid.size() % 128 || !std::equal(header, header + 8, edid.begin()))
            return {};
        size_t count = edid[126];
        // HDMI Forum EDID Extension Override Data Block (first CTA block).
        if (count == 1 && edid[128] == 2 && edid[130] >= 7 &&
            edid[132] == 0xe2 && edid[133] == 0x78 && edid[134] > 1)
            count = edid[134];
        if (edid.size() != (count + 1) * 128) return {};

        Plan plan;
        for (size_t block = 0; block <= count; ++block)
        {
            auto p = edid.data() + 128 * block;
            uint8_t sum = 0;
            for (size_t i = 0; i < 128; ++i) sum += p[i];
            if (sum) return {};
            if (!block || p[0] != 2) continue;
            if (p[1] != 3 || p[2] < 4 || p[2] > 127) return {};
            for (size_t i = 4; i < p[2];)
            {
                auto tag = p[i++];
                size_t n = tag & 31;
                if (!n || i + n > p[2]) return {};
                if ((tag >> 5) == 7 && p[i] == 0x78 &&
                    (block != 1 || i != 5 || n != 2 || edid[126] != 1 || p[i + 1] != count))
                    return {};
                if ((tag >> 5) == 7 && n >= 4 && p[i] == 1 &&
                    p[i + 1] == 0x46 && p[i + 2] == 0xd0 && p[i + 3] == 0)
                {
                    if (plan.block || n != 11 || (p[i + 4] >> 5) != 2) return {};
                    auto mode = p[i + 6] & 3;
                    if (mode < 2) return {};
                    plan.block = block;
                    plan.state = mode == 3 ? State::Native : State::Available;
                    if (mode == 2)
                    {
                        plan.replacement.assign(p, p + 128);
                        plan.replacement[i + 6] |= 1;
                        --plan.replacement[127]; // compensate the one-bit increment
                    }
                }
                i += n;
            }
        }
        return plan;
    }
}
