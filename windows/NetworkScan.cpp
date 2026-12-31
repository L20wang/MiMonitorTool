#include "pch.h"

#include "NetworkScan.h"
#include "Adb.h"

#include <algorithm>
#include <cstring>
#include <initializer_list>
#include <set>

#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "iphlpapi.lib")

namespace
{
    std::wstring ToLowerWide(std::wstring s)
    {
        for (auto& ch : s) ch = static_cast<wchar_t>(towlower(ch));
        return s;
    }

    bool ContainsAnyKeyword(std::wstring const& lower, std::initializer_list<wchar_t const*> words)
    {
        for (auto const* w : words)
        {
            if (lower.find(w) != std::wstring::npos) return true;
        }
        return false;
    }

    // Connects to TCP port and performs a lightweight 30-byte ADB CNXN handshake
    // so fake SYN-ACK responses from proxy TUN adapters are rejected immediately.
    bool ProbeAdbPort(uint32_t ipHostOrder, uint16_t port, int connectTimeoutMs)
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
        tv.tv_sec = connectTimeoutMs / 1000;
        tv.tv_usec = (connectTimeoutMs % 1000) * 1000;

        bool connected = false;
        if (select(0, nullptr, &writeSet, &exceptSet, &tv) > 0 && FD_ISSET(sock, &writeSet))
        {
            int err = 0;
            int len = sizeof(err);
            if (getsockopt(sock, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&err), &len) == 0 && err == 0)
                connected = true;
        }
        if (!connected)
        {
            closesocket(sock);
            return false;
        }

        // Standard ADB CNXN packet: header (24 bytes) + payload "host::" (6 bytes)
        // data_crc32 = sum("host::") = 'h'+'o'+'s'+'t'+':'+':' = 0x274
        static constexpr uint8_t kAdbCnxnPacket[30] = {
            'C', 'N', 'X', 'N',             // command: A_CNXN (0x4e584e43)
            0x00, 0x00, 0x00, 0x01,         // arg0: protocol version 0x01000000
            0x00, 0x10, 0x00, 0x00,         // arg1: maxdata 4096
            0x06, 0x00, 0x00, 0x00,         // data_length: 6
            0x74, 0x02, 0x00, 0x00,         // data_crc32: 0x00000274
            0xbc, 0xb1, 0xa7, 0xb1,         // magic: A_CNXN ^ 0xffffffff
            'h', 'o', 's', 't', ':', ':'
        };

        int sent = send(sock, reinterpret_cast<char const*>(kAdbCnxnPacket), static_cast<int>(sizeof(kAdbCnxnPacket)), 0);
        if (sent != static_cast<int>(sizeof(kAdbCnxnPacket)))
        {
            closesocket(sock);
            return false;
        }

        // Wait up to 300ms for a valid ADB banner ("AUTH" or "CNXN")
        fd_set readSet;
        FD_ZERO(&readSet);
        FD_SET(sock, &readSet);
        timeval readTv{};
        readTv.tv_sec = 0;
        readTv.tv_usec = 300 * 1000;

        bool isAdb = false;
        if (select(0, &readSet, nullptr, nullptr, &readTv) > 0 && FD_ISSET(sock, &readSet))
        {
            char magic[4]{};
            int got = recv(sock, magic, 4, 0);
            if (got == 4 &&
                (std::memcmp(magic, "AUTH", 4) == 0 || std::memcmp(magic, "CNXN", 4) == 0))
            {
                isAdb = true;
            }
        }
        closesocket(sock);
        return isAdb;
    }

    std::wstring FormatIp(uint32_t ipHostOrder)
    {
        return std::to_wstring((ipHostOrder >> 24) & 0xFF) + L"." +
               std::to_wstring((ipHostOrder >> 16) & 0xFF) + L"." +
               std::to_wstring((ipHostOrder >> 8) & 0xFF) + L"." +
               std::to_wstring(ipHostOrder & 0xFF);
    }

    bool IsAdbConnectSuccess(ProcResult const& res)
    {
        if (res.exitCode != 0) return false;
        std::wstring lower = ToLowerWide(res.output);
        if (lower.find(L"cannot") != std::wstring::npos ||
            lower.find(L"unable") != std::wstring::npos ||
            lower.find(L"failed") != std::wstring::npos)
            return false;
        return lower.find(L"connected") != std::wstring::npos;
    }
}

bool NetworkScan::HasLocalProxyOrTun()
{
    // 1. Check Windows system HTTP proxy (HKCU\...\Internet Settings\ProxyEnable)
    DWORD proxyEnable = 0;
    DWORD dataSize = sizeof(proxyEnable);
    if (RegGetValueW(
            HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Internet Settings",
            L"ProxyEnable",
            RRF_RT_REG_DWORD,
            nullptr,
            &proxyEnable,
            &dataSize) == ERROR_SUCCESS &&
        proxyEnable != 0)
    {
        return true;
    }

    // 2. Check active TUN / proxy virtual adapters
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
    if (rc != NO_ERROR) return false;

    for (auto* a = adapters; a != nullptr; a = a->Next)
    {
        if (a->OperStatus != IfOperStatusUp) continue;
        if (a->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
        if (a->IfType == IF_TYPE_PROP_VIRTUAL || a->PhysicalAddressLength == 0)
            return true;
        std::wstring desc = a->Description ? ToLowerWide(a->Description) : std::wstring{};
        std::wstring name = a->FriendlyName ? ToLowerWide(a->FriendlyName) : std::wstring{};
        auto keywords = { L"wintun", L"clash", L"mihomo", L"sing-box", L"wireguard", L"tailscale", L"vpn", L"tap-windows", L"openvpn" };
        if (ContainsAnyKeyword(desc, keywords) || ContainsAnyKeyword(name, keywords))
            return true;
    }
    return false;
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
    constexpr size_t kMaxDiscovered = 16;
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
                if (ProbeAdbPort(ip, 5555, timeoutMsPerHost))
                {
                    std::lock_guard<std::mutex> lock(foundMutex);
                    if (openIps.size() < kMaxDiscovered)
                        openIps.push_back(ip);
                }
            }
        });
    }
    for (auto& t : workers) t.join();
    WSACleanup();

    std::sort(openIps.begin(), openIps.end());
    std::vector<DiscoveredDevice> results;
    for (uint32_t ip : openIps)
    {
        std::wstring serial = FormatIp(ip) + L":5555";
        std::wstring model = L"无线 ADB 设备";
        if (auto bin = Adb::Binary())
        {
            auto conn = Adb::Run(*bin, { L"connect", serial }, 1800);
            if (IsAdbConnectSuccess(conn))
            {
                auto res = Adb::Run(*bin, { L"-s", serial, L"shell", L"getprop ro.product.model" }, 1800);
                if (res.exitCode == 0 && !res.output.empty())
                    model = res.output;
            }
        }
        results.push_back({ serial, model });
    }
    return results;
}
