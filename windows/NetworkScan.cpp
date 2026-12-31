#include "pch.h"

#include "NetworkScan.h"
#include "Adb.h"

#include <set>

#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "iphlpapi.lib")

namespace
{
    bool ProbeTcpPort(uint32_t ipHostOrder, uint16_t port, int timeoutMs)
    {
        SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (sock == INVALID_SOCKET) return false;

        u_long nonBlocking = 1;
        ioctlsocket(sock, FIONBIO, &nonBlocking);

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(port);
        addr.sin_addr.s_addr = htonl(ipHostOrder);

        connect(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));

        fd_set writeSet;
        fd_set exceptSet;
        FD_ZERO(&writeSet);
        FD_ZERO(&exceptSet);
        FD_SET(sock, &writeSet);
        FD_SET(sock, &exceptSet);
        timeval tv{};
        tv.tv_sec = timeoutMs / 1000;
        tv.tv_usec = (timeoutMs % 1000) * 1000;

        bool open = false;
        if (select(0, nullptr, &writeSet, &exceptSet, &tv) > 0 && FD_ISSET(sock, &writeSet))
        {
            int err = 0;
            int len = sizeof(err);
            if (getsockopt(sock, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&err), &len) == 0 && err == 0)
                open = true;
        }
        closesocket(sock);
        return open;
    }

    std::wstring FormatIp(uint32_t ipHostOrder)
    {
        return std::to_wstring((ipHostOrder >> 24) & 0xFF) + L"." +
               std::to_wstring((ipHostOrder >> 16) & 0xFF) + L"." +
               std::to_wstring((ipHostOrder >> 8) & 0xFF) + L"." +
               std::to_wstring(ipHostOrder & 0xFF);
    }
}

std::vector<NetworkScan::DiscoveredDevice> NetworkScan::ScanLanAdbDevices(int timeoutMsPerHost)
{
    WSADATA wsa{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return {};

    std::set<uint32_t> prefixes;
    std::set<uint32_t> selfIps;

    ULONG bufSize = 16384;
    std::vector<BYTE> buffer(bufSize);
    auto* adapters = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());
    ULONG rc = GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER,
            nullptr, adapters, &bufSize);
    if (rc == ERROR_BUFFER_OVERFLOW)
    {
        buffer.resize(bufSize);
        adapters = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());
        rc = GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER,
                nullptr, adapters, &bufSize);
    }
    if (rc == NO_ERROR)
    {
        for (auto* a = adapters; a != nullptr; a = a->Next)
        {
            if (a->OperStatus != IfOperStatusUp) continue;
            if (a->IfType == IF_TYPE_SOFTWARE_LOOPBACK || a->IfType == IF_TYPE_TUNNEL) continue;
            for (auto* uni = a->FirstUnicastAddress; uni != nullptr; uni = uni->Next)
            {
                if (!uni->Address.lpSockaddr || uni->Address.lpSockaddr->sa_family != AF_INET) continue;
                auto* sin = reinterpret_cast<sockaddr_in*>(uni->Address.lpSockaddr);
                uint32_t ip = ntohl(sin->sin_addr.s_addr);
                // Only private RFC1918 subnets (10/8, 172.16/12, 192.168/16)
                bool isPrivate = ((ip >> 24) == 10) ||
                                 ((ip >> 20) == ((172 << 4) | 1)) ||
                                 ((ip >> 16) == ((192 << 8) | 168));
                if (!isPrivate) continue;
                selfIps.insert(ip);
                prefixes.insert(ip & 0xFFFFFF00u);
            }
        }
    }

    std::vector<uint32_t> candidates;
    for (uint32_t base : prefixes)
    {
        for (uint32_t host = 1; host <= 254; ++host)
        {
            uint32_t ip = base | host;
            if (!selfIps.count(ip)) candidates.push_back(ip);
        }
    }

    std::mutex foundMutex;
    std::vector<uint32_t> openIps;
    std::atomic<size_t> nextIdx{ 0 };
    constexpr int kWorkerCount = 32;
    std::vector<std::thread> workers;
    workers.reserve(kWorkerCount);
    for (int w = 0; w < kWorkerCount; ++w)
    {
        workers.emplace_back([&] {
            for (;;)
            {
                size_t idx = nextIdx.fetch_add(1);
                if (idx >= candidates.size()) break;
                uint32_t ip = candidates[idx];
                if (ProbeTcpPort(ip, 5555, timeoutMsPerHost))
                {
                    std::lock_guard<std::mutex> lock(foundMutex);
                    openIps.push_back(ip);
                }
            }
        });
    }
    for (auto& t : workers) t.join();
    WSACleanup();

    std::vector<DiscoveredDevice> results;
    for (uint32_t ip : openIps)
    {
        std::wstring serial = FormatIp(ip) + L":5555";
        std::wstring model = L"无线 ADB 设备";
        if (auto bin = Adb::Binary())
        {
            Adb::Run(*bin, { L"connect", serial }, 1800);
            auto res = Adb::Run(*bin, { L"-s", serial, L"shell", L"getprop ro.product.model" }, 1800);
            if (res.exitCode == 0 && !res.output.empty())
                model = res.output;
        }
        results.push_back({ serial, model });
    }
    return results;
}
