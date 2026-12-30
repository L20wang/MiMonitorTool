package com.gprocontrol.ble;

import java.io.BufferedInputStream;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.OutputStream;
import java.net.Inet4Address;
import java.net.Inet6Address;
import java.net.InetAddress;
import java.net.Socket;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.util.Arrays;
import java.util.HashMap;
import java.util.HashSet;
import java.util.Locale;
import java.util.Map;
import java.util.Set;

/**
 * Lightweight HTTP/1.1 handler multiplexed onto TCP port 27892 alongside the desktop line protocol.
 * Stateless bearer-token auth reusing the monitor's 10-char pairing token + single-use QR OTP exchange.
 * Pure Java (no Android / org.json imports) so it compiles and tests cleanly on any JDK.
 */
final class WebHttpHandler {
    static final int HTTP_SO_TIMEOUT_MS = 5_000;
    private static final int MAX_HEADERS = 48;
    private static final int MAX_HEADER_BYTES = 4_096;
    private static final int MAX_PAIR_BODY = 2_048;
    private static final int MAX_CMD_BODY = 8_192;
    private static final int MAX_CMD_LINE_BYTES = 2_048;

    private static final Set<String> HTTP_METHODS = new HashSet<>(Arrays.asList(
            "GET", "POST", "PUT", "DELETE", "HEAD", "OPTIONS", "PATCH", "CONNECT", "TRACE"));

    private static final Set<String> ALLOWED_CMD_VERBS = new HashSet<>(Arrays.asList(
            "PING", "STATE", "FULLSTATE", "SOURCE", "VOLUME", "MUTE",
            "BACKLIGHT", "SET", "COLORGAINS", "LIGHT", "ATMOS",
            "KEY", "RESETPIC", "PRESET"));

    private static final String HTML_CSP =
            "default-src 'self'; img-src 'self' data:; style-src 'self' 'unsafe-inline'; "
            + "script-src 'self'; connect-src 'self'; frame-ancestors 'none'; base-uri 'none'; form-action 'self'";

    interface AssetProvider {
        byte[] load(String relativePath);
    }

    interface TokenProvider {
        String getToken();
    }

    interface PairingCodeValidator {
        boolean consume(String code);
    }

    interface CommandDispatcher {
        /** Returns JSON reply bytes (trailing newline optional), or null on timeout/failure. */
        byte[] dispatch(byte[] commandLine);
    }

    interface AuthRateLimiter {
        boolean isBlocked(String remoteIp);
        void recordResult(String remoteIp, boolean success);
    }

    interface DeviceMetaProvider {
        boolean webUiEnabled();
        String modelName();
        String versionName();
    }

    interface PresetStorage {
        String loadJson();
        boolean saveJson(String json);
    }

    private final AssetProvider assets;
    private final TokenProvider tokens;
    private final PairingCodeValidator pairing;
    private final CommandDispatcher dispatcher;
    private final AuthRateLimiter rateLimiter;
    private final DeviceMetaProvider meta;
    private final PresetStorage presets;
    private final String webHash;

    WebHttpHandler(
            AssetProvider assets,
            TokenProvider tokens,
            PairingCodeValidator pairing,
            CommandDispatcher dispatcher,
            AuthRateLimiter rateLimiter,
            DeviceMetaProvider meta,
            PresetStorage presets) {
        this.assets = assets;
        this.tokens = tokens;
        this.pairing = pairing;
        this.dispatcher = dispatcher;
        this.rateLimiter = rateLimiter;
        this.meta = meta;
        this.presets = presets;
        this.webHash = computeWebHash(assets != null ? assets.load("index.html") : null);
    }

    private static String computeWebHash(byte[] indexHtml) {
        if (indexHtml == null || indexHtml.length == 0) return "";
        try {
            byte[] digest = MessageDigest.getInstance("SHA-256").digest(indexHtml);
            StringBuilder sb = new StringBuilder(16);
            for (int i = 0; i < 8; i++) {
                sb.append(String.format(Locale.ROOT, "%02x", digest[i] & 0xFF));
            }
            return sb.toString();
        } catch (Exception ignored) {
            return Integer.toHexString(Arrays.hashCode(indexHtml));
        }
    }

