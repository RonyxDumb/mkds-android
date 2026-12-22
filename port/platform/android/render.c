// Android presentation thread: an OpenGL ES 3 context on the activity's surface, drawing each new frame with
// gl/present.c at the display's refresh rate.
#include "port.h"
#include "frame.h"
#include "present.h"
#include "guest_if.h"

#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/native_window.h>
#include <math.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <sys/system_properties.h>
#include <time.h>
#include <unistd.h>

static pthread_mutex_t s_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t s_cond = PTHREAD_COND_INITIALIZER;
static ANativeWindow *s_window; // requested window
static bool s_window_changed;
// A second display (dual-screen devices, issue #22): the touch screen is drawn there, the top screen on the first.
static ANativeWindow *s_window2;
static bool s_window2_changed;
static int s_layout[8] = {0, 0, 256, 192, 256, 0, 256, 192};
static pthread_t s_thread;
static bool s_thread_running;
// The options screen: the largest 3D scale (1 = the DS resolution, 0 = as large as the display needs) and whether
// frames are interpolated above 60 Hz.
static volatile int s_max_scale, s_interpolate = 1;

// The FPS counter (Options -> Graphics): frames shown and game frames drawn in the last second.
static volatile int s_fps_display, s_fps_game;
int android_render_fps(void) { return s_fps_display << 16 | s_fps_game; }

void android_render_set_options(int max_scale, bool interpolate) {
    s_max_scale = max_scale;
    s_interpolate = interpolate;
}

// RG Rotate fork: `adb shell setprop debug.mkds.prof 1` logs, each second, the frames shown, the game's frames, the
// longest time between two frames shown and the average CPU time spent on them, and present.c's own times.
static bool prof_wanted(void) {
    char v[PROP_VALUE_MAX] = "";
    return __system_property_get("debug.mkds.prof", v) > 0 && v[0] == '1';
}
static double now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1e3 + ts.tv_nsec / 1e6;
}

// RG Rotate fork: the game's VBlank in step with a 60 Hz display. Left to its own 59.83 Hz clock, the game's frames
// slide against the display's, and while the two nearly coincide a little jitter shows one frame twice and the next
// never (up to 5 a second). So the game's clock is steered, within 1 %, until each frame is ready PACE_AGE_MS before it
// is taken: early enough for the jitter, late enough to add little delay. The game then runs 0.3 % fast.
// Square displays only (phones as upstream); not online, where the players' clocks steer each other (wm7.c).
#define PACE_AGE_MS 5.0
#define GAME_RATE_MHZ 59826
static void pace_game(const FrameSnapshot *f, double age_ms, double display_period, int w, int h) {
    static uint32_t set = GAME_RATE_MHZ;
    double rate = GAME_RATE_MHZ, period = display_period * 1e3;
    bool square = abs(w - h) * 100 <= 8 * h;
    if (square && !f->net && period > 1e3 / 61.0 && period < 1e3 / 59.0) {
        double err = fmod(PACE_AGE_MS - age_ms, period); // > 0: the game must be earlier
        if (err > period / 2) err -= period;
        if (err < -period / 2) err += period;
        double nudge = err / period * 0.05;
        if (nudge > 0.01) nudge = 0.01;
        if (nudge < -0.01) nudge = -0.01;
        rate = 1e6 / period * (1 + nudge);
    }
    uint32_t mhz = (uint32_t) (rate + 0.5);
    if (mhz != set) guest_set_vblank_rate(set = mhz);
}

