# GProControl — Redmi G Pro 27U 原生 Windows 托盘控制台

融合 [Mimonitor_Toolbox](https://github.com/YiHoooong/Mimonitor_Toolbox) 的完整硬件参数控制与 [MonitorSwitch](https://github.com/HanHan666666/redmi-g-pro-27u-monitorswitch) 的 Windows 11 原生 WinUI 3 托盘弹出面板与离线蓝牙（BLE）架构，并原生内置 **SDR / HDR 双槽位预设组切换系统**。

## 核心亮点

- **Windows 11 原生 WinUI 3 托盘弹出面板**：参考 MonitorSwitch 的无边框 Desktop Acrylic 磨砂卡片设计，停靠任务栏右下角、点外自动收起、自动跟随系统深/浅色；采用「轻量 Win32 托盘常驻进程 + 按需启停 WinUI 3 渲染进程」双进程架构，后台常驻内存极低。
- **蓝牙 BLE 离线控制 + 无线 ADB 双通道**：
  - **蓝牙模式（推荐）**：搭配扩展版显示器端伴侣 APK（`GProControlBLE.apk`），无需 Wi-Fi 与 ADB 即可通过 BLE GATT 控制全部画质、游戏、灯效、音量、遥控及原子化预设切换。
  - **无线 ADB 模式**：支持局域网自动扫描发现小米显示器、自动部署 `MtkDirectTool.jar` / `VolDirectTool.jar` / `ColorfulLedTool.jar`，以及一键安装 `AdbGuardian` 保活守护。
- **预设组切换系统（Preset Groups）**：
  - **首页一键切换**：托盘面板首页直接以 2 列 Fluent 卡片展示常用预设（内置 `日常办公`、`FPS 竞技`、`HDR 影院`、`夜间护眼`），右键托盘图标亦可快速切换。
  - **一键快照与自定义编辑**：随时将当前显示器全部参数保存为新预设或覆盖现有槽位；支持增删改、克隆、上下排序、勾选包含的参数大项（画面 / 刷新同步 / 游戏工具 / 屏幕灯 / 音频 / 信号源）。
  - **SDR / HDR 独立双槽位与自动跟随**：每个预设严格隔离 SDR 与 HDR 画面槽位（避免背光/控光串味）；通过 Windows DXGI 自动监测小米显示器（EDID `XMI*`，覆盖 2025 款 `XMI27B3` 与 2026 款 `XMI3009`）的 SDR/HDR 状态，支持切换时自动套用对应槽位或分区控光记忆。
  - **全局快捷键 + 悬浮 HUD**：每个预设可自定义全局快捷键（如 `Ctrl+Alt+1..4`），内置 `Ctrl+Alt+P` 循环切换预设；切换时屏幕底部弹出无焦点 Acrylic HUD 提示，并自动保存「无预设还原快照」。
  - **严格硬件写入顺序**：无论蓝牙 `PRESET` 原子批量下发还是 ADB 下发，均严格遵循真机验证顺序：`信号源 → FreeSync / 320Hz → 画面模式 → 画面细项 → 游戏辅助 → 屏幕灯 → 音频`。
- **完整硬件功能覆盖**：
  - **快捷页**：预设组卡片、2×2 信号源切换（DP / HDMI 1 / HDMI 2 / USB-C）、精密控光四档快选、背光滑杆、音量滑杆与静音。
  - **画面页**：画面模式（标准/游戏/电影 + 真实底层场景编号）、精密控光、色温（含自定义 RGB 三色增益）、色域、灰阶响应时间、运动补偿（MEMC）、HDR 色调映射、自动光感、动态清晰度、黑色级别/对比度/饱和度/色调/锐度、恢复模式默认。
  - **游戏页**：320Hz 竞技模式、FreeSync Pro、准星（含仅游戏模式联动记忆）、动态准星、狙击镜与夜视、FPS 计数器、秒表、游戏定时器。
  - **灯效与遥控页**：屏幕炫彩灯（照明/氛围/纯色/循环/关 + 亮度 + 色温 + 纯色预设）、声音输出设备切换（扬声器 / HDMI eARC / 耳机孔）、虚拟遥控器。
  - **系统能力**：接管键盘音量键（按住 Alt 临时调系统音量，支持连按/长按加速与音量 HUD）、开机自启、显示器 4K UI 模式开关、操作日志记录。

## 目录结构

```text
redmi-gpro-control/
├─ Assets/                         # 设备端运行 JAR 与 AdbGuardian APK
├─ android/                        # 显示器端扩展 BLE 伴侣 APK（纯 Java，零第三方依赖）
│  ├─ src/com/gprocontrol/ble/     # BleControlService / MonitorController / TvServiceBridge / 保活服务
│  ├─ build-apk.sh                 # 纯 Android SDK CLI 构建与签名脚本
│  └─ install-apk.sh               # 可选 ADB 一键安装与权限/无障碍配置脚本
├─ windows/                        # Windows 原生 C++/WinRT + WinUI 3 应用
│  ├─ GProControl.vcxproj          # Visual Studio 2022 / WinUI 3 自包含工程
│  ├─ MonitorTypes.h               # 统一硬件状态与 MTK/Xiaomi 映射表（可移植 C++17）
│  ├─ PresetEngine.h/.cpp          # 预设组引擎：SDR/HDR 双槽位、JSON 持久化、快照与排序
│  ├─ BleProtocolCore.h/.cpp       # 扩展 BLE v2 帧编解码与状态合并
│  ├─ BleClient.h/.cpp             # Windows BLE GATT 长连接客户端
│  ├─ Adb.h/.cpp & Device.h/.cpp   # 无线 ADB 串行执行器与完整硬件驱动
│  ├─ HdrMonitor.h/.cpp            # DXGI IDXGIOutput6 HDR 实时检测与 EDID XMI 识别
│  ├─ NetworkScan.h/.cpp           # 局域网 5555 端口并发扫描
│  ├─ Hotkeys.h/.cpp               # Win32 全局快捷键管理
│  ├─ MainWindow.h/.cpp            # Win11 托盘弹出面板（4 标签页 + 预设组卡片）
│  ├─ SettingsWindow.h/.cpp        # 3 标签页设置与预设组管理器
│  ├─ OverlayHud.h/.cpp            # 音量与预设切换 Acrylic 悬浮提示
│  ├─ TrayHost.cpp & App.cpp       # 双进程托盘宿主与 WinUI 渲染进程 IPC
│  ├─ tests/CoreTests.cpp          # 核心映射、预设组、BLE 协议与音量策略单元测试
│  ├─ build.ps1 & package.ps1      # 构建与便携 ZIP / Inno Setup 安装包脚本
│  └─ installer/GProControl.iss    # Inno Setup 安装脚本
└─ .github/workflows/              # Windows 与 Android 自动构建 CI
```

## 构建指南

### 1. 构建显示器端蓝牙伴侣 APK（Linux / macOS）

依赖：JDK 21 + Android SDK（`platforms;android-34`、`build-tools;34.0.0`）

```bash
./android/build-apk.sh
# 产物：android/build/GProControlBLE.apk

# 可选：经 ADB 一键安装并配置权限与保活
./android/install-apk.sh 192.168.1.100 GProControlBLE
```

### 2. 构建 Windows 客户端（Windows 10/11 x64）

依赖：Visual Studio 2022（「使用 C++ 的桌面开发」工作负载）+ Windows 11 SDK `10.0.22621`

```powershell
cd windows
.\build.ps1                # 构建 Release x64（windows\build\Release\GProControl.exe）
.\package.ps1              # 打包便携 ZIP 与 Inno Setup 安装包（windows\dist\）
```

### 3. 运行核心单元测试

```bash
# Linux / macOS
g++ -std=c++17 -O2 -Wall -Wextra \
  windows/tests/CoreTests.cpp windows/PresetEngine.cpp \
  windows/BleProtocolCore.cpp windows/VolumeSyncQueue.cpp \
  -pthread -o /tmp/CoreTests && /tmp/CoreTests
```

## 致谢

本项目底层寄存器、设备控制工具及架构设计参考并致谢以下开源项目（均采用 MIT 协议）：
- [YiHoooong/Mimonitor_Toolbox](https://github.com/YiHoooong/Mimonitor_Toolbox)
- [HanHan666666/redmi-g-pro-27u-monitorswitch](https://github.com/HanHan666666/redmi-g-pro-27u-monitorswitch)
