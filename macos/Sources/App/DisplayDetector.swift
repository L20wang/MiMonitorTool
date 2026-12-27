import AppKit
import CoreGraphics

struct ExternalDisplaySnapshot: Equatable {
    var edidProductCode: String = ""
    var friendlyName: String = ""
    var hdrEnabled: Bool? = nil
    var pixelWidth: Int = 0
    var pixelHeight: Int = 0
    var refreshHz: Int = 0
}

enum DisplayDetector {
    /// Decodes a 16-bit EDID compressed 3-letter PNP vendor ID (e.g. 0x61A9 -> "XMI").
    static func decodePnpVendor(_ vendor: UInt32) -> String {
        let c1 = (vendor >> 10) & 0x1F
        let c2 = (vendor >> 5) & 0x1F
        let c3 = vendor & 0x1F
        guard (1...26).contains(c1), (1...26).contains(c2), (1...26).contains(c3) else {
            return ""
        }
        let scalars: [UnicodeScalar] = [
            UnicodeScalar(64 + c1)!,
            UnicodeScalar(64 + c2)!,
            UnicodeScalar(64 + c3)!,
        ]
        return String(String.UnicodeScalarView(scalars))
    }

    static func formatEdidCode(vendor: UInt32, model: UInt32) -> String {
        let pnp = decodePnpVendor(vendor)
        guard !pnp.isEmpty else { return "" }
        return String(format: "%@%04X", pnp, model & 0xFFFF)
    }

    /// Queries external displays, preferring any Xiaomi/Redmi monitor (XMI* or name containing Redmi/Xiaomi).
    static func queryTargetDisplay() -> ExternalDisplaySnapshot {
        var candidates: [ExternalDisplaySnapshot] = []
        for screen in NSScreen.screens {
            guard let num = screen.deviceDescription[NSDeviceDescriptionKey("NSScreenNumber")] as? NSNumber else {
                continue
            }
            let displayID = CGDirectDisplayID(num.uint32Value)
            if displayID == 0 || CGDisplayIsBuiltin(displayID) != 0 { continue }

            let vendor = CGDisplayVendorNumber(displayID)
            let model = CGDisplayModelNumber(displayID)
            let edidCode = formatEdidCode(vendor: vendor, model: model)
            let name = screen.localizedName
            let isHdr = screen.maximumPotentialExtendedDynamicRangeColorComponentValue > 1.0
            var pw = 0
            var ph = 0
            var hz = 0
            if let mode = CGDisplayCopyDisplayMode(displayID) {
                pw = mode.pixelWidth
                ph = mode.pixelHeight
                if mode.refreshRate > 0 {
                    hz = Int(mode.refreshRate.rounded())
                }
            }
            candidates.append(ExternalDisplaySnapshot(
                edidProductCode: edidCode,
                friendlyName: name,
                hdrEnabled: isHdr,
                pixelWidth: pw,
                pixelHeight: ph,
                refreshHz: hz
            ))
        }

        if let xiaomi = candidates.first(where: {
            $0.edidProductCode.uppercased().hasPrefix("XMI") ||
            $0.friendlyName.lowercased().contains("redmi") ||
            $0.friendlyName.lowercased().contains("xiaomi")
        }) {
            return xiaomi
        }
        return candidates.first ?? ExternalDisplaySnapshot()
    }
}
