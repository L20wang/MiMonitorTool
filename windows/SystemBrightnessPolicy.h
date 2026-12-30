#pragma once

#include <algorithm>
#include <chrono>
#include <optional>

namespace GPro
{
    // Maps Windows WMI brightness (0..100) to monitor hardware backlight (1..100).
    inline int MapSystemBrightnessToBacklight(int systemBrightness)
    {
        return std::clamp(systemBrightness, 1, 100);
    }

    // Tracks Windows system brightness changes for one-way sync to the external monitor.
    // - Never emits a backlight write on the initial baseline reading.
    // - Deduplicates identical system values and redundant mapped backlight values (e.g. 0 <-> 1).
    class SystemBrightnessSyncTracker
    {
    public:
        void Reset()
        {
            m_lastSystem.reset();
        }

        void SeedBaseline(int systemBrightness)
        {
            m_lastSystem = std::clamp(systemBrightness, 0, 100);
        }

        std::optional<int> OnSystemBrightnessObserved(int systemBrightness)
        {
            int clamped = std::clamp(systemBrightness, 0, 100);
            if (!m_lastSystem.has_value())
            {
                m_lastSystem = clamped;
                return std::nullopt;
            }
            if (*m_lastSystem == clamped)
                return std::nullopt;

            int prevMapped = MapSystemBrightnessToBacklight(*m_lastSystem);
            int nextMapped = MapSystemBrightnessToBacklight(clamped);
            m_lastSystem = clamped;
            if (prevMapped == nextMapped)
                return std::nullopt;
            return nextMapped;
        }

    private:
        std::optional<int> m_lastSystem;
    };

    // Leading-edge + trailing-edge throttle for rapid slider drags.
    // Ensures smooth live updates without flooding LAN/BLE/ADB and guarantees the final value is delivered.
    class SystemBrightnessThrottle
    {
    public:
        using Clock = std::chrono::steady_clock;

        explicit SystemBrightnessThrottle(std::chrono::milliseconds minInterval = std::chrono::milliseconds(80))
            : m_minInterval(minInterval)
        {}

        struct Decision
        {
            std::optional<int> sendNow;
            std::optional<std::chrono::milliseconds> scheduleDelay;
        };

        void Reset()
        {
            m_pending.reset();
            m_hasSent = false;
        }

        void SetMinInterval(std::chrono::milliseconds minInterval)
        {
            if (minInterval.count() < 1) minInterval = std::chrono::milliseconds(1);
            m_minInterval = minInterval;
        }

        std::chrono::milliseconds MinInterval() const { return m_minInterval; }

        Decision Submit(int backlight, Clock::time_point now)
        {
            int clamped = MapSystemBrightnessToBacklight(backlight);
            if (!m_hasSent || now - m_lastSent >= m_minInterval)
            {
                m_hasSent = true;
                m_lastSent = now;
                m_pending.reset();
                return { clamped, std::nullopt };
            }
            m_pending = clamped;
            auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
                (m_lastSent + m_minInterval) - now);
            if (remaining.count() < 1) remaining = std::chrono::milliseconds(1);
            return { std::nullopt, remaining };
        }

        std::optional<int> Flush(Clock::time_point now)
        {
            if (!m_pending.has_value()) return std::nullopt;
            int value = *m_pending;
            m_pending.reset();
            m_hasSent = true;
            m_lastSent = now;
            return value;
        }

        bool HasPending() const { return m_pending.has_value(); }

    private:
        std::chrono::milliseconds m_minInterval;
        Clock::time_point m_lastSent{};
        bool m_hasSent{ false };
        std::optional<int> m_pending;
    };
}
