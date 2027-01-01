package com.pocketnt.app;

import android.app.AlertDialog;
import android.content.Context;
import android.content.SharedPreferences;
import android.graphics.Color;
import android.graphics.drawable.GradientDrawable;
import android.text.InputType;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.ViewGroup;
import android.widget.ArrayAdapter;
import android.widget.CheckBox;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.Spinner;
import android.widget.TextView;
import android.widget.Toast;

import org.json.JSONArray;
import org.json.JSONObject;

import java.io.File;
import java.io.FileOutputStream;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;

/**
 * Per-game configuration profiles (resolution, Vulkan driver, virtual gamepad mode,
 * live Performance HUD, and safe environment variables).
 */
final class GameProfiles {
    private static final String PREF = "game_profiles";
    private static final String KEY_LIST = "profiles_json";

    static final class Profile {
        String name;
        int resMode;      // 0 = Native, 1 = 720p (1280x720), 2 = 540p (960x540)
        String driverId;  // "" = keep current, "system", or installed driver id
        int gamepadMode;  // 0 = Off, 1 = Xbox (XInput), 2 = PC (WASD+Mouse)
        boolean hudOn;
        String envExtra;

        JSONObject toJson() {
            JSONObject o = new JSONObject();
            try {
                o.put("name", name);
                o.put("resMode", resMode);
                o.put("driverId", driverId == null ? "" : driverId);
                o.put("gamepadMode", gamepadMode);
                o.put("hudOn", hudOn);
                o.put("envExtra", envExtra == null ? "" : envExtra);
            } catch (Exception ignored) {}
            return o;
        }

        static Profile fromJson(JSONObject o) {
            Profile p = new Profile();
            p.name = o.optString("name", "Profile");
            p.resMode = o.optInt("resMode", 1);
            p.driverId = o.optString("driverId", "");
            p.gamepadMode = o.optInt("gamepadMode", 0);
            p.hudOn = o.optBoolean("hudOn", true);
            p.envExtra = o.optString("envExtra", "");
            return p;
        }
    }

    private static List<Profile> defaults() {
        List<Profile> list = new ArrayList<>();
        list.add(make("Counter-Strike 2 (540p Max FPS)", 2, "", 2, true, "PANVK_KBASE_IMPORT_SYNC=0"));
        list.add(make("Euro Truck Simulator 2 (720p)", 1, "", 1, true, "PANVK_KBASE_IMPORT_SYNC=0"));
        list.add(make("SuperTuxKart (720p Balanced)", 1, "", 1, true, ""));
        list.add(make("Amarillo's Butt Slapper (720p 120Hz)", 1, "", 0, true, "PANVK_KBASE_IMPORT_SYNC=0"));
        return list;
    }

    private static Profile make(String name, int res, String drv, int gp, boolean hud, String env) {
        Profile p = new Profile();
        p.name = name;
        p.resMode = res;
        p.driverId = drv;
        p.gamepadMode = gp;
        p.hudOn = hud;
        p.envExtra = env;
        return p;
    }

    private static List<Profile> load(Context ctx) {
        SharedPreferences sp = ctx.getSharedPreferences(PREF, Context.MODE_PRIVATE);
        String raw = sp.getString(KEY_LIST, null);
        if (raw == null) {
            List<Profile> def = defaults();
            save(ctx, def);
            return def;
        }
        List<Profile> list = new ArrayList<>();
        try {
            JSONArray arr = new JSONArray(raw);
            for (int i = 0; i < arr.length(); i++) list.add(Profile.fromJson(arr.getJSONObject(i)));
        } catch (Exception e) {
            return defaults();
        }
        return list;
    }

    private static void save(Context ctx, List<Profile> list) {
        JSONArray arr = new JSONArray();
        for (Profile p : list) arr.put(p.toJson());
        ctx.getSharedPreferences(PREF, Context.MODE_PRIVATE).edit().putString(KEY_LIST, arr.toString()).apply();
    }

