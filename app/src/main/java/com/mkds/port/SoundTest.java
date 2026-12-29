package com.mkds.port;

import android.app.Activity;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;

import java.io.File;
import java.io.RandomAccessFile;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

/**
 * The Sound Test: every sequence of the game's sound archive (sound_data.sdat in the ROM), played by the port's sound
 * driver alone (the game's own sound is set aside while it runs), and shown as a piano roll: each track's notes in its
 * colour, scrolling past the playhead, with the notes sounding lit. Tap a sequence to play it (again to start over),
 * tap a track's chip to mute it. With a gamepad: up/down choose, A plays, Y stops, L/R choose a track, X mutes it,
 * B closes.
 *
 * The notes are read from the sequence data the way the sound driver runs it (port/platform/sound.c): notes, waits,
 * the tracks it opens, calls, loops and the jump back that makes the music loop.
 */
final class SoundTest {
    interface Host {
        void onSoundTestClosed();
    }

    // ---------------------------------------------------------------------------------------- the sound archive
    static final class Note {
        final int start, length, key, velocity, track;

        Note(int start, int length, int key, int velocity, int track) {
            this.start = start;
            this.length = length;
            this.key = key;
            this.velocity = velocity;
            this.track = track;
        }
    }

    static final class Sequence {
        final int index;
        Note[] notes = new Note[0]; // by start
        int trackMask;              // tracks that exist
        int end;                    // ticks of the first pass
        int loopStart = -1;         // where the music loops back to (ticks), -1 when it does not loop
        int minKey = 60, maxKey = 72;
        int tempo = 120;            // the first tempo
        double seconds;
        boolean decoded, failed;

        Sequence(int index) {
            this.index = index;
        }
    }

    private byte[] mSdat;
    private int mInfo, mFat;
    private final List<Sequence> mSeqs = new ArrayList<>();
    private String mError;

    private static int u8(byte[] b, int o) {
        return b[o] & 0xff;
    }

    private static int u16(byte[] b, int o) {
        return (b[o] & 0xff) | (b[o + 1] & 0xff) << 8;
    }

    private static int u32(byte[] b, int o) {
        return (b[o] & 0xff) | (b[o + 1] & 0xff) << 8 | (b[o + 2] & 0xff) << 16 | (b[o + 3] & 0xff) << 24;
    }

    // sound_data.sdat from the ROM's file system (only its bytes are read).
    private static byte[] readSdat(File romFile) throws Exception {
        try (RandomAccessFile rom = new RandomAccessFile(romFile, "r")) {
            byte[] h = new byte[0x50];
            rom.readFully(h);
            int fnt = u32(h, 0x40), fntSize = u32(h, 0x44), fat = u32(h, 0x48), fatSize = u32(h, 0x4c);
            byte[] fntb = new byte[fntSize], fatb = new byte[fatSize];
            rom.seek(fnt & 0xffffffffL);
            rom.readFully(fntb);
            rom.seek(fat & 0xffffffffL);
            rom.readFully(fatb);
            int dirs = u16(fntb, 6);
            byte[] name = "sound_data.sdat".getBytes("US-ASCII");
            for (int d = 0; d < dirs && d < 4096; d++) {
                int q = u32(fntb, d * 8), id = u16(fntb, d * 8 + 4);
                while (q >= 0 && q < fntb.length && fntb[q] != 0) {
                    int n = fntb[q] & 0x7f;
                    boolean dir = (fntb[q] & 0x80) != 0;
                    if (q + 1 + n > fntb.length) break;
                    boolean match = !dir && n == name.length;
                    for (int i = 0; match && i < n; i++) match = fntb[q + 1 + i] == name[i];
                    if (match) {
                        long start = u32(fatb, id * 8) & 0xffffffffL, stop = u32(fatb, id * 8 + 4) & 0xffffffffL;
                        byte[] out = new byte[(int) (stop - start)];
                        rom.seek(start);
                        rom.readFully(out);
                        return out;
                    }
                    q += 1 + n + (dir ? 2 : 0);
                    if (!dir) id++;
                }
            }
        }
        throw new Exception("sound_data.sdat not found");
    }

