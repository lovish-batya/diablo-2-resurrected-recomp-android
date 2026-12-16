package com.lovish.d2rmobile;

import android.content.Context;
import android.content.res.ColorStateList;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.LayerDrawable;
import android.graphics.drawable.StateListDrawable;
import android.view.View;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.ProgressBar;
import android.widget.TextView;

/**
 * Look of the setup screen, kept in line with the game's own menus: gold small-caps headings, dark stone panels with
 * a bronze frame, stone-grey buttons. Drawn in code so the APK carries no game art.
 */
final class SetupTheme {
    static final int GOLD = Color.rgb(0xD2, 0xB2, 0x6C), BODY = Color.rgb(0xDD, 0xD3, 0xBA), DIM = Color.rgb(0xC1, 0xB8, 0xA2),
            BRONZE = Color.rgb(0x7E, 0x65, 0x35), BRONZE_LIGHT = Color.rgb(0xB8, 0x95, 0x4A), ALERT = Color.rgb(0xD9, 0x6A, 0x56);

    private SetupTheme() {}

    static int dp(Context context, float value) { return Math.round(value * context.getResources().getDisplayMetrics().density); }

    private static GradientDrawable box(Context context, int top, int bottom, int stroke, int strokeColor, float radius) {
        GradientDrawable g = new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM, new int[] {top, bottom});
        g.setStroke(dp(context, stroke), strokeColor);
        g.setCornerRadius(dp(context, radius));
        return g;
    }

    /** The dark translucent panel that holds the content over the background picture. */
    static LayerDrawable panel(Context context) {
        GradientDrawable outer = box(context, 0xFF3B3020, 0xFF16120E, 2, BRONZE, 2);
        GradientDrawable inner = box(context, 0xF21A1917, 0xF20B0A09, 1, 0xFF55452C, 0);
        LayerDrawable layers = new LayerDrawable(new GradientDrawable[] {outer, inner});
        int inset = dp(context, 5);
        layers.setLayerInset(1, inset, inset, inset, inset);
        return layers;
    }

    static GradientDrawable section(Context context) {
        return box(context, 0xAA24211C, 0xCC100F0D, 1, 0xFF55452C, 1);
    }

    static void heading(Context context, TextView view, float size) {
        view.setTextSize(size);
        view.setTextColor(GOLD);
        view.setAllCaps(true);
        view.setLetterSpacing(0.12f);
        view.setTypeface(Typeface.SERIF, Typeface.BOLD);
        view.setShadowLayer(dp(context, 2), 0, dp(context, 1), Color.BLACK);
    }

    static void body(TextView view) {
        view.setTextColor(BODY);
        view.setTypeface(Typeface.SERIF);
        view.setLineSpacing(0, 1.12f);
    }

    static void dim(TextView view) {
        view.setTextColor(DIM);
        view.setTypeface(Typeface.SERIF);
    }

    static void stoneButton(Context context, Button button) {
        StateListDrawable states = new StateListDrawable();
        states.addState(new int[] {-android.R.attr.state_enabled}, box(context, 0xFF2B2B2D, 0xFF202022, 2, 0xFF4A4030, 2));
        states.addState(new int[] {android.R.attr.state_pressed}, box(context, 0xFF6C6C72, 0xFF48484D, 2, BRONZE_LIGHT, 2));
        states.addState(new int[] {android.R.attr.state_focused}, box(context, 0xFF6C6250, 0xFF494032, 3, GOLD, 2));
        states.addState(new int[0], box(context, 0xFF58585D, 0xFF38383C, 2, BRONZE, 2));
        button.setBackground(states);
        button.setTextColor(new ColorStateList(new int[][] {{-android.R.attr.state_enabled}, {}}, new int[] {0xFF6E6858, GOLD}));
        button.setTypeface(Typeface.SERIF, Typeface.BOLD);
        button.setLetterSpacing(0.06f);
        button.setStateListAnimator(null);
        button.setMinHeight(dp(context, 48));
        button.setPadding(dp(context, 16), dp(context, 8), dp(context, 16), dp(context, 8));
    }

    static void checkBox(CheckBox box) {
        Context context = box.getContext();
        box.setButtonTintList(ColorStateList.valueOf(GOLD));
        body(box);
        StateListDrawable states = new StateListDrawable();
        states.addState(new int[] {android.R.attr.state_pressed},
                box(context, 0xFF514632, 0xFF292219, 2, BRONZE_LIGHT, 1));
        states.addState(new int[] {android.R.attr.state_focused},
                box(context, 0xFF514632, 0xFF292219, 2, GOLD, 1));
        states.addState(new int[0], box(context, 0x66221F1A, 0x66110F0D, 1, 0xFF55452C, 1));
        box.setBackground(states);
        box.setMinHeight(dp(context, 48));
        box.setPadding(dp(context, 10), dp(context, 6), dp(context, 10), dp(context, 6));
    }

    static void progressBar(ProgressBar bar) {
        ColorStateList gold = ColorStateList.valueOf(GOLD);
        bar.setProgressTintList(gold);
        bar.setIndeterminateTintList(gold);
        bar.setProgressBackgroundTintList(ColorStateList.valueOf(0xFF3A3A3E));
    }

    /** A one-pixel gold rule that fades out at both ends, under the headings. */
    static View rule(Context context) {
        View v = new View(context);
        GradientDrawable g = new GradientDrawable(GradientDrawable.Orientation.LEFT_RIGHT,
                new int[] {Color.TRANSPARENT, BRONZE_LIGHT, GOLD, BRONZE_LIGHT, Color.TRANSPARENT});
        v.setBackground(g);
        return v;
    }
}
