// Android entry points (com.mkds.port.Native).
#include "port.h"
#include "frame.h"
#include "guest_if.h"

#include <android/native_window_jni.h>
#include <dlfcn.h>
#include <jni.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>

#ifdef PORT_IPC
#include "ipc/ipc.h"
#endif

void android_render_set_window(ANativeWindow *window);
void android_render_set_layout(const int *rects);
void android_render_set_window2(ANativeWindow *window);

// 32-bit: the DS address space must be reserved before anything else claims the low addresses: do it at load time.
// arm64: the game runs in its own process (ipc/ipc.h); this only creates the memory shared with it.
static bool s_memory_ok;
static char s_dir[512];

JNIEXPORT jint JNI_OnLoad(JavaVM *vm, void *reserved) {
    (void) vm, (void) reserved;
#ifdef PORT_IPC
    s_memory_ok = guest_load();
#else
    s_memory_ok = port_mem_init() && guest_load();
#endif
    return JNI_VERSION_1_6;
}

void android_crash_init(const char *dir, bool append);

JNIEXPORT void JNICALL Java_com_mkds_port_Native_init(JNIEnv *env, jclass cls, jstring dir) {
    (void) cls;
    const char *d = (*env)->GetStringUTFChars(env, dir, NULL);
    android_crash_init(d, false);
    snprintf(s_dir, sizeof(s_dir), "%s", d);
    (*env)->ReleaseStringUTFChars(env, dir, d);
    port_log("memory map %s", s_memory_ok ? "reserved" : "NOT reserved");
}

JNIEXPORT jstring JNICALL Java_com_mkds_port_Native_start(JNIEnv *env, jclass cls, jstring rom, jstring save) {
    (void) cls;
    if (!s_memory_ok) {
        return (*env)->NewStringUTF(env, "This device does not let the game reserve its memory at the addresses it "
                                         "needs (0x02000000-0x08000000).");
    }
    const char *rom_path = (*env)->GetStringUTFChars(env, rom, NULL);
    const char *save_path = (*env)->GetStringUTFChars(env, save, NULL);
#ifdef PORT_IPC
    // The game program sits next to this library (native libraries are extracted).
    char exe[600] = "libmkdsgame.so";
    Dl_info self;
    if (dladdr((void *) JNI_OnLoad, &self) && self.dli_fname && strrchr(self.dli_fname, '/')) {
        snprintf(exe, sizeof(exe), "%.*s/libmkdsgame.so", (int) (strrchr(self.dli_fname, '/') - self.dli_fname),
                 self.dli_fname);
    }
    const char *err = ipc_start(exe, rom_path, save_path, s_dir, 59826);
    (*env)->ReleaseStringUTFChars(env, rom, rom_path);
    (*env)->ReleaseStringUTFChars(env, save, save_path);
    if (err) {
        port_log("start: %s", err);
        return (*env)->NewStringUTF(env, err);
    }
    bool ok = true;
#else
    bool ok = port_rom_open(rom_path);
    if (ok) {
        port_save_set_path(save_path);
        char sm64[600];
        snprintf(sm64, sizeof(sm64), "%s/sm64.z64", s_dir);
        port_sm64_set_rom_path(sm64);
    }
    (*env)->ReleaseStringUTFChars(env, rom, rom_path);
    (*env)->ReleaseStringUTFChars(env, save, save_path);
    if (!ok) {
        return (*env)->NewStringUTF(env, "The ROM could not be opened.");
    }
    guest_set_vblank_rate(59826);
    guest_start_game();
#endif
    extern void android_audio_start(void);
    android_audio_start();
    return NULL;
}

JNIEXPORT void JNICALL Java_com_mkds_port_Native_setSurface(JNIEnv *env, jclass cls, jobject surface) {
    (void) cls;
    android_render_set_window(surface ? ANativeWindow_fromSurface(env, surface) : NULL);
}

