package com.mkds.port;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.util.SparseArray;
import android.view.HapticFeedbackConstants;
import android.view.MotionEvent;
import android.view.View;

/**
 * Screen layout and touch controls for playing on a phone in landscape.
 *
 * The game fills the display (gl/present.c): in races the race view with the map in a corner; elsewhere the two
 * screens side by side, the touch screen on the right, where touches go.
 * Controls:
 *  - left half: a floating stick that appears where the thumb lands and stays with that finger (the D-pad);
 *  - right side: a big A with R right above it (one thumb between them holds both: accelerate and drift), B, L (item),
 *    X and Y; a finger can slide from button to button;
 *  - top: SELECT, START, the options and, outside races, NET (the network settings: local or online play);
 *    with voice chat on, MIC (the microphone on or off).
 * Outside races the game's buttons and the stick are not shown (the menus are touched); touches on the touch
 * screen go to the game as stylus input.
 */
final class ControlsView extends View {
    private static final class Button {
        final int bits;
        String label;
        float x, y, r;

        Button(int bits, String label) {
            this.bits = bits;
            this.label = label;
        }

        boolean hit(float px, float py, float scale) {
            float dx = px - x, dy = py - y, rr = r * scale;
            return dx * dx + dy * dy <= rr * rr;
        }
    }

    private static final int NET = 1 << 29;  // not a DS button: opens the network settings
    private static final int MIC = 1 << 28;  // not a DS button: the voice chat's microphone
    private static final int OPT = 1 << 26; // not a DS button: the options screen
    private static final int OWN = NET | MIC | OPT;

    private final Button mA = new Button(Native.A, "A"), mB = new Button(Native.B, "B"), mX = new Button(Native.X, "X"),
            mY = new Button(Native.Y, "Y"), mL = new Button(Native.L, "L"), mR = new Button(Native.R, "R"),
            mStart = new Button(Native.START, "START"), mSelect = new Button(Native.SELECT, "SELECT"),
            mNet = new Button(NET, "NET"), mMic = new Button(MIC, "MIC"), mOpt = new Button(OPT, "⚙");
    // A and B in the menus of local and online play (their errors ask for A): at the corner of the top screen's part.
    private final Button mMenuA = new Button(Native.A, "A"), mMenuB = new Button(Native.B, "B");
    // A second drift button beside the stick (issue #100, Settings → Controls): R for the steering thumb.
    private final Button mStickDrift = new Button(Native.R, "DRIFT");
    // The Settings' Turbo button (Controls & HUD): a boost while held, in races.
    private final Button mTurbo = new Button(Native.TURBO, "TURBO");
    private boolean mTurboOn;
    private final Button[] mButtons = {mA, mB, mX, mY, mL, mR, mStickDrift, mTurbo, mStart, mSelect, mNet, mMic, mOpt, mMenuA,
            mMenuB};
    private boolean mStickDriftOn;
    private Runnable mOnNetwork, mOnMic, mOnOptions;
    // From the options screen (OptionsScreen): see applyOptions.
    private boolean mFixedStick = true, mTouchAlways, mAutoAccel, mBigDrift, mHaptics = true;
    private int mSteering; // 0 stick, 1 D-pad (the fixed base drawn as a cross), 2 tilt (and the stick)
    private int mMenuButtons; // outside races: 0 none, 1 L and R, 2 every game button and the stick
    private float mSizeScale = 1f, mOpacity = 1f;
    private long mAReleaseUntil; // auto-accelerate: A let go briefly when the A button is touched (a fresh press)
    private boolean mOnline, mVoice, mMicOn;
    private int mPlayers; // online in the room, this phone included; 0 = not known yet, -1 = the server is silent
    private String mPlayerNames = ""; // the others' names

    // What each finger does, by pointer id.
    private static final int ROLE_BUTTONS = 0, ROLE_STICK = 1, ROLE_STYLUS = 2, ROLE_NONE = 3;

    private static final class Finger {
        int role;
        float x0, y0, x, y;
        int part = -1; // the touch screen's part it touches (one screen's menus show it in parts)
    }

    private final SparseArray<Finger> mFingers = new SparseArray<>();
    private boolean mNetShown;
    private boolean mRace; // the game shows a race: its buttons and the stick are there
    private final Runnable mWatchRace = new Runnable() {
        @Override
        public void run() {
            boolean race = buttonsShown();
            if (race != mRace) {
                mRace = race;
                mFingers.clear();
                mTouchButtons = 0;
                send();
                invalidate();
            }
            boolean net = Native.isNet();
            if (net != mNetShown) { // A and B in the menus of local and online play
                mNetShown = net;
                invalidate();
            }
            if (mAutoAccel || mSteering == 2) send(); // A follows races starting and ending
            postDelayed(this, 200);
        }
    };
    private int mWidth, mHeight;
    private float mUnit;
    private final Paint mFill = new Paint(Paint.ANTI_ALIAS_FLAG), mText = new Paint(Paint.ANTI_ALIAS_FLAG),
            mRing = new Paint(Paint.ANTI_ALIAS_FLAG);
    private int mTouchButtons, mPadButtons, mStickButtons;
    private boolean mTouching;
    private int mTouchX, mTouchY;
    // Dual-screen devices (DualScreen): the top screen alone here, the touch screen touched on the second display.
    private boolean mDual, mExtTouching;
    private int mExtX, mExtY;

    void setDual(boolean dual) {
        mDual = dual;
        if (mWidth > 0) layoutScreens(mWidth, mHeight);
    }

    /** A touch on the second display's touch screen (DS pixels). */
    void setExternalTouch(boolean touching, int x, int y) {
        mExtTouching = touching;
        mExtX = x;
        mExtY = y;
        send();
    }

    ControlsView(Context context) {
        super(context);
        readOptions();
        post(mWatchRace);
        mText.setColor(0xc0ffffff);
        mText.setTextAlign(Paint.Align.CENTER);
        mText.setFakeBoldText(true);
        mRing.setStyle(Paint.Style.STROKE);
        mRing.setColor(0x60ffffff);
    }

