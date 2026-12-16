package com.lovish.d2rmobile;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.ContentResolver;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.net.Uri;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;
import android.os.PowerManager;
import java.io.File;
import java.io.FileNotFoundException;
import java.io.IOException;
import java.io.InputStream;
import java.util.ArrayList;
import java.util.List;

/**
 * Runs one game-preparation job in the foreground (a data-sync foreground service), so it survives the screen turning
 * off and the user leaving the app. The setup screen observes {@link #snapshot()}.
 */
public final class PrepareService extends Service {
    static final String ACTION_START = "com.lovish.d2rmobile.PREPARE_START";
    static final String ACTION_CANCEL = "com.lovish.d2rmobile.PREPARE_CANCEL";
    static final String EXTRA_KEYS = "keys";
    static final String EXTRA_PACKAGES = "packages";
    private static final String CHANNEL = "prepare";
    private static final int NOTIFICATION = 41;

    /** What the user interface shows; replaced as a whole on every change. */
    static final class Snapshot {
        final PreparationJob.State state;
        final String step;
        final int percent;
        final String message;
        Snapshot(PreparationJob.State state, String step, int percent, String message) {
            this.state = state; this.step = step; this.percent = percent; this.message = message;
        }
        boolean running() { return state == PreparationJob.State.STAGING || state == PreparationJob.State.RUNNING
                || state == PreparationJob.State.INSTALLING; }
    }

    interface Observer { void changed(Snapshot snapshot); }

    private static final Handler MAIN = new Handler(Looper.getMainLooper());
    private static volatile Snapshot snapshot;
    private static volatile Observer observer;
    private static PreparationJob job;
    private static boolean busy;
    private static boolean cancelEarly;

    static Snapshot snapshot() { return snapshot; }

    /** Observer calls arrive on the main thread; pass null to stop. */
    static void observe(Observer next) { observer = next; }

    private static void publish(Snapshot next) {
        snapshot = next;
        Observer o = observer;
        if (o != null) MAIN.post(() -> o.changed(next));
    }

    /** Root of everything the preparation keeps: work in progress and the installed generations. */
    static File root(Context context) { return new File(context.getFilesDir(), "prepare"); }

    static GenerationStore store(Context context) { return new GenerationStore(new File(root(context), "gen"), null); }

    private static final Object RECOVERY = new Object();

    /**
     * Clears what a job left behind when the process died (staged packages, the key copy, half-built generations).
     * Does nothing while a job is running in this process; a starting job waits for a recovery in progress.
     */
    static void recoverIfIdle(Context context) {
        synchronized (RECOVERY) {
            synchronized (PrepareService.class) { if (busy) return; }
            try {
                PreparationJob.recover(root(context));
                store(context).recover();
            } catch (IOException | RuntimeException ignored) {
                // the next job start repeats the recovery and reports a failure
            }
        }
    }

    private PowerManager.WakeLock wake;
    private long lastNotified;
    private int lastPercent = -1;
    private String lastStep = "";

    @Override public IBinder onBind(Intent intent) { return null; }