// A second display (dual-screen devices): the touch screen is drawn on it (render.c).
JNIEXPORT void JNICALL Java_com_mkds_port_Native_setSecondSurface(JNIEnv *env, jclass cls, jobject surface) {
    (void) cls;
    android_render_set_window2(surface ? ANativeWindow_fromSurface(env, surface) : NULL);
}

JNIEXPORT void JNICALL Java_com_mkds_port_Native_setLayout(JNIEnv *env, jclass cls, jint tx, jint ty, jint tw, jint th,
                                                           jint bx, jint by, jint bw, jint bh) {
    (void) env, (void) cls;
    int rects[8] = {tx, ty, tw, th, bx, by, bw, bh};
    android_render_set_layout(rects);
}

void android_set_input(int buttons, bool touching, int x, int y) {
    static PortInput *in; // in memory the guest can address (arm64 in-process bridge)
    if (!in) {
        extern void *host_low_alloc(size_t size);
        in = host_low_alloc(sizeof(*in));
    }
    *in = (PortInput) {(uint16_t) buttons, touching, (uint16_t) x, (uint16_t) y, false, (int8_t) (buttons >> 16)};
    guest_input_set(in);
}

JNIEXPORT void JNICALL Java_com_mkds_port_Native_setInput(JNIEnv *env, jclass cls, jint buttons, jboolean touching,
                                                          jint x, jint y) {
    (void) env, (void) cls;
    android_set_input(buttons, touching, x, y);
}

static bool s_paused, s_sound_test;

JNIEXPORT void JNICALL Java_com_mkds_port_Native_setPaused(JNIEnv *env, jclass cls, jboolean paused) {
    (void) env, (void) cls;
    guest_set_paused(paused);
    s_paused = paused;
    extern void android_audio_pause(bool paused);
    android_audio_pause(paused && !s_sound_test);
    if (paused) {
        guest_save_flush();
    }
}

// The Sound Test (SoundTest.java): seq >= 0 plays that sequence of the sound archive alone (from the start when it is
// another one or restart is set), -1 ends the test; mute: tracks not heard. The audio output runs during the test even with the game paused.
JNIEXPORT void JNICALL Java_com_mkds_port_Native_soundTest(JNIEnv *env, jclass cls, jint seq, jint mute,
                                                           jboolean restart) {
    (void) env, (void) cls;
    s_sound_test = seq != -1;
    guest_sound_test(seq, (uint32_t) mute, restart);
    extern void android_audio_pause(bool paused);
    android_audio_pause(s_paused && !s_sound_test);
}

// The sequence playing (-1 none) in the high half, the ticks played in the low half.
JNIEXPORT jlong JNICALL Java_com_mkds_port_Native_soundTestState(JNIEnv *env, jclass cls) {
    (void) env, (void) cls;
    uint32_t ticks = 0;
    int32_t playing = guest_sound_test_state(&ticks);
    return (jlong) ((uint64_t) (uint32_t) playing << 32 | ticks);
}

// The options screen: the largest 3D scale (0 = as the display needs) and frame interpolation above 60 Hz.
JNIEXPORT void JNICALL Java_com_mkds_port_Native_setGraphics(JNIEnv *env, jclass cls, jint max_scale,
                                                             jboolean interpolate) {
    (void) env, (void) cls;
    extern void android_render_set_options(int max_scale, bool interpolate);
    android_render_set_options(max_scale, interpolate);
}

// Races: the map's size in percent (0 hidden) and its corner; menus: both screens or the touch screen (gl/present.c).
// Textures: 0 original, 1 smooth, 2 HD (gl/gl3d.c).
JNIEXPORT void JNICALL Java_com_mkds_port_Native_log(JNIEnv *env, jclass cls, jstring line) {
    (void) cls;
    const char *l = (*env)->GetStringUTFChars(env, line, NULL);
    if (!l) return;
    port_log("%s", l);
    (*env)->ReleaseStringUTFChars(env, line, l);
}

