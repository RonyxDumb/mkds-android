package com.mkds.port;

import android.content.Context;
import android.content.SharedPreferences;

/**
 * The app's options as the bytes the game's own Options menu shows and changes (decomp
 * include/01/Menu/option_port_settings_impl.h, the S_* numbers): handed to the game at its start, and saved back to the
 * preferences when the menu's OK saves them.
 */
final class GameSettings {
    private GameSettings() {}

    static final int LANGUAGE = 0, STEERING = 1, AUTO_ACCEL = 2, BUTTON_SIZE = 3, OPACITY = 4, HAPTICS = 5,
            MENU_BUTTONS = 6, LOOK_BACK = 7, DPAD_A = 8, FRAME_RATE = 9, RESOLUTION = 10, TEXTURES = 11,
            MENU_SCREENS = 12, MAP_SIZE = 13, MAP_CORNER = 14, RANKING = 15, DRAW = 16, FPS = 17, SHY_GUY = 18,
            UNLOCK = 19, ICON = 20, STICK = 21, BIG_DRIFT = 22, TOUCH_ALWAYS = 23, SETTINGS_BUTTON = 24, VOLUME = 25, CPU_SHY_GUY = 26, MUSIC_VOLUME = 27, SOUND_VOLUME = 28,
            VERSION_MAJOR = 30, QUALITY = 32,
            VERSION_MINOR = 31,
            UNLISTED_MISSION = 29; // Unused Developer Stuff (decomp include/Main/System/port_unused.h)

    // The requests of the menu's rows (port_request_action).
    static final int EDIT_LAYOUT = 1, GAMEPAD = 2, EXPORT_SAVE = 3, IMPORT_SAVE = 4, MODS = 5, SHARE_LOG = 6,
            RESTART = 7, UPDATES = 8, EMBLEM = 9, SM64_ROM = 10, SOUND_TEST = 11;

    private static final int[] SIZES = {80, 100, 120, 140};
    private static final int[] OPACITIES = {40, 70, 100};
    private static final int[] MAP_SIZES = {0, 70, 100, 130};

    private static int indexOf(int[] values, int v, int fallback) {
        for (int i = 0; i < values.length; i++) {
            if (values[i] == v) return i;
        }
        return fallback;
    }

    static byte[] bytes(Context c, int language) {
        byte[] b = new byte[64];
        b[LANGUAGE] = (byte) language;
        b[STEERING] = (byte) OptionsScreen.steering(c);
        b[AUTO_ACCEL] = flag(OptionsScreen.autoAccelerate(c));
        b[BUTTON_SIZE] = (byte) indexOf(SIZES, OptionsScreen.buttonSizePercent(c), 1);
        b[OPACITY] = (byte) indexOf(OPACITIES, OptionsScreen.buttonOpacityPercent(c), 2);
        b[HAPTICS] = flag(OptionsScreen.haptics(c));
        b[MENU_BUTTONS] = (byte) OptionsScreen.menuButtons(c);
        b[LOOK_BACK] = flag(OptionsScreen.lookBack(c));
        b[DPAD_A] = flag(OptionsScreen.dpadCenterA(c));
        b[FRAME_RATE] = flag(OptionsScreen.highFrameRate(c));
        b[RESOLUTION] = (byte) (OptionsScreen.maxScale(c) == 8 ? 5 : Math.min(4, OptionsScreen.maxScale(c)));
        b[TEXTURES] = (byte) OptionsScreen.textureFilter(c);
        b[MENU_SCREENS] = (byte) OptionsScreen.menuScreens(c);
        b[MAP_SIZE] = (byte) indexOf(MAP_SIZES, OptionsScreen.hudSize(c), 2);
        b[MAP_CORNER] = (byte) OptionsScreen.hudCorner(c);
        b[RANKING] = flag(OptionsScreen.showRanking(c));
        b[DRAW] = (byte) OptionsScreen.drawDistance(c);
        b[FPS] = flag(OptionsScreen.showFps(c));
        b[SHY_GUY] = (byte) OptionsScreen.shyGuyColour(c);
        b[UNLOCK] = flag(OptionsScreen.unlockAll(c));
        b[ICON] = (byte) OptionsScreen.appIcon(c);
        b[STICK] = flag(!OptionsScreen.fixedStick(c));
        b[BIG_DRIFT] = flag(OptionsScreen.bigDrift(c));
        b[TOUCH_ALWAYS] = flag(OptionsScreen.touchAlways(c));
        b[SETTINGS_BUTTON] = flag(OptionsScreen.settingsButton(c));
        b[CPU_SHY_GUY] = flag(OptionsScreen.prefs(c).getBoolean("cpu_shy_guy", true));
        // 0 for 100% ... 4 for silence.
        b[MUSIC_VOLUME] = (byte) Math.min(4, OptionsScreen.prefs(c).getInt("music_volume", 0));
        b[SOUND_VOLUME] = (byte) Math.min(4, OptionsScreen.prefs(c).getInt("sound_volume", 0));
        b[QUALITY] = (byte) Math.min(2, OptionsScreen.prefs(c).getInt("quality", 0));
        b[VOLUME] = (byte) Math.min(4, (volume(c) + 12) / 25);
        b[UNLISTED_MISSION] = (byte) OptionsScreen.settingByte(c, UNLISTED_MISSION);
        for (int i = 33; i < 64; i++) b[i] = (byte) OptionsScreen.settingByte(c, i); // cheats, race view, HUD
        String[] version = BuildConfig.VERSION_NAME.split("\\.");
        try {
            b[VERSION_MAJOR] = (byte) Integer.parseInt(version[0]);
            b[VERSION_MINOR] = (byte) Integer.parseInt(version.length > 1 ? version[1] : "0");
        } catch (NumberFormatException e) {
            // shown as 0.0
        }
        return b;
    }