    /**
     * Strictly distinguishes HTTP/1.x request lines from the raw desktop TCP line protocol.
     */
    static boolean isHttpRequestLine(byte[] line) {
        if (line == null || line.length < 14) return false;
        String text = new String(line, StandardCharsets.ISO_8859_1);
        int sp1 = text.indexOf(' ');
        if (sp1 <= 0) return false;
        int sp2 = text.indexOf(' ', sp1 + 1);
        if (sp2 <= sp1 + 1) return false;
        if (text.indexOf(' ', sp2 + 1) >= 0) return false;

        String method = text.substring(0, sp1);
        if (!HTTP_METHODS.contains(method)) return false;
        String target = text.substring(sp1 + 1, sp2);
        if (!(target.startsWith("/") || "*".equals(target))) return false;
        String version = text.substring(sp2 + 1);
        return "HTTP/1.1".equals(version) || "HTTP/1.0".equals(version);
    }

    void handle(Socket socket, byte[] firstLine, BufferedInputStream in, OutputStream out) {
        try {
            socket.setSoTimeout(HTTP_SO_TIMEOUT_MS);
            if (!meta.webUiEnabled()) {
                sendJson(out, 403, "Forbidden", "{\"ok\":false,\"err\":\"webui_disabled\"}", false);
                return;
            }
            InetAddress remoteAddr = socket.getInetAddress();
            if (!isPrivateOrLoopback(remoteAddr)) {
                sendJson(out, 403, "Forbidden", "{\"ok\":false,\"err\":\"forbidden_ip\"}", false);
                return;
            }
            String remoteIp = remoteAddr != null ? remoteAddr.getHostAddress() : "unknown";

            String requestLine = new String(firstLine, StandardCharsets.ISO_8859_1);
            int sp1 = requestLine.indexOf(' ');
            int sp2 = requestLine.indexOf(' ', sp1 + 1);
            if (sp1 <= 0 || sp2 <= sp1 + 1) {
                sendJson(out, 400, "Bad Request", "{\"ok\":false,\"err\":\"bad_request\"}", false);
                return;
            }
            String method = requestLine.substring(0, sp1);
            String rawTarget = requestLine.substring(sp1 + 1, sp2);

            Map<String, String> headers = readHeaders(in);
            if (headers == null) {
                sendJson(out, 400, "Bad Request", "{\"ok\":false,\"err\":\"bad_headers\"}", false);
                return;
            }

            // Anti-DNS-Rebinding: reject any non-local/non-private Host header
            String host = headers.get("host");
            if (!isAllowedHostHeader(host)) {
                sendJson(out, 403, "Forbidden", "{\"ok\":false,\"err\":\"invalid_host\"}", false);
                return;
            }

            int qIdx = rawTarget.indexOf('?');
            String path = qIdx >= 0 ? rawTarget.substring(0, qIdx) : rawTarget;
            boolean headOnly = "HEAD".equals(method);

            if (path.startsWith("/api/")) {
                handleApi(method, path, host, remoteIp, headers, in, out);
                return;
            }

            if (!"GET".equals(method) && !headOnly) {
                sendJson(out, 405, "Method Not Allowed", "{\"ok\":false,\"err\":\"method_not_allowed\"}", headOnly);
                return;
            }
            handleStatic(path, headOnly, out);
        } catch (IOException ignored) {
            // Client disconnected or timed out
        }
    }

