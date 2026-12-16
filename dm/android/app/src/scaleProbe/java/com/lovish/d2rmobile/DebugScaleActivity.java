package com.lovish.d2rmobile;

import android.os.Bundle;
import android.os.Process;
import java.io.File;

/** Present ONLY in an explicitly enabled, exact-package Debug source build. */
public final class DebugScaleActivity extends DmActivity {
    private static final ProbePolicy POLICY = new ProbePolicy();
    private static native boolean nativeArm(String files, String ext, int scale);
    private boolean ownsProcess;

    private static void abort() {
        android.util.Log.e("dm", "scale probe invalidated; fresh process required");
        Process.killProcess(Process.myPid());
        throw new IllegalStateException("scale probe process must terminate");
    }

    @Override protected boolean acceptLaunch(Bundle state) {
        Object value = IntentEnvelope.scale(getIntent());
        if (!ProbeSession.consume(IntentEnvelope.token(getIntent())) ||
            POLICY.arm(BuildConfig.DEBUG, getPackageName(), true, state != null,
                       value != null, value) == ProbePolicy.Decision.REJECT) {
            android.util.Log.e("dm", "scale probe rejected: invalid launch or non-fresh process");
            return false;
        }
        if (!claimExperiment(DebugScaleActivity::abort)) {
            android.util.Log.e("dm", "scale probe rejected: ordinary activity already owns process");
            return false;
        }
        ownsProcess = true;
        android.util.Log.i("dm", "scale probe accepted: pid=" + Process.myPid()
                + " startUptimeMs=" + Process.getStartUptimeMillis());
        return true;
    }

    @Override protected boolean scaleExperiment() { return true; }

    @Override protected boolean armScaleExperiment(File ext) {
        int scale = POLICY.startNativeOnce(true, true, false);
        // Native independently checks debug-env absence and process identity.
        if (scale < 0 || !nativeArm(getFilesDir().getAbsolutePath(), ext.getAbsolutePath(), scale))
            abort();
        return true;
    }

    @Override protected void scaleExperimentResult(int result) {
        if (result < 0) abort();
        android.util.Log.i("dm", "scale probe native start succeeded; output/actual scale still require measurement");
    }

    @Override protected void onDestroy() {
        super.onDestroy();
        if (ownsProcess) {
            POLICY.newIntentOrRecreation();
            abort();
        }
    }
}
