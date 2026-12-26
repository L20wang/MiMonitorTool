import Foundation

enum VolumeKey: Equatable {
    case up
    case down
    case mute
}

struct VolumeKeyAction: Equatable {
    let key: VolumeKey
    let isRepeat: Bool
}

struct VolumeKeyModifiers: OptionSet, Equatable {
    let rawValue: UInt8
    static let option  = VolumeKeyModifiers(rawValue: 1 << 0)
    static let shift   = VolumeKeyModifiers(rawValue: 1 << 1)
    static let command = VolumeKeyModifiers(rawValue: 1 << 2)
    static let control = VolumeKeyModifiers(rawValue: 1 << 3)
}

enum VolumeKeyState: Equatable {
    case down, up, other
}

struct VolumeKeyEvent: Equatable {
    let keyCode: Int32
    let state: VolumeKeyState
    let isRepeat: Bool
    let modifiers: VolumeKeyModifiers
}

enum VolumeKeyDecision: Equatable {
    case passThrough
    case passThroughStrippingOption
    case consume(VolumeKeyAction?)
}

/// Pure state machine for macOS media volume keys (NX_KEYTYPE_SOUND_UP=0, DOWN=1, MUTE=7).
struct VolumeKeyPolicy {
    static let keySoundUp: Int32 = 0
    static let keySoundDown: Int32 = 1
    static let keyMute: Int32 = 7

    private var swallowedKeys: Set<Int32> = []

    mutating func reset() {
        swallowedKeys.removeAll()
    }

    mutating func decide(event: VolumeKeyEvent, shouldCapture: Bool) -> VolumeKeyDecision {
        let mapped: VolumeKey?
        switch event.keyCode {
        case Self.keySoundUp: mapped = .up
        case Self.keySoundDown: mapped = .down
        case Self.keyMute: mapped = .mute
        default: return .passThrough
        }
        guard let key = mapped else { return .passThrough }

        // Holding Option temporarily bypasses monitor capture to adjust macOS system volume
        if event.modifiers.contains(.option) {
            swallowedKeys.remove(event.keyCode)
            return .passThroughStrippingOption
        }
        if !event.modifiers.isEmpty {
            return .passThrough
        }

        if event.state == .up {
            if swallowedKeys.remove(event.keyCode) != nil {
                return .consume(nil)
            }
            return .passThrough
        }

        guard event.state == .down, shouldCapture else {
            return .passThrough
        }
        swallowedKeys.insert(event.keyCode)
        return .consume(VolumeKeyAction(key: key, isRepeat: event.isRepeat))
    }
}

struct VolumeStepAccelerator {
    private var lastDirection = 0
    private var lastTime: TimeInterval = 0
    private var streak = 0

    mutating func reset() {
        lastDirection = 0
        lastTime = 0
        streak = 0
    }

    mutating func nextStep(direction: Int, isRepeat: Bool, now: TimeInterval = Date().timeIntervalSinceReferenceDate) -> Int {
        guard direction != 0 else { return 0 }
        let dt = now - lastTime
        if direction == lastDirection && dt < 0.45 {
            streak += 1
        } else {
            streak = isRepeat ? 2 : 1
        }
        lastDirection = direction
        lastTime = now
        if streak >= 6 { return 5 }
        if streak >= 3 { return 2 }
        return 1
    }
}
