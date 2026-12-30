#include "SystemBrightnessMonitor.h"

#include <windows.h>
#include <objbase.h>
#include <oleauto.h>
#include <wbemidl.h>

#include <algorithm>
#include <chrono>

namespace
{
    struct BstrGuard
    {
        BSTR ptr{ nullptr };
        explicit BstrGuard(wchar_t const* text) : ptr(text ? SysAllocString(text) : nullptr) {}
        ~BstrGuard() { if (ptr) SysFreeString(ptr); }
        BstrGuard(BstrGuard const&) = delete;
        BstrGuard& operator=(BstrGuard const&) = delete;
        BSTR get() const { return ptr; }
    };

    template <typename T>
    struct ComPtr
    {
        T* ptr{ nullptr };
        ComPtr() = default;
        ~ComPtr() { Reset(); }
        ComPtr(ComPtr const&) = delete;
        ComPtr& operator=(ComPtr const&) = delete;
        void Reset()
        {
            if (ptr)
            {
                ptr->Release();
                ptr = nullptr;
            }
        }
        T** Put()
        {
            Reset();
            return &ptr;
        }
        T* Get() const { return ptr; }
        T* operator->() const { return ptr; }
        explicit operator bool() const { return ptr != nullptr; }
    };

    struct ComInitGuard
    {
        bool initialized{ false };
        explicit ComInitGuard(DWORD coInit)
        {
            HRESULT hr = CoInitializeEx(nullptr, coInit);
            initialized = (hr == S_OK || hr == S_FALSE);
        }
        ~ComInitGuard()
        {
            if (initialized) CoUninitialize();
        }
        ComInitGuard(ComInitGuard const&) = delete;
        ComInitGuard& operator=(ComInitGuard const&) = delete;
    };

    bool ConnectWmiRoot(ComPtr<IWbemServices>& services)
    {
        HRESULT secHr = CoInitializeSecurity(
            nullptr, -1, nullptr, nullptr,
            RPC_C_AUTHN_LEVEL_DEFAULT,
            RPC_C_IMP_LEVEL_IMPERSONATE,
            nullptr, EOAC_NONE, nullptr);
        if (FAILED(secHr) && secHr != RPC_E_TOO_LATE)
            return false;

        ComPtr<IWbemLocator> locator;
        HRESULT hr = CoCreateInstance(
            CLSID_WbemLocator, nullptr, CLSCTX_INPROC_SERVER,
            IID_IWbemLocator, reinterpret_cast<void**>(locator.Put()));
        if (FAILED(hr) || !locator) return false;

        BstrGuard ns(L"ROOT\\WMI");
        hr = locator->ConnectServer(
            ns.get(), nullptr, nullptr, nullptr, 0, nullptr, nullptr, services.Put());
        if (FAILED(hr) || !services) return false;

        hr = CoSetProxyBlanket(
            services.Get(),
            RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, nullptr,
            RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE,
            nullptr, EOAC_NONE);
        return SUCCEEDED(hr);
    }

    std::optional<int> ReadIntProperty(IWbemClassObject* obj, wchar_t const* name)
    {
        if (!obj) return std::nullopt;
        VARIANT vt;
        VariantInit(&vt);
        HRESULT hr = obj->Get(name, 0, &vt, nullptr, nullptr);
        if (FAILED(hr))
        {
            VariantClear(&vt);
            return std::nullopt;
        }
        std::optional<int> result;
        switch (vt.vt)
        {
        case VT_UI1:  result = static_cast<int>(vt.bVal); break;
        case VT_I1:   result = static_cast<int>(vt.cVal); break;
        case VT_I2:   result = static_cast<int>(vt.iVal); break;
        case VT_UI2:  result = static_cast<int>(vt.uiVal); break;
        case VT_I4:   result = static_cast<int>(vt.lVal); break;
        case VT_UI4:  result = static_cast<int>(vt.ulVal); break;
        case VT_INT:  result = static_cast<int>(vt.intVal); break;
        case VT_UINT: result = static_cast<int>(vt.uintVal); break;
        default: break;
        }
        VariantClear(&vt);
        return result;
    }

    std::optional<int> QueryBrightnessFromServices(IWbemServices* services)
    {
        if (!services) return std::nullopt;
        BstrGuard wql(L"WQL");
        BstrGuard query(L"SELECT CurrentBrightness FROM WmiMonitorBrightness WHERE Active = TRUE");
        ComPtr<IEnumWbemClassObject> enumerator;
        HRESULT hr = services->ExecQuery(
            wql.get(), query.get(),
            WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY,
            nullptr, enumerator.Put());
        if (FAILED(hr) || !enumerator) return std::nullopt;

        ComPtr<IWbemClassObject> obj;
        ULONG returned = 0;
        hr = enumerator->Next(1000, 1, obj.Put(), &returned);
        if (hr != WBEM_S_NO_ERROR || returned == 0 || !obj) return std::nullopt;

        auto val = ReadIntProperty(obj.Get(), L"CurrentBrightness");
        if (!val) return std::nullopt;
        return std::clamp(*val, 0, 100);
    }