    private void readOptions() {
        Context c = getContext();
        mTouchAlways = OptionsScreen.touchAlways(c);
        mSettingsButton = OptionsScreen.settingsButton(c);
        mAutoAccel = OptionsScreen.autoAccelerate(c);
        mBigDrift = OptionsScreen.bigDrift(c);
        mStickDriftOn = OptionsScreen.prefs(c).getBoolean("stick_drift", false);
        mAnalog = OptionsScreen.prefs(c).getBoolean("analog_steer", false);
        mTurboOn = (OptionsScreen.settingByte(c, 47) & 3) != 0;
        mSteering = OptionsScreen.steering(c);
        mFixedStick = OptionsScreen.fixedStick(c) || mSteering == 1; // the D-pad has a place of its own
        updateTilt();
        mHaptics = OptionsScreen.haptics(c);
        mMenuButtons = OptionsScreen.menuButtons(c);
        mSizeScale = OptionsScreen.buttonSizePercent(c) / 100f;
        mOpacity = OptionsScreen.buttonOpacityPercent(c) / 100f;
    }

    /** The options screen changed something: read the options again and lay out anew. */
    void applyOptions() {
        readOptions();
        if (mWidth > 0) layoutScreens(mWidth, mHeight);
        send();
    }

    /** What the options button does. */
    void setOnOptions(Runnable r) {
        mOnOptions = r;
    }

    // The DS screens' places in the Switch port's layouts (Settings → Display → Screen layout): 0 stacked, 1 side by
    // side, 2 large top, 3 large bottom, 4 top only, 5 bottom only, 6 bottom inset, 7 top inset; gap 0 none, 1 narrow,
    // 2 medium, 3 wide. Each screen in its 4:3 proportions.
    private static void fitScreen(int[] r, int at, int x, int y, int w, int h) {
        int sh = Math.min(h, w * 3 / 4), sw = sh * 4 / 3;
        r[at] = x + (w - sw) / 2;
        r[at + 1] = y + (h - sh) / 2;
        r[at + 2] = sw;
        r[at + 3] = sh;
    }

    static int[] classicLayout(int mode, int gapSetting, int width, int height) {
        int[] r = new int[8];
        int[] gaps = {0, 12, 24, 40};
        int gap = gaps[Math.max(0, Math.min(3, gapSetting))] * width / 1280;
        if (mode == 4 || mode == 5) {
            fitScreen(r, mode == 5 ? 4 : 0, 0, 0, width, height);
        } else if (mode == 6 || mode == 7) {
            int main = mode == 7 ? 4 : 0, inset = mode == 7 ? 0 : 4;
            fitScreen(r, main, 0, 0, width, height);
            int iw = r[main + 2] / 3, ih = iw * 3 / 4, g = Math.max(gap, width / 100);
            fitScreen(r, inset, r[main] + r[main + 2] - iw - g, r[main + 1] + r[main + 3] - ih - g, iw, ih);
        } else if (mode == 0) {
            int split = (height - gap) / 2;
            fitScreen(r, 0, 0, 0, width, split);
            fitScreen(r, 4, 0, split + gap, width, height - split - gap);
        } else {
            int split = mode == 1 ? width / 2 : width * 2 / 3;
            int large = mode == 3 ? 4 : 0, small = mode == 3 ? 0 : 4;
            fitScreen(r, large, gap, 0, split - 2 * gap, height);
            fitScreen(r, small, split, 0, width - split - gap, height);
        }
        return r;
    }

    void layoutScreens(int w, int h) {
        mWidth = w;
        mHeight = h;
        float u = mUnit = Math.min(h / 8f, w / 15f);
        int layout = OptionsScreen.prefs(getContext()).getInt("screen_layout", 0);
        Native.setWideAspect(layout == 0 || mDual ? (float) w / h : 4f / 3f);
        if (mDual) Native.setLayout(0, 0, w, h, 0, 0, 0, 0); // the top screen only: the other is on the second display
        else if (layout == 0) Native.setLayout(0, 0, w, h, 0, 0, w, h); // the same rectangle twice: one screen
        else {
            int[] r = classicLayout(layout - 1, OptionsScreen.prefs(getContext()).getInt("screen_gap", 0), w, h);
            if (OptionsScreen.prefs(getContext()).getBoolean("swap_screens", false)) {
                for (int i = 0; i < 4; i++) {
                    int t = r[i];
                    r[i] = r[i + 4];
                    r[i + 4] = t;
                }
            }
            Native.setLayout(r[0], r[1], r[2], r[3], r[4], r[5], r[6], r[7]);
        }

        float b = u * mSizeScale; // the game's buttons, at the chosen size
        if (mBigDrift) {
            // A in the corner, a large R to its left (with auto-accelerate the thumb rests there); B above A, L above R.
            place(mA, w - b * 1.45f, h - b * 1.45f, b * 0.9f);
            place(mR, w - b * 3.75f, h - b * 1.55f, b * 1.15f);
            place(mB, w - b * 1.45f, h - b * 3.35f, b * 0.75f);
            place(mL, w - b * 3.75f, h - b * 3.75f, b * 0.75f);
            place(mX, w - b * 2.6f, h - b * 4.9f, b * 0.5f);
            place(mY, w - b * 5.75f, h - b * 2.8f, b * 0.5f);
        } else {
            // Right hand: A big, R above it, close enough for one thumb to cover both; B to the left of A; L and X/Y
            // above B.
            place(mA, w - b * 1.45f, h - b * 1.55f, b * 0.95f);
            place(mR, w - b * 1.45f, h - b * 3.5f, b * 0.9f);
            place(mB, w - b * 3.45f, h - b * 1.1f, b * 0.75f);
            place(mL, w - b * 3.45f, h - b * 2.9f, b * 0.7f);
            place(mX, w - b * 3.1f, h - b * 4.55f, b * 0.5f);
            place(mY, w - b * 4.75f, h - b * 2.0f, b * 0.5f);
        }
        // Top: SELECT, START, swap.
        place(mSelect, w / 2f - u * 1.3f, u * 0.4f, u * 0.38f);
        place(mStart, w / 2f + u * 1.3f, u * 0.4f, u * 0.38f);
        place(mOpt, w / 2f + u * 2.6f, u * 0.4f, u * 0.38f);
        place(mNet, w / 2f - u * 2.6f, u * 0.4f, u * 0.38f);
        place(mMic, w / 2f - u * 3.6f, u * 0.4f, u * 0.38f);
        place(mMenuA, w / 2f - u * 1.1f, h - u * 1.2f, u * 0.75f);
        place(mMenuB, w / 2f - u * 2.75f, h - u * 0.9f, u * 0.6f);
        place(mStick, u * 2.3f, h - u * 2.3f, u * 1.4f * mSizeScale);
        place(mTurbo, w - b * 1.45f, h - b * 5.3f, b * 0.55f);
        place(mStickDrift, u * 2.3f + u * 2.35f * mSizeScale, h - u * 2.3f - u * 1.55f * mSizeScale, b * 0.62f);
        applyCustomLayout();
        mText.setTextSize(u * 0.42f);
        mRing.setStrokeWidth(u * 0.06f);
        invalidate();
    }

