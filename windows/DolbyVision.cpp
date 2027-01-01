#include "pch.h"
#include "DolbyVision.h"
#include <setupapi.h>
#include <winrt/Windows.Devices.Display.Core.h>

#pragma comment(lib, "setupapi.lib")

namespace
{
    using namespace Dolby;
    constexpr wchar_t backup[] = L"GProControl.LLDV.OriginalV1";
    constexpr wchar_t overrides[] = L"EDID_OVERRIDE";
    constexpr GUID monitorInterface{ 0xe6f07b5f, 0xee97, 0x4a90, {0xb0,0x76,0x33,0xf5,0x7b,0xf4,0xea,0xa7} };

    struct Key
    {
        HKEY value{};
        ~Key() { if (value) RegCloseKey(value); }
        Key() = default;
        Key(Key const&) = delete;
        Key& operator=(Key const&) = delete;
    };

    // Resolve the active monitor interface with SetupAPI. No registry path
    // or EDID payload is accepted from the caller, even after elevation.
    bool OpenMonitor(HdrMonitor::DisplayInfo const& target, bool write, Key& key)
    {
        if (!target.hdmi || _wcsicmp(target.productCode.c_str(), L"XMI3009") != 0) return false;
        auto set = SetupDiGetClassDevsW(&monitorInterface, nullptr, nullptr, DIGCF_DEVICEINTERFACE | DIGCF_PRESENT);
        if (set == INVALID_HANDLE_VALUE) return false;
        SP_DEVICE_INTERFACE_DATA iface{ sizeof(iface) };
        SP_DEVINFO_DATA dev{ sizeof(dev) };
        if (SetupDiOpenDeviceInterfaceW(set, target.deviceId.c_str(), 0, &iface))
        {
            DWORD size{};
            SetupDiGetDeviceInterfaceDetailW(set, &iface, nullptr, 0, &size, &dev);
            if (GetLastError() == ERROR_INSUFFICIENT_BUFFER)
            {
                auto h = SetupDiOpenDevRegKey(set, &dev, DICS_FLAG_GLOBAL, 0, DIREG_DEV,
                    KEY_READ | (write ? KEY_SET_VALUE | KEY_CREATE_SUB_KEY : 0));
                if (h != INVALID_HANDLE_VALUE) key.value = h;
            }
        }
        SetupDiDestroyDeviceInfoList(set);
        return key.value != nullptr;
    }

    LSTATUS Read(HKEY key, wchar_t const* name, Bytes& data)
    {
        DWORD size{};
        auto e = RegGetValueW(key, nullptr, name, RRF_RT_REG_BINARY, nullptr, nullptr, &size);
        if (e != ERROR_SUCCESS) return e;
        if (!size || size > 32768) return ERROR_INVALID_DATA;
        data.resize(size);
        e = RegGetValueW(key, nullptr, name, RRF_RT_REG_BINARY, nullptr, data.data(), &size);
        return e == ERROR_SUCCESS && size != data.size() ? ERROR_INVALID_DATA : e;
    }

    struct Record
    {
        Bytes original;
        Plan plan;
        Key blocks;
        std::wstring index;
        bool hasOverride{};