    private void handleApi(
            String method,
            String path,
            String host,
            String remoteIp,
            Map<String, String> headers,
            BufferedInputStream in,
            OutputStream out) throws IOException {
        // CSRF defense: reject cross-site Fetch metadata, mismatched Origin, and all OPTIONS preflights
        String secFetch = headers.get("sec-fetch-site");
        if (secFetch != null && "cross-site".equalsIgnoreCase(secFetch.trim())) {
            sendJson(out, 403, "Forbidden", "{\"ok\":false,\"err\":\"cross_site\"}", false);
            return;
        }
        String origin = headers.get("origin");
        if (origin != null && !origin.trim().isEmpty()) {
            String expectedOrigin = "http://" + host.trim();
            if (!expectedOrigin.equalsIgnoreCase(origin.trim())) {
                sendJson(out, 403, "Forbidden", "{\"ok\":false,\"err\":\"invalid_origin\"}", false);
                return;
            }
        }
        if ("OPTIONS".equals(method)) {
            sendJson(out, 403, "Forbidden", "{\"ok\":false,\"err\":\"cors_disabled\"}", false);
            return;
        }

        if ("/api/info".equals(path) && "GET".equals(method)) {
            String body = "{\"ok\":true,\"modelName\":\"" + escapeJson(meta.modelName())
                    + "\",\"version\":\"" + escapeJson(meta.versionName())
                    + "\",\"webHash\":\"" + escapeJson(webHash)
                    + "\",\"requiresAuth\":true}";
            sendJson(out, 200, "OK", body, false);
            return;
        }

        if ("/api/pair".equals(path) && "POST".equals(method)) {
            if (rateLimiter.isBlocked(remoteIp)) {
                sendJson(out, 429, "Too Many Requests", "{\"ok\":false,\"err\":\"rate_limited\"}", false);
                return;
            }
            byte[] body = readBody(in, headers, MAX_PAIR_BODY, out);
            if (body == null) return;
            String code = extractJsonString(new String(body, StandardCharsets.UTF_8), "code");
            boolean ok = code != null && pairing.consume(code);
            rateLimiter.recordResult(remoteIp, ok);
            if (!ok) {
                sendJson(out, 401, "Unauthorized", "{\"ok\":false,\"err\":\"invalid_or_expired_code\"}", false);
                return;
            }
            String token = tokens.getToken();
            sendJson(out, 200, "OK", "{\"ok\":true,\"token\":\"" + escapeJson(token) + "\"}", false);
            return;
        }

        if ("/api/auth".equals(path) && "POST".equals(method)) {
            if (rateLimiter.isBlocked(remoteIp)) {
                sendJson(out, 429, "Too Many Requests", "{\"ok\":false,\"err\":\"rate_limited\"}", false);
                return;
            }
            String candidate = extractBearerToken(headers.get("authorization"));
            if (candidate == null) {
                byte[] body = readBody(in, headers, MAX_PAIR_BODY, out);
                if (body == null) return;
                candidate = extractJsonString(new String(body, StandardCharsets.UTF_8), "token");
            }
            boolean ok = verifyToken(candidate);
            rateLimiter.recordResult(remoteIp, ok);
            if (!ok) {
                sendJson(out, 401, "Unauthorized", "{\"ok\":false,\"err\":\"unauthorized\"}", false);
                return;
            }
            sendJson(out, 200, "OK", "{\"ok\":true}", false);
            return;
        }

        // All remaining /api/* endpoints require valid Bearer token BEFORE reading request body
        if (rateLimiter.isBlocked(remoteIp)) {
            sendJson(out, 429, "Too Many Requests", "{\"ok\":false,\"err\":\"rate_limited\"}", false);
            return;
        }
        String bearer = extractBearerToken(headers.get("authorization"));
        if (!verifyToken(bearer)) {
            rateLimiter.recordResult(remoteIp, false);
            sendJson(out, 401, "Unauthorized", "{\"ok\":false,\"err\":\"unauthorized\"}", false);
            return;
        }
        rateLimiter.recordResult(remoteIp, true);

        if ("/api/state".equals(path) && "GET".equals(method)) {
            dispatchAndRespond("STATE".getBytes(StandardCharsets.UTF_8), out);
            return;
        }
        if ("/api/fullstate".equals(path) && "GET".equals(method)) {
            dispatchAndRespond("FULLSTATE".getBytes(StandardCharsets.UTF_8), out);
            return;
        }
        if ("/api/cmd".equals(path) && "POST".equals(method)) {
            byte[] body = readBody(in, headers, MAX_CMD_BODY, out);
            if (body == null) return;
            String line = extractJsonString(new String(body, StandardCharsets.UTF_8), "line");
            if (!isAllowedCommandLine(line)) {
                sendJson(out, 400, "Bad Request", "{\"ok\":false,\"err\":\"invalid_command\"}", false);
                return;
            }
            dispatchAndRespond(line.getBytes(StandardCharsets.UTF_8), out);
            return;
        }
        if ("/api/presets".equals(path) && "GET".equals(method)) {
            sendJson(out, 200, "OK", presets.loadJson(), false);
            return;
        }
        if ("/api/presets".equals(path) && "PUT".equals(method)) {
            byte[] body = readBody(in, headers, WebPresetStore.MAX_BYTES, out);
            if (body == null) return;
            String json = new String(body, StandardCharsets.UTF_8);
            if (!presets.saveJson(json)) {
                sendJson(out, 400, "Bad Request", "{\"ok\":false,\"err\":\"invalid_presets\"}", false);
                return;
            }
            sendJson(out, 200, "OK", "{\"ok\":true}", false);
            return;
        }

        sendJson(out, 404, "Not Found", "{\"ok\":false,\"err\":\"not_found\"}", false);
    }