    // ------------------------------------------------------------------------------------------ layout editor
    // The game's buttons can be moved and resized (Options > Controls > Edit layout): each one's place is kept in the
    // preferences as "layout_<label>" = x/width, y/height, radius/height, so that it fits any display; Reset removes
    // them all (the layout above comes back).
    // The stick: a fixed base (its place and size are the "STICK" button's, editable like the others).
    private final Button mStick = new Button(0, "STICK");
    private final Button[] mEditable = {mA, mB, mX, mY, mL, mR, mStickDrift, mTurbo, mStart, mSelect, mStick};
    private boolean mEditing;
    private Runnable mOnEditDone;
    private Button mSelected;
    private float mGrabDx, mGrabDy, mPinchStart, mPinchRadius;
    private final RectF[] mTools = {new RectF(), new RectF(), new RectF(), new RectF(), new RectF()};
    private static final String[] TOOL_LABELS = {"−", "+", "Reset", "Cancel", "Save"};

    private void applyCustomLayout() {
        android.content.SharedPreferences prefs = OptionsScreen.prefs(getContext());
        for (Button b : mEditable) {
            String v = prefs.getString("layout_" + b.label, null);
            if (v == null) continue;
            String[] parts = v.split(",");
            if (parts.length != 3) continue;
            try {
                b.x = Float.parseFloat(parts[0]) * mWidth;
                b.y = Float.parseFloat(parts[1]) * mHeight;
                b.r = Float.parseFloat(parts[2]) * mHeight;
            } catch (NumberFormatException ignored) {
            }
        }
    }

    boolean isEditing() {
        return mEditing;
    }

    /** Back while editing: the editor closes without saving. */
    void cancelEditing() {
        if (mEditing) stopEditing(false);
    }

    /** Shows the layout editor; done runs when it is closed (saved or not). */
    void startEditing(Runnable done) {
        mEditing = true;
        mOnEditDone = done;
        mSelected = mA;
        mFingers.clear();
        mTouchButtons = 0;
        send();
        invalidate();
    }

    private void stopEditing(boolean save) {
        if (save) {
            android.content.SharedPreferences.Editor ed = OptionsScreen.prefs(getContext()).edit();
            for (Button b : mEditable) {
                ed.putString("layout_" + b.label, (b.x / mWidth) + "," + (b.y / mHeight) + "," + (b.r / mHeight));
            }
            ed.apply();
        }
        mEditing = false;
        layoutScreens(mWidth, mHeight); // saved places, or the ones before
        if (mOnEditDone != null) mOnEditDone.run();
    }

    private void resetLayout() {
        android.content.SharedPreferences.Editor ed = OptionsScreen.prefs(getContext()).edit();
        for (Button b : mEditable) ed.remove("layout_" + b.label);
        ed.apply();
        layoutScreens(mWidth, mHeight);
    }

    private boolean editTouch(MotionEvent e) {
        int action = e.getActionMasked();
        if (action == MotionEvent.ACTION_DOWN) {
            float x = e.getX(), y = e.getY();
            for (int i = 0; i < mTools.length; i++) {
                if (!mTools[i].contains(x, y)) continue;
                performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
                switch (i) {
                    case 0: if (mSelected != null) mSelected.r = Math.max(mUnit * 0.3f, mSelected.r * 0.9f); break;
                    case 1: if (mSelected != null) mSelected.r = Math.min(mUnit * 2.2f, mSelected.r * 1.1f); break;
                    case 2: resetLayout(); break;
                    case 3: stopEditing(false); return true;
                    default: stopEditing(true); return true;
                }
                invalidate();
                return true;
            }
            mSelected = null;
            float best = Float.MAX_VALUE;
            for (Button b : mEditable) { // the nearest button under the finger
                float d = (float) Math.hypot(x - b.x, y - b.y);
                if (d <= Math.max(b.r, mUnit * 0.6f) && d < best) {
                    best = d;
                    mSelected = b;
                }
            }
            if (mSelected != null) {
                mGrabDx = mSelected.x - x;
                mGrabDy = mSelected.y - y;
                performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
            }
        } else if (action == MotionEvent.ACTION_POINTER_DOWN && mSelected != null && e.getPointerCount() == 2) {
            mPinchStart = (float) Math.hypot(e.getX(0) - e.getX(1), e.getY(0) - e.getY(1));
            mPinchRadius = mSelected.r;
        } else if (action == MotionEvent.ACTION_MOVE && mSelected != null) {
            if (e.getPointerCount() >= 2 && mPinchStart > 0) { // two fingers: size
                float d = (float) Math.hypot(e.getX(0) - e.getX(1), e.getY(0) - e.getY(1));
                mSelected.r = Math.max(mUnit * 0.3f, Math.min(mUnit * 2.2f, mPinchRadius * d / mPinchStart));
            } else if (e.getPointerCount() == 1) { // one finger: place, kept on the display
                mSelected.x = Math.max(mSelected.r, Math.min(mWidth - mSelected.r, e.getX() + mGrabDx));
                mSelected.y = Math.max(mSelected.r, Math.min(mHeight - mSelected.r, e.getY() + mGrabDy));
            }
        } else if (action == MotionEvent.ACTION_POINTER_UP || action == MotionEvent.ACTION_UP) {
            mPinchStart = 0;
        }
        invalidate();
        return true;
    }

