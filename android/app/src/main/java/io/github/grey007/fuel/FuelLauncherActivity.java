package io.github.grey007.fuel;

import android.app.Activity;
import android.app.ActivityManager;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageInfo;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.hardware.input.InputManager;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.util.DisplayMetrics;
import android.view.Display;
import android.view.Gravity;
import android.view.InputDevice;
import android.view.View;
import android.view.ViewGroup;
import android.widget.ArrayAdapter;
import android.widget.Button;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.SeekBar;
import android.widget.Spinner;
import android.widget.Switch;
import android.widget.TextView;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.InputStreamReader;
import java.nio.charset.StandardCharsets;
import java.util.HashMap;
import java.util.Locale;
import java.util.Map;

public class FuelLauncherActivity extends Activity implements InputManager.InputDeviceListener {
    private static final int REQ_OPEN_FUEL_TREE = 4101;

    private InputManager inputManager;
    private TextView versionPillView;
    private TextView deviceInfoView;
    private TextView ramTierView;
    private TextView controllerStatusView;
    private TextView assetStatusView;
    private TextView deadzoneLabelView;

    private Spinner backendSpinner;
    private Spinner resScaleSpinner;
    private Spinner targetHzSpinner;
    private Spinner physicsHzSpinner;
    private Spinner overlayModeSpinner;
    private SeekBar deadzoneSeek;
    private Switch audioSwitch;
    private Switch vsyncSwitch;
    private Switch fpsSwitch;
    private Switch ramSwitch;
    private Switch cpuSwitch;