    private void load(File rom) {
        try {
            mSdat = readSdat(rom);
            if (u32(mSdat, 0) != 0x54414453) throw new Exception("not a sound archive"); // "SDAT"
            mInfo = u32(mSdat, 0x18);
            mFat = u32(mSdat, 0x20);
            int list = mInfo + u32(mSdat, mInfo + 8);
            int count = u32(mSdat, list);
            for (int i = 0; i < count && i < 4096; i++) {
                if (u32(mSdat, list + 4 + i * 4) != 0) mSeqs.add(new Sequence(i));
            }
            if (mSeqs.isEmpty()) throw new Exception("no sequences");
        } catch (Exception e) {
            mError = "The sound archive cannot be read (" + e.getMessage() + ")";
        }
    }

    // The sequence data of sequence `index` (after the SSEQ header), or null.
    private byte[] sequenceData(int index) {
        int list = mInfo + u32(mSdat, mInfo + 8);
        int entry = mInfo + u32(mSdat, list + 4 + index * 4);
        int file = u16(mSdat, entry);
        int off = u32(mSdat, mFat + 12 + file * 16), len = u32(mSdat, mFat + 16 + file * 16);
        if (off < 0 || len < 0x1c || off + len > mSdat.length || u32(mSdat, off) != 0x51455353) return null; // "SSEQ"
        int data = u32(mSdat, off + 0x18);
        if (data < 0x1c || data >= len) return null;
        byte[] out = new byte[len - data];
        System.arraycopy(mSdat, off + data, out, 0, out.length);
        return out;
    }

    private static final int MAX_NOTES = 60000, MAX_STEPS = 400000;

    // One track as the driver runs it, until it ends or loops back; its notes go to `notes`. Returns {end, loop}.
    private static int[] runTrack(byte[] d, int trackNo, int pc, List<Note> notes, Map<Integer, Integer> tracks,
                                  int[] tempo) {
        int t = 0, transpose = 0, loop = -1;
        boolean noteWait = true;
        int[] stack = new int[3], loopCount = new int[3];
        boolean[] isLoop = new boolean[3];
        int depth = 0;
        HashMap<Integer, Integer> seen = new HashMap<>();
        for (int steps = 0; steps < MAX_STEPS && pc >= 0 && pc < d.length; steps++) {
            seen.putIfAbsent(pc, t);
            int cmd = u8(d, pc++);
            if (cmd == 0xa2) { // if: taken as true
                if (pc >= d.length) break;
                cmd = u8(d, pc++);
            }
            int argType = 0;
            if (cmd == 0xa0 || cmd == 0xa1) { // random / variable argument
                argType = cmd;
                if (pc >= d.length) break;
                cmd = u8(d, pc++);
            }
            if (pc >= d.length) break;
            if (cmd < 0x80) { // note: velocity, length
                int velocity = u8(d, pc++);
                int[] r = arg(d, pc, argType, 2);
                pc = r[1];
                int key = Math.max(0, Math.min(127, cmd + transpose));
                if (notes.size() < MAX_NOTES) notes.add(new Note(t, Math.max(1, r[0]), key, velocity, trackNo));
                if (noteWait) t += r[0];
                continue;
            }
            switch (cmd & 0xf0) {
                case 0x80: {
                    int[] r = arg(d, pc, argType, 2);
                    pc = r[1];
                    if (cmd == 0x80) t += r[0];
                    break;
                }
                case 0x90:
                    if (pc + 3 > d.length) return new int[] {t, loop};
                    if (cmd == 0x93) {
                        int no = u8(d, pc), off = u8(d, pc + 1) | u8(d, pc + 2) << 8 | u8(d, pc + 3) << 16;
                        pc += 4;
                        if (no < 16 && tracks != null) tracks.put(no, off);
                    } else if (cmd == 0x94 || cmd == 0x95) {
                        int off = u8(d, pc) | u8(d, pc + 1) << 8 | u8(d, pc + 2) << 16;
                        pc += 3;
                        if (cmd == 0x95) {
                            if (depth < 3) {
                                isLoop[depth] = false;
                                stack[depth++] = pc;
                            }
                            pc = off;
                        } else {
                            Integer back = seen.get(off);
                            if (back != null) return new int[] {t, back}; // the music loops
                            pc = off;
                        }
                    }
                    break;
                case 0xb0:
                    pc++;
                    pc = arg(d, pc, argType, 1)[1];
                    break;
                case 0xc0:
                case 0xd0: {
                    int[] r = arg(d, pc, argType, 0);
                    pc = r[1];
                    if (cmd == 0xc3) transpose = (byte) r[0];
                    else if (cmd == 0xc7) noteWait = (r[0] & 1) != 0;
                    else if (cmd == 0xd4 && depth < 3) { // loop start: count (0 = forever)
                        isLoop[depth] = true;
                        loopCount[depth] = r[0];
                        stack[depth++] = pc;
                    }
                    break;
                }
                case 0xe0: {
                    int[] r = arg(d, pc, argType, 1);
                    pc = r[1];
                    if (cmd == 0xe1 && tempo[0] == 0) tempo[0] = r[0];
                    break;
                }
                case 0xf0:
                    if (cmd == 0xfc) { // loop end
                        if (depth == 0 || !isLoop[depth - 1]) break;
                        if (loopCount[depth - 1] == 0) {
                            Integer back = seen.get(stack[depth - 1]);
                            return new int[] {t, back != null ? back : 0};
                        }
                        if (--loopCount[depth - 1] == 0) depth--;
                        else pc = stack[depth - 1];
                    } else if (cmd == 0xfd) { // return
                        if (depth > 0 && !isLoop[depth - 1]) pc = stack[--depth];
                    } else if (cmd == 0xfe) {
                        pc += 2;
                    } else if (cmd == 0xff) {
                        return new int[] {t, loop};
                    }
                    break;
                default:
                    break;
            }
        }
        return new int[] {t, loop};
    }

