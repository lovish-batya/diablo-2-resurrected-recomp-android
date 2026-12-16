package com.lovish.d2rmobile;

import android.app.Activity;
import android.os.Bundle;
import android.os.Process;

/** Inert protected bootstrap: no JNI, storage access, permission request or UI input. */
public final class DebugScalePrepareActivity extends Activity {
    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        try {
            if (!BuildConfig.DEBUG || !ProbePolicy.PACKAGE.equals(getPackageName()) ||
                state != null || !DmActivity.experimentProcessFresh() ||
                !IntentEnvelope.prepare(getIntent())) {
                android.util.Log.e("dm", "scale probe prepare rejected");
                return;
            }
            String token = ProbeSession.prepare();
            if (token == null) android.util.Log.e("dm", "scale probe prepare rejected: process already used");
            else android.util.Log.i("dm", "scale probe prepared: pid=" + Process.myPid()
                    + " startUptimeMs=" + Process.getStartUptimeMillis() + " token=" + token);
        } finally {
            finish();
        }
    }
}
