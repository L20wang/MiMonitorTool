package com.gprocontrol.ble;

import android.Manifest;
import android.app.Activity;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.graphics.Color;
import android.net.Uri;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.PowerManager;
import android.provider.Settings;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;

import java.net.Inet4Address;
import java.net.InetAddress;
import java.net.NetworkInterface;
import java.nio.charset.StandardCharsets;
import java.security.SecureRandom;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class MainActivity extends Activity {
    static final String SET_TOKEN = "com.gprocontrol.ble.ACTION_SET_TOKEN";
    private static final String TOKEN_KEY = "token";
    private static final String LAN_ENABLED_KEY = "lan_enabled";
    private static final String BLE_ENABLED_KEY = "ble_enabled";
    private static final String TOKEN_ALPHABET = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    private static final int RANDOM_TOKEN_LEN = 10;
    private static final int REQUEST_PERMISSIONS = 1001;
    private static final String[] RUNTIME_PERMISSIONS = {
            Manifest.permission.BLUETOOTH_ADVERTISE,
            Manifest.permission.BLUETOOTH_CONNECT,
            Manifest.permission.BLUETOOTH_SCAN,
            Manifest.permission.POST_NOTIFICATIONS,
    };

    private final Handler ui = new Handler(Looper.getMainLooper());
    private TextView statusView;
    private Button grantButton;
    private Button lanToggleButton;
    private Button bleToggleButton;
    private boolean promptedPermissions;
    private final Runnable update = new Runnable() {
        @Override
        public void run() {
            refreshUi();
            ui.postDelayed(this, 1_000);
        }
    };

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_SECURE);

        // Ensure a per-device random token is generated on first launch
        token(this);

        float density = getResources().getDisplayMetrics().density;
        int pad = Math.round(28 * density);
        int gap = Math.round(12 * density);

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setPadding(pad, pad, pad, pad);
        root.setBackgroundColor(Color.parseColor("#14161A"));

        TextView title = new TextView(this);
        title.setText("GProControl 伴侣服务");
        title.setTextSize(26);
        title.setTextColor(Color.WHITE);
        root.addView(title);

        statusView = new TextView(this);
        statusView.setTextSize(18);
        statusView.setTextColor(Color.parseColor("#D8DEE9"));
        statusView.setPadding(0, gap, 0, gap * 2);
        root.addView(statusView);

        grantButton = makeButton("授权蓝牙与通知权限", gap, v -> requestMissingPermissions());
        root.addView(grantButton);

        lanToggleButton = makeButton("局域网控制：已开启", gap, v -> {
            setLanEnabled(this, !isLanEnabled(this));
            BleControlService.requestCheck(this);
            refreshUi();
        });
        root.addView(lanToggleButton);

        bleToggleButton = makeButton("蓝牙控制：已开启", gap, v -> {
            setBleEnabled(this, !isBleEnabled(this));
            BleControlService.requestCheck(this);
            refreshUi();
        });
        root.addView(bleToggleButton);

        root.addView(makeButton("重新生成随机配对 Token", gap, v -> {
            String next = resetToken(this);
            Toast.makeText(this, "已生成新 Token：" + next, Toast.LENGTH_LONG).show();
            refreshUi();
        }));

        root.addView(makeButton("打开无障碍设置（后台切源与待机保活）", gap, v -> openAccessibilitySettings()));
        root.addView(makeButton("打开电池优化设置（可选，防止杀后台）", gap, v -> openBatterySettings()));
        root.addView(makeButton("重新检测并启动控制服务", gap, v -> {
            BleControlService.requestCheck(this);
            refreshUi();
        }));

        ScrollView scroll = new ScrollView(this);
        scroll.setFillViewport(true);
        scroll.addView(root);
        setContentView(scroll);
    }

    private Button makeButton(String label, int bottomGap, android.view.View.OnClickListener listener) {
        Button button = new Button(this);
        button.setText(label);
        button.setAllCaps(false);
        button.setTextSize(16);
        button.setFocusable(true);
        button.setFocusableInTouchMode(false);
        button.setOnClickListener(listener);
        LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT,
                LinearLayout.LayoutParams.WRAP_CONTENT
        );
        params.bottomMargin = bottomGap;
        button.setLayoutParams(params);
        return button;
    }

    @Override
    protected void onStart() {
        super.onStart();
        if (isBleEnabled(this) && !BleControlService.hasBluetoothPermissions(this)) {
            if (!promptedPermissions) {
                promptedPermissions = true;
                requestMissingPermissions();
            }
        }
        BleControlService.requestCheck(this);
        refreshUi();
        ui.post(update);
    }

    @Override
    protected void onStop() {
        ui.removeCallbacks(update);
        super.onStop();
    }

    @Override
    public void onRequestPermissionsResult(int requestCode, String[] permissions, int[] grantResults) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults);
        if (requestCode != REQUEST_PERMISSIONS) return;
        if (BleControlService.hasBluetoothPermissions(this)) {
            BleControlService.requestCheck(this);
        } else {
            Toast.makeText(this, "未授予蓝牙权限，仅局域网控制可用", Toast.LENGTH_LONG).show();
            BleControlService.requestCheck(this);
        }
        refreshUi();
    }

    private void requestMissingPermissions() {
        List<String> missing = new ArrayList<>();
        for (String permission : RUNTIME_PERMISSIONS) {
            if (checkSelfPermission(permission) != PackageManager.PERMISSION_GRANTED) {
                missing.add(permission);
            }
        }
        if (missing.isEmpty()) {
            BleControlService.requestCheck(this);
            refreshUi();
            return;
        }
        requestPermissions(missing.toArray(new String[0]), REQUEST_PERMISSIONS);
    }

    private void openAccessibilitySettings() {
        if (!tryStartActivity(new Intent(Settings.ACTION_ACCESSIBILITY_SETTINGS))) {
            Toast.makeText(this, "当前系统未提供无障碍设置入口，可使用桌面端一键部署启用", Toast.LENGTH_LONG).show();
        }
    }

    private void openBatterySettings() {
        Intent direct = new Intent(Settings.ACTION_REQUEST_IGNORE_BATTERY_OPTIMIZATIONS,
                Uri.parse("package:" + getPackageName()));
        if (tryStartActivity(direct)) return;
        if (!tryStartActivity(new Intent(Settings.ACTION_IGNORE_BATTERY_OPTIMIZATION_SETTINGS))) {
            Toast.makeText(this, "当前系统未提供电池优化设置入口", Toast.LENGTH_LONG).show();
        }
    }

    private boolean tryStartActivity(Intent intent) {
        try {
            startActivity(intent);
            return true;
        } catch (RuntimeException error) {
            return false;
        }
    }

    private void refreshUi() {
        boolean btReady = BleControlService.hasBluetoothPermissions(this);
        boolean lanOn = isLanEnabled(this);
        boolean bleOn = isBleEnabled(this);
        boolean accEnabled = isAccessibilityEnabled();
        boolean batteryExempt = isBatteryOptimizationIgnored();
        grantButton.setVisibility((!bleOn || btReady) ? android.view.View.GONE : android.view.View.VISIBLE);
        lanToggleButton.setText(lanOn ? "局域网控制：已开启（点击关闭）" : "局域网控制：已关闭（点击开启）");
        bleToggleButton.setText(bleOn ? "蓝牙控制：已开启（点击关闭）" : "蓝牙控制：已关闭（点击开启）");

        String ip = getLocalIpv4();
        StringBuilder sb = new StringBuilder();
        sb.append("局域网服务：").append(BleControlService.lanStatus);
        if (ip != null && !ip.isEmpty()) {
            sb.append("  (").append(ip).append(':').append(LanControlServer.TCP_PORT).append(')');
        }
        sb.append('\n');
        sb.append("蓝牙服务：").append(BleControlService.status).append('\n');
        sb.append("配对 Token：").append(token(this)).append('\n');
        sb.append("蓝牙权限：").append(btReady ? "已授权" : "未授权（仅影响蓝牙模式）").append('\n');
        sb.append("无障碍服务：").append(accEnabled ? "已开启" : "未开启（建议开启以提升后台保活）").append('\n');
        sb.append("电池优化：").append(batteryExempt ? "已忽略省电限制" : "默认（可选关闭）").append("\n\n");
        sb.append("在 Windows 端 GProControl 设置中选择「局域网直连」或「蓝牙直连」，填入上方配对 Token 即可控制全部画质/游戏/灯效/音量与预设组。若仅使用局域网模式，可关闭上方蓝牙控制开关。");
        statusView.setText(sb.toString());
    }

    private boolean isAccessibilityEnabled() {
        String enabled = Settings.Secure.getString(getContentResolver(), Settings.Secure.ENABLED_ACCESSIBILITY_SERVICES);
        if (enabled == null || enabled.isEmpty()) return false;
        String pkg = getPackageName();
        String shortName = pkg + "/.KeepAliveAccessibilityService";
        String fullName = pkg + "/" + pkg + ".KeepAliveAccessibilityService";
        for (String item : enabled.split(":")) {
            if (shortName.equals(item) || fullName.equals(item)) return true;
        }
        return false;
    }

    private boolean isBatteryOptimizationIgnored() {
        PowerManager pm = getSystemService(PowerManager.class);
        return pm != null && pm.isIgnoringBatteryOptimizations(getPackageName());
    }

    static String getLocalIpv4() {
        try {
            String fallback = null;
            for (NetworkInterface nif : Collections.list(NetworkInterface.getNetworkInterfaces())) {
                if (!nif.isUp() || nif.isLoopback()) continue;
                for (InetAddress addr : Collections.list(nif.getInetAddresses())) {
                    if (addr instanceof Inet4Address && !addr.isLoopbackAddress() && addr.isSiteLocalAddress()) {
                        String ip = addr.getHostAddress();
                        String name = nif.getName();
                        if (name != null && (name.startsWith("wlan") || name.startsWith("eth"))) {
                            return ip;
                        }
                        if (fallback == null) fallback = ip;
                    }
                }
            }
            return fallback;
        } catch (Exception ignored) {
            return null;
        }
    }

    static String generateRandomToken() {
        SecureRandom rng = new SecureRandom();
        StringBuilder sb = new StringBuilder(RANDOM_TOKEN_LEN);
        for (int i = 0; i < RANDOM_TOKEN_LEN; i++) {
            sb.append(TOKEN_ALPHABET.charAt(rng.nextInt(TOKEN_ALPHABET.length())));
        }
        return sb.toString();
    }

    static synchronized String token(Context context) {
        SharedPreferences prefs = preferences(context);
        String existing = prefs.getString(TOKEN_KEY, null);
        if (existing != null && !existing.isEmpty()) return existing;
        String generated = generateRandomToken();
        prefs.edit().putString(TOKEN_KEY, generated).commit();
        return generated;
    }

    static synchronized String resetToken(Context context) {
        String generated = generateRandomToken();
        preferences(context).edit().putString(TOKEN_KEY, generated).commit();
        BleControlService.requestCheck(context);
        return generated;
    }

    static boolean isLanEnabled(Context context) {
        return preferences(context).getBoolean(LAN_ENABLED_KEY, true);
    }

    static void setLanEnabled(Context context, boolean enabled) {
        preferences(context).edit().putBoolean(LAN_ENABLED_KEY, enabled).commit();
    }

    static boolean isBleEnabled(Context context) {
        return preferences(context).getBoolean(BLE_ENABLED_KEY, true);
    }

    static void setBleEnabled(Context context, boolean enabled) {
        preferences(context).edit().putBoolean(BLE_ENABLED_KEY, enabled).commit();
    }

    private static SharedPreferences preferences(Context context) {
        return context.createDeviceProtectedStorageContext()
                .getSharedPreferences("ble_control", Context.MODE_PRIVATE);
    }

    public static final class TokenReceiver extends BroadcastReceiver {
        @Override
        public void onReceive(Context context, Intent intent) {
            if (!SET_TOKEN.equals(intent.getAction())) return;
            String token = decodeToken(intent.getStringExtra("token_hex"));
            if (token == null || !preferences(context).edit().putString(TOKEN_KEY, token).commit()) {
                setResultCode(Activity.RESULT_CANCELED);
                return;
            }
            if (intent.hasExtra("lan_enabled")) {
                setLanEnabled(context, intent.getBooleanExtra("lan_enabled", true));
            }
            if (intent.hasExtra("ble_enabled")) {
                setBleEnabled(context, intent.getBooleanExtra("ble_enabled", true));
            }
            BleControlService.requestCheck(context);
            setResultCode(Activity.RESULT_OK);
        }

        private static String decodeToken(String hex) {
            if (hex == null || hex.length() < 2 || hex.length() > 226 || hex.length() % 2 != 0) return null;
            byte[] bytes = new byte[hex.length() / 2];
            for (int i = 0; i < bytes.length; i++) {
                int high = Character.digit(hex.charAt(i * 2), 16);
                int low = Character.digit(hex.charAt(i * 2 + 1), 16);
                if (high < 0 || low < 0) return null;
                int value = (high << 4) | low;
                if (value < 32 || value == 127) return null;
                bytes[i] = (byte) value;
            }
            return new String(bytes, StandardCharsets.UTF_8);
        }
    }
}