    // An argument: kind 0 byte, 1 signed 16 bits, 2 variable length; or the random / variable forms. Returns
    // {value, next position}.
    private static int[] arg(byte[] d, int pc, int argType, int kind) {
        if (argType == 0xa0) { // random between two 16-bit values: the lower one shown
            if (pc + 4 > d.length) return new int[] {0, d.length};
            return new int[] {(short) u16(d, pc), pc + 4};
        }
        if (argType == 0xa1) return new int[] {0, pc + 1};
        switch (kind) {
            case 0:
                return new int[] {u8(d, pc), pc + 1};
            case 1:
                if (pc + 2 > d.length) return new int[] {0, d.length};
                return new int[] {(short) u16(d, pc), pc + 2};
            default: {
                int v = 0;
                for (int i = 0; i < 4 && pc < d.length; i++) {
                    int b = u8(d, pc++);
                    v = v << 7 | (b & 0x7f);
                    if ((b & 0x80) == 0) break;
                }
                return new int[] {v, pc};
            }
        }
    }

    private void decode(Sequence s) {
        if (s.decoded) return;
        s.decoded = true;
        byte[] d = sequenceData(s.index);
        if (d == null) {
            s.failed = true;
            return;
        }
        List<Note> notes = new ArrayList<>();
        Map<Integer, Integer> tracks = new HashMap<>();
        tracks.put(0, 0);
        int[] tempo = {0};
        int end = 0, loop = -1;
        runTrack(d, 0, 0, new ArrayList<>(), tracks, tempo); // finds the tracks track 0 opens
        for (Map.Entry<Integer, Integer> e : new java.util.TreeMap<>(tracks).entrySet()) {
            int[] r = runTrack(d, e.getKey(), e.getValue(), notes, null, tempo);
            s.trackMask |= 1 << e.getKey();
            end = Math.max(end, r[0]);
            if (r[1] >= 0 && (loop < 0 || r[1] < loop)) loop = r[1];
        }
        notes.sort((a, b) -> a.start - b.start);
        s.notes = notes.toArray(new Note[0]);
        s.end = Math.max(end, 1);
        s.loopStart = loop;
        s.tempo = tempo[0] > 0 ? tempo[0] : 120;
        if (!notes.isEmpty()) {
            int lo = 127, hi = 0;
            for (Note n : notes) {
                lo = Math.min(lo, n.key);
                hi = Math.max(hi, n.key);
            }
            s.minKey = Math.max(0, lo - 2);
            s.maxKey = Math.min(127, Math.max(hi + 2, s.minKey + 12));
        }
        // Ticks per second: the driver advances tempo / 240 ticks per frame of 64 * 2728 / 33513982 s.
        s.seconds = s.end / (s.tempo * 33513982.0 / (64 * 2728) / 240);
    }

