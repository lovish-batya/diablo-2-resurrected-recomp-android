package com.lovish.d2rmobile;

import android.Manifest;
import android.app.Activity;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.text.format.Formatter;
import android.view.Gravity;
import android.view.View;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.TextView;
import java.io.File;
import java.io.IOException;
import java.util.ArrayList;
import java.util.List;

/**
 * First-run setup: pick the keys file and the folder with the game packages, then prepare the game on this device.
 * The work itself runs in {@link PrepareService}; this screen only collects the inputs and shows progress.
 */
public final class SetupActivity extends Activity {
    private static final int REQUEST_KEYS = 1, REQUEST_FOLDER = 2, REQUEST_NOTIFICATIONS = 3;

    private Uri keys;
    private String keysName;
    private String folderName;
    private final List<SafPackages.Doc> packages = new ArrayList<>();
    private final List<CheckBox> boxes = new ArrayList<>();

    private TextView intro, keysStatus, folderStatus, packagesTitle, space, status, message;
    private LinearLayout packageList, packageSection, inputs, running;
    private Button start, cancel, action;
    private ProgressBar progress;

    private TextView text(int size, int top) {
        TextView t = new TextView(this);
        t.setTextSize(size);
        t.setPadding(0, SetupTheme.dp(this, top / 2f), 0, 0);
        SetupTheme.body(t);
        return t;
    }

    private Button button(int label) {
        Button b = new Button(this);
        b.setText(label);
        b.setAllCaps(false);
        SetupTheme.stoneButton(this, b);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        lp.topMargin = SetupTheme.dp(this, 10);
        b.setLayoutParams(lp);
        return b;
    }

    private LinearLayout section() {
        LinearLayout section = new LinearLayout(this);
        section.setOrientation(LinearLayout.VERTICAL);
        section.setBackground(SetupTheme.section(this));
        int padding = SetupTheme.dp(this, 12);
        section.setPadding(padding, padding, padding, padding);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        lp.topMargin = SetupTheme.dp(this, 12);
        section.setLayoutParams(lp);
        return section;
    }

    /** Limit panel width using its actual parent, including split-screen and window resizing. */
    private final class SetupPanel extends LinearLayout {
        SetupPanel() { super(SetupActivity.this); }