    private static String resLabel(int m) {
        return m == 2 ? "540p" : (m == 1 ? "720p" : "Native");
    }

    private static String gpLabel(int m) {
        return m == 2 ? "PC WASD" : (m == 1 ? "Xbox" : "Pad Off");
    }

    static void show(MainActivity act) {
        List<Profile> list = load(act);
        AlertDialog.Builder b = new AlertDialog.Builder(act);
        Context dc = b.getContext();
        float d = dc.getResources().getDisplayMetrics().density;

        ScrollView scroll = new ScrollView(dc);
        LinearLayout root = new LinearLayout(dc);
        root.setOrientation(LinearLayout.VERTICAL);
        int pad = Math.round(16 * d);
        root.setPadding(pad, Math.round(10 * d), pad, Math.round(6 * d));
        scroll.addView(root);

        AlertDialog[] holder = {null};
        for (int i = 0; i < list.size(); i++) {
            final int idx = i;
            final Profile p = list.get(i);
            LinearLayout row = new LinearLayout(dc);
            row.setOrientation(LinearLayout.HORIZONTAL);
            row.setGravity(Gravity.CENTER_VERTICAL);
            GradientDrawable bg = new GradientDrawable();
            bg.setColor(0x18888888);
            bg.setCornerRadius(10 * d);
            row.setBackground(bg);
            row.setPadding(Math.round(12 * d), Math.round(10 * d), Math.round(8 * d), Math.round(10 * d));

            LinearLayout info = new LinearLayout(dc);
            info.setOrientation(LinearLayout.VERTICAL);
            TextView title = new TextView(dc);
            title.setText(p.name);
            title.setTextSize(TypedValue.COMPLEX_UNIT_SP, 14);
            info.addView(title);

            TextView sub = new TextView(dc);
            String summary = resLabel(p.resMode) + " · " + gpLabel(p.gamepadMode)
                    + (p.hudOn ? " · HUD" : "")
                    + (p.driverId != null && !p.driverId.isEmpty() ? " · " + p.driverId : "");
            sub.setText(summary);
            sub.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11.5f);
            sub.setAlpha(0.75f);
            info.addView(sub);

            info.setOnClickListener(v -> {
                apply(act, p);
                if (holder[0] != null) holder[0].dismiss();
            });
            row.addView(info, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));

            TextView del = new TextView(dc);
            del.setText("✕");
            del.setTextSize(TypedValue.COMPLEX_UNIT_SP, 14);
            del.setPadding(Math.round(10 * d), Math.round(6 * d), Math.round(10 * d), Math.round(6 * d));
            del.setOnClickListener(v -> {
                list.remove(idx);
                save(act, list);
                if (holder[0] != null) holder[0].dismiss();
                show(act);
            });
            row.addView(del);