    // ---------------------------------------------------------------------------------------- the screen
    private final Activity mActivity;
    private final Host mHost;
    private final Screen mView;
    private int mSelected, mPlaying = -1, mTrack;
    private int mMute;
    private float mListScroll;
    private boolean mClosed;
    private final java.util.HashSet<Integer> mPressed = new java.util.HashSet<>();

    SoundTest(Activity activity, File rom, Host host) {
        mActivity = activity;
        mHost = host;
        load(rom);
        mView = new Screen();
        mView.setFocusable(true);
        mView.setFocusableInTouchMode(true);
        mView.post(mView::requestFocus);
        if (!mSeqs.isEmpty()) decode(mSeqs.get(0));
    }

    View view() {
        return mView;
    }

    void close() {
        if (mClosed) return;
        mClosed = true;
        Native.soundTest(-1, 0, false);
        if (mView.getParent() instanceof android.view.ViewGroup) {
            ((android.view.ViewGroup) mView.getParent()).removeView(mView);
        }
        mHost.onSoundTestClosed();
    }

    private void play(int pos) {
        if (pos < 0 || pos >= mSeqs.size()) return;
        mSelected = pos;
        Sequence s = mSeqs.get(pos);
        decode(s);
        if (s.failed) return;
        if (mPlaying != pos) {
            mMute = 0;
            mTrack = 0;
        }
        mPlaying = pos;
        Native.soundTest(s.index, mMute, true);
        mView.invalidate();
    }

    private void stop() {
        if (mPlaying < 0) return;
        mPlaying = -1;
        Native.soundTest(-2, 0, false); // stops the sequence; the game's sound stays aside until the screen closes
        mView.invalidate();
    }

    private void toggleMute(int track) {
        mMute ^= 1 << track;
        if (mPlaying >= 0) Native.soundTest(mSeqs.get(mPlaying).index, mMute, false);
        mView.invalidate();
    }

    private void select(int pos) {
        mSelected = Math.max(0, Math.min(mSeqs.size() - 1, pos));
        decode(mSeqs.get(mSelected));
        mView.ensureVisible(mSelected);
        mView.invalidate();
    }

