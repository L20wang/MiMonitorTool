import AppKit
import SwiftUI

final class VolumeHUD {
    private var panel: NSPanel?
    private var hostingView: NSHostingView<HudCardView>?
    private var lastSize: NSSize = .zero
    private var hideWork: DispatchWorkItem?

    func show(title: String, subtitle: String, progress: Double? = nil, muted: Bool = false) {
        let content = HudCardView(title: title, subtitle: subtitle, progress: progress, muted: muted)
        let size = NSSize(width: 240, height: progress != nil ? 76 : 62)

        if panel == nil {
            let host = NSHostingView(rootView: content)
            host.frame = NSRect(origin: .zero, size: size)
            let p = NSPanel(
                contentRect: NSRect(origin: .zero, size: size),
                styleMask: [.nonactivatingPanel, .borderless],
                backing: .buffered,
                defer: false
            )
            p.isOpaque = false
            p.backgroundColor = .clear
            p.level = .statusBar
            p.ignoresMouseEvents = true
            p.hasShadow = true
            p.collectionBehavior = [.canJoinAllSpaces, .transient, .ignoresCycle]
            p.contentView = host
            hostingView = host
            lastSize = size
            panel = p
        } else {
            hostingView?.rootView = content
            if size != lastSize {
                hostingView?.frame = NSRect(origin: .zero, size: size)
                panel?.setContentSize(size)
                lastSize = size
            }
        }

        guard let panel else { return }

        if let screen = NSScreen.main ?? NSScreen.screens.first {
            let vf = screen.visibleFrame
            let x = vf.midX - size.width / 2
            let y = vf.minY + 96
            panel.setFrameOrigin(NSPoint(x: x, y: y))
        }
        panel.orderFrontRegardless()

        hideWork?.cancel()
        let work = DispatchWorkItem { [weak self] in
            self?.panel?.orderOut(nil)
        }
        hideWork = work
        DispatchQueue.main.asyncAfter(deadline: .now() + 1.4, execute: work)
    }
}

private struct HudCardView: View {
    let title: String
    let subtitle: String
    let progress: Double?
    let muted: Bool

    var body: some View {
        VStack(alignment: .leading, spacing: 6) {
            HStack(spacing: 8) {
                Image(systemName: muted ? "speaker.slash.fill" : (progress != nil ? "speaker.wave.2.fill" : "display"))
                    .font(.system(size: 14, weight: .semibold))
                Text(title)
                    .font(.system(size: 13, weight: .semibold))
                    .lineLimit(1)
                Spacer()
                if !subtitle.isEmpty {
                    Text(subtitle)
                        .font(.system(size: 12, weight: .medium))
                        .foregroundStyle(.secondary)
                }
            }
            if let progress {
                ProgressView(value: max(0, min(1, progress)))
                    .progressViewStyle(.linear)
            }
        }
        .padding(.horizontal, 14)
        .padding(.vertical, 12)
        .background(.ultraThinMaterial, in: RoundedRectangle(cornerRadius: 14, style: .continuous))
        .overlay(
            RoundedRectangle(cornerRadius: 14, style: .continuous)
                .strokeBorder(Color.white.opacity(0.16), lineWidth: 1)
        )
    }
}
