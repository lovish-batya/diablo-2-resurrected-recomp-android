package com.lovish.d2rmobile;

import java.security.SecureRandom;

/** Volatile, one-use challenge. Cold/replayed scale Intents cannot bootstrap it. */
final class ProbeSession {
    static final String PREPARE = ProbePolicy.PACKAGE + ".PREPARE_SCALE";
    static final String TOKEN = "dmProfileToken";
    private static boolean issued;
    private static String token;

    static synchronized String prepare() {
        if (issued) return null;
        byte[] bytes = new byte[16];
        new SecureRandom().nextBytes(bytes);
        StringBuilder text = new StringBuilder(32);
        for (byte b : bytes) text.append(String.format(java.util.Locale.ROOT, "%02x", b & 255));
        token = text.toString();
        issued = true;
        return token;
    }

    static synchronized boolean consume(Object supplied) {
        if (!(supplied instanceof String) || token == null || !token.equals(supplied)) return false;
        token = null;
        return true;
    }
}
