# 红米显示器系统关键 APK / JAR 清单（用于新机型或大版本 OTA 升级适配）

当显示器发布新款硬件，或系统大版本升级（如 OS3 → OS4 → OS5）导致某些控制项失效时，优先导出以下 3 个核心系统包做静态对比分析，通常几分钟就能精准定位改动点。

---

## 1. 关键系统包清单

| 包名 / 文件名 | 获取方式 | 负责的功能模块 |
| --- | --- | --- |
| **`mitvmiddlewareimpl.jar`** | `adb shell find /system /system_ext /product /vendor -name "mitvmiddlewareimpl*.jar" 2>/dev/null` | **底层画质 / 音频 / 灯光中间件**：MTK JNI 键值与枚举转换（背光、分区控光、HDR 色调映射 `convertHDRColorTuneValueToMtk`、暗场增强 Pro `setBlackStretch`/`g_video__vid_gamma_mode`、色温/色域/MEMC、背部氛围灯 `ColorfulLEDUtil`、屏幕同色 `g_video__pixel_report_en`、声音输出等） |
| **`com.xiaomi.mitv.settings`** | `adb shell pm path com.xiaomi.mitv.settings` | **显示器 OSD 设置菜单逻辑**：菜单项点击后读写哪些 `Settings.Global` 键、发什么广播或调用哪个 `startService`（如 `MonitorProfessionalSettingView` 控制 FPS 帧率、游戏准星、狙击镜、定时器、灯效菜单等） |
| **`com.xiaomi.mitv.tvplayer`** | `adb shell pm path com.xiaomi.mitv.tvplayer` | **信号源与游戏浮层渲染**：外部信号源切换（`ExternalSourceActivity`）、HDMI/DP 刷新率与 FreeSync 切换、屏幕右上角 FPS 浮层（`updateFreeSyncFrame`）、准星/狙击镜/秒表/定时器浮层 |

---

## 2. 一键导出命令（Windows PowerShell）

先开启显示器【网络 ADB 调试】，把 `$ip` 改为显示器局域网 IP 后在 PowerShell 中执行，3 个文件会自动保存到桌面 `MonitorDump` 文件夹：

```powershell
$ip = "192.168.31.xxx:5555"
$adb = (Get-ChildItem "$env:LOCALAPPDATA\Programs\GProControl\Assets\adb.exe","$env:TEMP\gpro_diag_adb\platform-tools\adb.exe" -ErrorAction SilentlyContinue | Select-Object -First 1).FullName
$out = "$env:USERPROFILE\Desktop\MonitorDump"
New-Item -ItemType Directory -Force -Path $out | Out-Null

& $adb connect $ip

# 1. 导出 mitvmiddlewareimpl.jar
$jar = (& $adb -s $ip shell "find /system /system_ext /product /vendor -name 'mitvmiddlewareimpl*.jar' 2>/dev/null | head -n 1").Trim()
if ($jar) { & $adb -s $ip pull $jar "$out\mitvmiddlewareimpl.jar" }

# 2. 导出 com.xiaomi.mitv.settings
$settingsApk = (& $adb -s $ip shell pm path com.xiaomi.mitv.settings).Replace("package:","").Trim()
if ($settingsApk) { & $adb -s $ip pull $settingsApk "$out\MitvSettings.apk" }

# 3. 导出 com.xiaomi.mitv.tvplayer
$playerApk = (& $adb -s $ip shell pm path com.xiaomi.mitv.tvplayer).Replace("package:","").Trim()
if ($playerApk) { & $adb -s $ip pull $playerApk "$out\MitvTvPlayer.apk" }

explorer $out
```

---

## 3. 排查分工速查

- **画质参数 / 暗场增强 / HDR 映射 / 氛围灯 / 声音输出** 无效 → 先看 **`mitvmiddlewareimpl.jar`**
- **OSD 开关类功能（FPS / 准星 / 狙击镜 / 定时器 / 秒表）** 点了没反应 → 先看 **`MitvSettings.apk`**（触发方）和 **`MitvTvPlayer.apk`**（接收/渲染方）
- **未知新功能或键值变化** → 先跑 `tools/一键排查显示器.bat` 抓前后 `Settings` diff + 去噪日志 + 活动窗口