    private void dispatchAndRespond(byte[] line, OutputStream out) throws IOException {
        byte[] reply = dispatcher.dispatch(line);
        if (reply == null || reply.length == 0) {
            sendJson(out, 503, "Service Unavailable", "{\"ok\":false,\"err\":\"timeout\"}", false);
            return;
        }
        String text = new String(reply, StandardCharsets.UTF_8).trim();
        sendJson(out, 200, "OK", text, false);
    }

    private void handleStatic(String rawPath, boolean headOnly, OutputStream out) throws IOException {
        String rel = normalizeStaticPath(rawPath);
        if (rel == null) {
            sendText(out, 400, "Bad Request", "Bad Request", headOnly);
            return;
        }
        byte[] content = assets.load(rel);
        if (content == null) {
            sendText(out, 404, "Not Found", "Not Found", headOnly);
            return;
        }
        String mime = mimeType(rel);
        boolean isHtml = rel.endsWith(".html");
        boolean isImmutable = rel.startsWith("assets/");

        StringBuilder hdr = new StringBuilder(256);
        hdr.append("HTTP/1.1 200 OK\r\n");
        hdr.append("Content-Type: ").append(mime).append("\r\n");
        hdr.append("Content-Length: ").append(content.length).append("\r\n");
        hdr.append("Connection: close\r\n");
        hdr.append("X-Content-Type-Options: nosniff\r\n");
        hdr.append("X-Frame-Options: DENY\r\n");
        hdr.append("Referrer-Policy: no-referrer\r\n");
        if (isHtml) {
            hdr.append("Content-Security-Policy: ").append(HTML_CSP).append("\r\n");
        }
        if (isImmutable) {
            hdr.append("Cache-Control: public, max-age=31536000, immutable\r\n");
        } else {
            hdr.append("Cache-Control: no-store, no-cache, must-revalidate\r\n");
            hdr.append("Pragma: no-cache\r\n");
        }
        hdr.append("\r\n");
        out.write(hdr.toString().getBytes(StandardCharsets.ISO_8859_1));
        if (!headOnly) {
            out.write(content);
        }
        out.flush();
    }

    private Map<String, String> readHeaders(BufferedInputStream in) throws IOException {
        Map<String, String> map = new HashMap<>();
        int totalBytes = 0;
        for (int count = 0; count < MAX_HEADERS; count++) {
            ByteArrayOutputStream lineBuf = new ByteArrayOutputStream(64);
            while (true) {
                int b = in.read();
                if (b < 0) return null;
                totalBytes++;
                if (totalBytes > MAX_HEADER_BYTES) return null;
                if (b == '\r') continue;
                if (b == '\n') break;
                if (b < 32 && b != '\t') return null;
                lineBuf.write(b);
            }
            if (lineBuf.size() == 0) {
                return map;
            }
            String line = new String(lineBuf.toByteArray(), StandardCharsets.ISO_8859_1);
            int colon = line.indexOf(':');
            if (colon <= 0) return null;
            String key = line.substring(0, colon).trim().toLowerCase(Locale.ROOT);
            String val = line.substring(colon + 1).trim();
            map.put(key, val);
        }
        return null; // Too many headers
    }

