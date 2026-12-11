package io.github.grey007.fuel;

import android.app.NativeActivity;
import android.content.Context;
import android.content.Intent;
import android.database.Cursor;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.hardware.input.InputManager;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.os.Handler;
import android.os.Looper;
import android.os.ParcelFileDescriptor;
import android.provider.DocumentsContract;
import android.view.Gravity;
import android.view.InputDevice;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.FrameLayout;
import android.widget.TextView;

import java.io.File;
import java.io.FileOutputStream;
import java.nio.charset.StandardCharsets;

public class FuelNativeActivity extends NativeActivity implements InputManager.InputDeviceListener {
    private static final int REQ_OPEN_FUEL_TREE = 4101;
    private Uri activeTreeUri;
    private InputManager inputManager;
    private boolean lastControllerConnected = false;
    private TextView telemetryHudView;
    private final Handler hudHandler = new Handler(Looper.getMainLooper());
    private final Runnable hudPoller = new Runnable() {
        @Override
        public void run() {
            updateTelemetryHud();
            hudHandler.postDelayed(this, 250L);
        }
    };

    static {
        System.loadLibrary("fuel_android");
    }

    private native void nativeOnAssetRootSelected(String pathOrUri);
    private native void nativeSetControllerConnected(boolean connected);
    private native String nativeGetTelemetryText();

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        inputManager = (InputManager) getSystemService(Context.INPUT_SERVICE);
        setupTelemetryHudView();
        syncControllerState(true);
        String discovered = findExistingAssetRoot();
        if (discovered != null) {
            nativeOnAssetRootSelected(discovered);
        }
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (inputManager != null) {
            inputManager.registerInputDeviceListener(this, null);
        }
        syncControllerState(true);
        hudHandler.post(hudPoller);
    }

    @Override
    protected void onPause() {
        hudHandler.removeCallbacks(hudPoller);
        if (inputManager != null) {
            inputManager.unregisterInputDeviceListener(this);
        }
        super.onPause();
    }

    private void setupTelemetryHudView() {
        int px = Math.round(10f * getResources().getDisplayMetrics().density);

        telemetryHudView = new TextView(this);
        telemetryHudView.setTypeface(Typeface.MONOSPACE);
        telemetryHudView.setTextSize(12f);
        telemetryHudView.setTextColor(Color.parseColor("#34D399"));
        GradientDrawable hudBg = new GradientDrawable();
        hudBg.setColor(Color.parseColor("#CC0B0F17"));
        hudBg.setStroke(Math.round(getResources().getDisplayMetrics().density), Color.parseColor("#5538BDF8"));
        hudBg.setCornerRadius(px);
        telemetryHudView.setBackground(hudBg);
        telemetryHudView.setPadding(px, px / 2, px, px / 2);
        telemetryHudView.setVisibility(View.GONE);
        telemetryHudView.setClickable(false);
        telemetryHudView.setFocusable(false);

        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT,
                ViewGroup.LayoutParams.WRAP_CONTENT,
                Gravity.TOP | Gravity.START
        );
        lp.leftMargin = px;
        lp.topMargin = px;
        addContentView(telemetryHudView, lp);

        /* Unobtrusive top-right Settings button to return to Launcher */
        Button settingsBtn = new Button(this);
        settingsBtn.setText("Settings");
        settingsBtn.setAllCaps(false);
        settingsBtn.setTextSize(11f);
        settingsBtn.setTextColor(Color.parseColor("#F8FAFC"));
        GradientDrawable btnBg = new GradientDrawable();
        btnBg.setColor(Color.parseColor("#AA131A24"));
        btnBg.setStroke(Math.round(getResources().getDisplayMetrics().density), Color.parseColor("#88F59E0B"));
        btnBg.setCornerRadius(px);
        settingsBtn.setBackground(btnBg);
        settingsBtn.setPadding(px, px / 3, px, px / 3);
        settingsBtn.setMinimumHeight(0);
        settingsBtn.setMinHeight(0);
        settingsBtn.setOnClickListener(v -> finish());

        FrameLayout.LayoutParams blp = new FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT,
                ViewGroup.LayoutParams.WRAP_CONTENT,
                Gravity.TOP | Gravity.END
        );
        blp.rightMargin = px;
        blp.topMargin = px;
        addContentView(settingsBtn, blp);
    }

    private void updateTelemetryHud() {
        if (telemetryHudView == null) {
            return;
        }
        String text = null;
        try {
            text = nativeGetTelemetryText();
        } catch (UnsatisfiedLinkError ignored) {
            return;
        }
        if (text != null && !text.isEmpty()) {
            telemetryHudView.setText(text);
            if (telemetryHudView.getVisibility() != View.VISIBLE) {
                telemetryHudView.setVisibility(View.VISIBLE);
            }
        } else if (telemetryHudView.getVisibility() != View.GONE) {
            telemetryHudView.setVisibility(View.GONE);
        }
    }

    @Override
    public void onInputDeviceAdded(int deviceId) {
        syncControllerState(false);
    }

    @Override
    public void onInputDeviceRemoved(int deviceId) {
        syncControllerState(false);
    }

    @Override
    public void onInputDeviceChanged(int deviceId) {
        syncControllerState(false);
    }

    private boolean isPhysicalGamepad(InputDevice dev) {
        if (dev == null || dev.isVirtual()) {
            return false;
        }
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O_MR1 && !dev.isEnabled()) {
            return false;
        }
        int sources = dev.getSources();
        boolean isGamepad = (sources & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD;
        boolean isJoystick = (sources & InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK;
        return isGamepad || isJoystick;
    }

    private boolean hasConnectedController() {
        if (inputManager == null) {
            return false;
        }
        int[] ids = inputManager.getInputDeviceIds();
        for (int id : ids) {
            if (isPhysicalGamepad(inputManager.getInputDevice(id))) {
                return true;
            }
        }
        return false;
    }

    private void syncControllerState(boolean forceNotify) {
        boolean connected = hasConnectedController();
        if (forceNotify || connected != lastControllerConnected) {
            lastControllerConnected = connected;
            nativeSetControllerConnected(connected);
        }
    }

    public void requestAssetFolderPicker() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
        intent.addFlags(
                Intent.FLAG_GRANT_READ_URI_PERMISSION
                        | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION
                        | Intent.FLAG_GRANT_PREFIX_URI_PERMISSION
        );
        startActivityForResult(intent, REQ_OPEN_FUEL_TREE);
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
                // Transient URI grant still valid for current process session.
            }
        }
        activeTreeUri = uri;
        String uriStr = uri.toString();
        persistSavedRoot(uriStr);
        nativeOnAssetRootSelected(uriStr);
    }

    public int openSafAssetFd(String winRelPath) {
        if (activeTreeUri == null || winRelPath == null || winRelPath.isEmpty()) {
            return -1;
        }
        String[] parts = winRelPath.replace('\\', '/').split("/");
        String curDocId = DocumentsContract.getTreeDocumentId(activeTreeUri);
        for (String part : parts) {
            if (part.isEmpty() || ".".equals(part) || "..".equals(part)) {
                return -1;
            }
            curDocId = findChildDocumentId(activeTreeUri, curDocId, part);
            if (curDocId == null) {
                return -1;
            }
        }
        Uri targetUri = DocumentsContract.buildDocumentUriUsingTree(activeTreeUri, curDocId);
        try (ParcelFileDescriptor pfd = getContentResolver().openFileDescriptor(targetUri, "r")) {
            return (pfd != null) ? pfd.detachFd() : -1;
        } catch (Exception ignored) {
            return -1;
        }
    }

    private String findChildDocumentId(Uri treeUri, String parentDocId, String nameLowerTarget) {
        Uri childrenUri = DocumentsContract.buildChildDocumentsUriUsingTree(treeUri, parentDocId);
        String[] proj = new String[] {
                DocumentsContract.Document.COLUMN_DOCUMENT_ID,
                DocumentsContract.Document.COLUMN_DISPLAY_NAME
        };
        try (Cursor c = getContentResolver().query(childrenUri, proj, null, null, null)) {
            if (c == null) {
                return null;
            }
            while (c.moveToNext()) {
                String docId = c.getString(0);
                String name = c.getString(1);
                if (name != null && name.equalsIgnoreCase(nameLowerTarget)) {
                    return docId;
                }
            }
        } catch (Exception ignored) {
            return null;
        }
        return null;
    }

    private String findExistingAssetRoot() {
        File extDir = getExternalFilesDir(null);
        if (extDir != null) {
            File localFuel = new File(extDir, "FUEL");
            if (isValidAssetDir(localFuel)) {
                return localFuel.getAbsolutePath();
            }
        }
        File sharedFuel = new File(Environment.getExternalStorageDirectory(), "FUEL");
        if (isValidAssetDir(sharedFuel)) {
            return sharedFuel.getAbsolutePath();
        }
        return null;
    }

    private boolean isValidAssetDir(File dir) {
        if (!dir.isDirectory()) {
            return false;
        }
        File lmenu = new File(dir, "DATAS/LMENU.DPC");
        File lmenuLower = new File(dir, "datas/lmenu.dpc");
        return lmenu.isFile() || lmenuLower.isFile();
    }

    private void persistSavedRoot(String uriOrPath) {
        File extDir = getExternalFilesDir(null);
        if (extDir == null) {
            return;
        }
        File out = new File(extDir, "fuel_asset_root.txt");
        try (FileOutputStream fos = new FileOutputStream(out, false)) {
            fos.write((uriOrPath + "\n").getBytes(StandardCharsets.UTF_8));
        } catch (Exception ignored) {
            // Non-fatal: active session URI remains mounted.
        }
    }
}
