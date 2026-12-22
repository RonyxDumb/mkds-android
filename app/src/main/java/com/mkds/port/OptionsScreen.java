package com.mkds.port;

import android.animation.ValueAnimator;
import android.app.Activity;
import android.content.SharedPreferences;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Shader;
import android.graphics.Typeface;
import android.graphics.drawable.Drawable;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.RippleDrawable;
import android.content.res.ColorStateList;
import android.text.TextUtils;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.animation.DecelerateInterpolator;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import java.util.List;

/**
 * The app's options, over the paused game, laid out for a wide screen: a sidebar of sections on the left (Graphics,
 * Controls, Game, Mods), the chosen section's settings on the right, in rounded groups. The look is the game's (deep
 * blue with a checkered band, red and yellow accents, bold italic titles) drawn with care: an 8 dp grid, one corner
 * radius per size, segmented controls with a sliding thumb, hairline separators, and touch feedback on every row.
 * Touch, or use a gamepad: up/down move, left/right change a choice, A chooses, L/R change the section, B closes.
 * Everything is kept in the "mkds" preferences and read through the getters below.
 */
final class OptionsScreen {
    interface Host {
        void onOptionsChanged();
        void onOptionsClosed();
        void exportSave();
        void importSave();
        void restartGame();
        void addMod();
        void onModChosen();
        void editLayout();
        void shareLog();
        void remapGamepad();
    }

    static final String PREFS = "mkds";

    // ---------------------------------------------------------------------------------------- stored options
    static SharedPreferences prefs(android.content.Context c) {
        return c.getSharedPreferences(PREFS, android.content.Context.MODE_PRIVATE);
    }

    /** Frames drawn at the display's full refresh rate (interpolated) or at the game's 60. */
    static boolean highFrameRate(android.content.Context c) { return prefs(c).getBoolean("high_fps", true); }

    /** The largest 3D scale: 0 = as the display needs, 1 = DS resolution, 2..4. */
    static int maxScale(android.content.Context c) { return prefs(c).getInt("max_scale", 0); }
    static int textureFilter(android.content.Context c) { return prefs(c).getInt("texture_filter", 0); }

    /** The on-screen controls stay with a gamepad connected. */
    static boolean settingsButton(android.content.Context c) { return prefs(c).getBoolean("settings_button", false); }
    static boolean touchAlways(android.content.Context c) { return prefs(c).getBoolean("touch_always", false); }

    /** In races, A is held unless B is: the right thumb is free for R (drift) and L. */
    static boolean autoAccelerate(android.content.Context c) { return prefs(c).getBoolean("auto_accel", false); }

    /** Drift button: R separate from A, larger, placed for the thumb (true), or R right above A (false). */
    static boolean bigDrift(android.content.Context c) { return prefs(c).getBoolean("big_drift", false); }

    /** X looks back in races instead of using the item (issues #55, #58; read at the game's start). */
    static boolean lookBack(android.content.Context c) { return prefs(c).getBoolean("look_back", false); }

    /** Steering (issues #48, #59): 0 the stick, 1 a D-pad, 2 tilting the phone like a wheel. */
    static int steering(android.content.Context c) { return prefs(c).getInt("steering", 0); }

    /** The stick: a fixed base (true) or one that appears where the thumb lands (false). */
    static boolean fixedStick(android.content.Context c) { return prefs(c).getBoolean("stick_fixed", true); }

    static int buttonSizePercent(android.content.Context c) { return prefs(c).getInt("button_size", 100); }

    static int buttonOpacityPercent(android.content.Context c) { return prefs(c).getInt("button_opacity", 100); }

    static boolean haptics(android.content.Context c) { return prefs(c).getBoolean("haptics", true); }

    /** A gamepad's or remote's D-pad centre (OK) works as A (issue #47: off by default, it is easy to press by mistake). */
    static boolean dpadCenterA(android.content.Context c) { return prefs(c).getBoolean("dpad_center_a", false); }

    /** The launcher icon (issues #44, #52): 0 the app's own, 1 the picture a player drew for it. */
    static int appIcon(android.content.Context c) {
        android.content.ComponentName fan = new android.content.ComponentName(c, "com.mkds.port.LauncherFan");
        return c.getPackageManager().getComponentEnabledSetting(fan)
                == android.content.pm.PackageManager.COMPONENT_ENABLED_STATE_ENABLED ? 1 : 0;
    }

    static void setAppIcon(android.content.Context c, int icon) {
        android.content.pm.PackageManager pm = c.getPackageManager();
        int on = android.content.pm.PackageManager.COMPONENT_ENABLED_STATE_ENABLED;
        int off = android.content.pm.PackageManager.COMPONENT_ENABLED_STATE_DISABLED;
        int keep = android.content.pm.PackageManager.DONT_KILL_APP;
        // The new one first, so that the app always has a launcher entry.
        pm.setComponentEnabledSetting(new android.content.ComponentName(c, icon == 1 ? "com.mkds.port.LauncherFan"
                : "com.mkds.port.LauncherDefault"), on, keep);
        pm.setComponentEnabledSetting(new android.content.ComponentName(c, icon == 1 ? "com.mkds.port.LauncherDefault"
                : "com.mkds.port.LauncherFan"), off, keep);
    }

    /** Shy Guy's colour in races (issue #41): a row of the game's HH_color palette; 3 is his red. */
    static int shyGuyColour(android.content.Context c) { return prefs(c).getInt("shy_guy_colour", 3); }

    /** One screen: the ranking beside the race map (off: the map alone). */
    static boolean showRanking(android.content.Context c) { return prefs(c).getBoolean("show_ranking", false); }

    /** How far objects are drawn (issue #60): 0 as on the DS, 1 twice as far, 2 always (read at the game's start). */
    static int drawDistance(android.content.Context c) { return prefs(c).getInt("draw_distance", 0); }

    /** The FPS counter in a corner (issue #43). */
    static boolean showFps(android.content.Context c) { return prefs(c).getBoolean("show_fps", false); }

    static boolean unlockAll(android.content.Context c) { return prefs(c).getBoolean("unlock_all", false); }