JNIEXPORT void JNICALL Java_com_mkds_port_Native_setTextureFilter(JNIEnv *env, jclass cls, jint mode) {
    (void) env, (void) cls;
    extern void gl3d_set_texture_filter(int mode);
    gl3d_set_texture_filter(mode);
}

JNIEXPORT void JNICALL Java_com_mkds_port_Native_setHud(JNIEnv *env, jclass cls, jint size_percent, jint corner,
                                                        jint menu_mode) {
    (void) env, (void) cls;
    extern void present_set_hud(int size_percent, int corner, int menu_mode);
    present_set_hud(size_percent, corner, menu_mode);
}

// One screen: where the touch screen's part of the picture is (surface pixels x, y, w, h; w 0 when there is none).
JNIEXPORT void JNICALL Java_com_mkds_port_Native_touchRect(JNIEnv *env, jclass cls, jfloatArray out) {
    (void) cls;
    extern void present_one_touch_rect(float *out);
    float r[4];
    present_one_touch_rect(r);
    (*env)->SetFloatArrayRegion(env, out, 0, 4, r);
}

JNIEXPORT jint JNICALL Java_com_mkds_port_Native_touchAt(JNIEnv *env, jclass cls, jfloat x, jfloat y, jint part) {
    (void) env, (void) cls;
    extern bool present_one_touch_at(float x, float y, int *part, int *out_x, int *out_y);
    int p = part, tx, ty;
    if (!present_one_touch_at(x, y, &p, &tx, &ty)) return -1;
    return tx | ty << 8 | p << 16;
}

// Widescreen: the race view's aspect ratio (the whole display); applies from the next race.
JNIEXPORT void JNICALL Java_com_mkds_port_Native_setWideAspect(JNIEnv *env, jclass cls, jfloat aspect) {
    (void) env, (void) cls;
    extern void present_set_wide(float aspect);
    present_set_wide(aspect);
    guest_set_aspect((int32_t) (aspect * 4096.0f + 0.5f));
}

// The console language for the game (before start): 1 English, 2 French, 3 German, 4 Italian, 5 Spanish.
JNIEXPORT void JNICALL Java_com_mkds_port_Native_setLanguage(JNIEnv *env, jclass cls, jint language) {
    (void) env, (void) cls;
    guest_set_language(language);
}

// The player's name for multiplayer and races (empty: the nickname of the save file). The game's font has the
// Latin characters; anything else becomes '?'.
JNIEXPORT void JNICALL Java_com_mkds_port_Native_setPlayerName(JNIEnv *env, jclass cls, jstring name) {
    (void) cls;
    uint16_t out[PORT_PLAYER_NAME] = {0};
    const jchar *chars = (*env)->GetStringChars(env, name, NULL);
    jsize length = (*env)->GetStringLength(env, name);
    for (jsize i = 0; chars && i < length && i < 10; i++) {
        out[i] = chars[i] >= 0x20 && chars[i] <= 0xff && chars[i] != 0x7f ? chars[i] : '?';
    }
    if (chars) (*env)->ReleaseStringChars(env, name, chars);
    guest_set_player_name(out);
}

// The game's volume in percent (the voice chat is not affected).
JNIEXPORT void JNICALL Java_com_mkds_port_Native_setGameVolume(JNIEnv *env, jclass cls, jint percent) {
    (void) env, (void) cls;
    extern void android_audio_set_volume(int percent);
    android_audio_set_volume(percent);
}

// Whether the game shows a race (the activity picks the screen layout from it).
// The player drives a race (auto-accelerate): after the countdown, before the goal, not in a demo.
JNIEXPORT jint JNICALL Java_com_mkds_port_Native_fps(JNIEnv *env, jclass cls) {
    (void) env, (void) cls;
    extern int android_render_fps(void);
    return android_render_fps();
}

