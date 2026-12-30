#pragma once

#include <atomic>
#include <functional>
#include <optional>
#include <thread>

// Monitors Windows native system brightness (WmiMonitorBrightness / WmiMonitorBrightnessEvent)
// on a dedicated MTA background thread so UI and TrayHost message loops are never blocked.
class SystemBrightnessMonitor
{
public:
    ~SystemBrightnessMonitor() { Stop(); }

    // Queries the current Windows WMI brightness (0..100), or nullopt if unavailable (e.g. desktop PC).
    // Intended for background threads (avoid calling on STA UI threads).
    static std::optional<int> QueryCurrentBrightness();

    // Returns true if the current machine exposes an active Windows WMI brightness interface.
    static bool IsAvailable();

    // Probes WMI brightness availability on a background MTA thread and invokes onResult on that thread.
    static void ProbeAvailabilityAsync(std::function<void(bool)> onResult);

    // Starts monitoring system brightness changes without blocking the caller thread.
    // Callback receives (brightness 0..100, isInitialBaseline).
    // Automatically reconnects with backoff after sleep/resume, lid close/open, GPU reset, or WMI restart.
    bool Start(std::function<void(int, bool)> onBrightness);
    void Stop();
    bool Running() const { return m_running.load(); }

private:
    std::atomic<bool> m_stop{ false };
    std::atomic<bool> m_running{ false };
    std::function<void(int, bool)> m_onBrightness;
    std::thread m_thread;
};
