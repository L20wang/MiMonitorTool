#pragma once

#include <functional>
#include <string>

#include "UpdateCore.h"

namespace UpdateChecker
{
    struct Result
    {
        bool ok{ false };
        GProUpdate::ReleaseInfo release{};
        std::wstring error;
    };

    // Fetches the latest stable GitHub release asynchronously on a background thread.
    void FetchLatestReleaseAsync(std::string currentVersion, std::function<void(Result)> completion);
}