    private static int volume(Context c) {
        return c.getSharedPreferences("network", Context.MODE_PRIVATE).getInt("volume", 100);
    }

    private static byte flag(boolean on) {
        return (byte) (on ? 1 : 0);
    }

    /** Saves what the game's menu saved (commit: a restart may follow at once, issue #53). */
    static void save(Context c, byte[] b) {
        SharedPreferences.Editor e = OptionsScreen.prefs(c).edit();
        if (b[LANGUAGE] >= 1 && b[LANGUAGE] <= 5) e.putInt("language", b[LANGUAGE]);
        e.putInt("steering", Math.min(2, b[STEERING]));
        e.putBoolean("auto_accel", b[AUTO_ACCEL] != 0);
        e.putInt("button_size", SIZES[Math.min(3, b[BUTTON_SIZE])]);
        e.putInt("button_opacity", OPACITIES[Math.min(2, b[OPACITY])]);
        e.putBoolean("haptics", b[HAPTICS] != 0);
        e.putInt("menu_buttons", Math.min(2, b[MENU_BUTTONS]));
        e.putBoolean("look_back", b[LOOK_BACK] != 0);
        e.putBoolean("dpad_center_a", b[DPAD_A] != 0);
        e.putBoolean("high_fps", b[FRAME_RATE] != 0);
        e.putInt("max_scale", b[RESOLUTION] == 5 ? 8 : Math.min(4, b[RESOLUTION]));
        e.putInt("texture_filter", Math.min(2, b[TEXTURES]));
        e.putInt("menu_screens", Math.min(2, b[MENU_SCREENS]));
        e.putInt("hud_size", MAP_SIZES[Math.min(3, b[MAP_SIZE])]);
        e.putInt("hud_corner", Math.min(3, b[MAP_CORNER]));
        e.putBoolean("show_ranking", b[RANKING] != 0);
        e.putInt("draw_distance", Math.min(2, b[DRAW]));
        e.putBoolean("show_fps", b[FPS] != 0);
        e.putInt("shy_guy_colour", b[SHY_GUY] & 7);
        e.putBoolean("unlock_all", b[UNLOCK] != 0);
        e.putBoolean("stick_fixed", b[STICK] == 0);
        e.putBoolean("big_drift", b[BIG_DRIFT] != 0);
        e.putBoolean("touch_always", b[TOUCH_ALWAYS] != 0);
        e.putBoolean("settings_button", b[SETTINGS_BUTTON] != 0);
        e.putBoolean("cpu_shy_guy", b[CPU_SHY_GUY] != 0);
        e.putInt("music_volume", Math.min(4, b[MUSIC_VOLUME]));
        e.putInt("sound_volume", Math.min(4, b[SOUND_VOLUME]));
        e.putInt("quality", Math.min(2, b[QUALITY]));
        e.putInt("b" + UNLISTED_MISSION, b[UNLISTED_MISSION] & 0xff);
        for (int i = 33; i < 64; i++) e.putInt("b" + i, b[i] & 0xff);
        e.commit();
        int volume = Math.min(4, b[VOLUME]) * 25;
        if (volume != volume(c)) {
            c.getSharedPreferences("network", Context.MODE_PRIVATE).edit().putInt("volume", volume).commit();
        }
        Native.setGameVolume(volume);
        if (b[ICON] != OptionsScreen.appIcon(c)) OptionsScreen.setAppIcon(c, b[ICON]);
    }
}