        State Load(HKEY device, bool write)
        {
            auto saved = Read(device, backup, original);
            if (saved == ERROR_FILE_NOT_FOUND)
            {
                if (Read(device, L"EDID", original) != ERROR_SUCCESS) return State::Unsupported;
            }
            else if (saved != ERROR_SUCCESS) return State::Conflict;
            // Validate the raw identity as well as the current PnP ID.
            constexpr uint8_t xmi3009[]{ 0x61, 0xa9, 0x09, 0x30 };
            if (original.size() < 128 || !std::equal(xmi3009, xmi3009 + 4, original.begin() + 8))
                return State::Unsupported;
            plan = Inspect(original);
            index = std::to_wstring(plan.block);
            auto e = RegOpenKeyExW(device, overrides, 0, KEY_READ | (write ? KEY_SET_VALUE : 0), &blocks.value);
            if (e == ERROR_SUCCESS)
            {
                DWORD count{};
                if (RegQueryInfoKeyW(blocks.value, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                                     &count, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) return State::Conflict;
                hasOverride = count != 0;
            }
            else if (e != ERROR_FILE_NOT_FOUND) return State::Conflict;

            if (saved == ERROR_FILE_NOT_FOUND) return hasOverride ? State::Conflict : plan.state;
            if (plan.state != State::Available) return State::Conflict;
            // A missing override after an interrupted write/remove is recoverable.
            if (hasOverride)
            {
                Bytes current;
                if (Read(blocks.value, index.c_str(), current) != ERROR_SUCCESS ||
                    current != plan.replacement) return State::Conflict;
            }
            return State::Managed;
        }

        LSTATUS Apply(HKEY device, bool enable)
        {
            auto state = Load(device, true);
            if (!enable)
            {
                if (state != State::Managed) return ERROR_INVALID_DATA;
                if (hasOverride)
                {
                    auto e = RegDeleteValueW(blocks.value, index.c_str());
                    if (e != ERROR_SUCCESS) return e;
                }
                return RegDeleteValueW(device, backup);
            }

            if (state != State::Available) return ERROR_INVALID_DATA;
            if (!blocks.value)
            {
                DWORD disposition{};
                auto e = RegCreateKeyExW(device, overrides, 0, nullptr, 0, KEY_READ | KEY_SET_VALUE,
                                         nullptr, &blocks.value, &disposition);
                if (e != ERROR_SUCCESS) return e;
                if (disposition != REG_CREATED_NEW_KEY) return ERROR_ALREADY_EXISTS;
            }
            auto e = RegSetValueExW(device, backup, 0, REG_BINARY, original.data(), static_cast<DWORD>(original.size()));
            if (e != ERROR_SUCCESS) return e;
            e = RegSetValueExW(blocks.value, index.c_str(), 0, REG_BINARY, plan.replacement.data(), 128);
            if (e != ERROR_SUCCESS) RegDeleteValueW(device, backup);
            return e;
        }
    };
}

Dolby::State Dolby::Query(HdrMonitor::DisplayInfo const& target)
{
    Key device;
    if (!OpenMonitor(target, false, device)) return State::Unsupported;
    return Record{}.Load(device.value, false);
}

int Dolby::Change(std::wstring const& deviceId, bool enable)
{
    if (deviceId.empty()) return ERROR_INVALID_PARAMETER;
    // Serialize simultaneous helpers (including a second settings window).
    winrt::handle guard{ CreateMutexW(nullptr, FALSE, L"Global\\GProControl.LLDV.Change") };
    if (!guard || GetLastError() == ERROR_ALREADY_EXISTS) return ERROR_BUSY;
    auto target = HdrMonitor::ResolveTargetDisplay(HdrMonitor::EnumerateDisplays(), deviceId);
    Key device;
    if (!target || !OpenMonitor(*target, true, device)) return ERROR_ACCESS_DENIED;
    return Record{}.Apply(device.value, enable);
}

std::wstring Dolby::Signal(std::wstring const& deviceId)
{
    using namespace winrt::Windows::Devices::Display::Core;
    try
    {
        auto manager = DisplayManager::Create(DisplayManagerOptions::None);
        auto snapshot = manager.TryReadCurrentStateForAllTargets();
        if (snapshot.ErrorCode() != DisplayManagerResult::Success) return L"未知";
        for (auto const& target : manager.GetCurrentTargets())
        {
            if (!target.IsConnected() || _wcsicmp(target.DeviceInterfacePath().c_str(), deviceId.c_str())) continue;
            auto path = snapshot.State().GetPathForTarget(target);
            if (!path) break;
            auto format = path.WireFormat();
            if (!format) break;
            switch (format.HdrMetadata())
            {
            case DisplayWireFormatHdrMetadata::DolbyVisionLowLatency: return L"Dolby Vision（低延迟）";
            case DisplayWireFormatHdrMetadata::Hdr10: return L"HDR10";
            case DisplayWireFormatHdrMetadata::Hdr10Plus: return L"HDR10+";
            default: return format.Eotf() == DisplayWireFormatEotf::Sdr ? L"SDR" : L"HDR（类型未知）";
            }
        }
    }
    catch (winrt::hresult_error const&) {}
    return L"未知";
}
