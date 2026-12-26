# GProControl — Redmi G Pro 32U 桌面控制中心

专为 **Redmi G Pro 32U** 显示器打造的 Windows 11 原生托盘控制台（后续将持续规划 macOS 等多端支持）。不用摸显示器背后的摇杆或找遥控器，直接在电脑右下角托盘即可调节亮度、音量、信号源、分区控光、320Hz / FreeSync、游戏准星、屏幕炫彩灯，并支持 **一键切换画质预设组 + 联动电脑系统 HDR 开关**。

<p align="center">
  <img src="docs/images/windows-main.png" alt="GProControl Windows 主界面" width="380" />
</p>

---

## 快速上手（小白 3 步搞定）

> 推荐使用 **局域网直连模式**：响应最快（毫秒级）、无需电脑带蓝牙，也无需命令行操作。

### 第 1 步：下载并打开 Windows 客户端
前往 [GitHub Releases](https://github.com/lingjiameng/MiMonitorTool/releases) 下载最新版本：
- **标准安装版**（推荐）：`GProControl-*-Windows-x64-Setup.exe`，双击安装即可（已内置显示器端伴侣 APK）。
- **便携免安装版**：`GProControl-*-Windows-x64.zip`，解压后双击 `GProControl.exe` 即可运行。

启动后，电脑右下角任务栏会出现显示器小图标（鼠标悬停会自动显示检测到的显示器型号与当前连接状态，如 `Redmi G Pro 32U · 局域网直连已连接`）。

### 第 2 步：在显示器开启一次「网络 ADB 调试」
使用显示器遥控器打开显示器设置 → **关于** → 连续点击 **「产品型号」** 开启开发者模式 → 在「账号与安全 / 开发者选项」中打开 **网络 ADB 调试**（仅首次一键安装伴侣 App 时需要，装完后可随时关闭 ADB）。

### 第 3 步：一键安装伴侣 App 并自动连接
1. 点击任务栏右下角图标 → 点击左下角 **「设置与预设...」**。
2. 「连接方式」保持默认 **「局域网直连（推荐）」**。
3. 在 **「首次使用：通过 ADB 一键安装显示器伴侣 App」** 区域点击 **「扫描 ADB」**（或手动输入显示器 IP，如 `192.168.31.94`），点击 **「一键安装 App」**。
4. 桌面端会自动完成：安装伴侣 App → 部署底层组件 → 授予权限与保活白名单 → **自动生成随机安全 Token 并同步到显示器与本机** → 自动拉起服务并连接。

安装完成后即可畅快使用！以后电脑和显示器开机都会自动重连。

---

## 三种连接模式（独立并列，按需选择）

在「设置与预设 → 连接设置」中可随时切换三种完全独立的模式：

| 连接模式 | 适合人群 | 特点 |
| --- | --- | --- |
| **局域网直连（推荐）** | 电脑和显示器在同一个路由器/Wi-Fi 下 | 速度最快、滑条跟手，**不需要电脑有蓝牙**，支持 UDP 一键自动发现显示器 |
| **蓝牙直连（BLE）** | 显示器不连 Wi-Fi / 跨网段使用 | 低功耗蓝牙直连，显示器断网也能控制全部功能 |
| **纯 ADB 模式** | 不想在显示器上安装任何 App | 直接走显示器 5555 端口控制，支持局域网扫描与一键部署 `AdbGuardian` 保活 |

> **安全说明**：显示器端伴侣 App 首次启动会生成 **10 位随机安全 Token**（不再使用固定默认密码），且支持在显示器 App 首页随时重新生成 Token，或单独关闭不需要的蓝牙/局域网服务。

---

## 核心功能一览

### 1. 画质预设组 + 电脑系统 HDR 联动
- **一键切换场景**：主面板首页直接展示预设卡片（默认内置 `日常办公`、`FPS 竞技`、`HDR 影院`、`夜间护眼`），支持托盘右键快速切换与全局快捷键（如 `Ctrl+Alt+1..4`、`Ctrl+Alt+P` 循环切换）。
- **联动开关电脑系统 HDR**：每个预设可单独设置「切换时联动电脑系统 HDR」（`保持不变` / `自动开启系统 HDR` / `自动关闭系统 HDR`），仅切换目标显示器而不影响副屏，状态本已一致时零等待跳过；预设配置采用跨平台统一格式，为后续 macOS 端共用做好准备。
- **SDR / HDR 双槽位隔离与差量更新**：每个预设独立保存 SDR 与 HDR 两套画质参数（背光、分区控光、画面模式、色温、HDR 色调映射等），应用时自动对比当前状态跳过未改动项，减少重复写入与闪屏；系统手动切换 HDR 时也支持自动跟随对应槽位。
- **一键快照与还原**：随时点「+ 保存当前」把当前显示器参数存为预设；点「还原」可一键回到套用预设前的状态。

### 2. 完整硬件参数控制
- **快捷页**：预设组卡片、亮度与音量滑条、一键静音、快速刷新。
- **画面页**：画面模式（标准 / 游戏 / 电影）、精密控光（关 / 低 / 中 / 高）、色温（含自定义 RGB 三色增益）、色域、灰阶响应时间、运动补偿（MEMC）、HDR 色调映射、自动光感、动态清晰度、黑色级别 / 对比度 / 饱和度 / 色调 / 锐度、恢复模式默认。
- **游戏页**：320Hz 竞技模式、FreeSync Pro、游戏准星（支持仅游戏模式自动联动）、动态准星、狙击镜与夜视、FPS 计数器、秒表、游戏定时器。
- **灯效与遥控**：屏幕炫彩灯（照明 / 氛围 / 纯色 / 循环 / 关 + 亮度 / 色温 / 颜色）、信号源切换（DP / HDMI 1 / HDMI 2 / USB-C）、声音输出（扬声器 / HDMI eARC / 耳机孔）、**独立可拖动置顶遥控器弹窗**（支持键盘方向键 / 回车 / Esc 操作，避免遮挡画面）。
- **系统增强**：接管键盘音量键直控显示器音量（按住 `Alt` 临时调系统音量）、开机自启、高分屏/双模切换分辨率自适应不位移、悬浮提示 HUD。

---

## 常见问题（FAQ）

<details>
<summary><b>Q1：一键安装伴侣 App 时提示无法连接 ADB？</b></summary>

1. 请确认电脑与显示器连接在同一个局域网（同一路由器下）。
2. 请确认显示器已开启「网络 ADB 调试」；首次连接时，显示器屏幕可能会弹出「允许 USB/网络调试」授权框，请用遥控器勾选「始终允许」并确认。
</details>

<details>
<summary><b>Q2：只用局域网直连，可以关掉显示器的蓝牙广播吗？</b></summary>

可以。在显示器上打开 **GProControl 伴侣服务**，直接点击 **「蓝牙控制：已开启（点击关闭）」** 即可关闭蓝牙广播，仅保留局域网控制服务。
</details>

<details>
<summary><b>Q3：如何手动安装伴侣 App 或查看配对 Token？</b></summary>

如果不想通过桌面端一键安装，也可以从 Releases 下载独立的 `GProControlBLE-*.apk` 用 U 盘安装到显示器。打开 App 后首页会直接显示当前局域网 IP 和 10 位随机 **配对 Token**，抄到 Windows 端设置页保存即可。
</details>

<details>
<summary><b>Q4：切换预设联动电脑 HDR 没生效怎么办？</b></summary>

请先在 Windows 设置页 →「联动与系统」中确认「HDR 检测目标显示器」选择了你的 Redmi G Pro 32U（默认自动识别小米显示器 EDID），且当前线材与刷新率支持开启 Windows HDR。
</details>

---

## 开发者构建指南

<details>
<summary>点击展开目录结构与本地编译步骤</summary>

### 目录结构
```text
MiMonitorTool/
├─ Assets/                         # 设备端运行 JAR 与 AdbGuardian APK
├─ docs/images/                    # README 界面截图
├─ android/                        # 显示器端伴侣 APK（纯 Java，零第三方依赖）
│  ├─ src/com/gprocontrol/ble/     # BleControlService / LanControlServer / MonitorController / TvServiceBridge
│  ├─ build-apk.sh                 # Android SDK CLI 构建与签名脚本
│  └─ install-apk.sh               # 可选命令行 ADB 安装脚本
├─ windows/                        # Windows 原生 C++/WinRT + WinUI 3 应用
│  ├─ GProControl.vcxproj          # Visual Studio 2022 / WinUI 3 自包含工程
│  ├─ PresetEngine.h/.cpp          # 跨平台预设组引擎（SDR/HDR 双槽位 + 系统 HDR 联动）
│  ├─ BleProtocolCore.h/.cpp       # 统一指令协议编解码（局域网 & 蓝牙共用）
│  ├─ LanClient.h/.cpp             # 局域网 TCP 客户端与 UDP 自动发现
│  ├─ BleClient.h/.cpp             # Windows BLE GATT 客户端
│  ├─ Adb.h/.cpp & Device.h/.cpp   # ADB 执行器、硬件控制与一键部署伴侣 App
│  ├─ HdrMonitor.h/.cpp            # DXGI HDR 状态检测 + DisplayConfig 系统 HDR 切换
│  ├─ MainWindow.h/.cpp            # Win11 托盘弹出面板（自适应分辨率/DPI 切换）
│  ├─ RemoteWindow.h/.cpp          # 独立可拖动置顶遥控器弹窗（支持键盘方向键）
│  ├─ SettingsWindow.h/.cpp        # 连接设置 / 预设组管理 / 系统联动窗口
│  ├─ OverlayHud.h/.cpp            # Acrylic 悬浮提示
│  ├─ TrayHost.cpp & App.cpp       # 双进程托盘宿主与 WinUI 渲染进程 IPC
│  └─ tests/CoreTests.cpp          # 核心映射、预设组、协议与音量队列单元测试
└─ .github/workflows/              # Windows + Android 自动编译与一体打包 CI
```

### 1. 构建显示器端伴侣 APK（Linux / macOS）
依赖：JDK 21 + Android SDK（`platforms;android-34`、`build-tools;34.0.0`）
```bash
./android/build-apk.sh
# 产物：android/build/GProControlBLE.apk
```

### 2. 构建 Windows 客户端（Windows 10/11 x64）
依赖：Visual Studio 2022（「使用 C++ 的桌面开发」）+ Windows 11 SDK `10.0.22621`
```powershell
cd windows
.\build.ps1
.\package.ps1
```

### 3. 运行核心单元测试
```bash
g++ -std=c++17 -O2 -Wall -Wextra \
  windows/tests/CoreTests.cpp windows/PresetEngine.cpp \
  windows/BleProtocolCore.cpp windows/VolumeSyncQueue.cpp \
  -pthread -o /tmp/CoreTests && /tmp/CoreTests
```
</details>

---

## 致谢

本项目底层寄存器、设备控制工具及架构设计参考并致谢以下开源项目（均采用 MIT 协议）：
- [YiHoooong/Mimonitor_Toolbox](https://github.com/YiHoooong/Mimonitor_Toolbox)
- [HanHan666666/redmi-g-pro-27u-monitorswitch](https://github.com/HanHan666666/redmi-g-pro-27u-monitorswitch)
