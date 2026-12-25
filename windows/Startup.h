#pragma once

#include <optional>

namespace Startup
{
    std::optional<bool> IsEnabled();
    bool SetEnabled(bool enabled);
}