    /** Gamepad and keyboard keys. True when taken. */
    boolean onKey(KeyEvent e) {
        boolean down = e.getAction() == KeyEvent.ACTION_DOWN;
        // A key released here was pressed here (not the A that opened the screen in the game's menu).
        int code = e.getKeyCode();
        if (down && e.getRepeatCount() == 0) mPressed.add(code);
        else if (!down && !mPressed.remove(code)) return true;
        switch (code) {
            case KeyEvent.KEYCODE_DPAD_UP:
                if (down) select(mSelected - 1);
                return true;
            case KeyEvent.KEYCODE_DPAD_DOWN:
                if (down) select(mSelected + 1);
                return true;
            case KeyEvent.KEYCODE_BUTTON_A:
            case KeyEvent.KEYCODE_DPAD_CENTER:
            case KeyEvent.KEYCODE_ENTER:
                if (!down) play(mSelected);
                return true;
            case KeyEvent.KEYCODE_BUTTON_Y:
                if (!down) stop();
                return true;
            case KeyEvent.KEYCODE_BUTTON_L1:
            case KeyEvent.KEYCODE_BUTTON_R1:
            case KeyEvent.KEYCODE_DPAD_LEFT:
            case KeyEvent.KEYCODE_DPAD_RIGHT:
                if (down && !mSeqs.isEmpty()) {
                    int mask = mSeqs.get(mSelected).trackMask;
                    if (mask == 0) return true;
                    boolean next = e.getKeyCode() == KeyEvent.KEYCODE_BUTTON_R1
                            || e.getKeyCode() == KeyEvent.KEYCODE_DPAD_RIGHT;
                    do {
                        mTrack = (mTrack + (next ? 1 : 15)) & 15;
                    } while ((mask >> mTrack & 1) == 0);
                    mView.invalidate();
                }
                return true;
            case KeyEvent.KEYCODE_BUTTON_X:
                if (!down) toggleMute(mTrack);
                return true;
            case KeyEvent.KEYCODE_BUTTON_B:
            case KeyEvent.KEYCODE_BACK:
            case KeyEvent.KEYCODE_ESCAPE:
                if (!down) close();
                return true;
            default:
                return true; // nothing reaches the paused game
        }
    }

    private static final int[] TRACK_COLOURS = {0xffff5d5d, 0xffffa43a, 0xffffe04a, 0xff9be35a, 0xff3fd68a, 0xff3fd6d0,
        0xff4aa8ff, 0xff7b7bff, 0xffb76bff, 0xffff6bd6, 0xffff8fa3, 0xffd9b38c, 0xffa8e6ff, 0xffc4ff8f, 0xffffc4a3,
        0xffd0d0d0};
    private static final int BG = 0xff0a0f17, PANEL = 0xff111824, CARD = 0xff19212e, INK = 0xffffffff;
    private static final int INK_2 = 0xff8d98a8, ACCENT = 0xff5fe0e6, HAIRLINE = 0xff253041;

    private final class Screen extends View {
        private final Paint mPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final RectF mRect = new RectF();
        private final RectF mList = new RectF(), mRoll = new RectF(), mCloseBox = new RectF();
        private final RectF[] mChips = new RectF[16];
        private final Typeface mBold = Typeface.create(Typeface.SANS_SERIF, Typeface.BOLD);
        private final Typeface mBoldItalic = Typeface.create(Typeface.SANS_SERIF, Typeface.BOLD_ITALIC);
        private float mRowH, mDownY, mDownScroll;
        private boolean mDragging;
        private int mShownTicks; // smoothed playhead

        Screen() {
            super(mActivity);
            for (int i = 0; i < 16; i++) mChips[i] = new RectF();
        }

        private float dp(float v) {
            return v * getResources().getDisplayMetrics().density;
        }

        void ensureVisible(int pos) {
            float top = pos * mRowH, bottom = top + mRowH, h = mList.height() - dp(56);
            if (top < mListScroll) mListScroll = top;
            else if (bottom > mListScroll + h) mListScroll = bottom - h;
        }

        private String duration(double s) {
            int t = (int) Math.round(s);
            return t / 60 + ":" + (t % 60 < 10 ? "0" : "") + t % 60;
        }

        private void text(Canvas c, String s, float x, float y, float size, int colour, Typeface face,
                          Paint.Align align) {
            mPaint.setTypeface(face);
            mPaint.setTextSize(size);
            mPaint.setColor(colour);
            mPaint.setTextAlign(align);
            c.drawText(s, x, y, mPaint);
            mPaint.setTextAlign(Paint.Align.LEFT);
        }

