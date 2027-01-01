# GProControl — Redmi G Pro 显示器多端控制中心（Windows / macOS / 手机 WebUI）

专为 **Redmi G Pro 智能显示器系列**（32U / 27U）打造的多端控制中心：**Windows 11 托盘面板 + macOS 菜单栏应用 + 手机/平板局域网 WebUI + 显示器端伴侣 App**。不用摸显示器背后的摇杆或找遥控器，直接在电脑或手机上调节亮度、音量、信号源、分区控光、320Hz / FreeSync、游戏准星、底部屏幕灯，并支持 **画质预设组 + 系统 HDR 联动 + `GPROU:` 分享码互通**。

| Windows 桌面端（快捷与预设） | 手机端 WebUI（局域网扫码即控） |
| :---: | :---: |
| <img src="docs/images/windows-main.png" alt="GProControl Windows 主界面（快捷与预设）" width="320" /> | <img src="docs/images/mobile-quick.png" alt="GProControl 手机端 WebUI 主界面（快捷页）" width="210" /> |

<details>
<summary><b>点击展开更多桌面端界面截图（画面 / 游戏 / 灯效遥控 / 连接设置 / 预设管理）</b></summary>

<br />

| 画面调节 | 游戏辅助 | 灯效与遥控 |
| :---: | :---: | :---: |
| <img src="docs/images/windows-picture.png" alt="桌面端画面页" width="250" /> | <img src="docs/images/windows-game.png" alt="桌面端游戏页" width="250" /> | <img src="docs/images/windows-light-remote.png" alt="桌面端灯效与遥控页" width="250" /> |

| 连接设置（一键安装伴侣 App） | 预设组管理（分享码 / 双槽位） |
| :---: | :---: |
| <img src="docs/images/windows-settings-connect.png" alt="桌面端连接设置" width="360" /> | <img src="docs/images/windows-settings-presets.png" alt="桌面端预设组管理" width="360" /> |

</details>

<details>
<summary><b>点击展开更多手机端 WebUI 截图（画面 / 游戏 / 灯效 / 设置与预设）</b></summary>

<br />

| 画面调节 | 游戏与同步 | 灯效与遥控入口 | 设置与预设管理 |
| :---: | :---: | :---: | :---: |
| <img src="docs/images/mobile-picture.png" alt="手机端画面页" width="190" /> | <img src="docs/images/mobile-game.png" alt="手机端游戏页" width="190" /> | <img src="docs/images/mobile-light.png" alt="手机端灯效页" width="190" /> | <img src="docs/images/mobile-settings.png" alt="手机端设置与预设管理" width="190" /> |

</details>

---

## 兼容性与实测状态

### 1. 支持的显示器型号

支持基于 **EDID 产品码 + 设备信息自动识别**，也可在桌面端「设置 → 连接设置」或手机端「设置」顶部 **手动指定型号**：

| 显示器型号 | EDID 特征码 | 适配特性 | 测试状态 |
| --- | --- | --- | --- |
| **Redmi G Pro 32U (2026 款)** | `XMI300A` | 全功能支持（含 USB-C、HDMI eARC、1152 分区控光、320Hz 双模、屏幕灯） | ✅ **Windows + 手机端已完全实测** |
| **Redmi G Pro 27U (2026 款)** | `XMI3009` | 与 32U 主板与命令集同源，全功能支持 | 🔶 理论完全兼容，欢迎实机反馈 |
| **Redmi G Pro 27U (2025 款)** | `XMI27B3` | 专属背部氛围灯（6 模式含屏幕同色 + 12 色预设）、FPS 帧率开关；自动隐藏无硬件的 USB-C / eARC / 定时器 / 秒表 / 动态清晰度 | ✅ **Windows 端已完全实测** |

