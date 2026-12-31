#pragma once

#include <string>
#include <vector>

namespace NetworkScan
{
    struct DiscoveredDevice
    {
        std::wstring ip;      // e.g. 192.168.1.100:5555
        std::wstring model;   // e.g. MiTV-MFFU1 or ADB 5555
    };

    // Scans local IPv4 /24 subnets for open port 5555 (wireless ADB)
    std::vector<DiscoveredDevice> ScanLanAdbDevices(int timeoutMsPerHost = 120);

    // Returns true if Windows system proxy or a TUN/virtual proxy adapter is currently active
    bool HasLocalProxyOrTun();
}
