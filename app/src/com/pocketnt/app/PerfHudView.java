package com.pocketnt.app;

import android.app.ActivityManager;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.os.BatteryManager;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.text.SpannableStringBuilder;
import android.text.Spanned;
import android.text.style.ForegroundColorSpan;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.widget.FrameLayout;
import android.widget.TextView;

import java.util.Locale;

/**
 * Lightweight, non-interactive live performance overlay showing real-time FPS,
 * frame time, desktop resolution, active Vulkan driver, RAM usage, and device temperature.
 */
final class PerfHudView extends TextView {
    private static final long INTERVAL_MS = 500L;

    private final PanelView panel;
    private final Handler handler = new Handler(Looper.getMainLooper());
    private long lastTickMs;
    private boolean running;

    private final Runnable tick = new Runnable() {
        @Override
        public void run() {
            if (!running) return;
            updateStats();
            handler.postDelayed(this, INTERVAL_MS);
        }
    };

    PerfHudView(Context ctx, PanelView panel) {
        super(ctx);
        this.panel = panel;
        setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
        setTextSize(TypedValue.COMPLEX_UNIT_SP, 10.5f);
        setTextColor(0xFFE5E7EB);
        setLineSpacing(0f, 1.1f);
        setClickable(false);
        setFocusable(false);
        setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);

        float d = ctx.getResources().getDisplayMetrics().density;
        int px = Math.round(8 * d), py = Math.round(5 * d);
        setPadding(px, py, px, py);

        GradientDrawable bg = new GradientDrawable();
        bg.setColor(0xCC0F141A);
        bg.setCornerRadius(8 * d);
        bg.setStroke(Math.max(1, Math.round(d)), 0x44FFFFFF);
        setBackground(bg);

        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.WRAP_CONTENT,
                FrameLayout.LayoutParams.WRAP_CONTENT,
                Gravity.TOP | Gravity.END);
        int m = Math.round(10 * d);
        lp.setMargins(m, m, m, m);
        setLayoutParams(lp);
        setVisibility(View.GONE);
    }

    void setActive(boolean on) {
        if (on == running) return;
        running = on;
        if (on) {
            panel.consumeFrameCount();
            lastTickMs = SystemClock.uptimeMillis();
            setVisibility(View.VISIBLE);
            bringToFront();
            updateStats();
            handler.removeCallbacks(tick);
            handler.postDelayed(tick, INTERVAL_MS);
        } else {
            handler.removeCallbacks(tick);
            setVisibility(View.GONE);
        }
    }

    @Override
    protected void onDetachedFromWindow() {
        handler.removeCallbacks(tick);
        running = false;
        super.onDetachedFromWindow();
    }

    private void updateStats() {
        long now = SystemClock.uptimeMillis();
        long dt = Math.max(1L, now - lastTickMs);
        lastTickMs = now;
        int frames = panel.consumeFrameCount();
        float fps = frames * 1000f / dt;
        float ms = frames > 0 ? (float) dt / frames : 0f;

        String res = panel.desktopWidth() + "x" + panel.desktopHeight();
        String drv = shortDriver(VulkanDrivers.activeLabel(getContext()));
        String ram = ramUsage();
        String temp = batteryTemp();

        int fpsColor = fps >= 55f ? 0xFF4ADE80 : (fps >= 30f ? 0xFFFACC15 : 0xFFF87171);
        String line1Fps = String.format(Locale.US, "%3.0f FPS", fps);
        String line1Rest = String.format(Locale.US, " %4.1fms | %s", ms, res);
        String line2 = drv + " | " + ram + (temp.isEmpty() ? "" : " | " + temp);

        SpannableStringBuilder sb = new SpannableStringBuilder();
        sb.append(line1Fps);
        sb.setSpan(new ForegroundColorSpan(fpsColor), 0, line1Fps.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
        sb.append(line1Rest).append('\n').append(line2);
        setText(sb);
    }

    private String shortDriver(String label) {
        if (label == null || label.isEmpty()) return "System";
        if (label.length() <= 18) return label;
        return label.substring(0, 17) + "…";
    }

    private String ramUsage() {
        try {
            ActivityManager am = (ActivityManager) getContext().getSystemService(Context.ACTIVITY_SERVICE);
            if (am == null) return "RAM ?";
            ActivityManager.MemoryInfo mi = new ActivityManager.MemoryInfo();
            am.getMemoryInfo(mi);
            double totalGb = mi.totalMem / (1024.0 * 1024.0 * 1024.0);
            double usedGb = (mi.totalMem - mi.availMem) / (1024.0 * 1024.0 * 1024.0);
            return String.format(Locale.US, "RAM %.1f/%.1fG", usedGb, totalGb);
        } catch (Exception e) {
            return "RAM ?";
        }
    }

    private String batteryTemp() {
        try {
            Intent i = getContext().registerReceiver(null, new IntentFilter(Intent.ACTION_BATTERY_CHANGED));
            if (i == null) return "";
            int tenths = i.getIntExtra(BatteryManager.EXTRA_TEMPERATURE, -1);
            if (tenths <= 0) return "";
            return String.format(Locale.US, "%.0f°C", tenths / 10.0f);
        } catch (Exception e) {
            return "";
        }
    }
}
