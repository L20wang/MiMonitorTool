package com.gprocontrol.ble;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;

import java.util.LinkedHashMap;
import java.util.Map;

/**
 * Monitor-side unified v2 presets.json storage shared across mobile browsers/PWAs.
 * Pure Java (no Android imports) so it can be unit-tested on any JDK.
 */
final class WebPresetStore {
    static final int MAX_BYTES = 262_144; // 256 KB
    static final String FILE_NAME = "presets.json";

    static final String DEFAULT_PRESETS_JSON = defaultPresetsJson("");

    private final File file;
    private final File tempFile;
    private final String modelId;

    WebPresetStore(File baseDir) {
        this(baseDir, "");
    }

    WebPresetStore(File baseDir, String modelId) {
        this.file = new File(baseDir, FILE_NAME);
        this.tempFile = new File(baseDir, FILE_NAME + ".tmp");
        this.modelId = modelId == null ? "" : modelId.trim();
    }

    static String defaultPresetsJson(String modelId) {
        String model = modelId == null ? "" : modelId.trim();
        boolean knownModel = "27u_2025".equals(model) || "27u_2026".equals(model) || "32u_2026".equals(model);
        boolean is25Model = "27u_2025".equals(model);
        boolean hasDynamicDefinition = knownModel && !is25Model;
        boolean fpsBinaryOnly = is25Model;
        boolean hasGameTimer = knownModel && !is25Model;
        boolean hasBlackStretch = knownModel && !is25Model;
        boolean hasStopwatch = knownModel && !is25Model;
        boolean hasBackRgbLight = is25Model;

        StringBuilder sb = new StringBuilder(2048);
        sb.append("{\"version\":2,\"activePresetId\":\"\",\"presets\":[");

        // 1. office
        Map<String, Integer> officeShared = defaultShared(knownModel, hasBackRgbLight, fpsBinaryOnly, hasGameTimer, hasBlackStretch, hasStopwatch, true, true, true);
        if (knownModel && !hasBackRgbLight) {
            officeShared.put("light_mode", 0);
            officeShared.put("light_brightness", 8);
            officeShared.put("light_temp", 1);
        }
        pruneInactiveSubkeys(officeShared);
        Map<String, Integer> officeSdr = defaultPicture(false, hasDynamicDefinition);
        officeSdr.put("backlight", 45);
        officeSdr.put("gamut", 3);
        Map<String, Integer> officeHdr = defaultPicture(true, hasDynamicDefinition);
        officeHdr.put("backlight", 65);
        appendPreset(sb, "office", "日常办公", "unchanged", true, true, true, officeSdr, officeHdr, officeShared);

        // 2. fps
        sb.append(',');
        Map<String, Integer> fpsShared = defaultShared(knownModel, hasBackRgbLight, fpsBinaryOnly, hasGameTimer, hasBlackStretch, hasStopwatch, true, true, true);
        fpsShared.put("freesync", 1);
        fpsShared.put("crosshair", 1);
        fpsShared.put("dynamic_crosshair", 1);
        if (knownModel) {
            if (fpsBinaryOnly) fpsShared.put("fps_counter_legacy", 1);
            else fpsShared.put("fps_counter", 1);
            if (hasBackRgbLight) fpsShared.put("back_light_mode", 5);
            else fpsShared.put("light_mode", 1);
        }
        pruneInactiveSubkeys(fpsShared);
        Map<String, Integer> fpsSdr = defaultPicture(false, hasDynamicDefinition);
        fpsSdr.put("picture_mode", 10);
        fpsSdr.put("backlight", 80);
        fpsSdr.put("local_dimming", 1);
        fpsSdr.put("color_temp", 0);
        fpsSdr.put("response_time", 3);
        fpsSdr.put("black_level", 55);
        fpsSdr.put("contrast", 55);
        fpsSdr.put("saturation", 55);
        Map<String, Integer> fpsHdr = defaultPicture(true, hasDynamicDefinition);
        fpsHdr.put("picture_mode", 16);
        fpsHdr.put("backlight", 100);
        fpsHdr.put("local_dimming", 3);
        fpsHdr.put("response_time", 3);
        fpsHdr.put("hdr_tone_mapping", 1);
        appendPreset(sb, "fps", "FPS 竞技", "unchanged", true, true, true, fpsSdr, fpsHdr, fpsShared);

        // 3. cinema
        sb.append(',');
        Map<String, Integer> cinemaShared = defaultShared(knownModel, hasBackRgbLight, fpsBinaryOnly, hasGameTimer, hasBlackStretch, hasStopwatch, true, true, true);
        if (knownModel) {
            if (hasBackRgbLight) cinemaShared.put("back_light_mode", 5);
            else cinemaShared.put("light_mode", 1);
        }
        pruneInactiveSubkeys(cinemaShared);
        Map<String, Integer> cinemaSdr = defaultPicture(false, hasDynamicDefinition);
        cinemaSdr.put("picture_mode", 9);
        cinemaSdr.put("backlight", 65);
        cinemaSdr.put("local_dimming", 3);
        cinemaSdr.put("color_temp", 2);
        cinemaSdr.put("gamut", 6);
        cinemaSdr.put("memc", 1);
        Map<String, Integer> cinemaHdr = defaultPicture(true, hasDynamicDefinition);
        cinemaHdr.put("picture_mode", 17);
        cinemaHdr.put("backlight", 100);
        cinemaHdr.put("local_dimming", 3);
        cinemaHdr.put("color_temp", 2);
        appendPreset(sb, "cinema", "HDR 影院", "hdr", true, true, true, cinemaSdr, cinemaHdr, cinemaShared);

        // 4. night
        sb.append(',');
        Map<String, Integer> nightShared = defaultShared(knownModel, hasBackRgbLight, fpsBinaryOnly, hasGameTimer, hasBlackStretch, hasStopwatch, false, false, true);
        if (knownModel) {
            if (!hasBackRgbLight) {
                nightShared.put("light_mode", 0);
                nightShared.put("light_brightness", 4);
                nightShared.put("light_temp", 2);
            } else {
                nightShared.put("back_light_mode", 1);
                nightShared.put("back_light_color", 6);
            }
        }
        pruneInactiveSubkeys(nightShared);
        Map<String, Integer> nightSdr = defaultPicture(false, hasDynamicDefinition);
        nightSdr.put("backlight", 18);
        nightSdr.put("local_dimming", 1);
        nightSdr.put("color_temp", 2);
        nightSdr.put("gamut", 3);
        nightSdr.put("black_level", 48);
        nightSdr.put("contrast", 48);
        Map<String, Integer> nightHdr = defaultPicture(true, hasDynamicDefinition);
        nightHdr.put("backlight", 30);
        nightHdr.put("color_temp", 2);
        appendPreset(sb, "night", "夜间护眼", "unchanged", false, false, true, nightSdr, nightHdr, nightShared);

        sb.append("]}");
        return sb.toString();
    }

