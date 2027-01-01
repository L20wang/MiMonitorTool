#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <thread>
#include <mutex>
#include <algorithm>
#include <cmath>

namespace GPro
{
    enum class MicStatus { Off, Standby, NoCable, NoTools, NoAdb, Connecting, Active, Failed };
    inline wchar_t const* MicDescription(MicStatus status)
    {
        switch (status)
        {
        case MicStatus::Standby: return L"待机，应用使用 VB-CABLE 录音端时自动拾音";
        case MicStatus::NoCable: return L"未找到可用的 VB-CABLE 录音端，请检查驱动";
        case MicStatus::NoTools: return L"请按说明安装 scrcpy-server 和 PortAudio 组件";
        case MicStatus::NoAdb: return L"请检查网络 ADB 地址和显示器调试授权";
        case MicStatus::Connecting: return L"正在连接显示器麦克风…";
        case MicStatus::Active: return L"正在使用显示器麦克风 · 48 kHz";
        case MicStatus::Failed: return L"音频流不可用，稍后重试";
        default: return L"已关闭";
        }
    }

    inline int ApplyMicGain(int16_t* pcm, size_t count, int db)
    {
        float factor = std::pow(10.f, std::clamp(db, -12, 24) / 20.f);
        int peak = 0;
        for (size_t i = 0; i < count; ++i)
        {
            float value = pcm[i] * factor;
            // Preserve unity gain and smoothly limit boosted peaks above -2.5 dBFS.
            constexpr float knee = 24576.f;
            if (factor > 1 && std::abs(value) > knee)
            {
                float excess = std::abs(value) - knee;
                value = std::copysign(knee + 8191.f * excess / (8191.f + excess), value);
            }
            int sample = static_cast<int>(value);
            pcm[i] = static_cast<int16_t>(sample);
            peak = std::max(peak, std::abs(sample));
        }
        return peak;
    }

    class MonitorMic
    {
    public:
        ~MonitorMic();
        void Configure(std::wstring const& address, int db);
        void SetGain(int db) { m_gain = db; }
        MicStatus Status() const { return m_status.load(); }
        int Peak() const { return m_peak.load(); }

    private:
        void Run();
        std::mutex m_lock;
        std::atomic<bool> m_quit{ false };
        void Stream(std::wstring const& address, uint64_t ticket);
        std::atomic<MicStatus> m_status{ MicStatus::Off };
        std::atomic<int> m_peak{ 0 }, m_gain{ 0 };
        std::atomic<uint64_t> m_ticket{ 0 };
        std::wstring m_address;
        std::thread m_worker;
    };
}
