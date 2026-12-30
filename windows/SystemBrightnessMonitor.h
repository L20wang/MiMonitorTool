#pragma once

#include <atomic>
#include <functional>
#include <optional>
#include <thread>

// Monitors Windows native system brightness (WmiMonitorBrightness / WmiMonitorBrightnessEvent)
// on a dedicated background thread so UI and TrayHost message loops are never blocked.
class SystemBrightnessMonitor
{
public:
    ~SystemBrightnessMonitor() { Stop(); }

    // Queries the current Windows WMI brightness (0..100), or nullopt if unavailable (e.g. desktop PC).
    static std::optional<int> QueryCurrentBrightness();

    // Returns true if the current machine exposes a Windows WMI brightness interface.
    static bool IsAvailable();

    // Starts monitoring system brightness changes.
    // Returns true if monitoring started successfully, false if WMI brightness is unavailable.
    // If outInitialBrightness is non-null, receives the initial WMI brightness reading (0..100).
    bool Start(std::function<void(int)> onBrightnessChanged, std::optional<int>* outInitialBrightness = nullptr);
    void Stop();
    bool Running() const { return m_running.load(); }

private:
    std::atomic<bool> m_stop{ false };
    std::atomic<bool> m_running{ false };
    std::function<void(int)> m_onChanged;
    std::thread m_thread;
};
