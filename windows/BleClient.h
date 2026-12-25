#pragma once

#include "BleProtocolCore.h"

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace Ble
{
    struct Peer
    {
        uint64_t address{};
        int addressType{ 2 };
    };

    class Client : public std::enable_shared_from_this<Client>
    {
    public:
        using Clock = std::chrono::steady_clock;
        using Dispatch = std::function<void(std::function<void()>)>;
        using Completion = std::function<void(std::optional<Response>)>;

        explicit Client(Dispatch dispatch);
        ~Client();

        Client(Client const&) = delete;
        Client& operator=(Client const&) = delete;

        void Start(std::wstring_view token, std::optional<Peer> preferred = std::nullopt);
        void Stop();
        void Send(Command command, int value, Completion completion);
        void SendRaw(Command command, std::string line, Completion completion);
        void Tick();
        Clock::time_point Deadline() const;

        std::function<void(Status)> OnStatus;
        std::function<void(Peer)> OnRemember;
        std::function<void(Response const&)> OnState;
        std::function<void()> OnDeadlineChanged;

    private:
        struct Impl;
        std::unique_ptr<Impl> m_impl;
    };
}