    private void drawEditor(Canvas c) {
        c.drawColor(0x99000814);
        // A faint grid helps line the buttons up.
        Paint grid = new Paint();
        grid.setColor(0x14ffffff);
        for (float gx = mUnit; gx < mWidth; gx += mUnit) c.drawLine(gx, 0, gx, mHeight, grid);
        for (float gy = mUnit; gy < mHeight; gy += mUnit) c.drawLine(0, gy, mWidth, gy, grid);
        mText.setTextAlign(Paint.Align.CENTER);
        for (Button b : mEditable) {
            boolean sel = b == mSelected;
            mFill.setColor(sel ? 0xb0e60012 : 0x70ffffff);
            c.drawCircle(b.x, b.y, b.r, mFill);
            mRing.setColor(sel ? 0xffffd21f : 0xc0ffffff);
            mRing.setAlpha(0xff);
            c.drawCircle(b.x, b.y, b.r, mRing);
            float size = mText.getTextSize();
            if (b.label.length() > 2) mText.setTextSize(b.r * 0.55f);
            mText.setAlpha(0xff);
            c.drawText(b.label, b.x, b.y - (mText.descent() + mText.ascent()) / 2, mText);
            mText.setTextSize(size);
        }
        mRing.setColor(0x60ffffff);
        // Toolbar, top centre: − + Reset Cancel Save.
        float th = mUnit * 0.8f, tw = mUnit * 1.6f, small = mUnit * 0.8f, gap = mUnit * 0.2f;
        float total = small * 2 + tw * 3 + gap * 4, x = (mWidth - total) / 2, y = mUnit * 0.9f;
        Paint pill = new Paint(Paint.ANTI_ALIAS_FLAG);
        for (int i = 0; i < mTools.length; i++) {
            float wdt = i < 2 ? small : tw;
            mTools[i].set(x, y, x + wdt, y + th);
            pill.setColor(i == 4 ? 0xffe60012 : i == 2 ? 0xff3a3f4a : 0xe6ffffff);
            c.drawRoundRect(mTools[i], th / 2, th / 2, pill);
            mText.setColor(i == 4 || i == 2 ? 0xffffffff : 0xff11151c);
            float size = mText.getTextSize();
            mText.setTextSize(th * 0.42f);
            c.drawText(TOOL_LABELS[i], mTools[i].centerX(), mTools[i].centerY() - (mText.descent() + mText.ascent()) / 2,
                    mText);
            mText.setTextSize(size);
            x += wdt + gap;
        }
        mText.setColor(0xc0ffffff);
        float size = mText.getTextSize();
        mText.setTextSize(mUnit * 0.3f);
        c.drawText("Drag a button to move it · pinch or − / + to resize", mWidth / 2f, y + th + mUnit * 0.55f, mText);
        mText.setTextSize(size);
    }

    private static void place(Button b, float x, float y, float r) {
        b.x = x;
        b.y = y;
        b.r = r;
    }

    private int mPulseButtons;
    private boolean mGamepadMode; // a gamepad is connected: the on-screen buttons and stick are hidden

    /** What the NET button does. */
    void setOnNetwork(Runnable r) {
        mOnNetwork = r;
    }

    /** Online play is set up: the NET button shows it. */
    void setOnline(boolean online) {
        mOnline = online;
        invalidate();
    }

    /** How many players are online in the room (OnlinePresence): shown next to NET. */
    void setPlayers(int players, String names) {
        mPlayers = players;
        mPlayerNames = names;
        invalidate();
    }

    /** What the MIC button does. */
    void setOnMic(Runnable r) {
        mOnMic = r;
    }

    /** Voice chat is running (the MIC button is there), with the microphone on or off. */
    void setVoice(boolean voice, boolean micOn) {
        mVoice = voice;
        mMicOn = micOn;
        invalidate();
    }

    // The buttons of the game are hidden with a gamepad (not the screen buttons); NET is hidden during races, MIC
    // without voice chat.
    private boolean mSettingsButton;

    /** The game's buttons are there: in races, and in the Test scene, which has nothing to touch. */
    private static boolean buttonsShown() {
        return Native.isRace() || Native.isTestScene();
    }

    private boolean hidden(Button b, boolean race) {
        // The settings are in the game's own Options menu (Options > Settings); the gear is optional (issue #67).
        if (b == mOpt) return !mSettingsButton;
        if (b == mTurbo) return !race || !mTurboOn || (mGamepadMode && !mTouchAlways);
        if (b == mStickDrift) return !race || !mStickDriftOn || mSteering == 2 || (mGamepadMode && !mTouchAlways);
        if (b == mMenuA || b == mMenuB) return race || !Native.isNet() || (mGamepadMode && !mTouchAlways);
        if (b.bits == MIC) return !mVoice;
        if (b.bits == NET) return race;
        if ((b.bits & OWN) != 0 || b.bits == Native.START || b.bits == Native.SELECT) return mGamepadMode && !mTouchAlways
                && b.bits != OPT;
        if (mGamepadMode && !mTouchAlways) return true;
        if (race && mSteering == 2) return b != mL && b != mR; // tilt: the wheel, L and R
        if (race) return false; // the game's buttons: in races
        // In menus, if chosen (mods whose menus use L and R, issues #16 and #18).
        return mMenuButtons == 0 || (mMenuButtons == 1 && b != mL && b != mR);
    }

    // The stick is used and shown: in races, and in menus when every button is shown there.
    private boolean stickOn(boolean race) {
        if (race && mSteering == 2) return false; // tilt: a wheel instead
        return race || mMenuButtons == 2;
    }

    boolean isGamepadMode() {
        return mGamepadMode;
    }

    void setGamepadMode(boolean on) {
        mGamepadMode = on;
        mFingers.clear();
        mTouchButtons = 0;
        send();
        invalidate();
    }

    /** Presses buttons for a moment (the system back gesture pauses a race with START). */
    void pulse(int buttons) {
        mPulseButtons |= buttons;
        send();
        postDelayed(() -> {
            mPulseButtons &= ~buttons;
            send();
        }, 120);
    }

    void setPadButtons(int b) {
        mPadButtons = b;
        send();
    }