    private final String[] backendVals = {"auto", "vulkan", "gles", "headless"};
    private final String[] resScaleVals = {"0.00", "0.50", "0.75", "1.00"};
    private final String[] targetHzVals = {"0", "60", "90", "120", "144"};
    private final String[] physicsHzVals = {"60", "120"};
    private final String[] overlayVals = {"auto", "show", "hide"};

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        inputManager = (InputManager) getSystemService(Context.INPUT_SERVICE);
        buildUi();
        loadSavedConfigIntoUi();
        refreshStatuses();
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (inputManager != null) {
            inputManager.registerInputDeviceListener(this, null);
        }
        refreshStatuses();
    }

    @Override
    protected void onPause() {
        if (inputManager != null) {
            inputManager.unregisterInputDeviceListener(this);
        }
        super.onPause();
    }

    @Override
    public void onInputDeviceAdded(int deviceId) {
        refreshControllerBanner();
    }

    @Override
    public void onInputDeviceRemoved(int deviceId) {
        refreshControllerBanner();
    }

    @Override
    public void onInputDeviceChanged(int deviceId) {
        refreshControllerBanner();
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode != REQ_OPEN_FUEL_TREE || resultCode != RESULT_OK || data == null) {
            return;
        }
        Uri uri = data.getData();
        if (uri == null) {
            return;
        }
        int takeFlags = data.getFlags() & Intent.FLAG_GRANT_READ_URI_PERMISSION;
        if (takeFlags != 0) {
            try {
                getContentResolver().takePersistableUriPermission(uri, Intent.FLAG_GRANT_READ_URI_PERMISSION);
            } catch (SecurityException ignored) {
                // Transient permission remains valid for current session.
            }
        }
        saveTextFile("fuel_asset_root.txt", uri.toString() + "\n");
        refreshAssetBanner(uri.toString());
    }

    private void buildUi() {
        DisplayMetrics dm = getResources().getDisplayMetrics();
        float widthDp = dm.widthPixels / Math.max(dm.density, 1f);
        boolean twoColumn = widthDp >= 640f;

        LinearLayout outerRoot = new LinearLayout(this);
        outerRoot.setOrientation(LinearLayout.VERTICAL);
        outerRoot.setBackgroundColor(Color.parseColor("#0B0F17"));
        int splashResId = getResources().getIdentifier("fuel_splash_bg", "drawable", getPackageName());
        if (splashResId != 0) {
            outerRoot.setBackgroundResource(splashResId);
        }

        LinearLayout bodyHost = new LinearLayout(this);
        bodyHost.setOrientation(twoColumn ? LinearLayout.HORIZONTAL : LinearLayout.VERTICAL);
        bodyHost.setLayoutParams(new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT,
                LinearLayout.LayoutParams.MATCH_PARENT));

        LinearLayout leftPane = new LinearLayout(this);
        leftPane.setOrientation(LinearLayout.VERTICAL);
        int pad = dp(16);
        leftPane.setPadding(pad, pad, twoColumn ? dp(10) : pad, pad);

        /* Hero Title Card with App Emblem & Banner */
        LinearLayout heroCard = makeCard("#E6131A24", "#E86A17");
        int bannerResId = getResources().getIdentifier("fuel_hero_banner", "drawable", getPackageName());
        if (bannerResId != 0) {
            ImageView bannerImg = new ImageView(this);
            bannerImg.setImageResource(bannerResId);
            bannerImg.setScaleType(ImageView.ScaleType.CENTER_CROP);
            LinearLayout.LayoutParams bannerLp = new LinearLayout.LayoutParams(
                    LinearLayout.LayoutParams.MATCH_PARENT, dp(88));
            bannerLp.bottomMargin = dp(10);
            bannerImg.setLayoutParams(bannerLp);
            heroCard.addView(bannerImg);
        }

        LinearLayout titleRow = new LinearLayout(this);
        titleRow.setOrientation(LinearLayout.HORIZONTAL);
        titleRow.setGravity(Gravity.CENTER_VERTICAL);

        int emblemResId = getResources().getIdentifier("fuel_emblem_badge", "drawable", getPackageName());
        if (emblemResId != 0) {
            ImageView emblemImg = new ImageView(this);
            emblemImg.setImageResource(emblemResId);
            emblemImg.setScaleType(ImageView.ScaleType.FIT_CENTER);
            LinearLayout.LayoutParams embLp = new LinearLayout.LayoutParams(dp(44), dp(44));
            embLp.rightMargin = dp(10);
            emblemImg.setLayoutParams(embLp);
            titleRow.addView(emblemImg);
        }

        TextView title = new TextView(this);
        title.setText("FUEL // PORTABLE");
        title.setTextColor(Color.parseColor("#F8FAFC"));
        title.setTextSize(22f);
        title.setTypeface(Typeface.DEFAULT_BOLD);
        LinearLayout.LayoutParams titleLp = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
        title.setLayoutParams(titleLp);
        titleRow.addView(title);

        versionPillView = makePill("beta", "#332214", "#F59E0B");
        titleRow.addView(versionPillView);
        heroCard.addView(titleRow);

        TextView subtitle = new TextView(this);
        subtitle.setText("Vulkan Android ARM64 Clean-Room Runtime");
        subtitle.setTextColor(Color.parseColor("#94A3B8"));
        subtitle.setTextSize(12f);
        subtitle.setPadding(0, dp(4), 0, 0);
        heroCard.addView(subtitle);
        leftPane.addView(heroCard);

        /* Hardware & Controller Status Card */
        LinearLayout sysCard = makeCard("#131A24", "#263244");
        addCardHeader(sysCard, "DEVICE & CONTROLLER");
        deviceInfoView = makeStatusText("#79C0FF");
        sysCard.addView(deviceInfoView);
        ramTierView = makeStatusText("#CBD5E1");
        sysCard.addView(ramTierView);
        controllerStatusView = makePill("Checking controllers...", "#1E293B", "#94A3B8");
        LinearLayout.LayoutParams ctrlLp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        ctrlLp.topMargin = dp(6);
        controllerStatusView.setLayoutParams(ctrlLp);
        sysCard.addView(controllerStatusView);
        leftPane.addView(sysCard);

        /* PC Game Data Card */
        LinearLayout dataCard = makeCard("#131A24", "#263244");
        addCardHeader(dataCard, "PC FUEL GAME DATA");
        assetStatusView = makeStatusText("#F2A93B");
        dataCard.addView(assetStatusView);
        Button pickFolderBtn = makeStyledButton("Select PC FUEL Folder (Optional)", "#1E293B", "#38BDF8", "#F8FAFC");
        LinearLayout.LayoutParams pickLp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        pickLp.topMargin = dp(8);
        pickFolderBtn.setLayoutParams(pickLp);
        pickFolderBtn.setOnClickListener(v -> openFolderPicker());
        dataCard.addView(pickFolderBtn);
        leftPane.addView(dataCard);

        /* Launch & Preset Actions */
        LinearLayout btnRow = new LinearLayout(this);
        btnRow.setOrientation(LinearLayout.HORIZONTAL);
        btnRow.setPadding(0, dp(8), 0, dp(4));

        Button lowEndBtn = makeStyledButton("Low-End", "#1E293B", "#475569", "#79C0FF");
        LinearLayout.LayoutParams lpLow = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
        lpLow.rightMargin = dp(6);
        lowEndBtn.setLayoutParams(lpLow);
        lowEndBtn.setOnClickListener(v -> applyLowEndPreset());

        Button resetBtn = makeStyledButton("Defaults", "#1E293B", "#475569", "#E2E8F0");
        LinearLayout.LayoutParams lpDef = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
        lpDef.rightMargin = dp(6);
        resetBtn.setLayoutParams(lpDef);
        resetBtn.setOnClickListener(v -> resetDefaults());

        Button launchBtn = makeStyledButton("LAUNCH FUEL", "#E86A17", "#F59E0B", "#FFFFFF");
        launchBtn.setTypeface(Typeface.DEFAULT_BOLD);
        LinearLayout.LayoutParams lpGo = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1.45f);
        launchBtn.setLayoutParams(lpGo);
        launchBtn.setOnClickListener(v -> {
            saveConfigFromUi();
            startActivity(new Intent(this, FuelNativeActivity.class));
        });

        btnRow.addView(lowEndBtn);
        btnRow.addView(resetBtn);
        btnRow.addView(launchBtn);
        leftPane.addView(btnRow);

        /* Right Pane: Settings Cards */
        LinearLayout settingsPane = new LinearLayout(this);
        settingsPane.setOrientation(LinearLayout.VERTICAL);
        settingsPane.setPadding(twoColumn ? dp(10) : pad, twoColumn ? pad : dp(4), pad, pad);

        LinearLayout gfxCard = makeCard("#131A24", "#263244");
        addCardHeader(gfxCard, "GRAPHICS & DISPLAY");
        backendSpinner = addDarkSpinnerRow(gfxCard, "Graphics Backend",
                new String[]{"Auto (Vulkan Preferred)", "Vulkan (Adreno / ARM64)", "OpenGL ES 3.x", "Headless (Diagnostics)"});
        resScaleSpinner = addDarkSpinnerRow(gfxCard, "Resolution Scale",
                new String[]{"Auto (RAM & Display Adaptive)", "0.50x (Low-RAM / Battery Saver)", "0.75x (Recommended >=1440p)", "1.00x (Native Resolution)"});
        targetHzSpinner = addDarkSpinnerRow(gfxCard, "Target Frame Rate",
                new String[]{"Display Auto", "60 Hz", "90 Hz", "120 Hz", "144 Hz"});
        vsyncSwitch = addSwitchRow(gfxCard, "VSync / Swapchain Pacing", true);
        settingsPane.addView(gfxCard);

        LinearLayout hudCard = makeCard("#131A24", "#263244");
        addCardHeader(hudCard, "TELEMETRY HUD OVERLAY");
        fpsSwitch = addSwitchRow(hudCard, "Show FPS Meter", false);
        ramSwitch = addSwitchRow(hudCard, "Show RAM Usage (Process + System)", false);
        cpuSwitch = addSwitchRow(hudCard, "Show CPU Usage (%)", false);
        settingsPane.addView(hudCard);

        LinearLayout ctrlCard = makeCard("#131A24", "#263244");
        addCardHeader(ctrlCard, "CONTROLS & SIMULATION");
        overlayModeSpinner = addDarkSpinnerRow(ctrlCard, "Touch Button Overlay",
                new String[]{"Auto-Hide when Controller Connected", "Always Show Touch Buttons", "Always Hide Touch Buttons"});
        physicsHzSpinner = addDarkSpinnerRow(ctrlCard, "Fixed Physics Tick Rate",
                new String[]{"60 Hz (Original Handling)", "120 Hz (High-Rate Sim)"});
        deadzoneLabelView = makeLabel("Controller Deadzone: 15%");
        ctrlCard.addView(deadzoneLabelView);
        deadzoneSeek = new SeekBar(this);
        deadzoneSeek.setMax(30);
        deadzoneSeek.setProgress(10);
        deadzoneSeek.setPadding(0, dp(4), 0, dp(8));
        deadzoneSeek.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            @Override
            public void onProgressChanged(SeekBar seekBar, int progress, boolean fromUser) {
                deadzoneLabelView.setText(String.format(Locale.US, "Controller Deadzone: %d%%", 5 + progress));
            }
            @Override public void onStartTrackingTouch(SeekBar seekBar) {}
            @Override public void onStopTrackingTouch(SeekBar seekBar) {}
        });
        ctrlCard.addView(deadzoneSeek);
        audioSwitch = addSwitchRow(ctrlCard, "Enable Game Audio (AAudio / DSound)", true);
        settingsPane.addView(ctrlCard);

        if (twoColumn) {
            ScrollView leftScroll = new ScrollView(this);
            leftScroll.addView(leftPane);
            leftScroll.setLayoutParams(new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.MATCH_PARENT, 0.43f));

            ScrollView rightScroll = new ScrollView(this);
            rightScroll.addView(settingsPane);
            rightScroll.setLayoutParams(new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.MATCH_PARENT, 0.57f));

            bodyHost.addView(leftScroll);
            bodyHost.addView(rightScroll);
            outerRoot.addView(bodyHost);
            setContentView(outerRoot);
        } else {
            ScrollView singleScroll = new ScrollView(this);
            singleScroll.setBackgroundColor(Color.parseColor("#0B0F17"));
            LinearLayout combined = new LinearLayout(this);
            combined.setOrientation(LinearLayout.VERTICAL);
            combined.addView(leftPane);
            combined.addView(settingsPane);
            singleScroll.addView(combined);
            setContentView(singleScroll);
        }
    }

    private void openFolderPicker() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
        intent.addFlags(
                Intent.FLAG_GRANT_READ_URI_PERMISSION
                        | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION
                        | Intent.FLAG_GRANT_PREFIX_URI_PERMISSION
        );
        startActivityForResult(intent, REQ_OPEN_FUEL_TREE);
    }

    private void refreshStatuses() {
        try {
            PackageInfo pi = getPackageManager().getPackageInfo(getPackageName(), 0);
            if (pi != null && pi.versionName != null) {
                versionPillView.setText("v" + pi.versionName);
            }
        } catch (Exception ignored) {}

        DisplayMetrics dm = new DisplayMetrics();
        Display disp = getWindowManager().getDefaultDisplay();
        if (disp != null) {
            disp.getRealMetrics(dm);
            float hz = disp.getRefreshRate();
            deviceInfoView.setText(String.format(Locale.US,
                    "%s | %dx%d @ %.0f Hz", Build.MODEL, dm.widthPixels, dm.heightPixels, hz));
        }

        ActivityManager am = (ActivityManager) getSystemService(Context.ACTIVITY_SERVICE);
        if (am != null) {
            ActivityManager.MemoryInfo mi = new ActivityManager.MemoryInfo();
            am.getMemoryInfo(mi);
            double gb = (double) mi.totalMem / (1024.0 * 1024.0 * 1024.0);
            String tier = (gb <= 4.2) ? "Low-RAM Profile" : "High-Mem Profile";
            ramTierView.setText(String.format(Locale.US, "System RAM: %.1f GB (%s)", gb, tier));
        }

        refreshControllerBanner();
        refreshAssetBanner(readSavedAssetRoot());
    }

    private void refreshControllerBanner() {
        boolean connected = false;
        String ctrlName = "";
        if (inputManager != null) {
            for (int id : inputManager.getInputDeviceIds()) {
                InputDevice dev = inputManager.getInputDevice(id);
                if (dev != null && !dev.isVirtual()) {
                    int s = dev.getSources();
                    if ((s & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD
                            || (s & InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK) {
                        connected = true;
                        ctrlName = dev.getName();
                        break;
                    }
                }
            }
        }
        if (connected) {
            stylePill(controllerStatusView, "Controller Active: " + ctrlName + " (Touch Hidden)", "#143326", "#34D399");
        } else {
            stylePill(controllerStatusView, "No BT/USB Controller (Touch Overlay Active)", "#1E293B", "#93C5FD");
        }
    }

    private void refreshAssetBanner(String rootHint) {
        if (rootHint != null && !rootHint.isEmpty()) {
            assetStatusView.setText("Mounted Root: " + rootHint);
            assetStatusView.setTextColor(Color.parseColor("#34D399"));
            return;
        }
        File extDir = getExternalFilesDir(null);
        File localFuel = (extDir != null) ? new File(extDir, "FUEL") : null;
        File sharedFuel = new File(Environment.getExternalStorageDirectory(), "FUEL");
        if (isValidAssetDir(localFuel)) {
            assetStatusView.setText("Auto-Detected: " + localFuel.getAbsolutePath());
            assetStatusView.setTextColor(Color.parseColor("#34D399"));
        } else if (isValidAssetDir(sharedFuel)) {
            assetStatusView.setText("Auto-Detected: " + sharedFuel.getAbsolutePath());
            assetStatusView.setTextColor(Color.parseColor("#34D399"));
        } else {
            assetStatusView.setText("Optional PC FUEL Data Not Found (Demo Preview Mode Ready)");
            assetStatusView.setTextColor(Color.parseColor("#F59E0B"));
        }
    }

    private boolean isValidAssetDir(File dir) {
        if (dir == null || !dir.isDirectory()) return false;
        return new File(dir, "DATAS/LMENU.DPC").isFile() || new File(dir, "datas/lmenu.dpc").isFile();
    }

    private String readSavedAssetRoot() {
        File extDir = getExternalFilesDir(null);
        if (extDir == null) return null;
        File f = new File(extDir, "fuel_asset_root.txt");
        if (!f.isFile()) return null;
        try (BufferedReader br = new BufferedReader(new InputStreamReader(new FileInputStream(f), StandardCharsets.UTF_8))) {
            String line = br.readLine();
            return (line != null) ? line.trim() : null;
        } catch (Exception ignored) {
            return null;
        }
    }

    private void applyLowEndPreset() {
        backendSpinner.setSelection(0);
        resScaleSpinner.setSelection(1);
        targetHzSpinner.setSelection(1);
        physicsHzSpinner.setSelection(0);
        vsyncSwitch.setChecked(true);
        saveConfigFromUi();
    }

    private void resetDefaults() {
        backendSpinner.setSelection(0);
        resScaleSpinner.setSelection(0);
        targetHzSpinner.setSelection(0);
        physicsHzSpinner.setSelection(0);
        overlayModeSpinner.setSelection(0);
        deadzoneSeek.setProgress(10);
        audioSwitch.setChecked(true);
        vsyncSwitch.setChecked(true);
        fpsSwitch.setChecked(false);
        ramSwitch.setChecked(false);
        cpuSwitch.setChecked(false);
        saveConfigFromUi();
    }

    private void loadSavedConfigIntoUi() {
        File extDir = getExternalFilesDir(null);
        if (extDir == null) return;
        File cfg = new File(extDir, "fuel_runtime.cfg");
        if (!cfg.isFile()) return;
        Map<String, String> kv = new HashMap<>();
        try (BufferedReader br = new BufferedReader(new InputStreamReader(new FileInputStream(cfg), StandardCharsets.UTF_8))) {
            String line;
            while ((line = br.readLine()) != null) {
                int eq = line.indexOf('=');
                if (eq > 0) kv.put(line.substring(0, eq).trim(), line.substring(eq + 1).trim());
            }
        } catch (Exception ignored) {
            return;
        }
        selectByValue(backendSpinner, backendVals, kv.get("backend"));
        selectByValue(resScaleSpinner, resScaleVals, kv.get("res_scale"));
        selectByValue(targetHzSpinner, targetHzVals, kv.get("target_hz"));
        selectByValue(physicsHzSpinner, physicsHzVals, kv.get("fixed_physics_hz"));
        selectByValue(overlayModeSpinner, overlayVals, kv.get("overlay_mode"));
        String dzStr = kv.get("deadzone");
        if (dzStr != null) {
            try {
                int pct = Math.round(Float.parseFloat(dzStr) * 100f);
                deadzoneSeek.setProgress(Math.max(0, Math.min(30, pct - 5)));
            } catch (NumberFormatException ignored) {}
        }
        if (kv.containsKey("audio")) audioSwitch.setChecked("1".equals(kv.get("audio")));
        if (kv.containsKey("vsync")) vsyncSwitch.setChecked("1".equals(kv.get("vsync")));
        if (kv.containsKey("show_fps")) fpsSwitch.setChecked("1".equals(kv.get("show_fps")));
        if (kv.containsKey("show_ram")) ramSwitch.setChecked("1".equals(kv.get("show_ram")));
        if (kv.containsKey("show_cpu")) cpuSwitch.setChecked("1".equals(kv.get("show_cpu")));
    }

    private void saveConfigFromUi() {
        float dz = (5 + deadzoneSeek.getProgress()) / 100.0f;
        StringBuilder sb = new StringBuilder();
        sb.append("res_scale=").append(resScaleVals[resScaleSpinner.getSelectedItemPosition()]).append('\n');
        sb.append("target_hz=").append(targetHzVals[targetHzSpinner.getSelectedItemPosition()]).append('\n');
        sb.append("fixed_physics_hz=").append(physicsHzVals[physicsHzSpinner.getSelectedItemPosition()]).append('\n');
        sb.append("backend=").append(backendVals[backendSpinner.getSelectedItemPosition()]).append('\n');
        sb.append("overlay_mode=").append(overlayVals[overlayModeSpinner.getSelectedItemPosition()]).append('\n');
        sb.append(String.format(Locale.US, "deadzone=%.2f\n", dz));
        sb.append("audio=").append(audioSwitch.isChecked() ? 1 : 0).append('\n');
        sb.append("vsync=").append(vsyncSwitch.isChecked() ? 1 : 0).append('\n');
        sb.append("show_fps=").append(fpsSwitch.isChecked() ? 1 : 0).append('\n');
        sb.append("show_ram=").append(ramSwitch.isChecked() ? 1 : 0).append('\n');
        sb.append("show_cpu=").append(cpuSwitch.isChecked() ? 1 : 0).append('\n');
        saveTextFile("fuel_runtime.cfg", sb.toString());
    }

    private void saveTextFile(String name, String contents) {
        File extDir = getExternalFilesDir(null);
        if (extDir == null) return;
        File out = new File(extDir, name);
        try (FileOutputStream fos = new FileOutputStream(out, false)) {
            fos.write(contents.getBytes(StandardCharsets.UTF_8));
        } catch (Exception ignored) {}
    }

    private void selectByValue(Spinner s, String[] vals, String target) {
        if (target == null) return;
        for (int i = 0; i < vals.length; ++i) {
            if (vals[i].equalsIgnoreCase(target)) {
                s.setSelection(i);
                return;
            }
        }
    }

    private int dp(int v) {
        return Math.round(v * getResources().getDisplayMetrics().density);
    }

    private LinearLayout makeCard(String fillHex, String strokeHex) {
        LinearLayout card = new LinearLayout(this);
        card.setOrientation(LinearLayout.VERTICAL);
        int p = dp(14);
        card.setPadding(p, p, p, p);
        GradientDrawable gd = new GradientDrawable();
        gd.setColor(Color.parseColor(fillHex));
        gd.setStroke(dp(1), Color.parseColor(strokeHex));
        gd.setCornerRadius(dp(12));
        card.setBackground(gd);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        lp.bottomMargin = dp(10);
        card.setLayoutParams(lp);
        return card;
    }

    private TextView makePill(String text, String bgHex, String fgHex) {
        TextView tv = new TextView(this);
        stylePill(tv, text, bgHex, fgHex);
        return tv;
    }

    private void stylePill(TextView tv, String text, String bgHex, String fgHex) {
        tv.setText(text);
        tv.setTextColor(Color.parseColor(fgHex));
        tv.setTextSize(11f);
        tv.setTypeface(Typeface.DEFAULT_BOLD);
        tv.setPadding(dp(10), dp(4), dp(10), dp(4));
        GradientDrawable gd = new GradientDrawable();
        gd.setColor(Color.parseColor(bgHex));
        gd.setCornerRadius(dp(16));
        tv.setBackground(gd);
    }

    private void addCardHeader(LinearLayout root, String text) {
        TextView tv = new TextView(this);
        tv.setText(text);
        tv.setTextColor(Color.parseColor("#38BDF8"));
        tv.setTextSize(12f);
        tv.setTypeface(Typeface.DEFAULT_BOLD);
        tv.setPadding(0, 0, 0, dp(6));
        root.addView(tv);
    }

    private TextView makeStatusText(String hexColor) {
        TextView tv = new TextView(this);
        tv.setTextColor(Color.parseColor(hexColor));
        tv.setTextSize(12f);
        tv.setPadding(0, dp(2), 0, dp(2));
        return tv;
    }

    private TextView makeLabel(String text) {
        TextView tv = new TextView(this);
        tv.setText(text);
        tv.setTextColor(Color.parseColor("#94A3B8"));
        tv.setTextSize(12f);
        tv.setPadding(0, dp(6), 0, dp(4));
        return tv;
    }

    private Spinner addDarkSpinnerRow(LinearLayout root, String label, String[] options) {
        root.addView(makeLabel(label));
        Spinner sp = new Spinner(this);
        ArrayAdapter<String> adapter = new ArrayAdapter<String>(this, android.R.layout.simple_spinner_item, options) {
            @Override
            public View getView(int position, View convertView, ViewGroup parent) {
                TextView tv = (TextView) super.getView(position, convertView, parent);
                tv.setTextColor(Color.parseColor("#F8FAFC"));
                tv.setTextSize(14f);
                tv.setPadding(dp(10), dp(8), dp(10), dp(8));
                return tv;
            }

            @Override
            public View getDropDownView(int position, View convertView, ViewGroup parent) {
                TextView tv = (TextView) super.getDropDownView(position, convertView, parent);
                tv.setBackgroundColor(Color.parseColor("#1A2332"));
                tv.setTextColor(Color.parseColor("#F8FAFC"));
                tv.setTextSize(14f);
                tv.setPadding(dp(14), dp(12), dp(14), dp(12));
                return tv;
            }
        };
        sp.setAdapter(adapter);
        GradientDrawable bg = new GradientDrawable();
        bg.setColor(Color.parseColor("#1A2332"));
        bg.setStroke(dp(1), Color.parseColor("#334155"));
        bg.setCornerRadius(dp(8));
        sp.setBackground(bg);
        root.addView(sp);
        return sp;
    }

    private Switch addSwitchRow(LinearLayout root, String label, boolean defVal) {
        Switch sw = new Switch(this);
        sw.setText(label);
        sw.setTextColor(Color.parseColor("#E2E8F0"));
        sw.setTextSize(13f);
        sw.setChecked(defVal);
        sw.setPadding(0, dp(8), 0, dp(6));
        root.addView(sw);
        return sw;
    }

    private Button makeStyledButton(String text, String fillHex, String strokeHex, String fgHex) {
        Button b = new Button(this);
        b.setText(text);
        b.setTextColor(Color.parseColor(fgHex));
        b.setAllCaps(false);
        b.setPadding(dp(10), dp(10), dp(10), dp(10));
        GradientDrawable gd = new GradientDrawable();
        gd.setColor(Color.parseColor(fillHex));
        gd.setStroke(dp(1), Color.parseColor(strokeHex));
        gd.setCornerRadius(dp(10));
        b.setBackground(gd);
        return b;
    }
}