    /** The language screen at each start (else the game starts at once in the chosen language, issue #40). */
    static boolean askLanguage(android.content.Context c) { return prefs(c).getBoolean("ask_language", false); }

    /** Outside races: 0 no game buttons (the menus are touched), 1 L and R only, 2 every button and the stick. */
    static int menuButtons(android.content.Context c) { return prefs(c).getInt("menu_buttons", 0); }

    /** Dual-screen devices: the touch screen on the second display (read at the game's start). */
    static boolean secondDisplay(android.content.Context c) { return prefs(c).getBoolean("second_display", true); }

    /**
     * Menus: 0 both screens side by side, 1 the touch screen alone, 2 one screen made of both, 3 stacked (the top
     * screen above the touch screen, as on a DS: the largest layout on a square display, so its default there).
     */
    static final int MENUS_STACKED = 3;
    static int menuScreens(android.content.Context c) {
        return prefs(c).getInt("menu_screens", Handheld.isSquare(c) ? MENUS_STACKED : 0);
    }

    /**
     * RG Rotate fork. Races on one screen: 0 the race view with the map over it in a corner (upstream), 1 stacked: the
     * race view at the top and the touch screen's map whole in the band below it (displays narrower than the race view,
     * square ones; elsewhere as 0), 2 fill: the game draws a taller, 1:1 race view that fills a square display, its
     * HUD at the square's edges, the map over it in a corner (the game takes it at the start, as its camera is made
     * for it). Fill is the default on a square display.
     */
    static final int RACE_OVERLAY = 0, RACE_STACKED = 1, RACE_FILL = 2;
    static int raceLayout(android.content.Context c) {
        return prefs(c).getInt("race_layout", Handheld.isSquare(c) ? RACE_FILL : RACE_OVERLAY);
    }

    /** RG Rotate fork: a square handheld's built-in controls count as a gamepad (the touch buttons hide). */
    static boolean builtInGamepad(android.content.Context c) { return prefs(c).getBoolean("builtin_gamepad", true); }

    /** Races: the map's size in percent of the usual one (0 hidden). */
    static int hudSize(android.content.Context c) { return prefs(c).getInt("hud_size", 100); }

    /** Races: the map's corner: 0 lower right, 1 lower left, 2 upper right, 3 upper left. */
    static int hudCorner(android.content.Context c) {
        // RG Rotate fork: upper right on a square display, under the lap counter and the time: the lower right corner
        // is where the road and the player's kart are.
        return prefs(c).getInt("hud_corner", Handheld.isSquare(c) ? 2 : 0);
    }

    // ---------------------------------------------------------------------------------------- look
    // A clean settings look in the manner of a tablet's system settings: a light grouped background, white rounded
    // groups of rows with fine separators, a sidebar of sections with coloured icon tiles, green switches and
    // segmented controls whose selection slides; everything animates (opening, closing, sections, rows, controls).
    private static final int BG = 0xfff2f2f7, CARD = 0xffffffff, INK = 0xff000000, INK_2 = 0xff8a8a8e;
    private static final int HEADING = 0xff6d6d72, HAIRLINE = 0xffd1d1d6, PRESSED = 0xffe5e5ea;
    private static final int ACCENT = 0xff007aff, GREEN = 0xff34c759, SWITCH_OFF = 0xffe9e9eb, TRACK = 0xffeeeef0;
    private static final int CHEVRON = 0xffc4c4c7;
    private static final String[] SECTIONS = {"Graphics", "Controls", "Game", "Mods"};
    private static final String[] SECTION_ICONS = {"◐", "◎", "★", "✚"};
    private static final int[] SECTION_TINTS = {0xff007aff, 0xffff9500, 0xff34c759, 0xffaf52de};

    private final Activity mActivity;
    private final Host mHost;
    private final FrameLayout mRoot;
    private final float mDp;
    private final LinearLayout mSidebar, mContent;
    private final ScrollView mScroll;
    private final TextView[] mTabs = new TextView[SECTIONS.length];
    private int mSection;
    private final boolean mCompact; // one column: tabs above the settings, choices under their labels

    OptionsScreen(Activity activity, Host host) {
        mActivity = activity;
        mHost = host;
        mDp = activity.getResources().getDisplayMetrics().density;
        mSection = prefs(activity).getInt("options_section", 0);
        if (mSection < 0 || mSection >= SECTIONS.length) mSection = 0;

        mRoot = new FrameLayout(activity);
        // Opaque: the game does not show through (a translucent view over the game's surface is drawn unevenly).
        mRoot.setBackgroundColor(BG);
        mRoot.setClickable(true); // nothing reaches the game under it
        mRoot.setTranslationZ(dp(64)); // over the on-screen controls
        View backdrop = new View(activity);
        backdrop.setBackground(new Backdrop());
        mRoot.addView(backdrop, new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT));

