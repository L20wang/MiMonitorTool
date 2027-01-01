#include "pch.h"
#include "App.h"
#include "Crash.h"
#include "DolbyVision.h"
#include "Log.h"
#include "TrayIcon.h"
#include <string_view>

int RunTray();

namespace
{
    void CALLBACK OnTrayExit(PTP_CALLBACK_INSTANCE, void*, PTP_WAIT, TP_WAIT_RESULT)
    {
        TerminateProcess(GetCurrentProcess(), 0);
    }

    void CloseTrayWatch(PTP_WAIT wait)
    {
        SetThreadpoolWait(wait, nullptr, nullptr);
        WaitForThreadpoolWaitCallbacks(wait, TRUE);
        CloseThreadpoolWait(wait);
    }
}

int APIENTRY wWinMain(HINSTANCE, HINSTANCE, LPWSTR arguments, int)
{
    Crash::Install();
    std::wstring_view command(arguments);
    constexpr std::wstring_view enable = L"--lldv-enable ";
    constexpr std::wstring_view restore = L"--lldv-restore ";
    if (command.substr(0, enable.size()) == enable)
        return Dolby::Change(std::wstring(command.substr(enable.size())), true);
    if (command.substr(0, restore.size()) == restore)
        return Dolby::Change(std::wstring(command.substr(restore.size())), false);
    if (command.substr(0, 5) != L"--ui ") return RunTray();

    HWND tray = FindWindowW(kTrayWindowClass, nullptr);
    DWORD pid{};
    if (!tray || !GetWindowThreadProcessId(tray, &pid) || command.substr(5) != std::to_wstring(pid)) return 1;
    winrt::handle parent{ OpenProcess(SYNCHRONIZE, FALSE, pid) };
    if (!parent) return 1;

    std::unique_ptr<TP_WAIT, decltype(&CloseTrayWatch)> trayWatch{
        CreateThreadpoolWait(OnTrayExit, nullptr, nullptr), CloseTrayWatch };
    if (!trayWatch) return 1;
    SetThreadpoolWait(trayWatch.get(), parent.get(), nullptr);

    if (!LoadLibraryExW(L"Microsoft.WindowsAppRuntime.dll", nullptr,
        LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32))
    {
        Log::Line(L"Unable to load the WinUI runtime: " + std::to_wstring(GetLastError()));
        return 1;
    }
    winrt::init_apartment(winrt::apartment_type::single_threaded);
    winrt::Microsoft::UI::Xaml::Application::Start([tray](auto&&) { winrt::make<App>(tray); });
    return 0;
}
