package io.github.grey007.fuel;

import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.graphics.Color;
import android.graphics.Typeface;
import android.hardware.input.InputManager;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.util.DisplayMetrics;
import android.view.Display;
import android.view.InputDevice;
import android.view.View;
import android.widget.ArrayAdapter;
import android.widget.Button;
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
    private TextView deviceInfoView;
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
                // Transient permission still works for this session.
            }
        }
        saveTextFile("fuel_asset_root.txt", uri.toString() + "\n");
        refreshAssetBanner(uri.toString());
    }

    private void buildUi() {
        ScrollView scroll = new ScrollView(this);
        scroll.setBackgroundColor(Color.parseColor("#0D1117"));

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        int pad = dp(20);
        root.setPadding(pad, pad, pad, pad);

        TextView title = new TextView(this);
        title.setText("FUEL Portable Launcher");
        title.setTextColor(Color.parseColor("#F0F6FC"));
        title.setTextSize(24f);
        title.setTypeface(Typeface.DEFAULT_BOLD);
        root.addView(title);

        TextView subtitle = new TextView(this);
        subtitle.setText("Android ARM64 Runtime Settings & Game Data Selector");
        subtitle.setTextColor(Color.parseColor("#8B949E"));
        subtitle.setTextSize(13f);
        subtitle.setPadding(0, dp(2), 0, dp(14));
        root.addView(subtitle);

        deviceInfoView = makeStatusText("#79C0FF");
        root.addView(deviceInfoView);

        controllerStatusView = makeStatusText("#34D399");
        root.addView(controllerStatusView);

        assetStatusView = makeStatusText("#F2A93B");
        root.addView(assetStatusView);

        Button pickFolderBtn = makeButton("Select PC FUEL Data Folder", "#21262D", "#F0F6FC");
        pickFolderBtn.setOnClickListener(v -> openFolderPicker());
        root.addView(pickFolderBtn);

        addSectionHeader(root, "Graphics & Display");
        backendSpinner = addSpinnerRow(root, "Graphics Backend",
                new String[]{"Auto (Vulkan Preferred)", "Vulkan (Adreno/ARM64)", "OpenGL ES 3.x", "Headless (Diagnostics)"});
        resScaleSpinner = addSpinnerRow(root, "Resolution Scale",
                new String[]{"Auto (Device Adaptive)", "0.50x (Battery / High Thermal)", "0.75x (Recommended >=1440p)", "1.00x (Native Resolution)"});
        targetHzSpinner = addSpinnerRow(root, "Target Frame Rate",
                new String[]{"Display Auto", "60 Hz", "90 Hz", "120 Hz", "144 Hz"});
        vsyncSwitch = addSwitchRow(root, "VSync / Swapchain Frame Pacing", true);

        addSectionHeader(root, "Telemetry HUD Overlay");
        fpsSwitch = addSwitchRow(root, "Show FPS Meter", false);
        ramSwitch = addSwitchRow(root, "Show RAM Usage (Process + System)", false);
        cpuSwitch = addSwitchRow(root, "Show CPU Usage (%)", false);

        addSectionHeader(root, "Controls & Physics");
        overlayModeSpinner = addSpinnerRow(root, "Touch Overlay Visibility",
                new String[]{"Auto-Hide when Controller Connected", "Always Show Touch Buttons", "Always Hide Touch Buttons"});
        physicsHzSpinner = addSpinnerRow(root, "Fixed Physics Tick Rate",
                new String[]{"60 Hz (Original Handling)", "120 Hz (High-Rate Sim)"});

        deadzoneLabelView = makeLabel("Controller Deadzone: 15%");
        root.addView(deadzoneLabelView);
        deadzoneSeek = new SeekBar(this);
        deadzoneSeek.setMax(30); // maps 5% .. 35%
        deadzoneSeek.setProgress(10);
        deadzoneSeek.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            @Override
            public void onProgressChanged(SeekBar seekBar, int progress, boolean fromUser) {
                deadzoneLabelView.setText(String.format(Locale.US, "Controller Deadzone: %d%%", 5 + progress));
            }
            @Override public void onStartTrackingTouch(SeekBar seekBar) {}
            @Override public void onStopTrackingTouch(SeekBar seekBar) {}
        });
        root.addView(deadzoneSeek);

        addSectionHeader(root, "Audio");
        audioSwitch = addSwitchRow(root, "Enable Game Audio (AAudio / DSound)", true);

        LinearLayout actionRow = new LinearLayout(this);
        actionRow.setOrientation(LinearLayout.HORIZONTAL);
        actionRow.setPadding(0, dp(18), 0, dp(8));

        Button lowEndBtn = makeButton("Low-End Preset", "#1F2937", "#79C0FF");
        LinearLayout.LayoutParams lpMid = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
        lpMid.rightMargin = dp(8);
        lowEndBtn.setLayoutParams(lpMid);
        lowEndBtn.setOnClickListener(v -> applyLowEndPreset());

        Button resetBtn = makeButton("Reset Defaults", "#30363D", "#E6EDF3");
        LinearLayout.LayoutParams lpLeft = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
        lpLeft.rightMargin = dp(8);
        resetBtn.setLayoutParams(lpLeft);
        resetBtn.setOnClickListener(v -> resetDefaults());

        Button launchBtn = makeButton("Launch FUEL", "#238636", "#FFFFFF");
        LinearLayout.LayoutParams lpRight = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1.3f);
        launchBtn.setLayoutParams(lpRight);
        launchBtn.setOnClickListener(v -> {
            saveConfigFromUi();
            startActivity(new Intent(this, FuelNativeActivity.class));
        });

        actionRow.addView(lowEndBtn);
        actionRow.addView(resetBtn);
        actionRow.addView(launchBtn);
        root.addView(actionRow);

        scroll.addView(root);
        setContentView(scroll);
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
        DisplayMetrics dm = new DisplayMetrics();
        Display disp = getWindowManager().getDefaultDisplay();
        if (disp != null) {
            disp.getRealMetrics(dm);
            float hz = disp.getRefreshRate();
            deviceInfoView.setText(String.format(Locale.US,
                    "Device: %s (%s) | Display: %dx%d @ %.0f Hz",
                    Build.MODEL, Build.HARDWARE, dm.widthPixels, dm.heightPixels, hz));
        }
        refreshControllerBanner();
        String savedRoot = readSavedAssetRoot();
        refreshAssetBanner(savedRoot);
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
            controllerStatusView.setText("Controller Connected (" + ctrlName + ") -> Touch Overlay Auto-Hidden");
            controllerStatusView.setTextColor(Color.parseColor("#34D399"));
        } else {
            controllerStatusView.setText("No BT/USB Controller Connected -> On-Screen Touch Buttons Enabled");
            controllerStatusView.setTextColor(Color.parseColor("#A5B4FC"));
        }
    }

    private void refreshAssetBanner(String rootHint) {
        if (rootHint != null && !rootHint.isEmpty()) {
            assetStatusView.setText("FUEL Assets Configured: " + rootHint);
            assetStatusView.setTextColor(Color.parseColor("#34D399"));
            return;
        }
        File extDir = getExternalFilesDir(null);
        File localFuel = (extDir != null) ? new File(extDir, "FUEL") : null;
        File sharedFuel = new File(Environment.getExternalStorageDirectory(), "FUEL");
        if (isValidAssetDir(localFuel)) {
            assetStatusView.setText("Auto-Detected Assets: " + localFuel.getAbsolutePath());
            assetStatusView.setTextColor(Color.parseColor("#34D399"));
        } else if (isValidAssetDir(sharedFuel)) {
            assetStatusView.setText("Auto-Detected Assets: " + sharedFuel.getAbsolutePath());
            assetStatusView.setTextColor(Color.parseColor("#34D399"));
        } else {
            assetStatusView.setText("FUEL PC Data Folder Not Selected Yet (tap below to select)");
            assetStatusView.setTextColor(Color.parseColor("#F2A93B"));
        }
    }

    private boolean isValidAssetDir(File dir) {
        if (dir == null || !dir.isDirectory()) {
            return false;
        }
        return new File(dir, "DATAS/LMENU.DPC").isFile()
                || new File(dir, "datas/lmenu.dpc").isFile();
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
        backendSpinner.setSelection(0);     // auto
        resScaleSpinner.setSelection(1);    // 0.50x low-RAM / battery saver
        targetHzSpinner.setSelection(1);    // 60 Hz
        physicsHzSpinner.setSelection(0);   // 60 Hz fixed sim
        vsyncSwitch.setChecked(true);
        saveConfigFromUi();
    }

    private void resetDefaults() {
        backendSpinner.setSelection(0);
        resScaleSpinner.setSelection(0);
        targetHzSpinner.setSelection(0);
        physicsHzSpinner.setSelection(0);
        overlayModeSpinner.setSelection(0);
        deadzoneSeek.setProgress(10); // 15%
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
                if (eq > 0) {
                    kv.put(line.substring(0, eq).trim(), line.substring(eq + 1).trim());
                }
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
                int prog = Math.max(0, Math.min(30, pct - 5));
                deadzoneSeek.setProgress(prog);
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
        } catch (Exception ignored) {
            // Non-fatal fallback
        }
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

    private void addSectionHeader(LinearLayout root, String text) {
        TextView tv = new TextView(this);
        tv.setText(text);
        tv.setTextColor(Color.parseColor("#58A6FF"));
        tv.setTextSize(15f);
        tv.setTypeface(Typeface.DEFAULT_BOLD);
        tv.setPadding(0, dp(14), 0, dp(4));
        root.addView(tv);
    }

    private TextView makeStatusText(String hexColor) {
        TextView tv = new TextView(this);
        tv.setTextColor(Color.parseColor(hexColor));
        tv.setTextSize(12f);
        tv.setPadding(0, dp(2), 0, dp(4));
        return tv;
    }

    private TextView makeLabel(String text) {
        TextView tv = new TextView(this);
        tv.setText(text);
        tv.setTextColor(Color.parseColor("#C9D1D9"));
        tv.setTextSize(13f);
        tv.setPadding(0, dp(8), 0, dp(2));
        return tv;
    }

    private Spinner addSpinnerRow(LinearLayout root, String label, String[] options) {
        root.addView(makeLabel(label));
        Spinner sp = new Spinner(this);
        ArrayAdapter<String> adapter = new ArrayAdapter<>(this, android.R.layout.simple_spinner_dropdown_item, options);
        sp.setAdapter(adapter);
        sp.setBackgroundColor(Color.parseColor("#161B22"));
        root.addView(sp);
        return sp;
    }

    private Switch addSwitchRow(LinearLayout root, String label, boolean defVal) {
        Switch sw = new Switch(this);
        sw.setText(label);
        sw.setTextColor(Color.parseColor("#E6EDF3"));
        sw.setChecked(defVal);
        sw.setPadding(0, dp(6), 0, dp(6));
        root.addView(sw);
        return sw;
    }

    private Button makeButton(String text, String bgHex, String fgHex) {
        Button b = new Button(this);
        b.setText(text);
        b.setBackgroundColor(Color.parseColor(bgHex));
        b.setTextColor(Color.parseColor(fgHex));
        b.setAllCaps(false);
        return b;
    }
}
