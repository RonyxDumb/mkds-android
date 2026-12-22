package com.mkds.port;

import android.content.Context;
import android.view.InputDevice;
import android.view.KeyEvent;

/**
 * RG Rotate fork: square-display handhelds (Anbernic RG Rotate, 720 x 720; also the RG Cube and others with a 1:1
 * panel and a built-in gamepad).
 *
 * The upstream app is designed for phones in landscape (16:9 and wider). On a square display:
 *  - the race view is 4:3 (the DS's own shape) and cannot fill the display, so a 180 px band is left: the stacked
 *    layouts put the touch screen's picture there instead of over the race;
 *  - "landscape" is not a shape the display has: Android may turn the picture a quarter turn for sensorLandscape, so
 *    the natural orientation is asked for;
 *  - the built-in controls are a gamepad that Android reports as built in (not external): upstream ignores built-in
 *    gamepads (phones list sensors as joysticks), so they are accepted here when they have a full set of DS buttons.
 *
 * Everything here keys off the display's shape, not the device's name, so the fork also behaves on other square
 * handhelds. Each choice can still be changed in the settings.
 */
final class Handheld {
    private Handheld() {}

    /** Width / height within this of 1: a square display. */
    private static final float SQUARE_TOLERANCE = 0.08f;

    private static Boolean sSquare;

    /** The device's display is (about) square, whatever the rotation. */
    static boolean isSquare(Context c) {
        if (sSquare != null) return sSquare;
        int w, h;
        android.view.WindowManager wm = c.getSystemService(android.view.WindowManager.class);
        if (android.os.Build.VERSION.SDK_INT >= 30 && wm != null) {
            android.graphics.Rect r = wm.getMaximumWindowMetrics().getBounds();
            w = r.width();
            h = r.height();
        } else {
            android.util.DisplayMetrics m = new android.util.DisplayMetrics();
            if (wm != null) wm.getDefaultDisplay().getRealMetrics(m);
            else m = c.getResources().getDisplayMetrics();
            w = m.widthPixels;
            h = m.heightPixels;
        }
        sSquare = isSquare(w, h);
        return sSquare;
    }

    static boolean isSquare(int w, int h) {
        if (w <= 0 || h <= 0) return false;
        float a = (float) Math.max(w, h) / Math.min(w, h);
        return a <= 1f + SQUARE_TOLERANCE;
    }

    /** The settings screens use a single column (narrow display, in dp). */
    static boolean compactSettings(Context c) {
        android.content.res.Configuration conf = c.getResources().getConfiguration();
        return conf.screenWidthDp > 0 && conf.screenWidthDp < 560;
    }

    /**
     * A built-in gamepad (the handheld's own controls). Upstream accepts only external gamepads on Android 10+;
     * on a square handheld an internal device counts too when it has the DS's face and shoulder buttons and START,
     * which the sensors and "virtual joysticks" of phones do not have.
     */
    static boolean isBuiltInGamepad(Context c, InputDevice d) {
        if (d == null || d.isVirtual()) return false;
        if (!isSquare(c) || !OptionsScreen.builtInGamepad(c)) return false;
        int s = d.getSources();
        boolean source = (s & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD
                || (s & InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK;
        if (!source) return false;
        boolean[] k = d.hasKeys(KeyEvent.KEYCODE_BUTTON_A, KeyEvent.KEYCODE_BUTTON_B, KeyEvent.KEYCODE_BUTTON_X,
                KeyEvent.KEYCODE_BUTTON_Y, KeyEvent.KEYCODE_BUTTON_L1, KeyEvent.KEYCODE_BUTTON_R1,
                KeyEvent.KEYCODE_BUTTON_START);
        for (boolean b : k) {
            if (!b) return false;
        }
        return true;
    }

    /** Logs the input devices once (for the hand-off: which device is the built-in pad, and how it is reported). */
    static void logInputDevices(Context c) {
        StringBuilder sb = new StringBuilder("rg: display square=").append(isSquare(c)).append('\n');
        for (int id : InputDevice.getDeviceIds()) {
            InputDevice d = InputDevice.getDevice(id);
            if (d == null) continue;
            sb.append("rg: input ").append(id).append(" \"").append(d.getName()).append("\" sources=0x")
                    .append(Integer.toHexString(d.getSources())).append(" virtual=").append(d.isVirtual());
            if (android.os.Build.VERSION.SDK_INT >= 29) sb.append(" external=").append(d.isExternal());
            sb.append(" vendor=0x").append(Integer.toHexString(d.getVendorId())).append(" product=0x")
                    .append(Integer.toHexString(d.getProductId())).append(" builtInPad=")
                    .append(isBuiltInGamepad(c, d)).append('\n');
        }
        android.util.Log.i("mkds", sb.toString());
    }
}
