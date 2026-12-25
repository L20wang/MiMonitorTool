#pragma once

#include "BleProtocolCore.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Lan
{
    constexpr uint16_t kDefaultPort = 27892;
    constexpr uint16_t kDiscoveryPort = 27893;

    struct DiscoveredMonitor
    {
        std::wstring ip;
        uint16_t port{ kDefaultPort };
        std::wstring model;
        std::wstring version;
    };

    // Broadcast UDP discovery (GPRO_DISCOVER_V1) to find monitors running the GProControl companion app.
    std::vector<DiscoveredMonitor> DiscoverMonitors(int timeoutMs = 1000);

    // Parse "GPRO_MONITOR_V1|<port>|<model>|<version>" reply (exported for unit tests).
    std::optional<DiscoveredMonitor> ParseDiscoveryReply(std::wstring const& ip, std::string_view payload);

    class Client : public std::enable_shared_from_this<Client>
    {
    public:
        using Dispatch = std::function<void(std::function<void()>)>;
        using Completion = std::function<void(std::optional<Ble::Response>)>;

        explicit Client(Dispatch dispatch);
        ~Client();

        Client(Client const&) = delete;
        Client& operator=(Client const&) = delete;

        void Start(std::wstring_view hostPort, std::wstring_view token);
        void Stop();
        void Send(Ble::Command command, int value, Completion completion);
        void SendRaw(Ble::Command command, std::string line, Completion completion);

        std::function<void(Ble::Status)> OnStatus;
        std::function<void(Ble::Response const&)> OnState;

    private:
        struct Impl;
        std::unique_ptr<Impl> m_impl;
    };
}