    void setStickButtons(int b) {
        mStickButtons = b;
        send();
    }

    private void send() {
        int buttons = mTouchButtons | mPadButtons | mStickButtons | mPulseButtons;
        if ((buttons & (Native.LEFT | Native.RIGHT)) == 0) buttons |= mTiltButtons; // the stick wins over tilting
        // Auto-accelerate: A held while the player drives (not in the title screen's demos, not during the countdown,
        // where holding A would rev the engine, and not after the goal), except while braking (B) and for a moment
        // when A itself is touched, so that the touch is a fresh press (the pause menu takes A).
        if ((mAutoAccel || mSteering == 2) && Native.isDriving() && !Native.isSm64() && (buttons & Native.B) == 0) {
            if (android.os.SystemClock.uptimeMillis() >= mAReleaseUntil) buttons |= Native.A;
            else buttons &= ~Native.A;
        }
        if (mAnalog && (buttons & (Native.LEFT | Native.RIGHT)) != 0) {
            boolean stickHeld = false;
            for (int i = 0; i < mFingers.size(); i++) stickHeld |= mFingers.valueAt(i).role == ROLE_STICK;
            int steer = stickHeld ? mTouchSteer : (mStickButtons & (Native.LEFT | Native.RIGHT)) != 0 ? mPadSteer : 0;
            if (steer != 0) buttons |= (steer & 0xff) << 16;
        }
        if (mExtTouching && !mTouching) Native.setInput(buttons, true, mExtX, mExtY);
        else Native.setInput(buttons, mTouching, mTouchX, mTouchY);
    }

    // Buttons under a point: slightly larger than drawn, so that a thumb between A and R holds both.
    private int buttonsAt(float x, float y) {
        int bits = 0;
        boolean race = buttonsShown();
        for (Button b : mButtons) {
            if (hidden(b, race)) continue;
            if (b.hit(x, y, 1.25f)) bits |= b.bits;
        }
        return bits;
    }

    // ---------------------------------------------------------------------------------------------- tilt steering
    // Tilting the phone like a wheel (issue #59). The DS steers with a digital pad: a small tilt is a short press
    // repeated, a larger one a longer press, full from TILT_FULL degrees (a dead zone of TILT_DEAD degrees). In races
    // the screen then shows a wheel turning with the phone, and only L (item) and R (drift): A is held (auto-accelerate).
    private static final float TILT_DEAD = 2.5f, TILT_FULL = 13f;
    private static final long TILT_PERIOD_MS = 90;
    private android.hardware.SensorManager mSensors;
    private float mTiltDegrees; // > 0: right
    private int mTiltButtons;
    private boolean mTiltOn;
    private final android.hardware.SensorEventListener mTiltListener = new android.hardware.SensorEventListener() {
        @Override
        public void onSensorChanged(android.hardware.SensorEvent e) {
            float ax = e.values[0], ay = e.values[1];
            // The component of "up" (the sensor's reading at rest) along the screen's right side, by its rotation.
            int rotation = getDisplay() != null ? getDisplay().getRotation() : android.view.Surface.ROTATION_90;
            float right;
            switch (rotation) {
                case android.view.Surface.ROTATION_90: right = -ay; break;
                case android.view.Surface.ROTATION_180: right = -ax; break;
                case android.view.Surface.ROTATION_270: right = ay; break;
                default: right = ax; break;
            }
            float g = (float) Math.sqrt(ax * ax + ay * ay + e.values[2] * e.values[2]);
            if (g < 1f) return;
            float s = Math.max(-1f, Math.min(1f, -right / g)); // turning the phone clockwise: right
            mTiltDegrees = (float) Math.toDegrees(Math.asin(s));
        }

        @Override
        public void onAccuracyChanged(android.hardware.Sensor sensor, int accuracy) {}
    };
    private final Runnable mTiltTick = new Runnable() {
        @Override
        public void run() {
            if (!mTiltOn) return;
            int bits = 0;
            if (Native.isDriving()) {
                float a = Math.abs(mTiltDegrees);
                if (a > TILT_DEAD) {
                    float duty = Math.min(1f, (a - TILT_DEAD) / (TILT_FULL - TILT_DEAD));
                    long phase = android.os.SystemClock.uptimeMillis() % TILT_PERIOD_MS;
                    if (duty >= 1f || phase < duty * TILT_PERIOD_MS) bits = mTiltDegrees > 0 ? Native.RIGHT : Native.LEFT;
                }
            }
            if (bits != mTiltButtons) {
                mTiltButtons = bits;
                send();
            }
            if (Native.isRace()) invalidate(); // the wheel turns with the phone
            postDelayed(this, 15);
        }
    };

    private void updateTilt() {
        boolean on = mSteering == 2 && isAttachedToWindow();
        if (on == mTiltOn) return;
        if (mSensors == null) mSensors = getContext().getSystemService(android.hardware.SensorManager.class);
        android.hardware.Sensor sensor = mSensors == null ? null
                : mSensors.getDefaultSensor(android.hardware.Sensor.TYPE_ACCELEROMETER);
        if (on && sensor != null) {
            mSensors.registerListener(mTiltListener, sensor, android.hardware.SensorManager.SENSOR_DELAY_GAME);
            mTiltOn = true;
            post(mTiltTick);
        } else {
            if (mSensors != null) mSensors.unregisterListener(mTiltListener);
            mTiltOn = false;
            removeCallbacks(mTiltTick);
            mTiltButtons = 0;
        }
    }

    @Override
    protected void onAttachedToWindow() {
        super.onAttachedToWindow();
        updateTilt();
    }

    @Override
    protected void onDetachedFromWindow() {
        super.onDetachedFromWindow();
        mSteering = mSteering == 2 ? -2 : mSteering; // keeps the choice, stops the sensor
        updateTilt();
        if (mSteering == -2) mSteering = 2;
    }

    // Analog steering (issue #112): how far the stick is pushed sideways, -127..127, sent with the buttons; the game
    // turns the kart that much of a full turn (decomp kart_motion.c). Off: the DS's digital left and right.
    private boolean mAnalog;
    private int mTouchSteer, mPadSteer;

    void setPadSteer(float x) {
        mPadSteer = Math.round(Math.max(-1f, Math.min(1f, x)) * 127);
    }