        @Override
        protected void onDraw(Canvas c) {
            int w = getWidth(), h = getHeight();
            float pad = dp(16);
            c.drawColor(BG);
            if (mError != null || mSeqs.isEmpty()) {
                text(c, mError != null ? mError : "No sequences", w / 2f, h / 2f, dp(16), INK, mBold,
                        Paint.Align.CENTER);
                closeButton(c, w);
                return;
            }

            // State of the driver: the sequence playing and the ticks played.
            long state = Native.soundTestState();
            int playing = (int) (state >> 32), ticks = (int) state;
            if (mPlaying >= 0 && playing < 0 && mShownTicks > 0) mPlaying = -1; // the sequence ended

            // Left: the sequences.
            float listW = Math.min(w * 0.3f, dp(300));
            mList.set(0, 0, listW, h);
            mPaint.setColor(PANEL);
            c.drawRect(mList, mPaint);
            text(c, "SOUND TEST", pad, dp(36), dp(22), INK, mBoldItalic, Paint.Align.LEFT);
            mRowH = dp(52);
            float top = dp(56);
            c.save();
            c.clipRect(0, top, listW, h);
            for (int i = 0; i < mSeqs.size(); i++) {
                float y = top + i * mRowH - mListScroll;
                if (y + mRowH < top || y > h) continue;
                Sequence s = mSeqs.get(i);
                boolean sel = i == mSelected, on = i == mPlaying;
                if (sel) {
                    mPaint.setColor(CARD);
                    mRect.set(dp(8), y + dp(3), listW - dp(8), y + mRowH - dp(3));
                    c.drawRoundRect(mRect, dp(8), dp(8), mPaint);
                    mPaint.setColor(ACCENT);
                    c.drawRoundRect(dp(8), y + dp(10), dp(12), y + mRowH - dp(10), dp(2), dp(2), mPaint);
                }
                text(c, (on ? "▶ " : "") + String.format(java.util.Locale.ROOT, "SEQ %03d", s.index), pad + dp(4),
                        y + dp(24), dp(15), on ? ACCENT : INK, mBold, Paint.Align.LEFT);
                String sub;
                if (!s.decoded) sub = "";
                else if (s.failed) sub = "cannot be read";
                else sub = Integer.bitCount(s.trackMask) + " tracks · " + duration(s.seconds)
                        + (s.loopStart >= 0 ? " · loops" : "");
                text(c, sub, pad + dp(4), y + dp(42), dp(12), INK_2, Typeface.SANS_SERIF, Paint.Align.LEFT);
            }
            c.restore();

            // Right: the selected sequence.
            Sequence s = mSeqs.get(mSelected);
            decode(s);
            float x0 = listW + pad, x1 = w - pad;
            text(c, String.format(java.util.Locale.ROOT, "SEQ %03d", s.index), x0, dp(36), dp(22), INK, mBoldItalic,
                    Paint.Align.LEFT);
            String hint = mPlaying == mSelected ? "Playing · tap to start over" : "Tap the sequence to play it";
            text(c, hint, x0 + dp(120), dp(34), dp(13), INK_2, Typeface.SANS_SERIF, Paint.Align.LEFT);
            closeButton(c, w);

            // Track chips: tap to mute.
            float chipW = Math.min(dp(44), (x1 - x0) / 16f - dp(4)), chipY = dp(52);
            for (int t = 0; t < 16; t++) {
                mChips[t].setEmpty();
                if ((s.trackMask >> t & 1) == 0) continue;
                float cx = x0 + t * (chipW + dp(4));
                mChips[t].set(cx, chipY, cx + chipW, chipY + dp(26));
                boolean muted = (mMute >> t & 1) != 0;
                mPaint.setColor(muted ? CARD : TRACK_COLOURS[t]);
                c.drawRoundRect(mChips[t], dp(6), dp(6), mPaint);
                if (t == mTrack) {
                    mPaint.setStyle(Paint.Style.STROKE);
                    mPaint.setStrokeWidth(dp(2));
                    mPaint.setColor(INK);
                    c.drawRoundRect(mChips[t], dp(6), dp(6), mPaint);
                    mPaint.setStyle(Paint.Style.FILL);
                }
                text(c, Integer.toString(t), mChips[t].centerX(), mChips[t].centerY() + dp(5), dp(13),
                        muted ? INK_2 : 0xff0a0f17, mBold, Paint.Align.CENTER);
            }

            // The piano roll.
            mRoll.set(x0, chipY + dp(38), x1, h - pad);
            mPaint.setColor(PANEL);
            c.drawRoundRect(mRoll, dp(10), dp(10), mPaint);
            if (s.failed || s.notes.length == 0) {
                text(c, s.failed ? "This sequence cannot be read" : "No notes", mRoll.centerX(), mRoll.centerY(),
                        dp(14), INK_2, mBold, Paint.Align.CENTER);
                if (mPlaying >= 0) postInvalidateOnAnimation();
                return;
            }
            float keysW = dp(28);
            float rx0 = mRoll.left + keysW, rx1 = mRoll.right - dp(6), ry0 = mRoll.top + dp(6), ry1 = mRoll.bottom - dp(6);
            int keys = s.maxKey - s.minKey + 1;
            float keyH = (ry1 - ry0) / keys;

            // Where the music is: the driver's ticks, folded into the first pass when it loops.
            int at = 0;
            if (mPlaying == mSelected && playing == s.index) {
                at = ticks;
                if (s.loopStart >= 0 && s.end > s.loopStart && at >= s.end) {
                    at = s.loopStart + (at - s.loopStart) % (s.end - s.loopStart);
                }
            }
            mShownTicks = at;
            float span = 48 * 16; // ticks across the roll: 16 beats
            float pxPerTick = (rx1 - rx0) / span;
            float headX = rx0 + (rx1 - rx0) * 0.25f;
            float tLeft = at - (headX - rx0) / pxPerTick;

            c.save();
            c.clipRect(mRoll.left, ry0, rx1, ry1);
            // Keyboard rows: the black keys' rows darker, a line at each C.
            for (int k = s.minKey; k <= s.maxKey; k++) {
                float y = ry1 - (k - s.minKey + 1) * keyH;
                int n = k % 12;
                boolean black = n == 1 || n == 3 || n == 6 || n == 8 || n == 10;
                mPaint.setColor(black ? 0xff0e1520 : 0xff141c29);
                c.drawRect(rx0, y, rx1, y + keyH, mPaint);
                if (n == 0) {
                    mPaint.setColor(HAIRLINE);
                    c.drawRect(rx0, y + keyH - dp(1), rx1, y + keyH, mPaint);
                }
            }
            // Beat lines, stronger every bar (4 beats of 48 ticks).
            int firstBeat = (int) Math.floor(tLeft / 48);
            for (int b = firstBeat; b * 48 < tLeft + span + 48; b++) {
                float x = rx0 + (b * 48 - tLeft) * pxPerTick;
                mPaint.setColor(b % 4 == 0 ? 0xff2a3647 : 0xff1b2432);
                c.drawRect(x, ry0, x + dp(b % 4 == 0 ? 1.5f : 1), ry1, mPaint);
            }
            if (s.loopStart >= 0) { // the loop point
                float x = rx0 + (s.loopStart - tLeft) * pxPerTick;
                mPaint.setColor(0x80ffe04a);
                c.drawRect(x, ry0, x + dp(2), ry1, mPaint);
            }
            // Notes.
            for (Note n : s.notes) {
                if (n.start > tLeft + span) break;
                if (n.start + n.length < tLeft) continue;
                float nx0 = rx0 + (n.start - tLeft) * pxPerTick, nx1 = rx0 + (n.start + n.length - tLeft) * pxPerTick;
                float y = ry1 - (n.key - s.minKey + 1) * keyH;
                boolean muted = (mMute >> n.track & 1) != 0;
                boolean sounding = mPlaying == mSelected && n.start <= at && at < n.start + n.length;
                int colour = TRACK_COLOURS[n.track & 15];
                if (muted) colour = 0xff2a3442;
                else if (!sounding) colour = (colour & 0x00ffffff) | (0x90 + n.velocity / 2) << 24;
                mPaint.setColor(colour);
                mRect.set(nx0, y + dp(0.5f), Math.max(nx1, nx0 + dp(2)), y + keyH - dp(0.5f));
                c.drawRoundRect(mRect, dp(2), dp(2), mPaint);
                if (sounding && !muted) {
                    mPaint.setStyle(Paint.Style.STROKE);
                    mPaint.setStrokeWidth(dp(1.5f));
                    mPaint.setColor(INK);
                    c.drawRoundRect(mRect, dp(2), dp(2), mPaint);
                    mPaint.setStyle(Paint.Style.FILL);
                }
            }
            c.restore();
            // The keyboard, with the keys sounding lit in their track's colour.
            boolean[] lit = new boolean[128];
            int[] litColour = new int[128];
            if (mPlaying == mSelected) {
                for (Note n : s.notes) {
                    if (n.start > at) break;
                    if (at < n.start + n.length && (mMute >> n.track & 1) == 0) {
                        lit[n.key] = true;
                        litColour[n.key] = TRACK_COLOURS[n.track & 15];
                    }
                }
            }
            for (int k = s.minKey; k <= s.maxKey; k++) {
                float y = ry1 - (k - s.minKey + 1) * keyH;
                int n = k % 12;
                boolean black = n == 1 || n == 3 || n == 6 || n == 8 || n == 10;
                mPaint.setColor(lit[k] ? litColour[k] : black ? 0xff1a1f28 : 0xffe8ecf2);
                c.drawRect(mRoll.left + dp(6), y + dp(0.5f), rx0 - dp(2), y + keyH - dp(0.5f), mPaint);
            }
            // The playhead.
            mPaint.setColor(ACCENT);
            c.drawRect(headX - dp(1), ry0, headX + dp(1), ry1, mPaint);
            if (mPlaying == mSelected) postInvalidateOnAnimation();
        }