        // RG Rotate fork: on a narrow display (a 720 x 720 handheld is about 360 dp wide) the sidebar becomes a row
        // of tabs above the settings, and the settings take the whole width (see mCompact below).
        mCompact = Handheld.compactSettings(activity);
        LinearLayout row = new LinearLayout(activity);
        row.setOrientation(mCompact ? LinearLayout.VERTICAL : LinearLayout.HORIZONTAL);
        mRoot.addView(row, new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT));

        // Sidebar: the title, the sections, and Close at the bottom.
        mSidebar = new LinearLayout(activity);
        mSidebar.setOrientation(mCompact ? LinearLayout.HORIZONTAL : LinearLayout.VERTICAL);
        if (mCompact) mSidebar.setPadding(dp(6), dp(6), dp(6), dp(2));
        else mSidebar.setPadding(dp(14), dp(18), dp(10), dp(12));
        if (!mCompact) {
            TextView title = new TextView(activity);
            title.setText("Settings");
            title.setTextColor(INK);
            title.setTextSize(30);
            title.setTypeface(Typeface.create(Typeface.DEFAULT, Typeface.BOLD));
            title.setPadding(dp(6), 0, 0, dp(10));
            mSidebar.addView(title);
        }
        for (int i = 0; i < SECTIONS.length; i++) {
            final int index = i;
            TextView tab = new TextView(activity);
            tab.setText(SECTIONS[i]);
            tab.setTextSize(mCompact ? 13 : 16);
            tab.setTypeface(Typeface.create(Typeface.DEFAULT, Typeface.NORMAL));
            tab.setSingleLine(true);
            if (mCompact) {
                tab.setGravity(Gravity.CENTER);
                tab.setPadding(dp(2), 0, dp(2), 0);
            } else {
                tab.setGravity(Gravity.CENTER_VERTICAL);
                tab.setPadding(dp(10), 0, dp(12), 0);
                tab.setCompoundDrawablePadding(dp(12));
                tab.setCompoundDrawablesRelative(new IconTile(SECTION_ICONS[i], SECTION_TINTS[i]), null, null, null);
            }
            tab.setFocusable(true);
            tab.setClickable(true);
            tab.setOnClickListener(v -> showSection(index));
            mTabs[i] = tab;
            LinearLayout.LayoutParams lp = mCompact ? new LinearLayout.LayoutParams(0, dp(36), 1)
                    : new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, dp(44));
            if (mCompact) lp.rightMargin = dp(2);
            else lp.bottomMargin = dp(2);
            mSidebar.addView(tab, lp);
        }
        TextView close = pill("Done", true);
        close.setOnClickListener(v -> close());
        if (mCompact) {
            close.setTextSize(13);
            mSidebar.addView(close, new LinearLayout.LayoutParams(0, dp(36), 0.9f));
            row.addView(mSidebar, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                    ViewGroup.LayoutParams.WRAP_CONTENT));
        } else {
            View spring = new View(activity);
            mSidebar.addView(spring, new LinearLayout.LayoutParams(1, 0, 1));
            LinearLayout.LayoutParams closeLp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                    dp(40));
            closeLp.topMargin = dp(8);
            mSidebar.addView(close, closeLp);
            // On short displays the sidebar scrolls rather than squeezing its rows.
            ScrollView sideScroll = new ScrollView(activity);
            sideScroll.setFillViewport(true);
            sideScroll.setVerticalScrollBarEnabled(false);
            sideScroll.addView(mSidebar, new ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                    ViewGroup.LayoutParams.MATCH_PARENT));
            row.addView(sideScroll, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.MATCH_PARENT, 0.28f));
        }

        // Content.
        mScroll = new ScrollView(activity);
        mScroll.setVerticalScrollBarEnabled(false);
        mScroll.setClipToPadding(false);
        if (mCompact) mScroll.setPadding(dp(8), dp(6), dp(8), dp(16));
        else mScroll.setPadding(dp(16), dp(18), dp(28), dp(24));
        mContent = new LinearLayout(activity);
        mContent.setOrientation(LinearLayout.VERTICAL);
        mScroll.addView(mContent);
        row.addView(mScroll, mCompact ? new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1)
                : new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.MATCH_PARENT, 0.72f));

        showSection(mSection);
        // Opening: the sheet fades in and settles from slightly smaller.
        mRoot.setAlpha(0f);
        mRoot.setScaleX(0.96f);
        mRoot.setScaleY(0.96f);
        mRoot.animate().alpha(1f).scaleX(1f).scaleY(1f).setDuration(260)
                .setInterpolator(new android.view.animation.PathInterpolator(0.2f, 0.9f, 0.3f, 1f)).start();
    }

    View view() {
        return mRoot;
    }

    private boolean mClosing;

    void close() {
        if (mClosing) return;
        mClosing = true;
        // Closing: fades out and shrinks a little, then leaves.
        mRoot.animate().alpha(0f).scaleX(0.97f).scaleY(0.97f).setDuration(180)
                .setInterpolator(new android.view.animation.PathInterpolator(0.4f, 0f, 1f, 1f))
                .withEndAction(() -> {
                    if (mRoot.getParent() instanceof ViewGroup) ((ViewGroup) mRoot.getParent()).removeView(mRoot);
                    mHost.onOptionsClosed();
                }).start();
    }

    /** The mods changed (one added): the Mods section is shown again. */
    void refreshMods() {
        if (mSection == 3) showSection(3);
    }

    /** Keys while the screen is open: D-pad moves the focus, A chooses, L/R change the section, B / START close. */
    boolean onKey(KeyEvent e) {
        int code = e.getKeyCode();
        boolean down = e.getAction() == KeyEvent.ACTION_DOWN;
        switch (code) {
            case KeyEvent.KEYCODE_DPAD_UP:
            case KeyEvent.KEYCODE_DPAD_DOWN:
            case KeyEvent.KEYCODE_DPAD_LEFT:
            case KeyEvent.KEYCODE_DPAD_RIGHT:
                if (down) navigate(code);
                return true;
            case KeyEvent.KEYCODE_BUTTON_A:
            case KeyEvent.KEYCODE_DPAD_CENTER:
            case KeyEvent.KEYCODE_ENTER:
                if (down) {
                    View f = mRoot.findFocus();
                    if (f == null) focusFirst();
                    else f.performClick();
                }
                return true;
            case KeyEvent.KEYCODE_BUTTON_L1:
            case KeyEvent.KEYCODE_BUTTON_R1:
                if (down) showSection((mSection + (code == KeyEvent.KEYCODE_BUTTON_R1 ? 1 : SECTIONS.length - 1))
                        % SECTIONS.length);
                return true;
            case KeyEvent.KEYCODE_BUTTON_B:
            case KeyEvent.KEYCODE_BUTTON_START:
            case KeyEvent.KEYCODE_BACK:
                if (down) close();
                return true;
            default:
                return false; // D-pad: focus navigation
        }
    }

    // Focus moves here rather than through the window's own navigation: opened with a touch, the window is in touch
    // mode and nothing takes the focus there (a gamepad could not move nor choose anything, issue #12); the stick and
    // a D-pad sent as axes (most gamepads) come here as D-pad keys too (MainActivity).
    void navigate(int keyCode) {
        View f = mRoot.findFocus();
        if (f == null) {
            focusFirst();
            return;
        }
        // A control that takes left / right itself (the segmented choices) first.
        if (f.dispatchKeyEvent(new KeyEvent(KeyEvent.ACTION_DOWN, keyCode))) {
            f.dispatchKeyEvent(new KeyEvent(KeyEvent.ACTION_UP, keyCode));
            return;
        }
        int dir = keyCode == KeyEvent.KEYCODE_DPAD_UP ? View.FOCUS_UP : keyCode == KeyEvent.KEYCODE_DPAD_DOWN
                ? View.FOCUS_DOWN : keyCode == KeyEvent.KEYCODE_DPAD_LEFT ? View.FOCUS_LEFT : View.FOCUS_RIGHT;
        View next = f.focusSearch(dir);
        if (next == null && dir == View.FOCUS_RIGHT && isTab(f) && mContent.getChildCount() > 0) {
            next = mContent.focusSearch(View.FOCUS_DOWN); // from the sections into the settings
        }
        if (next != null && isInside(next)) next.requestFocusFromTouch();
    }

    private void focusFirst() {
        mTabs[mSection].requestFocusFromTouch();
    }

    private boolean isTab(View v) {
        for (TextView t : mTabs) {
            if (t == v) return true;
        }
        return false;
    }

    private boolean isInside(View v) {
        for (android.view.ViewParent p = v.getParent(); p != null; p = p.getParent()) {
            if (p == mRoot) return true;
        }
        return false;
    }

    // ---------------------------------------------------------------------------------------- sections
    private int mLastSection;

    /** Opens on a section (the game's Options menu opens the mods). */
    void openSection(int index) {
        showSection(index);
    }

    private void showSection(int index) {
        mSection = index;
        // The section's large title, first in the content.
        prefs(mActivity).edit().putInt("options_section", index).apply();
        for (int i = 0; i < mTabs.length; i++) styleTab(mTabs[i], i == index);
        mContent.removeAllViews();
        if (!mCompact) { // compact: the selected tab names the section
            TextView large = new TextView(mActivity);
            large.setText(SECTIONS[index]);
            large.setTextSize(30);
            large.setTextColor(INK);
            large.setTypeface(Typeface.create(Typeface.DEFAULT, Typeface.BOLD));
            large.setPadding(dp(4), 0, 0, dp(6));
            mContent.addView(large);
        }
        switch (index) {
            case 0: buildGraphics(); break;
            case 1: buildControls(); break;
            case 2: buildGame(); break;
            default: buildMods(); break;
        }
        mScroll.scrollTo(0, 0);
        // The new section fades in sliding from the side the sections are listed in.
        mContent.setAlpha(0f);
        mContent.setTranslationX(dp(index >= mLastSection ? 24 : -24));
        mContent.animate().alpha(1f).translationX(0).setDuration(240)
                .setInterpolator(new android.view.animation.PathInterpolator(0.2f, 0.9f, 0.3f, 1f)).start();
        mLastSection = index;
        mTabs[index].post(() -> mTabs[index].requestFocus());
    }

    private void buildGraphics() {
        LinearLayout g = group("Display");
        segmented(g, "Frame rate", new String[] {"60 fps", "Display max"}, highFrameRate(mActivity) ? 1 : 0,
                i -> put("high_fps", i == 1));
        int[] scales = {0, 1, 2, 3, 4};
        segmented(g, "3D resolution", new String[] {"Auto", "1×", "2×", "3×", "4×"},
                indexOf(scales, maxScale(mActivity)), i -> putInt("max_scale", scales[i]));
        segmented(g, "Textures", new String[] {"Original", "Smooth", "HD"}, textureFilter(mActivity),
                i -> putInt("texture_filter", i));
        segmented(g, "Menus", new String[] {"Side by side", "Touch", "One screen", "Stacked"}, menuScreens(mActivity),
                i -> putInt("menu_screens", i));
        segmented(g, "Races", new String[] {"Map over race", "Map below", "Fill"}, raceLayout(mActivity), i -> {
            // Fill changes the game's own camera, which it takes at the start: a restart, as for "Objects drawn".
            boolean refill = (raceLayout(mActivity) == RACE_FILL) != (i == RACE_FILL);
            putInt("race_layout", i);
            if (refill) mHost.restartGame();
        });
        segmented(g, "Objects drawn", new String[] {"As on DS", "Farther", "Always"}, drawDistance(mActivity), i -> {
            putInt("draw_distance", i);
            mHost.restartGame();
        });
        toggle(g, "Show FPS", "Frames shown per second, and the game's own frames", showFps(mActivity),
                v -> put("show_fps", v));
        if (DualScreen.secondDisplay(mActivity) != null) {
            toggle(g, "Second display", "The touch screen on the second display (restarts the game)",
                    secondDisplay(mActivity), v -> {
                        put("second_display", v);
                        mHost.restartGame();
                    });
        }
        LinearLayout hud = group("Race map");
        int[] hudSizes = {0, 70, 100, 130};
        segmented(hud, "Map and ranking", new String[] {"Hidden", "S", "M", "L"},
                indexOf(hudSizes, hudSize(mActivity)), i -> putInt("hud_size", hudSizes[i]));
        segmented(hud, "Corner", new String[] {"↘", "↙", "↗", "↖"}, hudCorner(mActivity),
                i -> putInt("hud_corner", i));
        toggle(hud, "Ranking beside the map", "Off: the map alone (restarts the game)", showRanking(mActivity), v -> {
            put("show_ranking", v);
            mHost.restartGame();
        });
        footnote("Display max draws extra frames between the game's own on 90, 120 and 144 Hz displays. 60 fps and a "
                + "lower 3D resolution save battery. The race map shows the ranking and the time over it; hidden, the "
                + "pause menu is chosen with the stick and A.");
    }

    private void buildControls() {
        LinearLayout g = group("Touch");
        toggle(g, "Always show touch controls", "Also with a gamepad connected", touchAlways(mActivity),
                v -> put("touch_always", v));
        toggle(g, "Auto-accelerate", "A is held in races; B still brakes", autoAccelerate(mActivity),
                v -> put("auto_accel", v));
        segmented(g, "Steering", new String[] {"Stick", "D-pad", "Tilt"}, steering(mActivity),
                i -> putInt("steering", i));
        segmented(g, "Stick", new String[] {"Fixed", "Floating"}, fixedStick(mActivity) ? 0 : 1,
                i -> put("stick_fixed", i == 0));
        segmented(g, "Drift button (R)", new String[] {"Above A", "Large, apart"}, bigDrift(mActivity) ? 1 : 0,
                i -> put("big_drift", i == 1));
        LinearLayout look = group("Buttons");
        action(look, "Edit layout", "Move and resize the on-screen buttons", mHost::editLayout);
        int[] sizes = {80, 100, 120, 140};
        segmented(look, "Size", new String[] {"S", "M", "L", "XL"}, indexOf(sizes, buttonSizePercent(mActivity)),
                i -> putInt("button_size", sizes[i]));
        int[] opacities = {40, 70, 100};
        segmented(look, "Opacity", new String[] {"Low", "Medium", "High"},
                indexOf(opacities, buttonOpacityPercent(mActivity)), i -> putInt("button_opacity", opacities[i]));
        toggle(look, "Vibration", null, haptics(mActivity), v -> put("haptics", v));
        segmented(look, "Buttons in menus", new String[] {"None", "L / R", "All"}, menuButtons(mActivity),
                i -> putInt("menu_buttons", i));
        LinearLayout pad = group("Gamepad");
        if (Handheld.isSquare(mActivity)) {
            toggle(pad, "Built-in controls are a gamepad", "Hides the touch buttons on handhelds like the RG Rotate",
                    builtInGamepad(mActivity), v -> put("builtin_gamepad", v));
        }
        action(pad, "Map gamepad buttons", "Choose which gamepad button is each DS button", mHost::remapGamepad);
        toggle(pad, "X looks back", "In races X turns the camera round (L still uses the item); restarts the game",
                lookBack(mActivity), v -> {
                    put("look_back", v);
                    mHost.restartGame();
                });
        toggle(pad, "D-pad centre is A", "For TV remotes: the OK button presses A", dpadCenterA(mActivity),
                v -> put("dpad_center_a", v));
        footnote("Tilt: hold the phone like a wheel and tilt it to steer; in races only a wheel, L (item) and R (drift) "
                + "are shown and A is held for you. D-pad: a cross "
                + "instead of the stick. In Balloon Battle, Select also blows into the microphone: balloons inflate "
                + "while driving. With auto-accelerate, one thumb steers with the stick and the other drifts with R. Buttons in menus: "
                + "for mods whose menus use L and R (or the stick and A), shown outside races too.");
    }

    private void buildGame() {
        LinearLayout g = group("Progress");
        toggle(g, "Unlock everything", "Gold trophies with three stars in every cup", unlockAll(mActivity), v -> {
            put("unlock_all", v);
            if (v) {
                new android.app.AlertDialog.Builder(mActivity)
                        .setTitle("Unlock everything")
                        .setMessage("Every cup, class (Mirror included), character and kart: each Grand Prix gets a "
                                + "gold trophy with three stars in your save file. This cannot be undone (export your "
                                + "save first to keep a copy). The game restarts to apply it.")
                        .setPositiveButton("Restart now", (d, w) -> mHost.restartGame())
                        .setNegativeButton("Later", null)
                        .show();
            }
        });
        LinearLayout look = group("App icon");
        segmented(look, "Icon", new String[] {"Original", "Fan art"}, appIcon(mActivity), i -> setAppIcon(mActivity, i));
        LinearLayout sg = group("Shy Guy");
        // The game's own colour rows of Shy Guy (HH_color.NCLR), in their order.
        int[] rows = {3, 0, 1, 2, 4, 5, 6, 7};
        segmented(sg, "Colour in races", new String[] {"Red", "Green", "Blue", "Yellow", "Black", "Light blue", "Pink",
                "White"}, indexOf(rows, shyGuyColour(mActivity)), i -> {
                    putInt("shy_guy_colour", rows[i]);
                    mHost.restartGame();
                });
        LinearLayout lang = group("Language");
        // The game's languages (Europe): the IDs the game uses (1 English .. 5 Spanish).
        String[] names = {"EN", "FR", "DE", "IT", "ES"};
        int current = prefs(mActivity).getInt("language", MainActivity.gameLanguage());
        segmented(lang, "Game language", names, Math.max(0, Math.min(4, current - 1)), i -> {
            if (prefs(mActivity).getInt("language", MainActivity.gameLanguage()) == i + 1) return;
            prefs(mActivity).edit().putInt("language", i + 1).commit();
            new android.app.AlertDialog.Builder(mActivity)
                    .setTitle("Game language")
                    .setMessage("The game restarts in the new language (progress is saved).")
                    .setPositiveButton("Restart now", (d, w) -> mHost.restartGame())
                    .setNegativeButton("Later", null)
                    .show();
        });
        toggle(lang, "Ask at start", "Show the language screen each time the game starts", askLanguage(mActivity),
                v -> put("ask_language", v));
        LinearLayout s = group("Save file");
        action(s, "Export save file", "Keep a copy anywhere", mHost::exportSave);
        action(s, "Import save file", "From an export, a DS or an emulator", mHost::importSave);
        LinearLayout help = group("Help");
        action(help, "Share the log", "The game's messages, for reporting a problem", mHost::shareLog);
        footnote("Progress is saved every few seconds and when you leave the app. Uninstalling deletes it: export a "
                + "copy first.");
    }

    private void buildMods() {
        String active = Mods.active(mActivity);
        List<String> mods = Mods.list(mActivity);
        LinearLayout g = group("Active mod");
        radio(g, "None", "The original game", active.isEmpty(), () -> chooseMod(""));
        for (String name : mods) {
            radio(g, name, null, name.equals(active), () -> chooseMod(name), () -> confirmRemove(name));
        }
        LinearLayout add = group(null);
        action(add, "Add a mod…", "An .xdelta patch for Mario Kart DS (Europe), or a patched ROM", mHost::addMod);
        footnote("A mod's graphics, models, courses that take the place of the original ones, music and texts are "
                + "used. Courses, cups and menus a mod adds with its own code (CTGP-style) are not: the game's code "
                + "here is the port's. Each mod has its own save file. Touch and hold a mod to remove it.");
    }

    private void chooseMod(String name) {
        if (name.equals(Mods.active(mActivity))) return;
        Mods.setActive(mActivity, name);
        showSection(3);
        mHost.onModChosen();
    }

    private void confirmRemove(String name) {
        new android.app.AlertDialog.Builder(mActivity)
                .setTitle("Remove " + name + "?")
                .setMessage("Its save file is kept.")
                .setPositiveButton("Remove", (d, w) -> {
                    boolean wasActive = name.equals(Mods.active(mActivity));
                    Mods.remove(mActivity, name);
                    showSection(3);
                    if (wasActive) mHost.onModChosen();
                })
                .setNegativeButton("Cancel", null)
                .show();
    }

    // ---------------------------------------------------------------------------------------- building blocks
    private interface Pick {
        void picked(int index);
    }

    private interface Flip {
        void flipped(boolean on);
    }

    // commit, not apply: some options restart the game right after, and the process ends before an asynchronous write
    // (issue #53).
    private void put(String key, boolean value) {
        prefs(mActivity).edit().putBoolean(key, value).commit();
        mHost.onOptionsChanged();
    }

    private void putInt(String key, int value) {
        prefs(mActivity).edit().putInt(key, value).commit();
        mHost.onOptionsChanged();
    }

    private static int indexOf(int[] values, int v) {
        for (int i = 0; i < values.length; i++) {
            if (values[i] == v) return i;
        }
        return 0;
    }

    private int dp(float v) {
        return Math.round(v * mDp);
    }

    private void styleTab(TextView tab, boolean selected) {
        // The selected section: a blue rounded fill that fades in, white text; the others plain.
        GradientDrawable bg = new GradientDrawable();
        bg.setCornerRadius(dp(10));
        bg.setColor(ACCENT);
        bg.setAlpha(0);
        tab.setBackground(new RippleDrawable(ColorStateList.valueOf(0x22000000), bg, maskOf(dp(10))));
        if (selected) {
            ValueAnimator a = ValueAnimator.ofInt(0, 255);
            a.setDuration(200);
            a.addUpdateListener(an -> bg.setAlpha((int) an.getAnimatedValue()));
            a.start();
        }
        tab.setTextColor(selected ? Color.WHITE : INK);
        tab.setTypeface(Typeface.create(Typeface.DEFAULT, selected ? Typeface.BOLD : Typeface.NORMAL));
    }

    private TextView pill(String text, boolean strong) {
        TextView t = new TextView(mActivity);
        t.setText(text);
        t.setTextSize(15);
        t.setTypeface(Typeface.create(Typeface.DEFAULT, Typeface.BOLD));
        t.setGravity(Gravity.CENTER);
        t.setTextColor(strong ? Color.WHITE : ACCENT);
        GradientDrawable bg = new GradientDrawable();
        bg.setCornerRadius(dp(12));
        bg.setColor(strong ? ACCENT : CARD);
        t.setBackground(new RippleDrawable(ColorStateList.valueOf(0x33ffffff), bg, maskOf(dp(12))));
        t.setFocusable(true);
        t.setClickable(true);
        return t;
    }

    private static Drawable maskOf(int radius) {
        GradientDrawable m = new GradientDrawable();
        m.setCornerRadius(radius);
        m.setColor(Color.WHITE);
        return m;
    }

    // A titled group: a white card with rounded corners holding rows separated by hairlines.
    private LinearLayout group(String heading) {
        if (heading != null) {
            TextView h = new TextView(mActivity);
            h.setText(heading.toUpperCase(java.util.Locale.ROOT));
            h.setTextSize(12);
            h.setLetterSpacing(0.08f);
            h.setTypeface(Typeface.create(Typeface.DEFAULT, Typeface.BOLD));
            h.setTextColor(HEADING);
            h.setPadding(dp(16), mContent.getChildCount() == 0 ? 0 : dp(20), 0, dp(8));
            mContent.addView(h);
        } else {
            View gap = new View(mActivity);
            mContent.addView(gap, new LinearLayout.LayoutParams(1, dp(16)));
        }
        LinearLayout card = new LinearLayout(mActivity);
        card.setOrientation(LinearLayout.VERTICAL);
        GradientDrawable bg = new GradientDrawable();
        bg.setCornerRadius(dp(10));
        bg.setColor(CARD);
        card.setBackground(bg);
        card.setClipToOutline(true);
        mContent.addView(card, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT));
        return card;
    }

    private void footnote(String text) {
        TextView t = new TextView(mActivity);
        t.setText(text);
        t.setTextSize(12);
        t.setTextColor(HEADING);
        t.setLineSpacing(dp(2), 1f);
        t.setPadding(dp(16), dp(8), dp(16), 0);
        mContent.addView(t);
    }

    private LinearLayout rowIn(LinearLayout card) {
        if (card.getChildCount() > 0) {
            View line = new View(mActivity);
            line.setBackgroundColor(HAIRLINE);
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                    Math.max(1, dp(0.5f)));
            lp.leftMargin = dp(16);
            card.addView(line, lp);
        }
        LinearLayout row = new LinearLayout(mActivity);
        row.setOrientation(LinearLayout.HORIZONTAL);
        row.setGravity(Gravity.CENTER_VERTICAL);
        row.setMinimumHeight(dp(48));
        row.setPadding(dp(16), dp(6), dp(14), dp(6));
        card.addView(row, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT));
        return row;
    }

    private LinearLayout labels(LinearLayout row, String title, String subtitle) {
        LinearLayout box = new LinearLayout(mActivity);
        box.setOrientation(LinearLayout.VERTICAL);
        TextView t = new TextView(mActivity);
        t.setText(title);
        t.setTextSize(16);
        t.setTextColor(INK);
        t.setTypeface(Typeface.create(Typeface.DEFAULT, Typeface.NORMAL));
        t.setSingleLine(true);
        t.setEllipsize(TextUtils.TruncateAt.END);
        box.addView(t);
        if (subtitle != null) {
            TextView s = new TextView(mActivity);
            s.setText(subtitle);
            s.setTextSize(13);
            s.setTextColor(INK_2);
            box.addView(s);
        }
        row.addView(box, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1));
        return box;
    }

    private void segmented(LinearLayout card, String title, String[] options, int selected, Pick pick) {
        LinearLayout row = rowIn(card);
        labels(row, title, null);
        Segmented seg = new Segmented(options, selected, pick);
        if (mCompact) {
            // The choices on their own line, the row's whole width (several choices do not fit beside a label).
            row.setOrientation(LinearLayout.VERTICAL);
            row.setGravity(Gravity.NO_GRAVITY);
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, dp(34));
            lp.topMargin = dp(4);
            row.addView(seg, lp);
            ((LinearLayout.LayoutParams) row.getChildAt(0).getLayoutParams()).width = ViewGroup.LayoutParams.MATCH_PARENT;
            ((LinearLayout.LayoutParams) row.getChildAt(0).getLayoutParams()).weight = 0;
            return;
        }
        row.addView(seg, new LinearLayout.LayoutParams(dp(Math.max(160, options.length * 64)), dp(36)));
    }

    private void toggle(LinearLayout card, String title, String subtitle, boolean on, Flip flip) {
        LinearLayout row = rowIn(card);
        labels(row, title, subtitle);
        Switch sw = new Switch(on);
        row.addView(sw, new LinearLayout.LayoutParams(dp(52), dp(32)));
        rowFeedback(row, () -> {
            sw.set(!sw.on);
            flip.flipped(sw.on);
        });
    }

    private void action(LinearLayout card, String title, String subtitle, Runnable run) {
        LinearLayout row = rowIn(card);
        labels(row, title, subtitle);
        TextView chevron = new TextView(mActivity);
        chevron.setText("›");
        chevron.setTextSize(24);
        chevron.setTextColor(CHEVRON);
        row.addView(chevron);
        rowFeedback(row, run);
    }

    private void radio(LinearLayout card, String title, String subtitle, boolean checked, Runnable run) {
        radio(card, title, subtitle, checked, run, null);
    }

    private void radio(LinearLayout card, String title, String subtitle, boolean checked, Runnable run,
                       Runnable longPress) {
        LinearLayout row = rowIn(card);
        labels(row, title, subtitle);
        TextView mark = new TextView(mActivity);
        mark.setText(checked ? "✓" : "");
        mark.setTextSize(20);
        mark.setTypeface(Typeface.DEFAULT_BOLD);
        mark.setTextColor(ACCENT);
        row.addView(mark);
        rowFeedback(row, run);
        if (longPress != null) {
            row.setOnLongClickListener(v -> {
                longPress.run();
                return true;
            });
        }
    }

    // Rows highlight grey while pressed (fading in and out), and while focused with a gamepad.
    private void rowFeedback(View row, Runnable run) {
        android.graphics.drawable.StateListDrawable states = new android.graphics.drawable.StateListDrawable();
        states.setEnterFadeDuration(80);
        states.setExitFadeDuration(260);
        states.addState(new int[] {android.R.attr.state_pressed}, new android.graphics.drawable.ColorDrawable(PRESSED));
        states.addState(new int[] {android.R.attr.state_focused}, new android.graphics.drawable.ColorDrawable(0x22007aff));
        states.addState(new int[0], new android.graphics.drawable.ColorDrawable(0x00000000));
        row.setBackground(states);
        row.setFocusable(true);
        row.setClickable(true);
        row.setOnClickListener(v -> run.run());
    }

    // ---------------------------------------------------------------------------------------- controls
    /** iOS-style segmented control: a light track, a white thumb with a soft shadow that slides to the choice. */
    private final class Segmented extends View {
        private final String[] mOptions;
        private final Pick mPick;
        private int mSelected;
        private float mThumb; // animated position, in segments
        private final Paint mTrack = new Paint(Paint.ANTI_ALIAS_FLAG), mThumbPaint = new Paint(Paint.ANTI_ALIAS_FLAG),
                mText = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final RectF mRect = new RectF();

        Segmented(String[] options, int selected, Pick pick) {
            super(mActivity);
            mOptions = options;
            mPick = pick;
            mSelected = Math.max(0, Math.min(selected, options.length - 1));
            mThumb = mSelected;
            mTrack.setColor(TRACK);
            mThumbPaint.setColor(Color.WHITE);
            mThumbPaint.setShadowLayer(dp(3), 0, dp(1), 0x33000000);
            setLayerType(LAYER_TYPE_SOFTWARE, null); // the shadow
            mText.setTextAlign(Paint.Align.CENTER);
            mText.setTextSize(dp(13));
            setFocusable(true);
            setClickable(true);
            setOnClickListener(v -> choose((mSelected + 1) % mOptions.length)); // A with a gamepad: next
            setOnKeyListener((v, code, e) -> {
                if (e.getAction() != KeyEvent.ACTION_DOWN) return false;
                if (code == KeyEvent.KEYCODE_DPAD_LEFT && mSelected > 0) {
                    choose(mSelected - 1);
                    return true;
                }
                if (code == KeyEvent.KEYCODE_DPAD_RIGHT && mSelected < mOptions.length - 1) {
                    choose(mSelected + 1);
                    return true;
                }
                return false;
            });
        }

        private void choose(int index) {
            if (index == mSelected) return;
            ValueAnimator a = ValueAnimator.ofFloat(mThumb, index);
            a.setDuration(320);
            a.setInterpolator(new android.view.animation.OvershootInterpolator(0.9f));
            a.addUpdateListener(an -> {
                mThumb = (float) an.getAnimatedValue();
                invalidate();
            });
            a.start();
            mSelected = index;
            mPick.picked(index);
            performHapticFeedback(android.view.HapticFeedbackConstants.CLOCK_TICK);
        }

        @Override
        public boolean onTouchEvent(MotionEvent e) {
            if (e.getAction() == MotionEvent.ACTION_UP) {
                int index = (int) (e.getX() / getWidth() * mOptions.length);
                choose(Math.max(0, Math.min(index, mOptions.length - 1)));
            }
            return true;
        }

        @Override
        protected void onDraw(Canvas c) {
            float w = getWidth(), h = getHeight(), seg = w / mOptions.length, r = dp(9);
            mRect.set(0, 0, w, h);
            c.drawRoundRect(mRect, r, r, mTrack);
            float inset = dp(2.5f);
            mRect.set(mThumb * seg + inset, inset, (mThumb + 1) * seg - inset, h - inset);
            c.drawRoundRect(mRect, r - inset, r - inset, mThumbPaint);
            if (isFocused()) {
                Paint ring = new Paint(Paint.ANTI_ALIAS_FLAG);
                ring.setStyle(Paint.Style.STROKE);
                ring.setStrokeWidth(dp(2));
                ring.setColor(ACCENT);
                mRect.set(1, 1, w - 1, h - 1);
                c.drawRoundRect(mRect, r, r, ring);
            }
            for (int i = 0; i < mOptions.length; i++) {
                boolean on = i == mSelected;
                mText.setColor(on ? INK : 0xff3c3c43);
                mText.setTypeface(Typeface.create(Typeface.DEFAULT, on ? Typeface.BOLD : Typeface.NORMAL));
                // A label wider than its segment (narrow displays, many choices) is drawn smaller to fit.
                mText.setTextSize(dp(13));
                float room = seg - dp(6), wide = mText.measureText(mOptions[i]);
                if (wide > room && wide > 0) mText.setTextSize(Math.max(dp(8), dp(13) * room / wide));
                float y = h / 2 - (mText.descent() + mText.ascent()) / 2;
                c.drawText(mOptions[i], (i + 0.5f) * seg, y, mText);
            }
            mText.setTextSize(dp(13));
        }
    }

    /** A section's icon: a white symbol on a rounded square of the section's colour. */
    private final class IconTile extends Drawable {
        private final String mSymbol;
        private final Paint mPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final int mTint, mSize = dp(28);

        IconTile(String symbol, int tint) {
            mSymbol = symbol;
            mTint = tint;
            setBounds(0, 0, mSize, mSize);
        }

        @Override
        public void draw(Canvas c) {
            android.graphics.Rect b = getBounds();
            mPaint.setColor(mTint);
            c.drawRoundRect(new RectF(b), dp(7), dp(7), mPaint);
            mPaint.setColor(Color.WHITE);
            mPaint.setTextAlign(Paint.Align.CENTER);
            mPaint.setTextSize(b.height() * 0.6f);
            mPaint.setFakeBoldText(true);
            c.drawText(mSymbol, b.exactCenterX(), b.exactCenterY() - (mPaint.descent() + mPaint.ascent()) / 2, mPaint);
        }

        @Override
        public int getIntrinsicWidth() { return mSize; }

        @Override
        public int getIntrinsicHeight() { return mSize; }

        @Override
        public void setAlpha(int alpha) {}

        @Override
        public void setColorFilter(android.graphics.ColorFilter cf) {}

        @Override
        public int getOpacity() { return android.graphics.PixelFormat.TRANSLUCENT; }
    }

    /** A switch: a pill track (grey off, the game's red on) with a white knob that slides. */
    private final class Switch extends View {
        boolean on;
        private float mPos;
        private final Paint mPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final RectF mRect = new RectF();

        Switch(boolean on) {
            super(mActivity);
            this.on = on;
            mPos = on ? 1 : 0;
            setLayerType(LAYER_TYPE_SOFTWARE, null);
        }

        void set(boolean value) {
            on = value;
            ValueAnimator a = ValueAnimator.ofFloat(mPos, value ? 1 : 0);
            a.setDuration(300);
            a.setInterpolator(new android.view.animation.OvershootInterpolator(1.1f));
            a.addUpdateListener(an -> {
                mPos = (float) an.getAnimatedValue();
                invalidate();
            });
            a.start();
            performHapticFeedback(android.view.HapticFeedbackConstants.CLOCK_TICK);
        }

        @Override
        protected void onDraw(Canvas c) {
            float w = getWidth(), h = getHeight(), r = h / 2;
            int off = SWITCH_OFF;
            float p = Math.max(0f, Math.min(1f, mPos));
            int red = (int) (Color.red(off) + (Color.red(GREEN) - Color.red(off)) * p);
            int green = (int) (Color.green(off) + (Color.green(GREEN) - Color.green(off)) * p);
            int blue = (int) (Color.blue(off) + (Color.blue(GREEN) - Color.blue(off)) * p);
            mPaint.setShadowLayer(0, 0, 0, 0);
            mPaint.setColor(Color.rgb(red, green, blue));
            mRect.set(0, 0, w, h);
            c.drawRoundRect(mRect, r, r, mPaint);
            float knob = r - dp(2.5f), cx = r + (w - 2 * r) * mPos;
            mPaint.setColor(Color.WHITE);
            mPaint.setShadowLayer(dp(2), 0, dp(1), 0x40000000);
            c.drawCircle(cx, r, knob, mPaint);
        }
    }

    /** The backdrop: the game's deep blue, a diagonal checkered band and a soft vignette. */
    private final class Backdrop extends Drawable {
        private final Paint mPaint = new Paint(Paint.ANTI_ALIAS_FLAG);

        @Override
        public void draw(Canvas c) {
            mPaint.setColor(BG);
            c.drawRect(getBounds(), mPaint);
        }

        @Override
        public void setAlpha(int alpha) {}

        @Override
        public void setColorFilter(android.graphics.ColorFilter cf) {}

        @Override
        public int getOpacity() {
            return android.graphics.PixelFormat.TRANSLUCENT;
        }
    }
}