    boolean analog() {
        return mAnalog;
    }

    private int stickDirection(Finger f) {
        float dx = f.x - f.x0, dy = f.y - f.y0, dead = (mFixedStick ? mStick.r : mUnit * 1.2f) * 0.22f;
        int bits = 0;
        if (mAnalog) {
            float full = (mFixedStick ? mStick.r : mUnit * 1.2f) * 0.9f;
            mTouchSteer = Math.round(Math.max(-1f, Math.min(1f, dx / full)) * 127);
            dead = full * 0.08f; // a small push is already a small turn
            if (Math.abs(dx) > dead) bits |= dx < 0 ? Native.LEFT : Native.RIGHT;
            if (Math.abs(dy) > full * 0.25f && Math.abs(dy) > Math.abs(dx) * 0.45f) bits |= dy < 0 ? Native.UP : Native.DOWN;
            return bits;
        }
        // Wide left/right sectors (steering), narrower up/down.
        if (Math.abs(dx) > dead && Math.abs(dx) > Math.abs(dy) * 0.45f) bits |= dx < 0 ? Native.LEFT : Native.RIGHT;
        if (Math.abs(dy) > dead && Math.abs(dy) > Math.abs(dx) * 0.45f) bits |= dy < 0 ? Native.UP : Native.DOWN;
        return bits;
    }

    @Override
    public boolean onTouchEvent(MotionEvent e) {
        if (mEditing) return editTouch(e);
        int action = e.getActionMasked();
        int index = e.getActionIndex();
        if (action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_POINTER_DOWN) {
            float x = e.getX(index), y = e.getY(index);
            Finger f = new Finger();
            f.x0 = f.x = x;
            f.y0 = f.y = y;
            int bits = buttonsAt(x, y);
            if (bits != 0) {
                f.role = ROLE_BUTTONS;
                if ((bits & NET) != 0 && mOnNetwork != null) {
                    mOnNetwork.run();
                } else if ((bits & MIC) != 0 && mOnMic != null) {
                    mOnMic.run();
                } else if ((bits & OPT) != 0 && mOnOptions != null) {
                    post(mOnOptions);
                }
            } else if (!mDual && Native.touchAt(x, y, -1) >= 0) {
                f.role = ROLE_STYLUS;
                f.part = Native.touchAt(x, y, -1) >> 16;
            } else if (!stickOn(buttonsShown())) {
                f.role = ROLE_NONE; // outside the touch screen's part, in menus
            } else if (mGamepadMode) {
                // The screen touched outside the touch screen with the gamepad's controls on: the on-screen controls
                // come back (also when a built-in device was taken for a gamepad).
                mGamepadMode = false;
                f.role = x < mWidth * 0.5f ? ROLE_STICK : ROLE_BUTTONS;
            } else if (x < mWidth * 0.5f) {
                f.role = ROLE_STICK;
            } else {
                f.role = ROLE_BUTTONS;
            }
            if (mFixedStick && f.role != ROLE_STYLUS && f.role != ROLE_NONE && (bits & ~OWN) == 0
                    && stickOn(buttonsShown()) && Math.hypot(x - mStick.x, y - mStick.y) <= mStick.r * 1.8f) {
                f.role = ROLE_STICK; // on the stick (wherever it was placed)
            }
            if (f.role == ROLE_STICK && mFixedStick) { // the base stays where it is
                f.x0 = mStick.x;
                f.y0 = mStick.y;
            }
            mFingers.put(e.getPointerId(index), f);
        } else if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_POINTER_UP) {
            mFingers.remove(e.getPointerId(index));
        } else if (action == MotionEvent.ACTION_CANCEL) {
            mFingers.clear();
        }
        for (int i = 0; i < e.getPointerCount(); i++) {
            Finger f = mFingers.get(e.getPointerId(i));
            if (f == null) continue;
            f.x = e.getX(i);
            f.y = e.getY(i);
            if (f.role == ROLE_STICK && !mFixedStick) {
                // The stick follows a thumb that moves far: its centre stays within reach.
                float dx = f.x - f.x0, dy = f.y - f.y0, max = mUnit * 1.2f, d = (float) Math.hypot(dx, dy);
                if (d > max) {
                    f.x0 = f.x - dx * max / d;
                    f.y0 = f.y - dy * max / d;
                }
            }
        }