JNIEXPORT jboolean JNICALL Java_com_mkds_port_Native_isDriving(JNIEnv *env, jclass cls) {
    (void) env, (void) cls;
    extern bool present_is_driving(void);
    return present_is_driving();
}

// Mario 64 mode: Mario is the player in this race (auto-accelerate would make him jump).
JNIEXPORT jboolean JNICALL Java_com_mkds_port_Native_isSm64(JNIEnv *env, jclass cls) {
    (void) env, (void) cls;
    extern bool present_is_sm64(void);
    return present_is_sm64();
}

// The wireless unit is on (local or online play): the menus get A and B (errors ask for A).
JNIEXPORT jboolean JNICALL Java_com_mkds_port_Native_isNet(JNIEnv *env, jclass cls) {
    (void) env, (void) cls;
    extern bool present_is_net(void);
    return present_is_net();
}

JNIEXPORT jboolean JNICALL Java_com_mkds_port_Native_isRacePaused(JNIEnv *env, jclass cls) {
    (void) env, (void) cls;
    extern bool present_race_paused(void);
    return present_race_paused();
}

JNIEXPORT jlong JNICALL Java_com_mkds_port_Native_raceInfo(JNIEnv *env, jclass cls) {
    (void) env;
    (void) cls;
    extern uint64_t present_race_info(void);
    return (jlong) present_race_info();
}

JNIEXPORT jboolean JNICALL Java_com_mkds_port_Native_isTestScene(JNIEnv *env, jclass cls) {
    (void) env, (void) cls;
    extern bool present_is_test_scene(void);
    return present_is_test_scene();
}

JNIEXPORT jboolean JNICALL Java_com_mkds_port_Native_isRace(JNIEnv *env, jclass cls) {
    (void) env, (void) cls;
    extern bool present_is_race(void);
    return present_is_race();
}

// The port's settings (PORT_SETTINGS bytes, see port/platform/os.c), before the start.
JNIEXPORT void JNICALL Java_com_mkds_port_Native_setSettings(JNIEnv *env, jclass cls, jbyteArray values) {
    (void) cls;
    uint8_t v[PORT_SETTINGS] = {0};
    jsize n = (*env)->GetArrayLength(env, values);
    (*env)->GetByteArrayRegion(env, values, 0, n < PORT_SETTINGS ? n : PORT_SETTINGS, (jbyte *) v);
    guest_set_settings(v);
}

// A picture for the player's emblem: 32 x 32 RGBA bytes (the Options menu's EMBLEM IMAGE row).
JNIEXPORT void JNICALL Java_com_mkds_port_Native_setEmblem(JNIEnv *env, jclass cls, jbyteArray rgba) {
    (void) cls;
    uint8_t v[4096] = {0};
    jsize n = (*env)->GetArrayLength(env, rgba);
    (*env)->GetByteArrayRegion(env, rgba, 0, n < 4096 ? n : 4096, (jbyte *) v);
    guest_set_emblem(v);
}

// The settings as the game's Options menu last saved them; returns how many times it saved them.
JNIEXPORT jint JNICALL Java_com_mkds_port_Native_settings(JNIEnv *env, jclass cls, jbyteArray out) {
    (void) cls;
    extern uint32_t present_settings(uint8_t *out);
    uint8_t v[PORT_SETTINGS];
    uint32_t seq = present_settings(v);
    jsize n = (*env)->GetArrayLength(env, out);
    (*env)->SetByteArrayRegion(env, out, 0, n < PORT_SETTINGS ? n : PORT_SETTINGS, (const jbyte *) v);
    return (jint) seq;
}

// The last request of the Options menu (the action in the low byte) and how many there were (above it).
JNIEXPORT jlong JNICALL Java_com_mkds_port_Native_action(JNIEnv *env, jclass cls) {
    (void) env, (void) cls;
    extern uint32_t present_action(uint32_t *action);
    uint32_t action;
    uint32_t seq = present_action(&action);
    return (jlong) seq << 8 | (action & 0xff);
}
