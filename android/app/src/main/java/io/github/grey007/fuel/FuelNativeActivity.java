package io.github.grey007.fuel;

import android.app.NativeActivity;
import android.content.Context;
import android.content.Intent;
import android.database.Cursor;
import android.hardware.input.InputManager;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.os.ParcelFileDescriptor;
import android.provider.DocumentsContract;
import android.view.InputDevice;

import java.io.File;
import java.io.FileOutputStream;
import java.nio.charset.StandardCharsets;

public class FuelNativeActivity extends NativeActivity implements InputManager.InputDeviceListener {
    private static final int REQ_OPEN_FUEL_TREE = 4101;
    private Uri activeTreeUri;
    private InputManager inputManager;
    private boolean lastControllerConnected = false;

    static {
        System.loadLibrary("fuel_android");
    }

    private native void nativeOnAssetRootSelected(String pathOrUri);
    private native void nativeSetControllerConnected(boolean connected);

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        inputManager = (InputManager) getSystemService(Context.INPUT_SERVICE);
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