static void *render_thread(void *arg) {
    (void) arg;
    EGLDisplay dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    eglInitialize(dpy, NULL, NULL);
    const EGLint cfg_attr[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
                               EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_NONE};
    EGLConfig cfg;
    EGLint n;
    eglChooseConfig(dpy, cfg_attr, &cfg, 1, &n);
    const EGLint ctx_attr[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    EGLContext ctx = eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, ctx_attr);
    EGLSurface surf = EGL_NO_SURFACE;
    ANativeWindow *window = NULL, *window2 = NULL;
    EGLSurface surf2 = EGL_NO_SURFACE;
    bool gl_ready = false;
    uint64_t snap_time = 0, last_swap = 0;
    double swap_interval = 1.0 / 60; // measured display period (smoothed)
    const double game_period = 1.0 / 59.8261;

    for (;;) {
        pthread_mutex_lock(&s_lock);
        while (!s_window && !s_window_changed) {
            pthread_cond_wait(&s_cond, &s_lock);
        }
        if (s_window_changed) {
            s_window_changed = false;
            if (surf != EGL_NO_SURFACE) {
                eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
                eglDestroySurface(dpy, surf);
                surf = EGL_NO_SURFACE;
            }
            if (window) {
                ANativeWindow_release(window);
            }
            window = s_window;
            if (window) {
                ANativeWindow_acquire(window);
                surf = eglCreateWindowSurface(dpy, cfg, window, NULL);
                eglMakeCurrent(dpy, surf, surf, ctx);
                eglSwapInterval(dpy, 1);
                if (!gl_ready) {
                    gl_ready = true;
                    present_init();
                }
            }
        }
        if (s_window2_changed && window) {
            s_window2_changed = false;
            if (surf2 != EGL_NO_SURFACE) {
                eglMakeCurrent(dpy, surf, surf, ctx);
                eglDestroySurface(dpy, surf2);
                surf2 = EGL_NO_SURFACE;
            }
            if (window2) ANativeWindow_release(window2);
            window2 = s_window2;
            if (window2) {
                ANativeWindow_acquire(window2);
                surf2 = eglCreateWindowSurface(dpy, cfg, window2, NULL);
                if (surf2 != EGL_NO_SURFACE && eglMakeCurrent(dpy, surf2, surf2, ctx)) {
                    eglSwapInterval(dpy, 0); // the first display sets the pace
                } else if (surf2 != EGL_NO_SURFACE) {
                    eglDestroySurface(dpy, surf2);
                    surf2 = EGL_NO_SURFACE;
                }
                eglMakeCurrent(dpy, surf, surf, ctx);
            }
        }
        bool have_window = window != NULL;
        int layout[8];
        memcpy(layout, s_layout, sizeof(layout));
        pthread_mutex_unlock(&s_lock);
        if (!have_window) {
            continue;
        }
        int w = ANativeWindow_getWidth(window), h = ANativeWindow_getHeight(window);
        static double prof_update, prof_draw, prof_swap, prof_longest; // RG Rotate fork (prof_wanted)
        static int prof_late;
        double p0 = now_ms();
        const FrameSnapshot *f = guest_frame_acquire();
        static int games, swaps;
        static uint64_t fps_since;
        if (f) {
            games++;
            pace_game(f, p0 - f->time_ns / 1e6, swap_interval, w, h);
        }
        static uint64_t prof_first, prof_last; // the game's own frame numbers: how many it made, shown or not
        if (f) {
            if (!prof_first) prof_first = f->number;
            prof_last = f->number;
        }
        if (f) {
            // Internal 3D resolution: enough for the larger on-screen rectangle.
            int rect_h = layout[3] > layout[7] ? layout[3] : layout[7];
            // RG Rotate fork: the 3D is never taller than a 4:3 picture as wide as the rectangle (a square display
            // shows a 720 x 540 race view: scale 3, 768 x 576, not 4 for its 720 rows; half the pixels to shade).
            int rect_w = layout[3] > layout[7] ? layout[2] : layout[6];
            if (rect_w > 0 && rect_w * 3 / 4 < rect_h) rect_h = rect_w * 3 / 4;
            int scale = (rect_h + 191) / 192;
            if (scale < 1) scale = 1;
            if (scale > 6) scale = 6;
            // A chosen 3D resolution (Settings, 1x..8x as in the Switch port) is used as it is: above the display's
            // need it is supersampling.
            if (s_max_scale > 0) scale = s_max_scale > 8 ? 8 : s_max_scale;
            present_update(f, scale);
            snap_time = f->time_ns;
        }
        // Above 60 Hz the 3D is drawn between the last two game frames, one game frame behind (the snapshot taken
        // at snap_time is reached one period later), so that motion is smooth at 90, 120 or 144 Hz.
        struct timespec ts;
        clock_gettime(CLOCK_MONOTONIC, &ts);
        uint64_t now = (uint64_t) ts.tv_sec * 1000000000ull + (uint64_t) ts.tv_nsec;
        float t = 1.0f;
        if (s_interpolate && swap_interval < 1.0 / 75 && snap_time) {
            double since = (double) (int64_t) (now - snap_time) / 1e9;
            t = (float) (since / game_period);
            if (t < 0) t = 0;
            if (t > 1) t = 1;
        }
        if (surf2 != EGL_NO_SURFACE && eglMakeCurrent(dpy, surf2, surf2, ctx)) {
            int w2 = ANativeWindow_getWidth(window2), h2 = ANativeWindow_getHeight(window2);
            int bottom[8] = {0, 0, 0, 0, 0, 0, w2, h2};
            present_draw(bottom, w2, h2, t);
            eglSwapBuffers(dpy, surf2);
            eglMakeCurrent(dpy, surf, surf, ctx);
        }
        double p1 = now_ms();
        present_draw(layout, w, h, t);
        double p2 = now_ms();
        eglSwapBuffers(dpy, surf);
        prof_update += p1 - p0, prof_draw += p2 - p1, prof_swap += now_ms() - p2;
        clock_gettime(CLOCK_MONOTONIC, &ts);
        uint64_t after = (uint64_t) ts.tv_sec * 1000000000ull + (uint64_t) ts.tv_nsec;
        if (last_swap) {
            double d = (double) (after - last_swap) / 1e9;
            if (d * 1e3 > prof_longest) prof_longest = d * 1e3;
            if (d > 0.025) prof_late++;
            if (d < 0.1) swap_interval = swap_interval * 0.95 + d * 0.05;
        }
        last_swap = after;
        swaps++;
        if (!fps_since) fps_since = after;
        if (after - fps_since >= 1000000000ull) {
            double secs = (double) (after - fps_since) / 1e9;
            s_fps_display = (int) (swaps / secs + 0.5);
            s_fps_game = (int) (games / secs + 0.5);
            if (g_present_prof) {
                port_log("prof: shown %d, game %d of %d, late %d, longest %.1f ms; update %.2f, draw %.2f, swap %.2f ms; %dx%d",
                         s_fps_display, s_fps_game,
                         (int) ((prof_last - prof_first) / secs + 0.5), prof_late, prof_longest, prof_update / swaps, prof_draw / swaps,
                         prof_swap / swaps, w, h);
            }
            g_present_prof = prof_wanted();
            prof_update = prof_draw = prof_swap = prof_longest = 0;
            prof_late = 0;
            prof_first = prof_last;
            swaps = games = 0;
            fps_since = after;
        }
    }
    return NULL;
}

