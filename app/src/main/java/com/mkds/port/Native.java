package com.mkds.port;

import android.view.Surface;

/** The native game (libmkds.so, built from port/). */
final class Native {
    static {
        System.loadLibrary("mkds");
    }

    // DS buttons, as in the KEYINPUT register (1 = pressed).
    static final int A = 0x001, B = 0x002, SELECT = 0x004, START = 0x008, RIGHT = 0x010, LEFT = 0x020, UP = 0x040,
            DOWN = 0x080, R = 0x100, L = 0x200, X = 0x400, Y = 0x800,
            TURBO = 0x4000; // not a DS button: the Settings' Turbo button (a boost while held)

    /** Installs the crash handler (crash.txt) and the log (log.txt) in dir. */
    static native void init(String dir);

    /** Reserves the DS memory map, opens the ROM and starts the game thread. Returns an error message or null. */
    static native String start(String romPath, String savePath);

    static native void setSurface(Surface surface);

    /** A second display's surface (dual-screen devices): the touch screen is drawn there. Null: none. */
    static native void setSecondSurface(Surface surface);

    /** Screen rectangles in surface pixels: top screen, bottom screen (x, y, width, height each). */
    static native void setLayout(int tx, int ty, int tw, int th, int bx, int by, int bw, int bh);

    static native void setInput(int buttons, boolean touching, int touchX, int touchY);

    static native void setPaused(boolean paused);

    /** The options screen: the largest 3D scale (0 = as the display needs) and frame interpolation above 60 Hz. */
    static native void setGraphics(int maxScale, boolean interpolate);

    /** Races: the map (with the ranking and time) at sizePercent of its usual size (0 hidden), in a corner: 0 lower
     * right, 1 lower left, 2 upper right, 3 upper left. Menus: 0 both screens side by side, 1 the touch screen alone. */
    static native void setHud(int sizePercent, int corner, int menuScreens);

    /** Frames shown (high 16 bits) and game frames drawn (low 16 bits) in the last second. */
    static native int fps();

    /** A line in the game's log (log.txt). */
    static native void log(String line);

    /** Textures: 0 original (the DS's sharp texels), 1 smooth, 2 HD (scaled 4x, then smooth). */
    static native void setTextureFilter(int mode);

    /** One screen: where the touch screen's part of the picture is (x, y, w, h in surface pixels; w 0: none). */
    static native void touchRect(float[] out);
    // One screen: the touch screen's point at a point of the display, x | y << 8 | part << 16, or -1 outside it.
    // part -1: any part, else that part (a finger that slides out of it).
    static native int touchAt(float x, float y, int part);

    /** Widescreen: the aspect ratio of the race view (the whole display). */
    static native void setWideAspect(float aspect);

    /** The console language (before start): 1 English, 2 French, 3 German, 4 Italian, 5 Spanish. */
    static native void setLanguage(int language);

    /** The player's name in multiplayer and races, 10 characters at most; empty for the save file's nickname. */
    static native void setPlayerName(String name);

    /** The game's volume, 0 to 100 percent (the voice chat keeps its own). */
    static native void setGameVolume(int percent);

    /** The player drives a race: after the countdown, before the goal, not in a demo (auto-accelerate). */
    /** The port's settings (32 bytes, see MainActivity.settingsBytes), before the start. */
    /** A picture for the player's emblem: 32 x 32 RGBA bytes. */
    static native void setEmblem(byte[] rgba);

    static native void setSettings(byte[] values);

    /** The settings as the game's Options menu last saved them; returns how many times it saved them. */
    static native int settings(byte[] out);

    /** The last request of the game's Options menu: the action in the low byte, the count of requests above it. */
    static native long action();

    static native boolean isDriving();
    static native boolean isSm64();

    /** Whether the game is showing a race (the layout depends on it). */
    /** The race's pause menu is open. */
    static native boolean isRacePaused();

    static native boolean isRace();

    /** The game shows its Test scene (Unused Developer Stuff), which is used with the buttons. */
    static native boolean isTestScene();

    /** The race clock in ms + 1 (0: none) in the low 32 bits, the player's speed (about km/h) above. */
    static native long raceInfo();

    /** The wireless unit is on (local or online play): its menus ask for A. */
    static native boolean isNet();

    // Meta Quest build only (port/platform/android/xr.c).
    /** Starts showing the game in the headset (an OpenXR session for the activity). */
    static native void xrStart(android.app.Activity activity);

    static native void xrStop();

    /** 0 not running, 1 starting, 2 showing the game, -1 failed (xrError says why). */
    static native int xrState();

    static native String xrError();

    /** How often the microphone button of the controller has been pressed. */
    static native int xrMicToggles();

    /** How often the player has asked for the settings (a trigger pulled on the status line). */
    static native int xrSettingsRequests();

    /** The status line shown next to the game: STATUS_WIDTH x STATUS_HEIGHT ARGB pixels. */
    static native void xrSetStatus(int[] pixels);

    static final int XR_STATUS_WIDTH = 880, XR_STATUS_HEIGHT = 120;

    private Native() {}

    /**
     * The Sound Test: plays sequence seq of the sound archive alone, from the start when it is another one or restart
     * is set (-1 ends the test and gives the game its sound back); mute: tracks not heard, bit n for track n.
     */
    static native void soundTest(int seq, int mute, boolean restart);

    /** The Sound Test's sequence playing (-1 none) in the high 32 bits, the ticks played in the low 32 bits. */
    static native long soundTestState();
}
