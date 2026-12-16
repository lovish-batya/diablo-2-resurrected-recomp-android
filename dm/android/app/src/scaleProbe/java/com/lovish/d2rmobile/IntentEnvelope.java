package com.lovish.d2rmobile;

import android.content.Intent;
import android.os.Bundle;
import java.util.Set;

final class IntentEnvelope {
    private static boolean envelope(Intent intent, String action, String component) {
        return intent != null && action.equals(intent.getAction()) &&
                intent.getComponent() != null &&
                ProbePolicy.PACKAGE.equals(intent.getComponent().getPackageName()) &&
                component.equals(intent.getComponent().getClassName()) &&
                intent.getData() == null && intent.getType() == null &&
                intent.getClipData() == null && intent.getSelector() == null &&
                intent.getSourceBounds() == null && intent.getIdentifier() == null &&
                (intent.getCategories() == null || intent.getCategories().isEmpty()) &&
                (intent.getFlags() & ~Intent.FLAG_ACTIVITY_NEW_TASK) == 0;
    }
    static boolean prepare(Intent intent) {
        try {
            return envelope(intent, ProbeSession.PREPARE, DebugScalePrepareActivity.class.getName()) &&
                (intent.getExtras() == null ||
                 (!intent.getExtras().hasFileDescriptors() && intent.getExtras().keySet().isEmpty()));
        } catch (RuntimeException malformed) { return false; }
    }
    static Object token(Intent intent) {
        try { return scale(intent) != null ? intent.getExtras().get(ProbeSession.TOKEN) : null; }
        catch (RuntimeException malformed) { return null; }
    }
    static Object scale(Intent intent) {
        try {
            if (!envelope(intent, ProbePolicy.ACTION, DebugScaleActivity.class.getName())) return null;
            Bundle extras = intent.getExtras();
            if (extras == null || extras.hasFileDescriptors()) return null;
            Set<String> keys = extras.keySet();
            if (keys.size() != 2 || !keys.contains(ProbePolicy.KEY) || !keys.contains(ProbeSession.TOKEN)) return null;
            Object token = extras.get(ProbeSession.TOKEN);
            if (!(token instanceof String) || !((String)token).matches("[0-9a-f]{32}")) return null;
            Object value = extras.get(ProbePolicy.KEY);
            return value instanceof String ? value : null;
        } catch (RuntimeException malformed) {
            return null;
        }
    }
}
