import SwiftUI

struct RemotePanelView: View {
    @ObservedObject var state: AppState

    var body: some View {
        VStack(spacing: 14) {
            HStack {
                remoteButton("电源", icon: "power", key: "KEYCODE_POWER")
                Spacer()
                remoteButton("主页", icon: "house.fill", key: "KEYCODE_HOME")
                Spacer()
                remoteButton("菜单", icon: "line.3.horizontal", key: "KEYCODE_MENU")
            }

            VStack(spacing: 8) {
                dpadButton("chevron.up", key: "KEYCODE_DPAD_UP")
                HStack(spacing: 12) {
                    dpadButton("chevron.left", key: "KEYCODE_DPAD_LEFT")
                    Button {
                        state.sendRemoteKey("KEYCODE_DPAD_CENTER")
                    } label: {
                        Text("OK")
                            .font(.system(size: 13, weight: .bold))
                            .frame(width: 56, height: 56)
                            .background(Circle().fill(Color.accentColor.opacity(0.26)))
                    }
                    .buttonStyle(.plain)
                    dpadButton("chevron.right", key: "KEYCODE_DPAD_RIGHT")
                }
                dpadButton("chevron.down", key: "KEYCODE_DPAD_DOWN")
            }

            HStack(spacing: 10) {
                remoteButton("返回", icon: "arrow.uturn.backward", key: "KEYCODE_BACK")
                remoteButton("静音", icon: "speaker.slash.fill", key: "KEYCODE_VOLUME_MUTE")
                remoteButton("音量-", icon: "speaker.wave.1.fill", key: "KEYCODE_VOLUME_DOWN")
                remoteButton("音量+", icon: "speaker.wave.3.fill", key: "KEYCODE_VOLUME_UP")
            }

            Text("独立置顶窗口，可自由拖动")
                .font(.system(size: 11))
                .foregroundStyle(.secondary)
        }
        .padding(16)
        .frame(width: 248)
        .disabled(!state.online)
    }

    private func dpadButton(_ symbol: String, key: String) -> some View {
        Button {
            state.sendRemoteKey(key)
        } label: {
            Image(systemName: symbol)
                .font(.system(size: 16, weight: .semibold))
                .frame(width: 48, height: 40)
                .background(RoundedRectangle(cornerRadius: 10, style: .continuous).fill(Color.primary.opacity(0.08)))
        }
        .buttonStyle(.plain)
    }

    private func remoteButton(_ title: String, icon: String, key: String) -> some View {
        Button {
            state.sendRemoteKey(key)
        } label: {
            VStack(spacing: 4) {
                Image(systemName: icon).font(.system(size: 13))
                Text(title).font(.system(size: 10))
            }
            .frame(width: 50, height: 42)
            .background(RoundedRectangle(cornerRadius: 9, style: .continuous).fill(Color.primary.opacity(0.07)))
        }
        .buttonStyle(.plain)
    }
}