        @Override protected void onMeasure(int widthMeasureSpec, int heightMeasureSpec) {
            int width = Math.min(MeasureSpec.getSize(widthMeasureSpec), SetupTheme.dp(SetupActivity.this, 560));
            super.onMeasure(MeasureSpec.makeMeasureSpec(width, MeasureSpec.getMode(widthMeasureSpec)), heightMeasureSpec);
        }
    }

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        LinearLayout page = new SetupPanel();
        page.setOrientation(LinearLayout.VERTICAL);
        int pad = SetupTheme.dp(this, 24);
        page.setBackground(SetupTheme.panel(this));
        page.setPadding(pad, pad, pad, pad);
        TextView title = text(24, 0);
        SetupTheme.heading(this, title, 24);
        title.setAccessibilityHeading(true);
        title.setGravity(Gravity.CENTER_HORIZONTAL);
        title.setText(R.string.dmAndroidSetupTitle);
        View rule = SetupTheme.rule(this);
        LinearLayout.LayoutParams ruleParams = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, SetupTheme.dp(this, 1.5f));
        ruleParams.topMargin = SetupTheme.dp(this, 8);
        rule.setLayoutParams(ruleParams);
        intro = text(16, 24);
        intro.setText(R.string.dmAndroidSetupIntro);
        page.addView(title);
        page.addView(rule);
        page.addView(intro);

        inputs = new LinearLayout(this);
        inputs.setOrientation(LinearLayout.VERTICAL);
        LinearLayout selection = section();
        Button pickKeys = button(R.string.dmAndroidSetupKeys);
        pickKeys.setOnClickListener(v -> pick(REQUEST_KEYS));
        keysStatus = text(14, 4);
        SetupTheme.dim(keysStatus);
        Button pickFolder = button(R.string.dmAndroidSetupFolder);
        pickFolder.setOnClickListener(v -> pick(REQUEST_FOLDER));
        folderStatus = text(14, 4);
        SetupTheme.dim(folderStatus);
        packagesTitle = text(16, 16);
        SetupTheme.heading(this, packagesTitle, 14);
        packageList = new LinearLayout(this);
        packageList.setOrientation(LinearLayout.VERTICAL);
        packageSection = section();
        packageSection.addView(packagesTitle);
        packageSection.addView(packageList);
        space = text(14, 16);
        SetupTheme.dim(space);
        start = button(R.string.dmAndroidSetupStart);
        start.setOnClickListener(v -> begin());
        for (View v : new View[] {pickKeys, keysStatus, pickFolder, folderStatus}) selection.addView(v);
        for (View v : new View[] {selection, packageSection, space, start}) inputs.addView(v);
        page.addView(inputs);

        running = section();
        status = text(18, 32);
        SetupTheme.heading(this, status, 18);
        status.setAccessibilityHeading(true);
        progress = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        progress.setMax(100);
        SetupTheme.progressBar(progress);
        TextView working = text(14, 16);
        SetupTheme.dim(working);
        working.setText(R.string.dmAndroidSetupWorking);
        cancel = button(R.string.dmCancel);
        cancel.setOnClickListener(v -> startService(new Intent(this, PrepareService.class).setAction(PrepareService.ACTION_CANCEL)));
        for (View v : new View[] {status, progress, working, cancel}) running.addView(v);
        page.addView(running);

        message = text(16, 24);
        message.setAccessibilityLiveRegion(View.ACCESSIBILITY_LIVE_REGION_POLITE);
        action = button(R.string.dmAndroidSetupPlay);
        action.setVisibility(View.GONE);
        page.addView(message);
        page.addView(action);
        // Background picture and a dim layer under a scrolling, centred panel (at most 560 dp wide).
        FrameLayout root = new FrameLayout(this);
        ImageView background = new ImageView(this);
        background.setImageResource(R.drawable.setup_background);
        background.setScaleType(ImageView.ScaleType.CENTER_CROP);
        root.addView(background, new FrameLayout.LayoutParams(FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT));
        View dim = new View(this);
        dim.setBackgroundColor(0x55000000);
        root.addView(dim, new FrameLayout.LayoutParams(FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT));
        LinearLayout centre = new LinearLayout(this);
        centre.setGravity(Gravity.CENTER);
        int margin = SetupTheme.dp(this, 16);
        LinearLayout.LayoutParams panelParams = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        panelParams.setMargins(margin, margin, margin, margin);
        centre.addView(page, panelParams);
        ScrollView scroll = new ScrollView(this);
        scroll.setFillViewport(true);
        scroll.addView(centre, new ScrollView.LayoutParams(ScrollView.LayoutParams.MATCH_PARENT, ScrollView.LayoutParams.WRAP_CONTENT));
        root.addView(scroll, new FrameLayout.LayoutParams(FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT));
        setContentView(root);
        refresh();
        new Thread(() -> PrepareService.recoverIfIdle(this), "dm-recover").start();
        debugStart(getIntent());
    }

    @Override protected void onResume() {
        super.onResume();
        PrepareService.observe(this::show);
        show(PrepareService.snapshot());
    }

    @Override protected void onPause() {
        super.onPause();
        PrepareService.observe(null);
    }

    private void pick(int request) {
        Intent intent = request == REQUEST_KEYS
                ? new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*")
                : new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
        intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION);
        startActivityForResult(intent, request);
    }

    @Override protected void onActivityResult(int request, int result, Intent data) {
        if (result != RESULT_OK || data == null || data.getData() == null) return;
        Uri uri = data.getData();
        try {
            getContentResolver().takePersistableUriPermission(uri, Intent.FLAG_GRANT_READ_URI_PERMISSION);
        } catch (SecurityException ignored) {
            // the grant for this run is enough; only a persisted one would survive a restart
        }
        if (request == REQUEST_KEYS) {
            try { keysName = SafPackages.describe(getContentResolver(), uri).name; } catch (IOException e) { keysName = uri.getLastPathSegment(); }
            keys = uri;
            refresh();
        } else if (request == REQUEST_FOLDER) {
            folderName = uri.getLastPathSegment();
            new Thread(() -> {
                List<SafPackages.Doc> found;
                try { found = SafPackages.find(getContentResolver(), uri); } catch (IOException | RuntimeException e) { found = new ArrayList<>(); }
                List<SafPackages.Doc> result2 = found;
                runOnUiThread(() -> { setPackages(result2); refresh(); });
            }, "dm-list-packages").start();
        }
    }

    private void setPackages(List<SafPackages.Doc> found) {
        packages.clear();
        packages.addAll(found);
        boxes.clear();
        packageList.removeAllViews();
        boolean any = false;
        for (SafPackages.Doc doc : found) any |= doc.looksLikeTheGame();
        for (SafPackages.Doc doc : found) {
            CheckBox box = new CheckBox(this);
            SetupTheme.checkBox(box);
            box.setText(doc.name + (doc.size >= 0 ? "  (" + Formatter.formatFileSize(this, doc.size) + ")" : ""));
            box.setChecked(any ? doc.looksLikeTheGame() : false);
            box.setOnCheckedChangeListener((b, checked) -> refresh());
            boxes.add(box);
            packageList.addView(box);
        }
    }

    private long selectedBytes() {
        long total = 0;
        for (int i = 0; i < boxes.size(); i++) if (boxes.get(i).isChecked())
            total = PrepareSteps.addPackageBytes(total, packages.get(i).size);
        return total;
    }

    private int selectedCount() {
        int count = 0;
        for (CheckBox box : boxes) if (box.isChecked()) count++;
        return count;
    }

    private void refresh() {
        keysStatus.setText(keys == null ? "" : getString(R.string.dmAndroidSetupKeysSet, keysName));
        folderStatus.setText(folderName == null ? "" : getString(R.string.dmAndroidSetupFolderSet, folderName));
        keysStatus.setVisibility(keys == null ? View.GONE : View.VISIBLE);
        folderStatus.setVisibility(folderName == null ? View.GONE : View.VISIBLE);
        packageSection.setVisibility(folderName == null ? View.GONE : View.VISIBLE);
        packagesTitle.setVisibility(folderName == null ? View.GONE : View.VISIBLE);
        packagesTitle.setText(packages.isEmpty() ? getString(R.string.dmAndroidSetupNoPackages) : getString(R.string.dmAndroidSetupPackages, packages.size()));
        long selected = selectedBytes();
        long needed = PreparationJob.requiredFreeSpace(PrepareSteps.requiredBytes(selected));
        long free = PrepareService.root(this).getParentFile().getUsableSpace();
        boolean roomy = selected >= 0 && needed != Long.MAX_VALUE && free >= needed;
        space.setVisibility(selectedCount() == 0 ? View.GONE : View.VISIBLE);
        space.setText(selected < 0 ? getString(R.string.dmAndroidSetupSizeUnknown)
                : needed == Long.MAX_VALUE ? getString(R.string.dmAndroidSetupSpaceLow)
                : getString(R.string.dmAndroidSetupSpace, Formatter.formatFileSize(this, needed), Formatter.formatFileSize(this, free)));
        start.setEnabled(keys != null && selectedCount() > 0 && roomy);
    }

    private void begin() {
        if (Build.VERSION.SDK_INT >= 33 && checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED) {
            // The job runs either way; without the permission the system just hides its notification.
            requestPermissions(new String[] {Manifest.permission.POST_NOTIFICATIONS}, REQUEST_NOTIFICATIONS);
        }
        List<String> chosen = new ArrayList<>();
        for (int i = 0; i < boxes.size(); i++) if (boxes.get(i).isChecked()) chosen.add(packages.get(i).uri.toString());
        launch(keys.toString(), chosen.toArray(new String[0]));
    }

    private void launch(String keysUri, String[] packageUris) {
        message.setText("");
        Intent intent = new Intent(this, PrepareService.class).setAction(PrepareService.ACTION_START)
                .putExtra(PrepareService.EXTRA_KEYS, keysUri).putExtra(PrepareService.EXTRA_PACKAGES, packageUris);
        startForegroundService(intent);
        show(new PrepareService.Snapshot(PreparationJob.State.STAGING, "stage", 0, null));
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

    private void show(PrepareService.Snapshot snapshot) {
        boolean busy = snapshot != null && snapshot.running();
        inputs.setVisibility(busy ? View.GONE : View.VISIBLE);
        running.setVisibility(busy ? View.VISIBLE : View.GONE);
        intro.setVisibility(busy ? View.GONE : View.VISIBLE);
        action.setVisibility(View.GONE);
        if (busy) {
            status.setText(stepLabel(snapshot.step));
            progress.setIndeterminate(snapshot.percent <= 0);
            progress.setProgress(snapshot.percent);
            return;
        }
        message.setTextColor(SetupTheme.BODY);
        if (snapshot == null) { message.setText(""); return; }
        switch (snapshot.state) {
            case DONE:
                inputs.setVisibility(View.GONE);
                intro.setVisibility(View.GONE);
                message.setTextColor(SetupTheme.GOLD);
                message.setText(R.string.dmAndroidSetupDone);
                action.setText(R.string.dmAndroidSetupPlay);
                action.setOnClickListener(v -> {
                    startActivity(new Intent(this, DmActivity.class).addFlags(Intent.FLAG_ACTIVITY_CLEAR_TOP));
                    finish();
                });
                action.setVisibility(View.VISIBLE);
                break;
            case CANCELLED:
                message.setText(R.string.dmAndroidSetupCancelled);
                break;
            default:
                message.setTextColor(SetupTheme.ALERT);
                message.setText(snapshot.message == null ? "" : getString(R.string.dmAndroidSetupFailed, snapshot.message));
                action.setText(R.string.dmAndroidSetupRetry);
                action.setOnClickListener(v -> { message.setText(""); action.setVisibility(View.GONE); });
                action.setVisibility(View.VISIBLE);
        }
    }

    /** Debug builds only: start straight from files given as intent extras, so device tests need no document picker. */
    private void debugStart(Intent intent) {
        if (!BuildConfig.DEBUG || !intent.getBooleanExtra("debugStart", false)) return;
        String keysPath = intent.getStringExtra("debugKeys");
        String[] paths = intent.getStringArrayExtra("debugPackages");
        if (keysPath == null || paths == null) return;
        String[] uris = new String[paths.length];
        for (int i = 0; i < paths.length; i++) uris[i] = Uri.fromFile(new File(paths[i])).toString();
        launch(Uri.fromFile(new File(keysPath)).toString(), uris);
    }
}