            LinearLayout.LayoutParams rlp = new LinearLayout.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
            rlp.bottomMargin = Math.round(8 * d);
            root.addView(row, rlp);
        }

        b.setTitle(R.string.game_profiles)
                .setView(scroll)
                .setPositiveButton(R.string.game_profile_new, (dlg, w) -> showCreate(act))
                .setNegativeButton(R.string.cancel, null);
        holder[0] = b.show();
    }

    private static void showCreate(MainActivity act) {
        AlertDialog.Builder b = new AlertDialog.Builder(act);
        Context dc = b.getContext();
        float d = dc.getResources().getDisplayMetrics().density;

        ScrollView scroll = new ScrollView(dc);
        LinearLayout root = new LinearLayout(dc);
        root.setOrientation(LinearLayout.VERTICAL);
        int pad = Math.round(18 * d);
        root.setPadding(pad, Math.round(10 * d), pad, Math.round(8 * d));
        scroll.addView(root);

        EditText nameEt = new EditText(dc);
        nameEt.setHint("Game name (e.g. GTA V)");
        root.addView(nameEt);

        Spinner resSp = new Spinner(dc);
        resSp.setAdapter(new ArrayAdapter<>(dc, android.R.layout.simple_spinner_dropdown_item,
                new String[]{"Native Resolution", "720p Balanced (1280x720)", "540p Max FPS (960x540)"}));
        resSp.setSelection(1);
        root.addView(resSp);

        List<VulkanDrivers.Entry> drivers = VulkanDrivers.list(act);
        List<String> drvIds = new ArrayList<>();
        List<String> drvNames = new ArrayList<>();
        drvIds.add("");
        drvNames.add("Keep Current Vulkan Driver");
        drvIds.add("system");
        drvNames.add("System Vulkan Driver");
        for (VulkanDrivers.Entry e : drivers) {
            drvIds.add(e.id);
            drvNames.add(e.name);
        }
        Spinner drvSp = new Spinner(dc);
        drvSp.setAdapter(new ArrayAdapter<>(dc, android.R.layout.simple_spinner_dropdown_item, drvNames));
        root.addView(drvSp);

        Spinner gpSp = new Spinner(dc);
        gpSp.setAdapter(new ArrayAdapter<>(dc, android.R.layout.simple_spinner_dropdown_item,
                new String[]{"Gamepad: Off", "Gamepad: Xbox (XInput)", "Gamepad: PC (WASD+Mouse)"}));
        root.addView(gpSp);

        CheckBox hudCb = new CheckBox(dc);
        hudCb.setText(R.string.perf_hud);
        hudCb.setChecked(true);
        root.addView(hudCb);

        EditText envEt = new EditText(dc);
        envEt.setHint("Extra env (optional, e.g. PANVK_KBASE_IMPORT_SYNC=0)");
        envEt.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        root.addView(envEt);

        b.setTitle(R.string.game_profile_new)
                .setView(scroll)
                .setPositiveButton(R.string.display_apply, (dlg, w) -> {
                    String nm = nameEt.getText().toString().trim();
                    if (nm.isEmpty()) nm = "Custom Profile";
                    Profile p = make(
                            nm,
                            resSp.getSelectedItemPosition(),
                            drvIds.get(drvSp.getSelectedItemPosition()),
                            gpSp.getSelectedItemPosition(),
                            hudCb.isChecked(),
                            envEt.getText().toString().trim());
                    List<Profile> list = load(act);
                    list.add(0, p);
                    save(act, list);
                    apply(act, p);
                })
                .setNegativeButton(R.string.cancel, null)
                .show();
    }

    private static void apply(MainActivity act, Profile p) {
        act.applyProfileResolution(p.resMode);
        if (p.driverId != null && !p.driverId.isEmpty()) {
            VulkanDrivers.selectId(act, p.driverId);
            act.matchDriver();
        }
        act.applyProfileGamepad(p.gamepadMode);
        act.setPerfHud(p.hudOn);
        writeSafeEnv(act, p.envExtra);
        Toast.makeText(act, act.getString(R.string.game_profile_applied, p.name), Toast.LENGTH_SHORT).show();
    }

    /** Writes optional extra env vars while blocking unsafe Mali-G57 dma-buf import overrides. */
    private static void writeSafeEnv(Context ctx, String envExtra) {
        File envFile = new File(ctx.getFilesDir(), "environment");
        if (envExtra == null || envExtra.trim().isEmpty()) return;
        StringBuilder safe = new StringBuilder();
        for (String line : envExtra.split("[\r\n;]+")) {
            String t = line.trim();
            if (t.isEmpty() || !t.contains("=")) continue;
            if (t.equalsIgnoreCase("POCKETNT_GPU_MEMORY=imported")) continue; // prevents mt6789 mali_kbase panic
            safe.append(t).append('\n');
        }
        if (safe.length() == 0) return;
        try (FileOutputStream out = new FileOutputStream(envFile)) {
            out.write(safe.toString().getBytes(StandardCharsets.UTF_8));
        } catch (Exception ignored) {}
    }
}
