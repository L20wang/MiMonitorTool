#include "pch.h"

#include "UpdateChecker.h"

#include "Config.h"
#include "Log.h"

#include <winhttp.h>
#include <thread>

namespace
{
    struct WinHttpHandle
    {
        HINTERNET h{ nullptr };
        WinHttpHandle() = default;
        explicit WinHttpHandle(HINTERNET handle) : h(handle) {}
        ~WinHttpHandle() { if (h) WinHttpCloseHandle(h); }
        WinHttpHandle(WinHttpHandle const&) = delete;
        WinHttpHandle& operator=(WinHttpHandle const&) = delete;
        operator HINTERNET() const { return h; }
        explicit operator bool() const { return h != nullptr; }
    };

    UpdateChecker::Result FetchLatestReleaseSync(std::string const& currentVersion)
    {
        UpdateChecker::Result res{};
        std::wstring ua = L"GProControl/" + Config::Utf8ToWide(currentVersion);

        WinHttpHandle session(WinHttpOpen(
            ua.c_str(),
            WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
            WINHTTP_NO_PROXY_NAME,
            WINHTTP_NO_PROXY_BYPASS,
            0));
        if (!session)
        {
            session.h = WinHttpOpen(
                ua.c_str(),
                WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                WINHTTP_NO_PROXY_NAME,
                WINHTTP_NO_PROXY_BYPASS,
                0);
        }
        if (!session)
        {
            res.error = L"无法初始化网络组件";
            return res;
        }

        // 6s short timeouts so domestic networks never hang
        WinHttpSetTimeouts(session, 6000, 6000, 6000, 6000);

        WinHttpHandle connect(WinHttpConnect(session, L"api.github.com", INTERNET_DEFAULT_HTTPS_PORT, 0));
        if (!connect)
        {
            res.error = L"无法连接到 GitHub";
            return res;
        }

        std::wstring path = Config::Utf8ToWide(GProUpdate::kLatestReleaseApiPath);
        WinHttpHandle request(WinHttpOpenRequest(
            connect,
            L"GET",
            path.c_str(),
            nullptr,
            WINHTTP_NO_REFERER,
            WINHTTP_DEFAULT_ACCEPT_TYPES,
            WINHTTP_FLAG_SECURE));
        if (!request)
        {
            res.error = L"创建更新请求失败";
            return res;
        }

        wchar_t const* headers = L"Accept: application/vnd.github+json\r\nX-GitHub-Api-Version: 2022-11-28\r\n";
        if (!WinHttpSendRequest(request, headers, static_cast<DWORD>(-1), WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
            !WinHttpReceiveResponse(request, nullptr))
        {
            res.error = L"网络请求超时或失败";
            return res;
        }

        DWORD statusCode = 0;
        DWORD statusSize = sizeof(statusCode);
        if (!WinHttpQueryHeaders(
                request,
                WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                WINHTTP_HEADER_NAME_BY_INDEX,
                &statusCode,
                &statusSize,
                WINHTTP_NO_HEADER_INDEX) ||
            statusCode != 200)
        {
            res.error = statusCode == 403 ? L"GitHub 请求频率受限，请稍后再试" : L"获取版本信息失败 (HTTP " + std::to_wstring(statusCode) + L")";
            return res;
        }

        std::string body;
        constexpr size_t kMaxBytes = 256 * 1024;
        for (;;)
        {
            DWORD available = 0;
            if (!WinHttpQueryDataAvailable(request, &available) || available == 0) break;
            if (body.size() >= kMaxBytes) break;
            DWORD toRead = static_cast<DWORD>(std::min<size_t>(available, kMaxBytes - body.size()));
            size_t oldSize = body.size();
            body.resize(oldSize + toRead);
            DWORD read = 0;
            if (!WinHttpReadData(request, body.data() + oldSize, toRead, &read) || read == 0)
            {
                body.resize(oldSize);
                break;
            }
            body.resize(oldSize + read);
        }

        auto parsed = GProUpdate::ParseGitHubReleaseJson(body);
        if (!parsed.valid)
        {
            res.error = L"解析版本信息失败";
            return res;
        }

        res.ok = true;
        res.release = std::move(parsed);
        return res;
    }
}

void UpdateChecker::FetchLatestReleaseAsync(std::string currentVersion, std::function<void(Result)> completion)
{
    std::thread([ver = std::move(currentVersion), cb = std::move(completion)]() mutable {
        auto result = FetchLatestReleaseSync(ver);
        if (result.ok)
            Log::Line(L"Update check succeeded: latest=" + Config::Utf8ToWide(result.release.version));
        else
            Log::Line(L"Update check failed: " + result.error);
        if (cb) cb(std::move(result));
    }).detach();
}