    private byte[] readBody(BufferedInputStream in, Map<String, String> headers, int maxBytes, OutputStream out)
            throws IOException {
        if (headers.containsKey("transfer-encoding")) {
            sendJson(out, 400, "Bad Request", "{\"ok\":false,\"err\":\"unsupported_encoding\"}", false);
            return null;
        }
        String cl = headers.get("content-length");
        if (cl == null) {
            sendJson(out, 411, "Length Required", "{\"ok\":false,\"err\":\"length_required\"}", false);
            return null;
        }
        int len;
        try {
            len = Integer.parseInt(cl.trim());
        } catch (NumberFormatException e) {
            sendJson(out, 400, "Bad Request", "{\"ok\":false,\"err\":\"bad_content_length\"}", false);
            return null;
        }
        if (len < 0) {
            sendJson(out, 400, "Bad Request", "{\"ok\":false,\"err\":\"bad_content_length\"}", false);
            return null;
        }
        if (len > maxBytes) {
            sendJson(out, 413, "Payload Too Large", "{\"ok\":false,\"err\":\"payload_too_large\"}", false);
            return null;
        }
        byte[] buf = new byte[len];
        int off = 0;
        while (off < len) {
            int n = in.read(buf, off, len - off);
            if (n < 0) {
                sendJson(out, 400, "Bad Request", "{\"ok\":false,\"err\":\"truncated_body\"}", false);
                return null;
            }
            off += n;
        }
        return buf;
    }

    private boolean verifyToken(String candidate) {
        if (candidate == null || candidate.isEmpty()) return false;
        String current = tokens.getToken();
        if (current == null || current.isEmpty()) return false;
        return MessageDigest.isEqual(
                current.getBytes(StandardCharsets.UTF_8),
                candidate.getBytes(StandardCharsets.UTF_8));
    }

    private static String extractBearerToken(String authHeader) {
        if (authHeader == null) return null;
        String trimmed = authHeader.trim();
        if (trimmed.length() <= 7) return null;
        if (!trimmed.substring(0, 7).equalsIgnoreCase("Bearer ")) return null;
        String token = trimmed.substring(7).trim();
        return token.isEmpty() ? null : token;
    }

    static boolean isAllowedCommandLine(String line) {
        if (line == null || line.isEmpty()) return false;
        byte[] bytes = line.getBytes(StandardCharsets.UTF_8);
        if (bytes.length > MAX_CMD_LINE_BYTES) return false;
        for (byte b : bytes) {
            int v = b & 0xFF;
            if (v < 32 || v == 127) return false;
        }
        int sp = line.indexOf(' ');
        String verb = sp >= 0 ? line.substring(0, sp) : line;
        return ALLOWED_CMD_VERBS.contains(verb);
    }

    static boolean isPrivateOrLoopback(InetAddress addr) {
        if (addr == null) return false;
        if (addr instanceof Inet4Address) {
            return isPrivateOrLoopbackIpv4Bytes(addr.getAddress());
        }
        if (addr instanceof Inet6Address) {
            if (addr.isLoopbackAddress() || addr.isLinkLocalAddress()) return true;
            byte[] b = addr.getAddress();
            // ULA fc00::/7
            if ((b[0] & 0xFE) == 0xFC) return true;
            // IPv4-mapped IPv6 ::ffff:a.b.c.d
            boolean mapped = true;
            for (int i = 0; i < 10; i++) {
                if (b[i] != 0) { mapped = false; break; }
            }
            if (mapped && (b[10] & 0xFF) == 0xFF && (b[11] & 0xFF) == 0xFF) {
                return isPrivateOrLoopbackIpv4Bytes(new byte[]{ b[12], b[13], b[14], b[15] });
            }
        }
        return false;
    }

    private static boolean isPrivateOrLoopbackIpv4Bytes(byte[] b) {
        if (b == null || b.length != 4) return false;
        int a = b[0] & 0xFF;
        int c = b[1] & 0xFF;
        if (a == 127) return true;
        if (a == 10) return true;
        if (a == 172 && c >= 16 && c <= 31) return true;
        if (a == 192 && c == 168) return true;
        if (a == 169 && c == 254) return true;
        return false;
    }

