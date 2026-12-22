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
import android.widget.HorizontalScrollView;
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

    /** Its corner: 0 top right, 1 top left, 2 bottom right, 3 bottom left; RG Rotate fork: 4 top centre, a square display's default. */
    static int fpsCorner(android.content.Context c) {
        return prefs(c).getInt("fps_corner", Handheld.isSquare(c) ? 4 : 0);
    }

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
    // The look of the Nintendo Switch port's settings (MKDS_RE_NX): a dark panel, the sections listed on the left
    // with a cyan bar on the chosen one, rows with a title, a short line under it and their value in a dark box
    // ("<  value  >"), and the controls' hints along the bottom.
    private static final int BG = 0xff0a0f17, PANEL = 0xff111824, CARD = 0xff19212e, INK = 0xffffffff;
    private static final int INK_2 = 0xff8d98a8, HEADING = 0xff8d98a8, HAIRLINE = 0xff253041, PRESSED = 0xff243246;
    private static final int ACCENT = 0xff5fe0e6, GREEN = 0xff5fe0e6, SWITCH_OFF = 0xff0d131c, TRACK = 0xff0d131c;
    private static final int CHEVRON = 0xff5b6678, TAB_ON = 0xff1d2838;
    private static final String[] SECTIONS = {"Display", "Audio", "Controls & HUD", "Kart cheats", "Item cheats",
            "Character cheats", "Game", "Mods"};
    static final int SECTION_MODS = 7;

    private final Activity mActivity;
    private final Host mHost;
    private final FrameLayout mRoot;
    private final float mDp;
    private final LinearLayout mSidebar, mContent;
    private final ScrollView mScroll;
    private final TextView[] mTabs = new TextView[SECTIONS.length];
    private int mSection;
    private HorizontalScrollView mTabScroll; // compact: the tabs' row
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
        // of tabs above the settings, and the settings take the whole width.
        mCompact = Handheld.compactSettings(activity);
        LinearLayout panel = new LinearLayout(activity);
        panel.setOrientation(LinearLayout.VERTICAL);
        GradientDrawable panelBg = new GradientDrawable();
        panelBg.setCornerRadius(dp(16));
        panelBg.setColor(PANEL);
        panelBg.setStroke(Math.max(1, dp(1)), HAIRLINE);
        panel.setBackground(panelBg);
        panel.setClipToOutline(true);
        FrameLayout.LayoutParams panelLp = new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT);
        if (mCompact) panelLp.setMargins(dp(4), dp(4), dp(4), dp(4));
        else panelLp.setMargins(dp(28), dp(14), dp(28), dp(14));
        mRoot.addView(panel, panelLp);
        LinearLayout row = new LinearLayout(activity);
        row.setOrientation(mCompact ? LinearLayout.VERTICAL : LinearLayout.HORIZONTAL);
        panel.addView(row, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1));
        // The hints along the bottom, as on the Switch.
        View rule = new View(activity);
        rule.setBackgroundColor(HAIRLINE);
        panel.addView(rule, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, Math.max(1, dp(1))));
        TextView hints = new TextView(activity);
        hints.setText(hint("L / R", "Tabs") + "      " + hint("D-pad", "Navigate") + "      " + hint("A", "Change")
                + "      " + hint("B", "Resume"));
        hints.setTextColor(INK_2);
        hints.setTextSize(12);
        hints.setPadding(dp(20), dp(8), dp(20), dp(8));
        if (mCompact) {
            hints.setText("L / R  Tabs     D-pad  Navigate     A  Change     B  Resume");
            hints.setTextSize(11);
            hints.setGravity(Gravity.CENTER);
            hints.setSingleLine(true);
            hints.setPadding(dp(6), dp(5), dp(6), dp(5));
        }
        panel.addView(hints);

        // Sidebar: the title, the sections, and Close at the bottom.
        mSidebar = new LinearLayout(activity);
        mSidebar.setOrientation(mCompact ? LinearLayout.HORIZONTAL : LinearLayout.VERTICAL);
        if (mCompact) mSidebar.setPadding(dp(6), dp(6), dp(6), dp(4));
        else mSidebar.setPadding(dp(14), dp(18), dp(10), dp(12));
        TextView title = new TextView(activity);
        title.setText("Settings");
        title.setTextColor(INK);
        title.setTextSize(26);
        title.setTypeface(Typeface.create("sans-serif-light", Typeface.NORMAL));
        title.setPadding(dp(6), 0, 0, dp(10));
        if (!mCompact) mSidebar.addView(title);
        for (int i = 0; i < SECTIONS.length; i++) {
            final int index = i;
            TextView tab = new TextView(activity);
            tab.setText(SECTIONS[i]);
            tab.setTextSize(mCompact ? 13 : 16);
            tab.setTypeface(Typeface.create(Typeface.DEFAULT, Typeface.NORMAL));
            tab.setSingleLine(true);
            tab.setGravity(mCompact ? Gravity.CENTER : Gravity.CENTER_VERTICAL);
            tab.setPadding(dp(mCompact ? 11 : 10), 0, dp(mCompact ? 11 : 12), 0);
            tab.setFocusable(true);
            tab.setClickable(true);
            tab.setOnClickListener(v -> showSection(index));
            mTabs[i] = tab;
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(mCompact ? ViewGroup.LayoutParams.WRAP_CONTENT
                    : ViewGroup.LayoutParams.MATCH_PARENT, dp(mCompact ? 34 : 38));
            if (mCompact) lp.rightMargin = dp(2);
            else lp.bottomMargin = dp(2);
            mSidebar.addView(tab, lp);
        }
        TextView close = pill("Resume", true);
        close.setOnClickListener(v -> close());
        if (mCompact) {
            // The tabs scroll sideways (eight do not fit; showSection keeps the chosen one in view), Resume stays.
            LinearLayout top = new LinearLayout(activity);
            top.setGravity(Gravity.CENTER_VERTICAL);
            HorizontalScrollView tabScroll = mTabScroll = new HorizontalScrollView(activity);
            tabScroll.setHorizontalScrollBarEnabled(false);
            tabScroll.setHorizontalFadingEdgeEnabled(true);
            tabScroll.setFadingEdgeLength(dp(24));
            tabScroll.addView(mSidebar);
            top.addView(tabScroll, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1));
            close.setTextSize(13);
            LinearLayout.LayoutParams clp = new LinearLayout.LayoutParams(dp(72), dp(32));
            clp.setMargins(dp(4), 0, dp(6), 0);
            top.addView(close, clp);
            row.addView(top);
        } else {
        View spring = new View(activity);
        mSidebar.addView(spring, new LinearLayout.LayoutParams(1, 0, 1));
        LinearLayout.LayoutParams closeLp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, dp(40));
        closeLp.topMargin = dp(8);
        mSidebar.addView(close, closeLp);
        // On short displays the sidebar scrolls rather than squeezing its rows.
        ScrollView sideScroll = new ScrollView(activity);
        sideScroll.setFillViewport(true);
        sideScroll.setVerticalScrollBarEnabled(false);
        sideScroll.addView(mSidebar, new ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT));
        row.addView(sideScroll, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.MATCH_PARENT, 0.26f));
        View divider = new View(activity);
        divider.setBackgroundColor(HAIRLINE);
        LinearLayout.LayoutParams dlp = new LinearLayout.LayoutParams(Math.max(1, dp(1)),
                ViewGroup.LayoutParams.MATCH_PARENT);
        dlp.topMargin = dp(18);
        dlp.bottomMargin = dp(18);
        row.addView(divider, dlp);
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
                : new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.MATCH_PARENT, 0.74f));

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

    private static String hint(String key, String what) {
        return key + "   " + what;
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
        if (mSection == SECTION_MODS) showSection(SECTION_MODS);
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
        if (!mCompact) { // RG Rotate fork: compact: the selected tab names the section
        TextView large = new TextView(mActivity);
        large.setText(SECTIONS[index]);
        large.setTextSize(22);
        large.setTextColor(INK);
        large.setTypeface(Typeface.create("sans-serif-light", Typeface.NORMAL));
        large.setPadding(dp(4), 0, 0, dp(6));
        mContent.addView(large);
        }
        switch (index) {
            case 0: buildGraphics(); break;
            case 1: buildAudio(); break;
            case 2: buildControls(); break;
            case 3: buildKartCheats(); break;
            case 4: buildItemCheats(); break;
            case 5: buildCharacterCheats(); break;
            case 6: buildGame(); break;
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
        if (mTabScroll != null) mTabScroll.post(() -> // the chosen tab in the middle of the row, as far as it scrolls
                mTabScroll.smoothScrollTo(mTabs[index].getLeft() - (mTabScroll.getWidth() - mTabs[index].getWidth()) / 2, 0));
    }

    private void buildGraphics() {
        LinearLayout g = group("Display");
        segmented(g, "Frame rate", new String[] {"60 fps", "Display max"}, highFrameRate(mActivity) ? 1 : 0,
                i -> put("high_fps", i == 1));
        int[] scales = {0, 1, 2, 3, 4, 8};
        segmented(g, "3D resolution", new String[] {"Auto", "1×", "2×", "3×", "4×", "8×"},
                indexOf(scales, maxScale(mActivity)), i -> putInt("max_scale", scales[i]));
        segmented(g, "Textures", new String[] {"Original", "Smooth", "HD"}, textureFilter(mActivity),
                i -> putInt("texture_filter", i));
        segmented(g, "Screen layout", new String[] {"Widescreen", "Stacked", "Side by side", "Large top",
                "Large bottom", "Top only", "Bottom only", "Bottom inset", "Top inset"},
                prefs(mActivity).getInt("screen_layout", 0), i -> {
                    // RG Rotate fork: Fill is for one screen: its camera, taken at the start, changes with this too.
                    boolean refill = raceLayout(mActivity) == RACE_FILL
                            && (prefs(mActivity).getInt("screen_layout", 0) == 0) != (i == 0);
                    putInt("screen_layout", i);
                    if (refill) mHost.restartGame();
                });
        segmented(g, "Screen spacing", new String[] {"None", "Narrow", "Medium", "Wide"},
                prefs(mActivity).getInt("screen_gap", 0), i -> putInt("screen_gap", i));
        toggle(g, "Swap screens", "Reverse the top and bottom screens in DS layouts",
                prefs(mActivity).getBoolean("swap_screens", false), v -> put("swap_screens", v));
        segmented(g, "Menus", new String[] {"Both screens", "Touch screen", "One screen", "Stacked"}, menuScreens(mActivity),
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
        LinearLayout look = group("Race view");
        segmented(look, "Quality", new String[] {"DS", "High", "Ultra"}, Math.min(2, prefs(mActivity).getInt("quality", 0)),
                i -> putInt("quality", i));
        toggleByte(look, "First-person view", "Drive with the camera at the driver's eye level", 43);
        String[] fov = {"Normal", "+5%", "+10%", "+15%", "+20%", "+25%", "+30%"};
        segmentedByte(look, "Field of view", fov, 44);
        footnote("Display max draws extra frames between the game's own on 90, 120 and 144 Hz displays. 60 fps and a "
                + "lower 3D resolution save battery. High and Ultra quality add ray-traced sun shadows, ambient "
                + "occlusion, glow and smooth edges to races.");
    }

    private void buildAudio() {
        LinearLayout g = group("Volume");
        String[] levels = {"0%", "25%", "50%", "75%", "100%"};
        int master = Math.max(0, Math.min(4, (mActivity.getSharedPreferences("network",
                android.content.Context.MODE_PRIVATE).getInt("volume", 100) + 12) / 25));
        segmented(g, "Master volume", levels, master, i -> {
            mActivity.getSharedPreferences("network", android.content.Context.MODE_PRIVATE).edit()
                    .putInt("volume", i * 25).commit();
            Native.setGameVolume(i * 25);
            pushSettings();
        });
        // The game's own bytes: 0 for 100% ... 4 for silence.
        segmented(g, "Music volume", levels, 4 - Math.min(4, prefs(mActivity).getInt("music_volume", 0)),
                i -> putInt("music_volume", 4 - i));
        segmented(g, "Sound effects volume", levels, 4 - Math.min(4, prefs(mActivity).getInt("sound_volume", 0)),
                i -> putInt("sound_volume", 4 - i));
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
        toggle(g, "Drift button by the stick", "A second R beside the stick, for the steering thumb (move it with "
                + "Edit layout)", prefs(mActivity).getBoolean("stick_drift", false), v -> put("stick_drift", v));
        segmented(g, "Turbo button", new String[] {"Off", "On"}, Math.min(1, settingByte(mActivity, 47) & 3),
                i -> putByte(47, (settingByte(mActivity, 47) & ~3) | i));
        toggleBit(g, "Swap item and drift", "L drifts and R uses the item while driving", 47, 4);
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
        LinearLayout hud = group("Race HUD");
        int[] hudSizes = {0, 70, 100, 130};
        segmented(hud, "Map and ranking", new String[] {"Hidden", "S", "M", "L"},
                indexOf(hudSizes, hudSize(mActivity)), i -> putInt("hud_size", hudSizes[i]));
        segmented(hud, "Corner", new String[] {"↘", "↙", "↗", "↖"}, hudCorner(mActivity),
                i -> putInt("hud_corner", i));
        toggle(hud, "Ranking beside the map", "Off: the map alone (restarts the game)", showRanking(mActivity), v -> {
            put("show_ranking", v);
            mHost.restartGame();
        });
        toggleBit(hud, "Race timer", "The race clock under the lap counter", 45, 1);
        segmented(hud, "FPS counter position", Handheld.isSquare(mActivity)
                        ? new String[] {"Top right", "Top left", "Bottom right", "Bottom left", "Top centre"}
                        : new String[] {"Top right", "Top left", "Bottom right", "Bottom left"},
                fpsCorner(mActivity), i -> putInt("fps_corner", i));
        toggleBit(hud, "Speedometer", "Your speed while driving", 45, 2);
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

    private void buildKartCheats() {
        LinearLayout g = group("Your kart");
        toggleBit(g, "Permanent star", "Renew star power while racing", 33, 1);
        toggleBit(g, "No terrain slowdown", "Maintain speed on slower ground", 33, 2);
        toggleBit(g, "Easy mini-turbo", "Release a drift to get its boost immediately", 33, 4);
        toggleBit(g, "No spinouts", "Block spin reactions from hazards", 33, 8);
        toggleBit(g, "No lightning shrink", "Prevent lightning from shrinking your kart", 33, 16);
        toggleBit(g, "No Blooper ink", "Keep your view clear when a Blooper strikes", 33, 32);
        String[] speeds = new String[13];
        for (int i = 0; i < speeds.length; i++) speeds[i] = (100 + i * 25) + "%";
        segmentedByte(g, "Top speed", speeds, 36);
        toggleBit(g, "Moon jump", "Tap your drift button for a much higher hop", 33, 64);
        toggleBit(g, "Quick respawn", "Return to the track sooner after a fall", 33, 128);
        toggleBit(g, "Perfect rocket start", "Get the strongest boost when the race starts", 34, 1);
        toggleBit(g, "Always turbo", "Boost again when the current one ends", 34, 8);
        toggleBit(g, "Drive through traffic", "Pass through cars, buses and trucks", 34, 2);
        toggleBit(g, "Drive through racers", "Your kart passes through other racers", 34, 4);
        segmentedByte(g, "VS lap count", new String[] {"Course", "1", "2", "3", "4", "5"}, 37);
        footnote("Cheats apply to your kart in races on this device: not online and not with other consoles.");
    }

    private static final String[] ITEMS = {"Off", "Green Shell", "Red Shell", "Banana", "Fake Item Box", "Mushroom",
            "Triple Mushrooms", "Bob-omb", "Blue Shell", "Lightning", "Triple Green Shells", "Triple Bananas",
            "Triple Red Shells", "Star", "Golden Mushroom", "Bullet Bill", "Blooper", "Boo"};

    private void buildItemCheats() {
        LinearLayout g = group("Your items");
        toggleBit(g, "Infinite mushrooms", "Keep regular and triple mushrooms after use", 34, 16);
        toggleBit(g, "Instant roulette", "Skip the item box spin", 34, 32);
        segmentedByte(g, "Item box override", ITEMS, 38);
        segmentedByte(g, "Refill item", ITEMS, 39);
        toggleBit(g, "Rapid fire", "Hold the item button to use items repeatedly", 34, 64);
        toggleBit(g, "Longer Boo", "Double the duration of your Boo effect", 35, 1);
        toggleBit(g, "Longer Bullet Bill", "Keep Bullet Bill active for up to twice as long", 35, 2);
        toggleBit(g, "Blue shell shield", "Protect your kart from blue shell blasts", 35, 4);
        toggleBit(g, "Fast blue shells", "Your blue shells chase rivals faster", 35, 32);
        toggleBit(g, "Mega Bob-ombs", "Double the blast radius of your Bob-ombs", 35, 64);
        toggleBit(g, "Short Bob-omb fuse", "Detonate your Bob-ombs shortly after they land", 35, 128);
        LinearLayout cpu = group("CPU rivals");
        toggleBit(cpu, "No CPU items", "CPU rivals skip item boxes", 34, 128);
        segmentedByte(cpu, "CPU item boxes", ITEMS, 40);
    }

    private void buildCharacterCheats() {
        LinearLayout g = group("Size");
        String[] sizes = {"100%", "50%", "75%", "125%", "150%", "200%"};
        segmentedByte(g, "Player size", sizes, 41);
        segmentedByte(g, "CPU size", sizes, 42);
        toggleBit(g, "Bouncing Yaris", "Squash and stretch player and CPU karts as they bounce", 35, 8);
        LinearLayout done = group("Progress");
        toggleBit(done, "100% completed", "Unlock everything in solo menus. Keeps your save intact.", 35, 16);
        LinearLayout sg = group("Shy Guy");
        int[] rows = {3, 0, 1, 2, 4, 5, 6, 7};
        segmented(sg, "Colour in races", new String[] {"Red", "Green", "Blue", "Yellow", "Black", "Light blue", "Pink",
                "White"}, indexOf(rows, shyGuyColour(mActivity)), i -> {
                    putInt("shy_guy_colour", rows[i]);
                    mHost.restartGame();
                });
        toggle(sg, "Shy Guy among the CPU rivals", "When every character is unlocked",
                prefs(mActivity).getBoolean("cpu_shy_guy", true), v -> put("cpu_shy_guy", v));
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
        toggleByte(g, "Random seed from the clock", "The random course and the CPU picks change on each start "
                + "(read at the start; off: as on the DS)", 46);
        LinearLayout look = group("App icon");
        segmented(look, "Icon", new String[] {"Original", "Fan art"}, appIcon(mActivity), i -> setAppIcon(mActivity, i));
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
                + "used. Courses, cups and menus a mod adds with its own code are not, except CTGP Nitro 1.1.0's cups "
                + "and arenas (R on the cup and stage screens): the game's code "
                + "here is the port's. Each mod has its own save file. Touch and hold a mod to remove it.");
    }

    private void chooseMod(String name) {
        if (name.equals(Mods.active(mActivity))) return;
        Mods.setActive(mActivity, name);
        showSection(SECTION_MODS);
        mHost.onModChosen();
    }

    private void confirmRemove(String name) {
        new android.app.AlertDialog.Builder(mActivity)
                .setTitle("Remove " + name + "?")
                .setMessage("Its save file is kept.")
                .setPositiveButton("Remove", (d, w) -> {
                    boolean wasActive = name.equals(Mods.active(mActivity));
                    Mods.remove(mActivity, name);
                    showSection(SECTION_MODS);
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
        pushSettings();
    }

    private void putInt(String key, int value) {
        prefs(mActivity).edit().putInt(key, value).commit();
        pushSettings();
    }

    // The port's raw setting bytes (33.. : cheats, race view, HUD), kept as "b<index>" and sent to the game at once.
    static int settingByte(android.content.Context c, int index) { return prefs(c).getInt("b" + index, 0); }

    private void putByte(int index, int value) {
        prefs(mActivity).edit().putInt("b" + index, value & 0xff).commit();
        pushSettings();
    }

    private void pushSettings() {
        Native.setSettings(GameSettings.bytes(mActivity, prefs(mActivity).getInt("language",
                MainActivity.gameLanguage())));
        mHost.onOptionsChanged();
    }

    private void toggleByte(LinearLayout card, String title, String subtitle, int index) {
        toggle(card, title, subtitle, settingByte(mActivity, index) != 0, v -> putByte(index, v ? 1 : 0));
    }

    private void toggleBit(LinearLayout card, String title, String subtitle, int index, int bit) {
        toggle(card, title, subtitle, (settingByte(mActivity, index) & bit) != 0, v -> {
            int b = settingByte(mActivity, index);
            putByte(index, v ? b | bit : b & ~bit);
        });
    }

    private void segmentedByte(LinearLayout card, String title, String[] options, int index) {
        segmented(card, title, options, Math.min(options.length - 1, settingByte(mActivity, index)),
                i -> putByte(index, i));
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
        GradientDrawable fill = new GradientDrawable();
        fill.setCornerRadius(dp(6));
        fill.setColor(TAB_ON);
        GradientDrawable bar = new GradientDrawable();
        bar.setCornerRadius(dp(2));
        bar.setColor(ACCENT);
        android.graphics.drawable.LayerDrawable bg = new android.graphics.drawable.LayerDrawable(
                new Drawable[] {fill, bar});
        bg.setLayerInset(1, 0, dp(9), 0, dp(9));
        bg.setLayerWidth(1, dp(3));
        bg.setAlpha(0);
        tab.setBackground(new RippleDrawable(ColorStateList.valueOf(0x22ffffff), bg, maskOf(dp(6))));
        if (selected) {
            ValueAnimator a = ValueAnimator.ofInt(0, 255);
            a.setDuration(200);
            a.addUpdateListener(an -> bg.setAlpha((int) an.getAnimatedValue()));
            a.start();
        }
        tab.setTextColor(selected ? ACCENT : 0xffc9d1dc);
        tab.setTypeface(Typeface.create(Typeface.DEFAULT, Typeface.NORMAL));
    }

    private TextView pill(String text, boolean strong) {
        TextView t = new TextView(mActivity);
        t.setText(text);
        t.setTextSize(15);
        t.setTypeface(Typeface.create(Typeface.DEFAULT, Typeface.BOLD));
        t.setGravity(Gravity.CENTER);
        t.setTextColor(strong ? 0xff0a0f17 : ACCENT);
        GradientDrawable bg = new GradientDrawable();
        bg.setCornerRadius(dp(8));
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
            h.setPadding(dp(6), mContent.getChildCount() <= 1 ? dp(4) : dp(16), 0, dp(6));
            mContent.addView(h);
        } else {
            View gap = new View(mActivity);
            mContent.addView(gap, new LinearLayout.LayoutParams(1, dp(16)));
        }
        LinearLayout card = new LinearLayout(mActivity);
        card.setOrientation(LinearLayout.VERTICAL);
        GradientDrawable bg = new GradientDrawable();
        bg.setCornerRadius(dp(8));
        bg.setColor(0x00000000);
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
        LinearLayout row = new LinearLayout(mActivity);
        row.setOrientation(LinearLayout.HORIZONTAL);
        row.setGravity(Gravity.CENTER_VERTICAL);
        row.setMinimumHeight(dp(46));
        row.setPadding(dp(14), dp(5), dp(8), dp(5));
        LinearLayout.LayoutParams rlp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT);
        rlp.bottomMargin = dp(6);
        card.addView(row, rlp);
        return row;
    }

    private LinearLayout labels(LinearLayout row, String title, String subtitle) {
        LinearLayout box = new LinearLayout(mActivity);
        box.setOrientation(LinearLayout.VERTICAL);
        TextView t = new TextView(mActivity);
        t.setText(title);
        t.setTextSize(15);
        t.setTextColor(INK);
        t.setTypeface(Typeface.create(Typeface.DEFAULT, Typeface.NORMAL));
        t.setSingleLine(true);
        t.setEllipsize(TextUtils.TruncateAt.END);
        box.addView(t);
        if (subtitle != null) {
            TextView s = new TextView(mActivity);
            s.setText(subtitle);
            s.setTextSize(11);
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
        row.addView(seg, new LinearLayout.LayoutParams(dp(mCompact ? 150 : 170), dp(32)));
        rowFeedback(row, () -> seg.choose((seg.mSelected + 1) % options.length));
    }

    private void toggle(LinearLayout card, String title, String subtitle, boolean on, Flip flip) {
        LinearLayout row = rowIn(card);
        labels(row, title, subtitle);
        Switch sw = new Switch(on);
        row.addView(sw, new LinearLayout.LayoutParams(dp(mCompact ? 110 : 170), dp(32)));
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
        states.addState(new int[] {android.R.attr.state_pressed}, roundFill(PRESSED, 0));
        states.addState(new int[] {android.R.attr.state_focused}, roundFill(TAB_ON, ACCENT));
        states.addState(new int[0], roundFill(CARD, 0));
        row.setBackground(states);
        row.setFocusable(true);
        row.setClickable(true);
        row.setOnClickListener(v -> run.run());
    }

    private Drawable roundFill(int color, int stroke) {
        GradientDrawable d = new GradientDrawable();
        d.setCornerRadius(dp(8));
        d.setColor(color);
        if (stroke != 0) d.setStroke(dp(1.5f), stroke);
        return d;
    }

    // ---------------------------------------------------------------------------------------- controls
    /** A choice as on the Switch: the value in a dark box between two arrows; the arrows (or left / right) change it. */
    private final class Segmented extends View {
        private final String[] mOptions;
        private final Pick mPick;
        int mSelected;
        private float mSlide; // -1..1 while the new value slides in
        private final Paint mBox = new Paint(Paint.ANTI_ALIAS_FLAG), mText = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final RectF mRect = new RectF();

        Segmented(String[] options, int selected, Pick pick) {
            super(mActivity);
            mOptions = options;
            mPick = pick;
            mSelected = Math.max(0, Math.min(selected, options.length - 1));
            mText.setTextAlign(Paint.Align.CENTER);
            mText.setTextSize(dp(13));
            setFocusable(true);
            setClickable(true);
            setOnClickListener(v -> choose((mSelected + 1) % mOptions.length)); // A with a gamepad: next
            setOnKeyListener((v, code, e) -> {
                if (e.getAction() != KeyEvent.ACTION_DOWN) return false;
                if (code == KeyEvent.KEYCODE_DPAD_LEFT) {
                    choose((mSelected + mOptions.length - 1) % mOptions.length);
                    return true;
                }
                if (code == KeyEvent.KEYCODE_DPAD_RIGHT) {
                    choose((mSelected + 1) % mOptions.length);
                    return true;
                }
                return false;
            });
        }

        void choose(int index) {
            if (index == mSelected) return;
            float from = index > mSelected ? 1f : -1f;
            ValueAnimator a = ValueAnimator.ofFloat(from, 0f);
            a.setDuration(180);
            a.setInterpolator(new DecelerateInterpolator());
            a.addUpdateListener(an -> {
                mSlide = (float) an.getAnimatedValue();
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
                if (e.getX() < getWidth() * 0.3f) choose((mSelected + mOptions.length - 1) % mOptions.length);
                else choose((mSelected + 1) % mOptions.length);
            }
            return true;
        }

        @Override
        protected void onDraw(Canvas c) {
            float w = getWidth(), h = getHeight(), r = dp(6);
            mBox.setColor(TRACK);
            mRect.set(0, 0, w, h);
            c.drawRoundRect(mRect, r, r, mBox);
            float y = h / 2 - (mText.descent() + mText.ascent()) / 2;
            if (mOptions.length > 1) {
                mText.setColor(ACCENT);
                mText.setTypeface(Typeface.DEFAULT);
                c.drawText("<", dp(14), y, mText);
                c.drawText(">", w - dp(14), y, mText);
            }
            c.save();
            c.clipRect(dp(26), 0, w - dp(26), h);
            mText.setColor(INK);
            mText.setAlpha((int) (255 * (1 - Math.abs(mSlide))));
            // RG Rotate fork: a value wider than its box is drawn smaller to fit.
            float room = w - dp(54), wide = mText.measureText(mOptions[mSelected]);
            if (wide > room) mText.setTextSize(Math.max(dp(8), dp(13) * room / wide));
            c.drawText(mOptions[mSelected], w / 2 + mSlide * dp(24), y, mText);
            mText.setTextSize(dp(13));
            mText.setAlpha(255);
            c.restore();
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

    /** On / Off as on the Switch: the word in a dark box, cyan when on. */
    private final class Switch extends View {
        boolean on;
        private final Paint mPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final RectF mRect = new RectF();

        Switch(boolean on) {
            super(mActivity);
            this.on = on;
            mPaint.setTextAlign(Paint.Align.CENTER);
            mPaint.setTextSize(dp(13));
        }

        void set(boolean value) {
            on = value;
            invalidate();
            performHapticFeedback(android.view.HapticFeedbackConstants.CLOCK_TICK);
        }

        @Override
        protected void onDraw(Canvas c) {
            float w = getWidth(), h = getHeight(), r = dp(6);
            mPaint.setColor(SWITCH_OFF);
            mRect.set(0, 0, w, h);
            c.drawRoundRect(mRect, r, r, mPaint);
            mPaint.setColor(on ? ACCENT : INK_2);
            float y = h / 2 - (mPaint.descent() + mPaint.ascent()) / 2;
            c.drawText(on ? "On" : "Off", w / 2, y, mPaint);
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