        private void closeButton(Canvas c, int w) {
            float r = dp(18);
            mCloseBox.set(w - dp(16) - 2 * r, dp(14), w - dp(16), dp(14) + 2 * r);
            mPaint.setColor(CARD);
            c.drawOval(mCloseBox, mPaint);
            text(c, "✕", mCloseBox.centerX(), mCloseBox.centerY() + dp(6), dp(17), INK, mBold, Paint.Align.CENTER);
        }

        @Override
        public boolean onTouchEvent(MotionEvent e) {
            float x = e.getX(), y = e.getY();
            switch (e.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    mDownY = y;
                    mDownScroll = mListScroll;
                    mDragging = false;
                    return true;
                case MotionEvent.ACTION_MOVE:
                    if (mList.contains(x, mDownY) && Math.abs(y - mDownY) > dp(8)) mDragging = true;
                    if (mDragging) {
                        float max = Math.max(0, mSeqs.size() * mRowH - (mList.height() - dp(56)));
                        mListScroll = Math.max(0, Math.min(max, mDownScroll - (y - mDownY)));
                        invalidate();
                    }
                    return true;
                case MotionEvent.ACTION_UP:
                    if (mDragging) return true;
                    if (mCloseBox.contains(x, y)) {
                        close();
                        return true;
                    }
                    if (mList.contains(x, y) && y > dp(56)) {
                        int pos = (int) ((y - dp(56) + mListScroll) / mRowH);
                        if (pos >= 0 && pos < mSeqs.size()) play(pos);
                        return true;
                    }
                    for (int t = 0; t < 16; t++) {
                        if (!mChips[t].isEmpty() && mChips[t].contains(x, y)) {
                            mTrack = t;
                            toggleMute(t);
                            return true;
                        }
                    }
                    if (mRoll.contains(x, y)) { // tapping the roll plays or stops the sequence shown
                        if (mPlaying == mSelected) stop();
                        else play(mSelected);
                    }
                    return true;
                default:
                    return true;
            }
        }
    }
}