    static boolean isAllowedHostHeader(String rawHost) {
        if (rawHost == null) return false;
        String h = rawHost.trim();
        if (h.isEmpty()) return false;

        String hostOnly;
        String portPart = null;
        if (h.startsWith("[")) {
            int close = h.indexOf(']');
            if (close < 0) return false;
            hostOnly = h.substring(0, close + 1);
            if (close + 1 < h.length()) {
                if (h.charAt(close + 1) != ':') return false;
                portPart = h.substring(close + 2);
            }
        } else {
            int colon = h.indexOf(':');
            if (colon >= 0) {
                if (h.indexOf(':', colon + 1) >= 0) return false;
                hostOnly = h.substring(0, colon);
                portPart = h.substring(colon + 1);
            } else {
                hostOnly = h;
            }
        }

        if (portPart != null) {
            if (portPart.isEmpty() || portPart.length() > 5) return false;
            int port = 0;
            for (int i = 0; i < portPart.length(); i++) {
                char ch = portPart.charAt(i);
                if (ch < '0' || ch > '9') return false;
                port = port * 10 + (ch - '0');
            }
            if (port < 1 || port > 65535) return false;
        }

        if ("localhost".equalsIgnoreCase(hostOnly) || "[::1]".equals(hostOnly)) {
            return true;
        }
        String[] parts = hostOnly.split("\\.", -1);
        if (parts.length != 4) return false;
        byte[] octets = new byte[4];
        for (int i = 0; i < 4; i++) {
            String p = parts[i];
            if (p.isEmpty() || p.length() > 3) return false;
            int v = 0;
            for (int j = 0; j < p.length(); j++) {
                char ch = p.charAt(j);
                if (ch < '0' || ch > '9') return false;
                v = v * 10 + (ch - '0');
            }
            if (v > 255) return false;
            octets[i] = (byte) v;
        }
        return isPrivateOrLoopbackIpv4Bytes(octets);
    }

    static String normalizeStaticPath(String rawPath) {
        if (rawPath == null || !rawPath.startsWith("/")) return null;
        if ("/".equals(rawPath)) return "index.html";
        String path = rawPath.substring(1);
        if (path.isEmpty() || path.contains("..") || path.contains("\\") || path.contains("//")) {
            return null;
        }
        for (int i = 0; i < path.length(); i++) {
            char ch = path.charAt(i);
            if (ch <= 32 || ch >= 127 || ch == ':' || ch == '?') return null;
        }
        return path;
    }

    private static String mimeType(String path) {
        String lower = path.toLowerCase(Locale.ROOT);
        if (lower.endsWith(".html")) return "text/html; charset=utf-8";
        if (lower.endsWith(".js") || lower.endsWith(".mjs")) return "application/javascript; charset=utf-8";
        if (lower.endsWith(".css")) return "text/css; charset=utf-8";
        if (lower.endsWith(".json") || lower.endsWith(".webmanifest")) return "application/json; charset=utf-8";
        if (lower.endsWith(".svg")) return "image/svg+xml";
        if (lower.endsWith(".png")) return "image/png";
        if (lower.endsWith(".ico")) return "image/x-icon";
        return "application/octet-stream";
    }

    private static void sendJson(OutputStream out, int code, String reason, String json, boolean headOnly)
            throws IOException {
        byte[] body = json.getBytes(StandardCharsets.UTF_8);
        String hdr = "HTTP/1.1 " + code + " " + reason + "\r\n"
                + "Content-Type: application/json; charset=utf-8\r\n"
                + "Content-Length: " + body.length + "\r\n"
                + "Connection: close\r\n"
                + "Cache-Control: no-store\r\n"
                + "X-Content-Type-Options: nosniff\r\n"
                + "X-Frame-Options: DENY\r\n"
                + "Referrer-Policy: no-referrer\r\n"
                + "\r\n";
        out.write(hdr.getBytes(StandardCharsets.ISO_8859_1));
        if (!headOnly) out.write(body);
        out.flush();
    }