### 2. 多端支持说明
- **Windows（Win10 1809+ / Win11 x64）**：配合 Redmi G Pro 32U 与 27U (2025 款) 已完成全链路实测；安装包**已内置官方 `adb`**，无需额外配置环境。
- **macOS（macOS 13+ Apple Silicon）**：已通过 CI 编译与核心单测，安装包同样**已内置官方 `adb`**，欢迎 Mac 用户实机反馈；功能与 Windows 端基本对齐，仅缺少**主动开关系统 HDR**（macOS 暂不开放系统 HDR 开关 API，支持检测外接屏 HDR 状态自动跟随预设槽位）。
- **手机 / 平板 WebUI（Android / iOS 浏览器）**：内置在显示器端伴侣 App 中，**目前仅支持局域网控制**（手机与显示器需连接在同一 Wi-Fi / 路由器下），扫码即可免输 Token 直连。

---

## 快速上手（桌面端用户 · 小白 3 步搞定）

> 推荐使用 **局域网直连模式**：响应最快（毫秒级）、无需电脑带蓝牙，也无需命令行操作。

### 第 1 步：下载并打开桌面客户端
前往 [GitHub Releases](https://github.com/lingjiameng/MiMonitorTool/releases) 下载最新版本：
- **Windows**：下载 `GProControl-*-Windows-x64-Setup.exe` 安装（或解压便携版 `GProControl-*-Windows-x64.zip` 运行 `GProControl.exe`）。
- **macOS**：下载 `GProControl-*-macOS-arm64.dmg` 打开后将 `GProControl.app` 拖入「应用程序」并启动（首次打开若提示无法验证开发者，右键点「打开」放行一次即可；后续升级因签名固定无需重新授权权限）。

启动后，Windows 右下角任务栏 / macOS 顶部菜单栏会出现显示器图标（自动显示识别到的显示器型号与连接状态）。

### 第 2 步：在显示器开启一次「网络 ADB 调试」
使用显示器遥控器打开显示器设置 → **关于** → 连续点击 **「产品型号」** 开启开发者模式 → 在「账号与安全 / 开发者选项」中打开 **网络 ADB 调试**（仅首次一键安装或升级伴侣 App 时需要，装完后可随时关闭 ADB）。

### 第 3 步：一键安装伴侣 App 并自动连接
1. 点击托盘 / 菜单栏图标 → 点击 **「设置与预设...」**。
2. 「连接方式」保持默认 **「局域网直连（推荐）」**。
3. 在 **「通过 ADB 一键安装显示器伴侣 App」** 区域点击 **「扫描 ADB」**（或手动输入显示器 IP，如 `192.168.1.100`），点击 **「一键安装 App」**（安装包已内置官方 `adb`，无需手动安装 `platform-tools`，任意连接模式下均可直接执行）。
4. 桌面端会自动完成：推送安装伴侣 App → 部署底层组件 → 授予权限与保活白名单 → **自动生成 10 位随机安全 Token 并同步到显示器与本机** → 自动拉起服务并连接。

安装完成后即可畅快使用！以后电脑和显示器开机都会自动重连，此时也可以直接用手机扫码打开手机端控制台。

---

## 只想用手机端控制？（无需电脑客户端）

> ⚠️ **注意**：手机端 WebUI **目前仅支持局域网控制**，请确保手机与显示器连接在**同一个 Wi-Fi / 路由器**下（暂不支持蓝牙直连或公网远程控制）。

如果你不打算安装 Windows / macOS 桌面端，只想用手机或平板直接调节显示器，只需把伴侣 APK 安装到显示器上即可：

1. **单独下载伴侣 APK**：前往 [GitHub Releases](https://github.com/lingjiameng/MiMonitorTool/releases) 下载 `GProControlBLE-*.apk`。
2. **安装到显示器**：将 APK 拷贝到 U 盘插到显示器 USB 接口，用显示器自带的「高清播放器 / 文件管理」找到并安装（也可用手机无线传软件或命令行 `adb install` 安装）。
3. **打开显示器端伴侣 App**：在显示器应用列表中启动 **GProControl 伴侣服务**，按提示确认所需权限，并保持 **「手机网页控制」** 为开启状态（默认开启），页面左侧会直接显示 **局域网访问二维码** 与地址（默认端口 `27892`）。
4. **手机扫码免输 Token 直连**：确保手机与显示器在同一局域网，用手机相机或浏览器扫描显示器屏幕上的二维码即可自动完成配对登录（首次连接会弹窗让你确认显示器型号）。
5. **（可选）添加到手机桌面**：由于局域网使用 `http://` 协议，浏览器不会自动弹出「安装应用」提示；如需一键直达，可在手机浏览器菜单中点击 **「添加快捷方式」**（iPhone Safari 为「分享 → 添加到主屏幕」）。
6. **（可选）防止后台休眠断连**：在显示器伴侣 App 页面下方可按需打开「无障碍设置」与「电池优化设置」，提升切源与后台保活稳定性。

---

## 三种桌面连接模式（独立并列，按需选择）

在「设置与预设 → 连接设置」中可随时切换三种完全独立的模式：

| 连接模式 | 适合人群 | 特点 |
| --- | --- | --- |
| **局域网直连（推荐）** | 电脑和显示器在同一路由器 / 局域网下 | 速度最快、滑条跟手，**不需要电脑有蓝牙**，支持 UDP 一键自动发现显示器，同时与手机 WebUI 复用 `27892` 端口 |
| **蓝牙直连（BLE）** | 显示器不连 Wi-Fi / 跨网段使用 | 低功耗蓝牙直连，显示器断网也能控制全部功能 |
| **纯 ADB 模式** | 不想在显示器上安装任何 App | 直接走显示器 5555 端口控制，支持局域网扫描发现 |

> **安全说明**：显示器端伴侣 App 采用横屏双栏 TV 界面（支持遥控器高对比度焦点导航），首次启动生成 **10 位随机安全 Token**，支持随时重置 Token、刷新一次性扫码配对码，或分别开关局域网 / 蓝牙 / 手机网页控制服务。

---

## 核心功能一览

### 1. 画质预设组 + 系统 HDR 联动 + `GPROU:` 分享码
- **一键切换场景**：桌面端与手机端首页均展示预设卡片（内置 `日常办公`、`FPS 竞技`、`HDR 影院`、`夜间护眼`，均可自由修改与删除），Windows 端支持托盘右键快速切换与全局快捷键（`Ctrl+Alt+1..4`、`Ctrl+Alt+P` 循环切换）。
- **联动电脑系统 HDR**：Windows 端每个预设可单独设置「切换时联动系统 HDR」（`保持不变` / `自动开启` / `自动关闭`），**仅针对目标红米显示器切换，不影响多屏副屏；未直连本机（纯远程控制）时自动跳过本机 HDR 检测，绝不误判笔记本内屏**；macOS 端支持检测外接屏 HDR 状态自动跟随预设槽位。
- **SDR / HDR 双槽位隔离与差量更新**：每个预设独立保存 SDR 与 HDR 两套画质参数，应用时自动对比当前显示器状态跳过未改动项，避免重复写入与闪屏。
- **跨端 `GPROU:` 分享码 & JSON 导入导出**：支持一键生成紧凑的 `GPROU:` 分享码（带机型与预设名文本前缀）或批量导出/导入 JSON 文件，Windows / macOS / 手机端 WebUI 三端预设格式完全互通。

### 2. 完整硬件参数控制与 TV 专区
- **快捷页**：预设组卡片、亮度与音量滑条、一键静音、手机端支持信号源直切与「管理」直达预设页。
- **画面页**：画面模式（标准 / 游戏 / 电影）、精密控光（关 / 低 / 中 / 高）、色温（含自定义 RGB 三色增益）、色域、灰阶响应时间、运动补偿（MEMC）、HDR 色调映射、自动光感、动态清晰度、黑色级别 / 对比度 / 饱和度 / 色调 / 锐度、恢复模式默认。
- **游戏页**：320Hz 竞技模式、FreeSync Pro、游戏准星与动态准星、狙击镜与狙击夜视、暗场增强 Pro、FPS 计数器、秒表、游戏定时器。
- **灯效与遥控**：屏幕灯（底部炫彩灯：照明 / 氛围 / 纯色 / 七彩 / 关 + 亮度 / 色温 / 颜色，2025 款 27U 自动切换为背部氛围灯）、信号源切换（DP / HDMI 1 / HDMI 2 / USB-C）、声音输出（扬声器 / HDMI eARC / 耳机孔）、**桌面端独立可拖动置顶遥控器弹窗** / **手机端独立全屏虚拟遥控器**。
- **Windows TV 专区**：支持拖拽 APK 一键推送安装到显示器，以及实验性 4K UI 模式切换（带风险提示与一键恢复 1080p）。
- **系统增强**：接管键盘音量键直控显示器音量（Windows 按住 `Alt` / macOS 按住 `Option` 临时调系统音量）、**联动 Windows 系统亮度滑块 / 笔记本亮度快捷键同步调节显示器背光**、开机自启、Windows 分辨率/DPI 切换自适应不位移、悬浮提示 HUD。

---

## 常见问题（FAQ）

<details>
<summary><b>Q1：一键安装伴侣 App 或扫描 ADB 时提示无法连接 / 扫不到设备？</b></summary>

1. 请确认电脑与显示器连接在同一个局域网（同一路由器下）。
2. **检查是否开启了本地代理 / TUN 虚拟网卡**（如 Clash、v2rayN 等）：代理可能劫持局域网连接导致 ADB 扫描不全或连不上，建议暂时关闭代理或将局域网网段加入直连绕过。
3. 请确认显示器已通过「设置 → 关于 → 连续点击产品型号」开启开发者模式，并打开「网络 ADB 调试」；首次连接时显示器屏幕会弹出授权框，请用遥控器勾选「始终允许」并确认。
4. 安装包已内置官方 `adb`，若仍提示未找到 `adb`，请确认便携版解压完整（`Assets` 目录完整未被杀毒软件误删）。
</details>

<details>
<summary><b>Q2：只用局域网或手机端控制，可以关掉显示器的蓝牙广播吗？</b></summary>

可以。在显示器上打开 **GProControl 伴侣服务**，用遥控器选中并关闭 **「蓝牙控制」** 即可，且后续覆盖升级伴侣 App 时会保留你手动设置的开关状态。
</details>

<details>
<summary><b>Q3：自动识别型号不对，或手里是其他红米型号怎么办？</b></summary>

桌面端进入「设置与预设 → 连接设置」，或手机端进入「设置」，在顶部的 **「显示器型号」** 下拉框中均可随时手动指定型号；桌面端下方会显示当前读取到的设备码，欢迎把新机型的信息反馈到 Issue 以便加入自动识别表。
</details>

<details>
<summary><b>Q4：为什么手机浏览器打开 WebUI 没有自动提示「安装应用」？</b></summary>

浏览器自动弹出 PWA 安装提示需要 `HTTPS` 协议，而显示器局域网控制台使用 `http://192.168.x.x:27892/`，无法给内网 IP 签发受信任的 HTTPS 证书。如需桌面快捷入口，直接在手机浏览器菜单中点击 **「添加快捷方式」**（iPhone Safari 为「分享 → 添加到主屏幕」）即可。
</details>

<details>
<summary><b>Q5：macOS 首次打开提示“无法验证开发者”？</b></summary>

由于 macOS 版采用免费持久自签名证书（未经 Apple 付费公证），首次打开时请右键点击 `GProControl.app` 选择「打开」（或在「系统设置 → 隐私与安全性」点击「仍要打开」）。放行一次后即可正常使用，且因签名证书固定，后续升级版本不会丢失蓝牙与辅助功能权限。
</details>

---

## Windows 显示器麦克风（实验性）

在「设置 → 联动与系统 → 显示器麦克风」确认网络 ADB 地址，开启按需拾音。功能默认关闭，独立记住授权地址，换设备前请先关闭。仅在可信局域网使用，并在显示器上确认 ADB 调试授权。只支持具备可用内置麦克风的 MiTV 系列固件，部分系统可能禁止后台录音。

1. 从 [VB-Audio](https://vb-audio.com/Cable/) 安装标准 VB-CABLE。程序不会安装驱动、改名或修改默认音频设备。请避免向这条虚拟线同时播放其他声音。
2. 确认 `GProControl.exe` 旁有随程序构建的 `MonitorMicServer.jar`。另建 `Mic` 文件夹，放入支持 WDM-KS 的 PortAudio v19 x64 库 `libportaudio64bit.dll`。此库需自行安装，可从 [sounddevice 0.5.6](https://pypi.org/project/sounddevice/0.5.6/#files) 的 win_amd64 wheel 内 `_sounddevice_data/portaudio-binaries/` 解压。用 Get-FileHash 核对该版本的 SHA-256 为 `EC080194F01E4095C7FB43DBD7ED05AF922C5B34295056A9FF56782741D65481`。

3. 在通话软件中选择 CABLE Output 录音端。首次使用要等待 ADB 连接。正常说话时根据电平调节增益，较轻的声音可先尝试 +12 dB。增强时会对大音量峰值软限幅，底噪也可能被放大。

打开按需拾音后，托盘进程会通过 ADB 在显示器上预先启动辅助进程，保持专用的标准输入输出通道。待机时不打开麦克风，也不创建端口转发。只有 VB-CABLE 录音端有活动会话且未静音时，才采集 48 kHz 双声道 PCM 并送入虚拟声卡。音频只在内存中缓存。录音预览和常驻监听也会触发拾音。托盘橙点表示正在拾音。

当最后一个客户端停止录音或该录音端静音时，显示器释放麦克风并恢复待机。应用内静音可能仍占用录音端。关闭设置窗口后按需拾音仍有效，关闭功能或退出托盘会断开辅助进程。拾音期间若约 1.1 秒没有收到心跳，辅助进程会自行退出。刚启动或网络重连时需要额外等待。

如需重建显示器端组件，请安装 JDK 21、Android SDK Platform 35 和 Build Tools 36.0.0，设置 `JAVA_HOME` 与 `ANDROID_HOME`，在仓库根目录用 PowerShell 运行 `./windows/tools/Build-MonitorMicServer.ps1`。源码见 [MonitorMicServer.java](windows/tools/MonitorMicServer.java)，要求 Android 10 或更高版本。

## 开发者构建指南

<details>
<summary>点击展开目录结构与本地编译步骤</summary>

### 目录结构
```text
MiMonitorTool/
├─ Assets/                         # 设备端运行 JAR
├─ docs/images/                    # README 界面截图（已清理元数据）
├─ web/                            # 手机/平板局域网 WebUI（Vue 3 + TypeScript + Tailwind）
│  ├─ src/                         # App / QuickTab / PictureTab / GameTab / LightTab / SettingsTab / RemoteTab
│  └─ tests/shareCodec.test.mjs    # 预设引擎与 GPROU 分享码单元测试
├─ android/                        # 显示器端伴侣 APK（纯 Java，零第三方依赖，内嵌 web/dist）
│  ├─ src/com/gprocontrol/ble/     # BleControlService / LanControlServer / WebHttpHandler / WebPresetStore / MonitorController
│  ├─ tests/WebControlTests.java   # 纯 Java WebUI 安全校验、二维码与预设存储单测
│  ├─ build-apk.sh                 # Android SDK CLI 构建与签名脚本
│  └─ install-apk.sh               # 可选命令行 ADB 安装脚本
├─ windows/                        # Windows 原生 C++/WinRT + WinUI 3 应用
│  ├─ GProControl.vcxproj          # Visual Studio 2022 / WinUI 3 自包含工程
│  ├─ MonitorTypes.h               # 硬件映射、多机型 EDID 识别与能力表
│  ├─ PresetEngine.h/.cpp          # 跨平台预设组引擎（SDR/HDR 双槽位 + GPROU 分享码 + 系统 HDR 联动）
│  ├─ BleProtocolCore.h/.cpp       # 统一指令协议编解码（局域网 & 蓝牙共用）
│  ├─ LanClient.h/.cpp             # 局域网 TCP 客户端与 UDP 自动发现
│  ├─ BleClient.h/.cpp             # Windows BLE GATT 客户端
│  ├─ Adb.h/.cpp & Device.h/.cpp   # ADB 执行器、硬件控制与一键部署伴侣 App
│  ├─ NetworkScan.h/.cpp           # 无线 ADB 局域网扫描（含真 ADB 握手校验与代理检测）
│  ├─ HdrMonitor.h/.cpp            # DisplayConfig 单屏 HDR 检测与切换
│  ├─ MainWindow.h/.cpp            # Win11 托盘弹出面板（自适应分辨率/DPI 切换）
│  ├─ RemoteWindow.h/.cpp          # 独立可拖动置顶遥控器弹窗
│  ├─ SettingsWindow.h/.cpp        # 连接设置 / 预设组管理 / 联动与系统 / TV 专区窗口
│  ├─ OverlayHud.h/.cpp            # Acrylic 悬浮提示
│  ├─ TrayHost.cpp & App.cpp       # 双进程托盘宿主与 WinUI 渲染进程 IPC
│  └─ tests/CoreTests.cpp          # 核心映射、机型识别、预设组与协议单元测试
├─ macos/                          # macOS 原生 SwiftUI 菜单栏应用（macOS 13+ arm64）
│  ├─ Sources/Core/                # MonitorTypes / Config / Protocol / PresetEngine / LanClient / BleClient / Adb / Device
│  ├─ Sources/App/                 # GProControlApp / AppState / DisplayDetector / PanelContent / SettingsView / RemotePanel / VolumeHUD
│  ├─ Tests/main.swift             # macOS Core Swift 单元测试
│  └─ build.sh & test.sh           # 纯 swiftc CLI 编译与测试脚本
└─ .github/workflows/              # Windows + macOS + Android + WebUI 联合自动构建与发布 CI
```

### 1. 构建手机端 WebUI 与显示器端伴侣 APK（Linux / macOS）
```bash
cd web && npm ci && npm run typecheck && npm test && npm run build && cd ..
./android/build-apk.sh
# 产物：android/build/GProControlBLE.apk
```

### 2. 构建 Windows 客户端（Windows 10/11 x64）
```powershell
cd windows
.\build.ps1
.\package.ps1
```

### 3. 构建与测试 macOS 客户端（macOS 13+ Apple Silicon）
```bash
./macos/test.sh
./macos/build.sh
# 产物：macos/build/GProControl.app
```

### 4. 运行 C++ 核心单元测试
```bash
g++ -std=c++17 -O2 -Wall -Wextra \
  windows/tests/CoreTests.cpp windows/PresetEngine.cpp \
  windows/BleProtocolCore.cpp windows/VolumeSyncQueue.cpp windows/UpdateCore.cpp \
  -pthread -o /tmp/CoreTests && /tmp/CoreTests
```
</details>

---

## 致谢

本项目底层寄存器、设备控制工具及架构设计参考并致谢以下开源项目（均采用 MIT 协议）：
- [YiHoooong/Mimonitor_Toolbox](https://github.com/YiHoooong/Mimonitor_Toolbox)
- [HanHan666666/redmi-g-pro-27u-monitorswitch](https://github.com/HanHan666666/redmi-g-pro-27u-monitorswitch)

## 开源协议

本项目采用 [Apache License 2.0](LICENSE) 开源协议；第三方组件版权声明与致谢清单请参见 [NOTICE](NOTICE)。
