#pragma once

#include <optional>
#include <string>
#include <vector>

struct ProcResult
{
    int exitCode{ -1 };
    std::wstring output;
};

namespace Adb
{
    std::optional<std::wstring> Binary();
    void InvalidateBinary();
    ProcResult Run(std::wstring const& executable, std::vector<std::wstring> const& arguments, int timeoutMs = 5000);
    std::optional<ProcResult> Exec(std::vector<std::wstring> const& arguments, int timeoutMs = 5000);
    bool Connect();
    std::optional<std::wstring> Shell(std::wstring const& command, int timeoutMs = 5000);
    bool Push(std::wstring const& localPath, std::wstring const& remotePath);
    bool InstallApk(std::wstring const& localApkPath);
    std::wstring BuildTvServiceCommand(std::vector<std::vector<std::wstring>> const& commands);
    std::optional<std::wstring> TvServiceRun(std::vector<std::wstring> const& parts, int timeoutMs = 5000);
    std::optional<std::wstring> TvServiceRunChained(std::vector<std::vector<std::wstring>> const& commands, int timeoutMs = 5000);
}
