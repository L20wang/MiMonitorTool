#pragma once
#include "DolbyEdid.h"
#include "HdrMonitor.h"

namespace Dolby
{
    State Query(HdrMonitor::DisplayInfo const& target);
    std::wstring Signal(std::wstring const& deviceId);
    int Change(std::wstring const& deviceId, bool enable);
}