    void SleepInterruptible(std::atomic<bool> const& stop, int totalMs)
    {
        constexpr int kSliceMs = 100;
        for (int elapsed = 0; elapsed < totalMs && !stop.load(); elapsed += kSliceMs)
        {
            int step = std::min(kSliceMs, totalMs - elapsed);
            std::this_thread::sleep_for(std::chrono::milliseconds(step));
        }
    }
}

std::optional<int> SystemBrightnessMonitor::QueryCurrentBrightness()
{
    ComInitGuard com(COINIT_MULTITHREADED);
    ComPtr<IWbemServices> services;
    if (!ConnectWmiRoot(services)) return std::nullopt;
    return QueryBrightnessFromServices(services.Get());
}

bool SystemBrightnessMonitor::IsAvailable()
{
    return QueryCurrentBrightness().has_value();
}

void SystemBrightnessMonitor::ProbeAvailabilityAsync(std::function<void(bool)> onResult)
{
    if (!onResult) return;
    try
    {
        std::thread([cb = std::move(onResult)]() mutable {
            bool available = IsAvailable();
            try { cb(available); }
            catch (...) {}
        }).detach();
    }
    catch (...)
    {
        try { onResult(false); }
        catch (...) {}
    }
}

bool SystemBrightnessMonitor::Start(std::function<void(int, bool)> onBrightness)
{
    if (Running()) return true;
    Stop();
    m_stop = false;
    m_onBrightness = std::move(onBrightness);

    try
    {
        m_running = true;
        m_thread = std::thread([this]() {
            struct RunningGuard
            {
                std::atomic<bool>& flag;
                ~RunningGuard() { flag = false; }
            } runningGuard{ m_running };

            ComInitGuard com(COINIT_MULTITHREADED);
            constexpr int kInitialBackoffMs = 500;
            constexpr int kMaxBackoffMs = 5000;
            int backoffMs = kInitialBackoffMs;

            while (!m_stop.load())
            {
                ComPtr<IWbemServices> services;
                if (!ConnectWmiRoot(services))
                {
                    SleepInterruptible(m_stop, backoffMs);
                    backoffMs = std::min(kMaxBackoffMs, backoffMs * 2);
                    continue;
                }

                auto initial = QueryBrightnessFromServices(services.Get());
                if (!initial.has_value())
                {
                    SleepInterruptible(m_stop, backoffMs);
                    backoffMs = std::min(kMaxBackoffMs, backoffMs * 2);
                    continue;
                }

                backoffMs = kInitialBackoffMs;
                if (m_onBrightness)
                {
                    try { m_onBrightness(*initial, true); }
                    catch (...) {}
                }

                BstrGuard wql(L"WQL");
                BstrGuard eventQuery(L"SELECT Brightness FROM WmiMonitorBrightnessEvent WHERE Active = TRUE");
                ComPtr<IEnumWbemClassObject> eventEnum;
                HRESULT eventHr = services->ExecNotificationQuery(
                    wql.get(), eventQuery.get(),
                    WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY,
                    nullptr, eventEnum.Put());

                if (SUCCEEDED(eventHr) && eventEnum)
                {
                    while (!m_stop.load())
                    {
                        ComPtr<IWbemClassObject> obj;
                        ULONG returned = 0;
                        HRESULT hr = eventEnum->Next(250, 1, obj.Put(), &returned);
                        if (m_stop.load()) break;

                        if (hr == WBEM_S_NO_ERROR && returned == 1 && obj)
                        {
                            if (auto val = ReadIntProperty(obj.Get(), L"Brightness"))
                            {
                                int clamped = std::clamp(*val, 0, 100);
                                if (m_onBrightness)
                                {
                                    try { m_onBrightness(clamped, false); }
                                    catch (...) {}
                                }
                            }
                        }
                        else if (hr == WBEM_S_TIMEDOUT)
                        {
                            continue;
                        }
                        else
                        {
                            // FAILED(hr), WBEM_S_FALSE, or unexpected end-of-stream:
                            // subscription invalidated (e.g. sleep/resume, lid close, GPU reset, WMI restart).
                            // Break to outer loop to reconnect with backoff instead of spinning or exiting.
                            break;
                        }
                    }
                }
                else
                {
                    // Fallback polling if WmiMonitorBrightnessEvent subscription is unavailable on this driver.
                    int lastPolled = *initial;
                    while (!m_stop.load())
                    {
                        SleepInterruptible(m_stop, 250);
                        if (m_stop.load()) break;
                        auto current = QueryBrightnessFromServices(services.Get());
                        if (!current.has_value())
                        {
                            // Panel inactive or WMI disconnected; reconnect via outer backoff loop.
                            break;
                        }
                        if (*current != lastPolled)
                        {
                            lastPolled = *current;
                            if (m_onBrightness)
                            {
                                try { m_onBrightness(*current, false); }
                                catch (...) {}
                            }
                        }
                    }
                }

                if (!m_stop.load())
                {
                    SleepInterruptible(m_stop, backoffMs);
                    backoffMs = std::min(kMaxBackoffMs, backoffMs * 2);
                }
            }
        });
    }
    catch (...)
    {
        m_running = false;
        m_onBrightness = {};
        return false;
    }

    return true;
}

void SystemBrightnessMonitor::Stop()
{
    m_stop = true;
    if (m_thread.joinable())
        m_thread.join();
    m_running = false;
    m_onBrightness = {};
}