    private static Map<String, Integer> defaultPicture(boolean isHdr, boolean hasDynamicDefinition) {
        Map<String, Integer> m = new LinkedHashMap<>();
        m.put("picture_mode", isHdr ? 18 : 14);
        m.put("light_sensor", 0);
        m.put("backlight", isHdr ? 80 : 50);
        m.put("black_level", 50);
        m.put("contrast", 50);
        m.put("saturation", 50);
        m.put("hue", 50);
        m.put("sharpness", 0);
        m.put("color_temp", 1);
        m.put("local_dimming", isHdr ? 2 : 0);
        m.put("memc", 0);
        m.put("response_time", 2);
        m.put("gamut", 0);
        if (isHdr) m.put("hdr_tone_mapping", 0);
        if (hasDynamicDefinition) m.put("dynamic_definition", 0);
        return m;
    }

    private static Map<String, Integer> defaultShared(
            boolean knownModel,
            boolean hasBackRgbLight,
            boolean fpsBinaryOnly,
            boolean hasGameTimer,
            boolean hasBlackStretch,
            boolean hasStopwatch,
            boolean displaySync,
            boolean gameTools,
            boolean screenLight) {
        Map<String, Integer> m = new LinkedHashMap<>();
        if (displaySync) {
            m.put("freesync", 0);
            m.put("mode_320", 0);
        }
        if (gameTools) {
            m.put("crosshair", 0);
            m.put("dynamic_crosshair", 0);
            m.put("sniper_scope", 0);
            m.put("sniper_night", 0);
            if (knownModel) {
                if (!fpsBinaryOnly) m.put("fps_counter", 0);
                if (fpsBinaryOnly) m.put("fps_counter_legacy", 0);
                if (hasGameTimer) m.put("game_timer", 0);
                if (hasBlackStretch) m.put("black_stretch", 0);
                if (hasStopwatch) m.put("stopwatch", 0);
            }
        }
        if (screenLight && knownModel) {
            if (hasBackRgbLight) m.put("back_light_mode", 0);
            else m.put("light_mode", 4);
        }
        return m;
    }

