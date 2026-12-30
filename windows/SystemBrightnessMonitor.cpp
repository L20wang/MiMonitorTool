#include "SystemBrightnessMonitor.h"

#include <windows.h>
#include <objbase.h>
#include <oleauto.h>
#include <wbemidl.h>

#include <algorithm>
#include <chrono>
#include <future>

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
        BstrGuard query(L"SELECT CurrentBrightness FROM WmiMonitorBrightness");
        ComPtr<IEnumWbemClassObject> enumerator;
        HRESULT hr = services->ExecQuery(
            wql.get(), query.get(),
            WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY,
            nullptr, enumerator.Put());
        if (FAILED(hr) || !enumerator) return std::nullopt;

        ComPtr<IWbemClassObject> obj;
        ULONG returned = 0;
        hr = enumerator->Next(1000, 1, obj.Put(), &returned);
        if (FAILED(hr) || returned == 0 || !obj) return std::nullopt;

        auto val = ReadIntProperty(obj.Get(), L"CurrentBrightness");
        if (!val) return std::nullopt;
        return std::clamp(*val, 0, 100);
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

bool SystemBrightnessMonitor::Start(std::function<void(int)> onBrightnessChanged, std::optional<int>* outInitialBrightness)
{
    if (Running()) return true;
    Stop();
    m_stop = false;
    m_onChanged = std::move(onBrightnessChanged);

    std::promise<std::optional<int>> ready;
    auto future = ready.get_future();

    try
    {
        m_thread = std::thread([this, ready = std::move(ready)]() mutable {
            struct RunningGuard
            {
                std::atomic<bool>& flag;
                ~RunningGuard() { flag = false; }
            };
            ComInitGuard com(COINIT_MULTITHREADED);
            ComPtr<IWbemServices> services;
            if (!ConnectWmiRoot(services))
            {
                ready.set_value(std::nullopt);
                return;
            }

            auto initial = QueryBrightnessFromServices(services.Get());
            if (!initial.has_value())
            {
                ready.set_value(std::nullopt);
                return;
            }

            BstrGuard wql(L"WQL");
            BstrGuard eventQuery(L"SELECT Brightness FROM WmiMonitorBrightnessEvent");
            ComPtr<IEnumWbemClassObject> eventEnum;
            HRESULT eventHr = services->ExecNotificationQuery(
                wql.get(), eventQuery.get(),
                WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY,
                nullptr, eventEnum.Put());

            m_running = true;
            RunningGuard runningGuard{ m_running };
            ready.set_value(initial);

            if (SUCCEEDED(eventHr) && eventEnum)
            {
                while (!m_stop.load())
                {
                    ComPtr<IWbemClassObject> obj;
                    ULONG returned = 0;
                    HRESULT hr = eventEnum->Next(250, 1, obj.Put(), &returned);
                    if (m_stop.load()) break;
                    if (SUCCEEDED(hr) && returned == 1 && obj)
                    {
                        if (auto val = ReadIntProperty(obj.Get(), L"Brightness"))
                        {
                            int clamped = std::clamp(*val, 0, 100);
                            if (m_onChanged)
                            {
                                try { m_onChanged(clamped); }
                                catch (...) {}
                            }
                        }
                    }
                    else if (hr != WBEM_S_TIMEDOUT && FAILED(hr))
                    {
                        break;
                    }
                }
                return;
            }

            // Fallback polling if WmiMonitorBrightnessEvent subscription is unavailable on this driver.
            int lastPolled = *initial;
            while (!m_stop.load())
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(250));
                if (m_stop.load()) break;
                if (auto current = QueryBrightnessFromServices(services.Get()))
                {
                    if (*current != lastPolled)
                    {
                        lastPolled = *current;
                        if (m_onChanged)
                        {
                            try { m_onChanged(*current); }
                            catch (...) {}
                        }
                    }
                }
            }
        });
    }
    catch (...)
    {
        m_onChanged = {};
        return false;
    }

    auto initial = future.get();
    if (initial.has_value())
    {
        if (outInitialBrightness) *outInitialBrightness = initial;
        return true;
    }
    if (m_thread.joinable()) m_thread.join();
    m_onChanged = {};
    return false;
}

void SystemBrightnessMonitor::Stop()
{
    m_stop = true;
    if (m_thread.joinable())
        m_thread.join();
    m_onChanged = {};
}
