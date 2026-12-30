package com.gprocontrol.ble;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;

/**
 * Monitor-side unified v2 presets.json storage shared across mobile browsers/PWAs.
 * Pure Java (no Android imports) so it can be unit-tested on any JDK.
 */
final class WebPresetStore {
    static final int MAX_BYTES = 262_144; // 256 KB
    static final String FILE_NAME = "presets.json";

    static final String DEFAULT_PRESETS_JSON =
            "{"
            + "\"version\":2,"
            + "\"activePresetId\":\"\","
            + "\"presets\":["
            + "{"
            + "\"id\":\"office\","
            + "\"name\":\"日常办公\","
            + "\"systemHdr\":\"unchanged\","
            + "\"options\":{\"picture\":true,\"displaySync\":false,\"gameTools\":true,\"screenLight\":false,\"audio\":false,\"inputSource\":false},"
            + "\"sdr\":{\"picture_mode\":14,\"backlight\":45,\"local_dimming\":0,\"color_temp\":1,\"gamut\":3,\"response_time\":2},"
            + "\"hdr\":{\"picture_mode\":18,\"backlight\":60,\"local_dimming\":2,\"color_temp\":1,\"hdr_tone_mapping\":0},"
            + "\"shared\":{\"crosshair\":0,\"fps_counter\":0}"
            + "},"
            + "{"
            + "\"id\":\"fps\","
            + "\"name\":\"FPS 竞技\","
            + "\"systemHdr\":\"unchanged\","
            + "\"options\":{\"picture\":true,\"displaySync\":false,\"gameTools\":true,\"screenLight\":false,\"audio\":false,\"inputSource\":false},"
            + "\"sdr\":{\"picture_mode\":10,\"backlight\":85,\"local_dimming\":0,\"color_temp\":1,\"response_time\":3,\"black_level\":56},"
            + "\"hdr\":{\"picture_mode\":13,\"backlight\":100,\"local_dimming\":2,\"response_time\":3,\"hdr_tone_mapping\":1},"
            + "\"shared\":{\"crosshair\":1,\"fps_counter\":1}"
            + "},"
            + "{"
            + "\"id\":\"cinema\","
            + "\"name\":\"HDR 影院\","
            + "\"systemHdr\":\"hdr\","
            + "\"options\":{\"picture\":true,\"displaySync\":false,\"gameTools\":true,\"screenLight\":false,\"audio\":false,\"inputSource\":false},"
            + "\"sdr\":{\"picture_mode\":12,\"backlight\":75,\"local_dimming\":3,\"color_temp\":2,\"gamut\":6},"
            + "\"hdr\":{\"picture_mode\":15,\"backlight\":100,\"local_dimming\":3,\"color_temp\":2,\"hdr_tone_mapping\":0},"
            + "\"shared\":{\"crosshair\":0,\"fps_counter\":0}"
            + "},"
            + "{"
            + "\"id\":\"night\","
            + "\"name\":\"夜间护眼\","
            + "\"systemHdr\":\"sdr\","
            + "\"options\":{\"picture\":true,\"displaySync\":false,\"gameTools\":true,\"screenLight\":true,\"audio\":false,\"inputSource\":false},"
            + "\"sdr\":{\"picture_mode\":14,\"backlight\":22,\"local_dimming\":1,\"color_temp\":2,\"gamut\":3},"
            + "\"hdr\":{\"picture_mode\":18,\"backlight\":35,\"local_dimming\":2,\"color_temp\":2},"
            + "\"shared\":{\"crosshair\":0,\"light_mode\":0,\"light_brightness\":4,\"light_temp\":2}"
            + "}"
            + "]"
            + "}";

    private final File file;
    private final File tempFile;

    WebPresetStore(File baseDir) {
        this.file = new File(baseDir, FILE_NAME);
        this.tempFile = new File(baseDir, FILE_NAME + ".tmp");
    }

    synchronized String loadJson() {
        if (!file.isFile() || file.length() <= 0 || file.length() > MAX_BYTES) {
            return DEFAULT_PRESETS_JSON;
        }
        try (FileInputStream in = new FileInputStream(file)) {
            ByteArrayOutputStream out = new ByteArrayOutputStream((int) file.length());
            byte[] buf = new byte[4096];
            int n;
            while ((n = in.read(buf)) >= 0) {
                if (out.size() + n > MAX_BYTES) {
                    return DEFAULT_PRESETS_JSON;
                }
                out.write(buf, 0, n);
            }
            String text = out.toString(StandardCharsets.UTF_8.name());
            return isValidPresetDocument(text) ? text : DEFAULT_PRESETS_JSON;
        } catch (IOException ignored) {
            return DEFAULT_PRESETS_JSON;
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
