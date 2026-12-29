package com.gprocontrol.ble;

import android.os.IBinder;
import android.os.Parcel;
import android.util.Log;

import java.lang.reflect.Method;

/**
 * Direct Binder bridge to MiTV system TvService (mitv.internal.ITvService, tx=3).
 *
 * Uses strict program & token whitelisting and ${IFS} space encoding matching
 * both Mimonitor_Toolbox and MonitorSwitch.
 */
final class TvServiceBridge {
    private static final String TAG = "GProControlBLE";
    private static final String SERVICE = "TvService";
    private static final String DESCRIPTOR = "mitv.internal.ITvService";
    private static final int TRANSACTION_RUN_SYSTEM_COMMAND = 3;
    private static final String IFS = "${IFS}";
    private static final int MAX_COMMAND_LENGTH = 2048;
    private static final int MAX_TOKEN_LENGTH = 240;

    private static final String[] PROGRAMS = {
            "am", "chmod", "cp", "input", "mkdir", "rm", "setprop", "settings", "wm", "/system/bin/app_process",
    };

    private TvServiceBridge() {}

    static boolean isAvailable() {
        return binder() != null;
    }

    static String encodeArgs(String... parts) {
        if (parts == null || parts.length == 0) return null;
        int program = isEnvAssignment(parts[0]) ? 1 : 0;
        if (program >= parts.length || !isProgram(parts[program])) {
            Log.w(TAG, "Rejected non-whitelisted TvService program: " + (program < parts.length ? parts[program] : ""));
            return null;
        }
        StringBuilder encoded = new StringBuilder();
        for (String part : parts) {
            if (!isSafeToken(part)) {
                Log.w(TAG, "Rejected unsafe TvService token");
                return null;
            }
            encoded.append(IFS).append(part);
        }
        return encoded.toString();
    }

    static boolean runArgs(String... parts) {
        String encoded = encodeArgs(parts);
        return encoded != null && runShell(encoded);
    }

    static boolean runChain(String[]... commands) {
        if (commands == null || commands.length == 0) return false;
        StringBuilder chain = new StringBuilder();
        for (int i = 0; i < commands.length; i++) {
            String segment = encodeArgs(commands[i]);
            if (segment == null) return false;
            if (i > 0) chain.append(';');
            chain.append(segment);
        }
        return runShell(chain.toString());
    }

    static boolean runShell(String encodedCommand) {
        if (!isSafeCommand(encodedCommand)) {
            Log.w(TAG, "Rejected unsafe TvService command");
            return false;
        }
        StringBuilder script = new StringBuilder();
        String[] segments = encodedCommand.split(";", -1);
        for (int i = 0; i < segments.length; i++) {
            if (i > 0) script.append(';');
            script.append("eval").append(segments[i]);
        }
        return transact("sh -c " + script);
    }

    static boolean startMtkDaemon(String jarPath, String cacheDir, int port) {
        if (port < 1024 || port > 65535) return false;
        String encoded = encodeArgs(
                "CLASSPATH=" + jarPath,
                "/system/bin/app_process",
                cacheDir,
                "MtkDirectTool",
                "daemon",
                Integer.toString(port));
        if (encoded == null || !isSafeCommand(encoded)) return false;
        return transact("sh -c eval" + encoded + IFS + "&");
    }

    private static volatile Method cachedGetService;
    private static volatile IBinder cachedBinder;
    private static volatile String cachedDescriptor;

    private static boolean transact(String command) {
        IBinder service = binder();
        if (service == null) return false;
        Parcel data = Parcel.obtain();
        Parcel reply = Parcel.obtain();
        try {
            data.writeInterfaceToken(descriptor(service));
            data.writeString(command);
            boolean handled = service.transact(TRANSACTION_RUN_SYSTEM_COMMAND, data, reply, 0);
            if (!handled) Log.w(TAG, "TvService did not accept command: " + command);
            return handled;
        } catch (Throwable error) {
            cachedBinder = null;
            cachedDescriptor = null;
            Log.w(TAG, "TvService execution failed: " + command, error);
            return false;
        } finally {
            reply.recycle();
            data.recycle();
        }
    }

    private static String descriptor(IBinder service) {
        String desc = cachedDescriptor;
        if (desc != null) return desc;
        try {
            String actual = service.getInterfaceDescriptor();
            if (actual != null && !actual.isEmpty()) {
                cachedDescriptor = actual;
                return actual;
            }
        } catch (Throwable error) {
            Log.w(TAG, "Failed to read TvService descriptor, using fallback", error);
        }
        return DESCRIPTOR;
    }

    private static IBinder binder() {
        IBinder b = cachedBinder;
        if (b != null && b.isBinderAlive()) return b;
        try {
            Method getService = cachedGetService;
            if (getService == null) {
                Class<?> manager = Class.forName("android.os.ServiceManager");
                getService = manager.getMethod("getService", String.class);
                cachedGetService = getService;
            }
            Object service = getService.invoke(null, SERVICE);
            if (service instanceof IBinder) {
                cachedBinder = (IBinder) service;
                cachedDescriptor = null;
                return cachedBinder;
            }
            return null;
        } catch (Throwable error) {
            Log.w(TAG, "Unable to locate system " + SERVICE, error);
            return null;
        }
    }

    private static boolean isSafeCommand(String encoded) {
        if (encoded == null || encoded.isEmpty() || encoded.length() > MAX_COMMAND_LENGTH) return false;
        for (String segment : encoded.split(";", -1)) {
            int cursor = 0;
            boolean expectProgram = true;
            while (cursor < segment.length()) {
                if (!segment.startsWith(IFS, cursor)) return false;
                cursor += IFS.length();
                int end = segment.indexOf(IFS, cursor);
                if (end < 0) end = segment.length();
                String token = segment.substring(cursor, end);
                if (!isSafeToken(token)) return false;
                if (expectProgram) {
                    if (isProgram(token)) {
                        expectProgram = false;
                    } else if (!isEnvAssignment(token)) {
                        return false;
                    }
                }
                cursor = end;
            }
            if (expectProgram) return false;
        }
        return true;
    }

    private static boolean isEnvAssignment(String token) {
        return token != null && token.startsWith("CLASSPATH=") && token.length() > "CLASSPATH=".length();
    }

    private static boolean isSafeToken(String token) {
        if (token == null || token.isEmpty() || token.length() > MAX_TOKEN_LENGTH) return false;
        for (int i = 0; i < token.length(); i++) {
            char c = token.charAt(i);
            boolean safe = (c >= 'a' && c <= 'z')
                    || (c >= 'A' && c <= 'Z')
                    || (c >= '0' && c <= '9')
                    || c == '_' || c == '.' || c == '/' || c == '=' || c == ':'
                    || c == '@' || c == '+' || c == '-';
            if (!safe) return false;
        }
        return true;
    }

    private static boolean isProgram(String token) {
        for (String program : PROGRAMS) {
            if (program.equals(token)) return true;
        }
        return false;
    }
}