void android_render_set_window(ANativeWindow *window) {
    pthread_mutex_lock(&s_lock);
    if (s_window) {
        ANativeWindow_release(s_window);
    }
    s_window = window;
    s_window_changed = true;
    if (!s_thread_running) {
        s_thread_running = true;
        pthread_create(&s_thread, NULL, render_thread, NULL);
    }
    pthread_cond_signal(&s_cond);
    pthread_mutex_unlock(&s_lock);
    // A destroyed surface must not be used after surfaceDestroyed returns: wait for the render thread to let go.
    while (!window) {
        pthread_mutex_lock(&s_lock);
        bool pending = s_window_changed;
        pthread_mutex_unlock(&s_lock);
        if (!pending) break;
        usleep(1000);
    }
}

// The second display's surface (NULL: none). Like the first, not used after this returns with NULL.
void android_render_set_window2(ANativeWindow *window) {
    pthread_mutex_lock(&s_lock);
    if (s_window2) ANativeWindow_release(s_window2);
    s_window2 = window;
    s_window2_changed = true;
    pthread_cond_signal(&s_cond);
    pthread_mutex_unlock(&s_lock);
    while (!window) {
        pthread_mutex_lock(&s_lock);
        bool pending = s_window2_changed && s_window && s_thread_running;
        pthread_mutex_unlock(&s_lock);
        if (!pending) break;
        usleep(1000);
    }
}

void android_render_set_layout(const int *rects) {
    pthread_mutex_lock(&s_lock);
    memcpy(s_layout, rects, sizeof(s_layout));
    pthread_mutex_unlock(&s_lock);
}