    private static void pruneInactiveSubkeys(Map<String, Integer> shared) {
        Integer lm = shared.get("light_mode");
        if (lm != null) {
            if (lm != 0 && lm != 2) shared.remove("light_brightness");
            if (lm != 0) shared.remove("light_temp");
            if (lm != 2) shared.remove("light_color");
        } else {
            shared.remove("light_brightness");
            shared.remove("light_temp");
            shared.remove("light_color");
        }
        Integer blm = shared.get("back_light_mode");
        if (blm != null) {
            if (blm != 1 && blm != 2) shared.remove("back_light_color");
        } else {
            shared.remove("back_light_color");
        }
    }

    private static void appendPreset(
            StringBuilder sb,
            String id,
            String name,
            String systemHdr,
            boolean displaySync,
            boolean gameTools,
            boolean screenLight,
            Map<String, Integer> sdr,
            Map<String, Integer> hdr,
            Map<String, Integer> shared) {
        sb.append("{\"id\":\"").append(id)
          .append("\",\"name\":\"").append(name)
          .append("\",\"systemHdr\":\"").append(systemHdr)
          .append("\",\"options\":{\"picture\":true,\"displaySync\":").append(displaySync)
          .append(",\"gameTools\":").append(gameTools)
          .append(",\"screenLight\":").append(screenLight)
          .append(",\"audio\":false,\"inputSource\":false},\"sdr\":");
        appendIntMap(sb, sdr);
        sb.append(",\"hdr\":");
        appendIntMap(sb, hdr);
        sb.append(",\"shared\":");
        appendIntMap(sb, shared);
        sb.append('}');
    }

    private static void appendIntMap(StringBuilder sb, Map<String, Integer> map) {
        sb.append('{');
        boolean first = true;
        for (Map.Entry<String, Integer> e : map.entrySet()) {
            if (!first) sb.append(',');
            first = false;
            sb.append('"').append(e.getKey()).append("\":").append(e.getValue());
        }
        sb.append('}');
    }

    synchronized String loadJson() {
        String fallback = defaultPresetsJson(modelId);
        if (!file.isFile() || file.length() <= 0 || file.length() > MAX_BYTES) {
            return fallback;
        }
        try (FileInputStream in = new FileInputStream(file)) {
            ByteArrayOutputStream out = new ByteArrayOutputStream((int) file.length());
            byte[] buf = new byte[4096];
            int n;
            while ((n = in.read(buf)) >= 0) {
                if (out.size() + n > MAX_BYTES) {
                    return fallback;
                }
                out.write(buf, 0, n);
            }
            String text = out.toString(StandardCharsets.UTF_8.name());
            return isValidPresetDocument(text) ? text : fallback;
        } catch (IOException ignored) {
            return fallback;
        }
    }

    synchronized boolean saveJson(String json) {
        if (json == null) return false;
        byte[] bytes = json.getBytes(StandardCharsets.UTF_8);
        if (bytes.length == 0 || bytes.length > MAX_BYTES) return false;
        if (!isValidPresetDocument(json)) return false;

        File parent = file.getParentFile();
        if (parent != null && !parent.exists() && !parent.mkdirs()) {
            return false;
        }

        try {
            try (FileOutputStream fos = new FileOutputStream(tempFile, false)) {
                fos.write(bytes);
                fos.getFD().sync();
            }
            if (tempFile.renameTo(file)) {
                return true;
            }
            // Fallback for filesystems where renameTo does not overwrite an existing file
            try (FileOutputStream fos = new FileOutputStream(file, false)) {
                fos.write(bytes);
                fos.getFD().sync();
            }
            //noinspection ResultOfMethodCallIgnored
            tempFile.delete();
            return true;
        } catch (IOException ignored) {
            //noinspection ResultOfMethodCallIgnored
            tempFile.delete();
            return false;
        }
    }

    static boolean isValidPresetDocument(String raw) {
        if (raw == null) return false;
        String trimmed = raw.trim();
        if (trimmed.length() < 14 || trimmed.charAt(0) != '{' || trimmed.charAt(trimmed.length() - 1) != '}') {
            return false;
        }
        return trimmed.contains("\"presets\"");
    }
}