    private static void sendText(OutputStream out, int code, String reason, String text, boolean headOnly)
            throws IOException {
        byte[] body = text.getBytes(StandardCharsets.UTF_8);
        String hdr = "HTTP/1.1 " + code + " " + reason + "\r\n"
                + "Content-Type: text/plain; charset=utf-8\r\n"
                + "Content-Length: " + body.length + "\r\n"
                + "Connection: close\r\n"
                + "X-Content-Type-Options: nosniff\r\n"
                + "X-Frame-Options: DENY\r\n"
                + "Referrer-Policy: no-referrer\r\n"
                + "\r\n";
        out.write(hdr.getBytes(StandardCharsets.ISO_8859_1));
        if (!headOnly) out.write(body);
        out.flush();
    }

    /**
     * Minimal top-level JSON string field extractor (avoids org.json dependency on pure JDK).
     */
    static String extractJsonString(String json, String fieldName) {
        if (json == null || fieldName == null) return null;
        int n = json.length();
        int i = 0;
        while (i < n && Character.isWhitespace(json.charAt(i))) i++;
        if (i >= n || json.charAt(i) != '{') return null;
        int depth = 0;
        while (i < n) {
            char ch = json.charAt(i);
            if (ch == '{' || ch == '[') {
                depth++;
                i++;
                continue;
            }
            if (ch == '}' || ch == ']') {
                depth--;
                i++;
                if (depth <= 0) return null;
                continue;
            }
            if (ch == '"') {
                int[] next = new int[1];
                String str = readJsonStringLiteral(json, i, next);
                if (str == null) return null;
                i = next[0];
                if (depth == 1 && fieldName.equals(str)) {
                    while (i < n && Character.isWhitespace(json.charAt(i))) i++;
                    if (i < n && json.charAt(i) == ':') {
                        i++;
                        while (i < n && Character.isWhitespace(json.charAt(i))) i++;
                        if (i >= n || json.charAt(i) != '"') return null;
                        return readJsonStringLiteral(json, i, next);
                    }
                }
                continue;
            }
            i++;
        }
        return null;
    }

    private static String readJsonStringLiteral(String s, int start, int[] outEnd) {
        int n = s.length();
        if (start >= n || s.charAt(start) != '"') return null;
        StringBuilder sb = new StringBuilder();
        int i = start + 1;
        while (i < n) {
            char ch = s.charAt(i++);
            if (ch == '"') {
                outEnd[0] = i;
                return sb.toString();
            }
            if (ch == '\\') {
                if (i >= n) return null;
                char esc = s.charAt(i++);
                switch (esc) {
                    case '"': sb.append('"'); break;
                    case '\\': sb.append('\\'); break;
                    case '/': sb.append('/'); break;
                    case 'b': sb.append('\b'); break;
                    case 'f': sb.append('\f'); break;
                    case 'n': sb.append('\n'); break;
                    case 'r': sb.append('\r'); break;
                    case 't': sb.append('\t'); break;
                    case 'u':
                        if (i + 4 > n) return null;
                        try {
                            int cp = Integer.parseInt(s.substring(i, i + 4), 16);
                            sb.append((char) cp);
                            i += 4;
                        } catch (NumberFormatException e) {
                            return null;
                        }
                        break;
                    default:
                        return null;
                }
            } else {
                sb.append(ch);
            }
        }
        return null;
    }

    private static String escapeJson(String s) {
        if (s == null) return "";
        StringBuilder sb = new StringBuilder(s.length() + 8);
        for (int i = 0; i < s.length(); i++) {
            char ch = s.charAt(i);
            switch (ch) {
                case '"': sb.append("\\\""); break;
                case '\\': sb.append("\\\\"); break;
                case '\b': sb.append("\\b"); break;
                case '\f': sb.append("\\f"); break;
                case '\n': sb.append("\\n"); break;
                case '\r': sb.append("\\r"); break;
                case '\t': sb.append("\\t"); break;
                default:
                    if (ch < 32) {
                        sb.append(String.format(Locale.ROOT, "\\u%04x", (int) ch));
                    } else {
                        sb.append(ch);
                    }
            }
        }
        return sb.toString();
    }
}
