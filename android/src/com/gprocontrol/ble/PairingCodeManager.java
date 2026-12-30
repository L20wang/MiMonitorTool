package com.gprocontrol.ble;

import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.security.SecureRandom;

/**
 * In-memory single-use pairing code manager for QR auto-login (no session table).
 * Pure Java (no Android imports) so it can be unit-tested on any JDK.
 */
final class PairingCodeManager {
    static final long DEFAULT_TTL_MS = 180_000L;
    private static final String ALPHABET = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    private static final int CODE_LENGTH = 12;

    private final SecureRandom rng = new SecureRandom();
    private final long ttlMs;
    private String activeCode;
    private long expiresAtMs;

    PairingCodeManager() {
        this(DEFAULT_TTL_MS);
    }

    PairingCodeManager(long ttlMs) {
        this.ttlMs = ttlMs;
    }

    synchronized String getOrCreate(long nowMs) {
        if (activeCode == null || nowMs >= expiresAtMs) {
            return generate(nowMs);
        }
        return activeCode;
    }

    synchronized String forceRefresh(long nowMs) {
        return generate(nowMs);
    }

    synchronized int remainingSeconds(long nowMs) {
        if (activeCode == null || nowMs >= expiresAtMs) {
            return 0;
        }
        long remainMs = expiresAtMs - nowMs;
        return (int) ((remainMs + 999L) / 1000L);
    }

    synchronized boolean consume(String candidate, long nowMs) {
        if (activeCode == null || nowMs >= expiresAtMs) {
            activeCode = null;
            expiresAtMs = 0L;
            return false;
        }
        if (candidate == null || candidate.isEmpty()) {
            return false;
        }
        byte[] expected = activeCode.getBytes(StandardCharsets.UTF_8);
        byte[] actual = candidate.trim().toUpperCase(java.util.Locale.ROOT).getBytes(StandardCharsets.UTF_8);
        if (MessageDigest.isEqual(expected, actual)) {
            activeCode = null;
            expiresAtMs = 0L;
            return true;
        }
        return false;
    }

    synchronized void invalidate() {
        activeCode = null;
        expiresAtMs = 0L;
    }

    private String generate(long nowMs) {
        StringBuilder sb = new StringBuilder(CODE_LENGTH);
        for (int i = 0; i < CODE_LENGTH; i++) {
            sb.append(ALPHABET.charAt(rng.nextInt(ALPHABET.length())));
        }
        activeCode = sb.toString();
        expiresAtMs = nowMs + ttlMs;
        return activeCode;
    }
}