    @Override public int onStartCommand(Intent intent, int flags, int startId) {
        String action = intent == null ? null : intent.getAction();
        if (ACTION_CANCEL.equals(action)) {
            synchronized (PrepareService.class) {
                if (job != null) job.cancel();
                else if (busy) cancelEarly = true;   // still unpacking the runtime; begin() checks this before starting the job
            }
            return START_NOT_STICKY;
        }
        if (!ACTION_START.equals(action)) {
            stopSelf();
            return START_NOT_STICKY;
        }
        startForeground(NOTIFICATION, notification(getString(R.string.dmAndroidSetupWorking), 0),
                ServiceInfo.FOREGROUND_SERVICE_TYPE_DATA_SYNC);
        synchronized (PrepareService.class) {
            if (busy) return START_NOT_STICKY;   // a job is already running; the extra start only re-enters the foreground
            busy = true;
            cancelEarly = false;
        }
        String keys = intent.getStringExtra(EXTRA_KEYS);
        String[] packages = intent.getStringArrayExtra(EXTRA_PACKAGES);
        PowerManager power = getSystemService(PowerManager.class);
        wake = power.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "d2r:prepare");
        wake.acquire(8 * 60 * 60 * 1000L);
        publish(new Snapshot(PreparationJob.State.STAGING, "stage", 0, null));
        new Thread(() -> begin(keys, packages), "dm-prepare-start").start();
        return START_NOT_STICKY;
    }

    /** Android 15 limits a data-sync service's total run time; end the job cleanly instead of being killed. */
    public void onTimeout(int startId, int fgsType) {
        synchronized (PrepareService.class) { if (job != null) job.cancel(); }
        publish(new Snapshot(PreparationJob.State.FAILED, "", 0, getString(R.string.dmAndroidSetupTimeout)));
        stopSelf();
    }

    private void begin(String keys, String[] packages) {
        try {
            DeviceRuntime runtime = new DeviceRuntime(this);
            if (!runtime.available()) { finish(PreparationJob.State.FAILED, getString(R.string.dmAndroidSetupNoTools), null); return; }
            File root = root(this);
            ContentResolver resolver = getContentResolver();
            List<PreparationJob.Opener> openers = new ArrayList<>();
            long total = 0;
            for (String text : packages) {
                SafPackages.Doc doc = SafPackages.describe(resolver, Uri.parse(text));
                if (doc.size < 0) {
                    finish(PreparationJob.State.FAILED, getString(R.string.dmAndroidSetupSizeUnknown), null);
                    return;
                }
                openers.add(opener(resolver, doc));
                total = PrepareSteps.addPackageBytes(total, doc.size);
            }
            long required = PreparationJob.requiredFreeSpace(PrepareSteps.requiredBytes(total));
            if (required == Long.MAX_VALUE || root.getParentFile().getUsableSpace() < required) {
                finish(PreparationJob.State.FAILED, getString(R.string.dmAndroidSetupSpaceLow), null);
                return;
            }
            synchronized (RECOVERY) {
                PreparationJob.recover(root);
                store(this).recover();
            }
            runtime.prepare();
            PreparationJob.Inputs inputs = new PreparationJob.Inputs(opener(resolver, Uri.parse(keys)), null, openers);
            PreparationJob next = new PreparationJob(root, store(this),
                    PrepareSteps.create(runtime, OverlayIdentity.expected(BuildConfig.DM_OVERLAY_VARIANT)), inputs,
                    new PreparationJob.Options(PrepareSteps.requiredBytes(total), false), this::onState);
            synchronized (PrepareService.class) {
                if (cancelEarly) { finish(PreparationJob.State.CANCELLED, null, null); return; }
                job = next;
            }
            next.start();
            PreparationJob.Outcome outcome = next.await(Long.MAX_VALUE / 4);
            String message = outcome == null ? null : outcome.message;
            if (PrepareSteps.SIZE_UNKNOWN.equals(message)) message = getString(R.string.dmAndroidSetupSizeUnknown);
            else if (PrepareSteps.SIZE_CHANGED.equals(message)) message = getString(R.string.dmAndroidSetupSizeChanged);
            else if ("Not enough free storage.".equals(message)) message = getString(R.string.dmAndroidSetupSpaceLow);
            finish(outcome == null ? PreparationJob.State.FAILED : outcome.state,
                    message, outcome == null ? null : outcome.generation);
        } catch (IOException | RuntimeException e) {
            finish(PreparationJob.State.FAILED, getString(R.string.dmAndroidSetupFailed,
                    e.getClass().getSimpleName()), null);
        } catch (InterruptedException e) {
            finish(PreparationJob.State.CANCELLED, null, null);
        }
    }

    private static PreparationJob.Opener opener(ContentResolver resolver, Uri uri) {
        return new PreparationJob.Opener() {
            @Override public InputStream open() throws IOException {
                InputStream in = resolver.openInputStream(uri);
                if (in == null) throw new FileNotFoundException("selected file is no longer available");
                return in;
            }
        };
    }

    private static PreparationJob.Opener opener(ContentResolver resolver, SafPackages.Doc doc) {
        return new PreparationJob.Opener() {
            @Override public InputStream open() throws IOException {
                InputStream in = resolver.openInputStream(doc.uri);
                if (in == null) throw new FileNotFoundException("selected file is no longer available");
                return in;
            }
            @Override public String name() { return doc.name; }
            @Override public long length() { return doc.size; }
        };
    }

    private void onState(PreparationJob.State state, String step, int percent) {
        if (state == PreparationJob.State.DONE || state == PreparationJob.State.FAILED || state == PreparationJob.State.CANCELLED) return;
        publish(new Snapshot(state, step, percent, null));
        long now = System.currentTimeMillis();
        if (!step.equals(lastStep) || percent != lastPercent && now - lastNotified > 2000) {
            lastStep = step; lastPercent = percent; lastNotified = now;
            getSystemService(NotificationManager.class).notify(NOTIFICATION, notification(stepLabel(step), percent));
        }
    }

    private void finish(PreparationJob.State state, String message, File generation) {
        String text = state == PreparationJob.State.DONE ? getString(R.string.dmAndroidSetupDone)
                : state == PreparationJob.State.CANCELLED ? getString(R.string.dmAndroidSetupCancelled)
                : getString(R.string.dmAndroidSetupFailed, message == null ? "" : message);
        synchronized (PrepareService.class) { job = null; busy = false; cancelEarly = false; }
        publish(new Snapshot(state, "", state == PreparationJob.State.DONE ? 100 : 0,
                state == PreparationJob.State.DONE || state == PreparationJob.State.CANCELLED ? null : message));
        if (wake != null && wake.isHeld()) wake.release();
        stopForeground(STOP_FOREGROUND_REMOVE);
        Notification done = baseBuilder().setContentTitle(getString(R.string.dmAndroidName)).setContentText(text)
                .setProgress(0, 0, false).setOngoing(false).setAutoCancel(true)
                .setContentIntent(PendingIntent.getActivity(this, 0, new Intent(this, SetupActivity.class),
                        PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT)).build();
        getSystemService(NotificationManager.class).notify(NOTIFICATION + 1, done);
        stopSelf();
    }

    private String stepLabel(String step) {
        switch (step) {
            case "stage": return getString(R.string.dmAndroidSetupStepStage);
            case "extract": return getString(R.string.dmAndroidSetupStepExtract);
            case "pack": return getString(R.string.dmAndroidSetupStepPack);
            case "assemble": return getString(R.string.dmAndroidSetupStepAssemble);
            case "install": return getString(R.string.dmAndroidSetupStepInstall);
            default: return getString(R.string.dmAndroidSetupWorking);
        }
    }

    private Notification.Builder baseBuilder() {
        NotificationManager manager = getSystemService(NotificationManager.class);
        manager.createNotificationChannel(new NotificationChannel(CHANNEL, getString(R.string.dmAndroidSetupChannel),
                NotificationManager.IMPORTANCE_LOW));
        return new Notification.Builder(this, CHANNEL).setSmallIcon(android.R.drawable.stat_sys_download);
    }

    private Notification notification(String text, int percent) {
        PendingIntent open = PendingIntent.getActivity(this, 0, new Intent(this, SetupActivity.class),
                PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT);
        PendingIntent cancel = PendingIntent.getService(this, 1,
                new Intent(this, PrepareService.class).setAction(ACTION_CANCEL),
                PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT);
        return baseBuilder().setContentTitle(getString(R.string.dmAndroidSetupTitle)).setContentText(text)
                .setOngoing(true).setOnlyAlertOnce(true).setProgress(100, percent, percent <= 0)
                .setContentIntent(open)
                .addAction(new Notification.Action.Builder(null, getString(R.string.dmCancel), cancel).build()).build();
    }
}