        int buttons = 0;
        boolean touching = false;
        for (int i = 0; i < mFingers.size(); i++) {
            Finger f = mFingers.valueAt(i);
            switch (f.role) {
            case ROLE_STICK:
                buttons |= stickDirection(f);
                break;
            case ROLE_NONE:
                break;
            case ROLE_STYLUS:
                touching = true;
                int at = Native.touchAt(f.x, f.y, f.part);
                if (at >= 0) {
                    mTouchX = clamp(at & 0xff, 255);
                    mTouchY = clamp((at >> 8) & 0xff, 191);
                }
                break;
            default:
                buttons |= buttonsAt(f.x, f.y) & ~OWN;
                break;
            }
        }
        if (mHaptics && (buttons & ~mTouchButtons) != 0) performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
        if (mAutoAccel && (buttons & ~mTouchButtons & Native.A) != 0) {
            mAReleaseUntil = android.os.SystemClock.uptimeMillis() + 60;
            postDelayed(this::send, 70);
        }
        mTouchButtons = buttons;
        mTouching = touching;
        send();
        invalidate();
        return true;
    }

    private static int clamp(int v, int max) {
        return Math.max(0, Math.min(max, v));
    }

    @Override
    protected void onDraw(Canvas c) {
        if (mEditing) {
            drawEditor(c);
            return;
        }
        int pressed = mTouchButtons | mPadButtons | mStickButtons;
        boolean race = buttonsShown();
        for (Button b : mButtons) {
            if (hidden(b, race)) continue;
            drawButton(c, b, (b.bits & OWN) == 0 && (pressed & b.bits) == b.bits);
        }
        mRing.setAlpha(0x60);
        mText.setAlpha(0xc0);
        if (mOnline && !race && mPlayers != 0) {
            // Next to NET: who is there.
            float size = mText.getTextSize();
            mText.setTextSize(mUnit * 0.32f);
            mText.setTextAlign(Paint.Align.LEFT);
            String text = mPlayers < 0 ? "no server" : mPlayers == 1 ? "1 online (you)" : mPlayers + " online";
            if (mPlayers > 1 && !mPlayerNames.isEmpty()) {
                text += ": " + (mPlayerNames.length() > 36 ? mPlayerNames.substring(0, 35) + "…" : mPlayerNames);
            }
            c.drawText(text, mNet.x + mNet.r * 1.3f, mNet.y - (mText.descent() + mText.ascent()) / 2, mText);
            mText.setTextAlign(Paint.Align.CENTER);
            mText.setTextSize(size);
        }
        if (race && mSteering == 2 && (!mGamepadMode || mTouchAlways)) {
            drawWheel(c);
            return;
        }
        if (mFixedStick) {
            if (stickOn(race) && (!mGamepadMode || mTouchAlways)) drawFixedStick(c);
            return;
        }
        // The stick under the thumb.
        for (int i = 0; i < mFingers.size(); i++) {
            Finger f = mFingers.valueAt(i);
            if (f.role != ROLE_STICK) continue;
            mFill.setColor(0x30000000);
            c.drawCircle(f.x0, f.y0, mUnit * 1.2f, mFill);
            c.drawCircle(f.x0, f.y0, mUnit * 1.2f, mRing);
            mFill.setColor(0x70ffffff);
            c.drawCircle(f.x, f.y, mUnit * 0.5f, mFill);
        }
        if (stickOn(race) && (!mGamepadMode || mTouchAlways) && (mFingers.size() == 0 || !hasStick())) {
            // Where the stick goes.
            mRing.setAlpha(0x30);
            c.drawCircle(mUnit * 2.2f, mHeight - mUnit * 2.2f, mUnit * 1.2f, mRing);
            mRing.setAlpha(0x60);
        }
    }

    // ------------------------------------------------------------------------------------------ the buttons' look
    // Glass buttons: a dark translucent body lit from above, a thin rim and a soft shadow; the face buttons' letters in
    // the colours of the classic four (A red, B yellow, X blue, Y green). L and R are shoulder pills, START and SELECT
    // small pills. Pressed: a little smaller, light, the rim in the button's colour.
    private final Paint mBody = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final RectF mBox = new RectF();

    private int tint(Button b) {
        if ((b.bits & OWN) != 0) return 0xffffffff;
        switch (b.bits) {
            case Native.A: return 0xffff6b6b;
            case Native.B: return 0xffffcf4a;
            case Native.X: return 0xff5aa9ff;
            case Native.Y: return 0xff4fd67f;
            default: return 0xffffffff;
        }
    }

    private void drawButton(Canvas c, Button b, boolean on) {
        float alpha = (b.bits & OWN) != 0 ? 1f : mOpacity;
        boolean shoulder = b == mL || b == mR;
        boolean pill = shoulder || b.label.length() > 2;
        float r = b.r * (on ? 0.93f : 1f);
        float hw = r, hh = shoulder ? r * 0.64f : pill ? r * 0.56f : r;
        float corner = pill ? hh : r;
        mBox.set(b.x - hw, b.y - hh, b.x + hw, b.y + hh);
        // The shadow, a little below.
        mBody.setShader(null);
        mBody.setColor(0xff000000);
        mBody.setAlpha(Math.round(0x38 * alpha));
        mBox.offset(0, r * 0.07f);
        c.drawRoundRect(mBox, corner, corner, mBody);
        mBox.offset(0, -r * 0.07f);
        // The body: lit from above.
        int top, bottom;
        if (on) {
            top = 0xe8ffffff;
            bottom = 0xc8d8dee8;
        } else if (b.bits == NET && mOnline || b.bits == MIC && mMicOn) {
            top = 0xc04cc97a;
            bottom = 0xc0238a4a;
        } else if (b.bits == MIC) {
            top = 0xc0e25b5b;
            bottom = 0xc0a02c2c;
        } else {
            top = 0x70505866;
            bottom = 0x70101418;
        }
        mBody.setShader(new android.graphics.LinearGradient(0, mBox.top, 0, mBox.bottom, top, bottom,
                android.graphics.Shader.TileMode.CLAMP));
        mBody.setAlpha(Math.round(0xff * alpha));
        c.drawRoundRect(mBox, corner, corner, mBody);
        mBody.setShader(null);
        // The rim, and a highlight along the top.
        int tint = tint(b);
        float stroke = mRing.getStrokeWidth();
        mRing.setColor(on ? tint : 0xffffffff);
        mRing.setAlpha(Math.round((on ? 0xff : 0x58) * alpha));
        c.drawRoundRect(mBox, corner, corner, mRing);
        if (!on) {
            mRing.setStrokeWidth(stroke * 0.8f);
            mRing.setAlpha(Math.round(0x30 * alpha));
            mBox.inset(stroke * 1.6f, stroke * 1.6f);
            c.drawArc(mBox, 200, 140, false, mRing);
            mBox.inset(-stroke * 1.6f, -stroke * 1.6f);
            mRing.setStrokeWidth(stroke);
        }
        mRing.setColor(0xffffffff);
        // The label.
        float size = mText.getTextSize();
        if (pill && !shoulder) mText.setTextSize(hh * 0.78f);
        else if (shoulder) mText.setTextSize(hh * 1.05f);
        else mText.setTextSize(r * 0.95f);
        mText.setColor(on ? 0xff20242c : tint);
        mText.setAlpha(Math.round((on ? 0xff : 0xe6) * alpha));
        c.drawText(b.label, b.x, b.y - (mText.descent() + mText.ascent()) / 2, mText);
        mText.setTextSize(size);
        mText.setColor(0xc0ffffff);
    }

    // The fixed stick: a base with the four directions marked (lit while pressed) and the knob, which follows the
    // thumb within the base.
    private void drawFixedStick(Canvas c) {
        float cx = mStick.x, cy = mStick.y, r = mStick.r;
        Finger thumb = null;
        for (int i = 0; i < mFingers.size(); i++) {
            if (mFingers.valueAt(i).role == ROLE_STICK) thumb = mFingers.valueAt(i);
        }
        int dirs = thumb != null ? stickDirection(thumb) : 0;
        if (mSteering == 1) { // the D-pad: a cross, its arms lit while pressed
            drawDpad(c, cx, cy, r, dirs);
            return;
        }
        mFill.setColor(0x40000000);
        mFill.setAlpha(Math.round(0x40 * mOpacity));
        c.drawCircle(cx, cy, r, mFill);
        mRing.setAlpha(Math.round(0x70 * mOpacity));
        c.drawCircle(cx, cy, r, mRing);
        // Direction marks: small triangles near the rim.
        android.graphics.Path tri = new android.graphics.Path();
        int[] bits = {Native.UP, Native.RIGHT, Native.DOWN, Native.LEFT};
        for (int k = 0; k < 4; k++) {
            double a = Math.toRadians(-90 + k * 90);
            float tx = cx + (float) Math.cos(a) * r * 0.78f, ty = cy + (float) Math.sin(a) * r * 0.78f;
            float sz = r * 0.13f;
            double pa = a + Math.PI / 2;
            tri.reset();
            tri.moveTo(tx + (float) Math.cos(a) * sz, ty + (float) Math.sin(a) * sz);
            tri.lineTo(tx + (float) Math.cos(pa) * sz, ty + (float) Math.sin(pa) * sz);
            tri.lineTo(tx - (float) Math.cos(pa) * sz, ty - (float) Math.sin(pa) * sz);
            tri.close();
            boolean on = (dirs & bits[k]) != 0;
            mFill.setColor(on ? 0xffffd21f : 0x90ffffff);
            mFill.setAlpha(Math.round((on ? 0xff : 0x90) * mOpacity));
            c.drawPath(tri, mFill);
        }
        // The knob.
        float kx = cx, ky = cy;
        if (thumb != null) {
            float dx = thumb.x - cx, dy = thumb.y - cy, d = (float) Math.hypot(dx, dy), max = r * 0.6f;
            if (d > max) {
                dx = dx * max / d;
                dy = dy * max / d;
            }
            kx += dx;
            ky += dy;
        }
        mFill.setColor(thumb != null ? 0xe0ffffff : 0xa0ffffff);
        mFill.setAlpha(Math.round((thumb != null ? 0xe0 : 0xa0) * mOpacity));
        c.drawCircle(kx, ky, r * 0.42f, mFill);
        mRing.setAlpha(0x60);
    }

    // Tilt: a wheel where the stick is, turned as the phone is (up to 90 degrees), its rim lit on the side it steers.
    private void drawWheel(Canvas c) {
        float cx = mStick.x, cy = mStick.y, r = mStick.r * 1.15f;
        float angle = Math.max(-90f, Math.min(90f, mTiltDegrees * 3f));
        c.save();
        c.rotate(angle, cx, cy);
        Paint rim = new Paint(Paint.ANTI_ALIAS_FLAG);
        rim.setStyle(Paint.Style.STROKE);
        rim.setStrokeWidth(r * 0.2f);
        rim.setColor(0xc0303030);
        rim.setAlpha(Math.round(0xc0 * mOpacity));
        c.drawCircle(cx, cy, r * 0.88f, rim);
        rim.setStrokeWidth(r * 0.06f);
        rim.setColor(0xd0ffffff);
        rim.setAlpha(Math.round(0xb0 * mOpacity));
        c.drawCircle(cx, cy, r * 0.98f, rim);
        // Spokes and the hub.
        rim.setStrokeWidth(r * 0.14f);
        rim.setColor(0xb0303030);
        rim.setAlpha(Math.round(0xb0 * mOpacity));
        c.drawLine(cx - r * 0.8f, cy, cx + r * 0.8f, cy, rim);
        c.drawLine(cx, cy, cx, cy + r * 0.8f, rim);
        mFill.setColor(0xd0ffffff);
        mFill.setAlpha(Math.round(0xd0 * mOpacity));
        c.drawCircle(cx, cy, r * 0.22f, mFill);
        // The top mark: where straight ahead is.
        mFill.setColor((mTiltButtons & (Native.LEFT | Native.RIGHT)) != 0 ? 0xffffd21f : 0xffffffff);
        mFill.setAlpha(Math.round(0xff * mOpacity));
        c.drawCircle(cx, cy - r * 0.88f, r * 0.1f, mFill);
        c.restore();
        // While the phone is turning the wheel: invalidated by the tilt tick.
    }

    private void drawDpad(Canvas c, float cx, float cy, float r, int dirs) {
        float arm = r * 0.36f, len = r * 0.95f;
        android.graphics.RectF h = new android.graphics.RectF(cx - len, cy - arm, cx + len, cy + arm);
        android.graphics.RectF v = new android.graphics.RectF(cx - arm, cy - len, cx + arm, cy + len);
        mFill.setColor(0x50000000);
        mFill.setAlpha(Math.round(0x50 * mOpacity));
        c.drawRoundRect(h, arm * 0.4f, arm * 0.4f, mFill);
        c.drawRoundRect(v, arm * 0.4f, arm * 0.4f, mFill);
        mRing.setAlpha(Math.round(0x70 * mOpacity));
        c.drawRoundRect(h, arm * 0.4f, arm * 0.4f, mRing);
        c.drawRoundRect(v, arm * 0.4f, arm * 0.4f, mRing);
        int[] bits = {Native.UP, Native.RIGHT, Native.DOWN, Native.LEFT};
        float[][] centres = {{cx, cy - len * 0.6f}, {cx + len * 0.6f, cy}, {cx, cy + len * 0.6f}, {cx - len * 0.6f, cy}};
        for (int k = 0; k < 4; k++) {
            boolean on = (dirs & bits[k]) != 0;
            mFill.setColor(on ? 0xffffd21f : 0x90ffffff);
            mFill.setAlpha(Math.round((on ? 0xff : 0x70) * mOpacity));
            c.drawCircle(centres[k][0], centres[k][1], arm * 0.45f, mFill);
        }
        mRing.setAlpha(0x60);
    }

    private boolean hasStick() {
        for (int i = 0; i < mFingers.size(); i++) {
            if (mFingers.valueAt(i).role == ROLE_STICK) return true;
        }
        return false;
    }
}
