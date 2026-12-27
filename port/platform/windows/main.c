// Mario Kart DS for Windows: the game (the same single image as the 32-bit Android build) with an SDL2 window,
// OpenGL 3.3 (gl/ through windows/include/GLES3/gl3.h), SDL audio, the keyboard, gamepads and the mouse as the
// stylus, and a menu bar with the Android app's options (menu.c). The game's own Options menu (Settings) works as on
// the phone: what it saves is kept here too.
#include "pc.h"
#include "frame.h"
#include "guest_if.h"
#include "present.h"
#include "hostapi.h"

#include <GLES3/gl3.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_syswm.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>

#include "pc_ui.h"

char g_pc_dir[MAX_PATH * 3];
PcConfig g_cfg;
SDL_Window *g_window;
HWND g_hwnd;

const wchar_t *pc_wide(const char *s) {
    static wchar_t buf[8][MAX_PATH * 2];
    static int which;
    wchar_t *o = buf[which = (which + 1) & 7];
    if (!MultiByteToWideChar(CP_UTF8, 0, s, -1, o, MAX_PATH * 2)) o[0] = 0;
    return o;
}

static void narrow(const wchar_t *w, char *out, size_t size) {
    if (!WideCharToMultiByte(CP_UTF8, 0, w, -1, out, (int) size, NULL, NULL)) out[0] = 0;
}

// ------------------------------------------------------------------------------------------------------ the log
static FILE *s_log;
static CRITICAL_SECTION s_log_lock;
void pc_log_line(const char *line) {
    static int init;
    if (!init) {
        init = 1;
        InitializeCriticalSection(&s_log_lock);
    }
    EnterCriticalSection(&s_log_lock);
    if (s_log) {
        fprintf(s_log, "%s\n", line);
        fflush(s_log);
    }
    LeaveCriticalSection(&s_log_lock);
}

// --------------------------------------------------------------------------------------------------- the config
// mkds.ini: "key=value" lines. The game's settings are the 48 bytes the game's Options menu shows (s=hex).
static const char *const KEY_NAMES[PC_BIND_COUNT] = {"A", "B", "X", "Y", "L", "R", "START", "SELECT",
                                                     "UP", "DOWN", "LEFT", "RIGHT", "TURBO"};
const char *const g_bind_labels[PC_BIND_COUNT] = {"A", "B", "X", "Y", "L", "R", "START", "SELECT",
                                                  "Up", "Down", "Left", "Right", "Turbo"};
const uint16_t g_bind_bits[PC_BIND_COUNT] = {0x001, 0x002, 0x400, 0x800, 0x200, 0x100, 0x008, 0x004,
                                             0x040, 0x080, 0x020, 0x010, 0x4000};

void pc_default_keys(void) {
    static const SDL_Scancode keys[PC_BIND_COUNT] = {SDL_SCANCODE_X, SDL_SCANCODE_Z, SDL_SCANCODE_S, SDL_SCANCODE_A,
                                                     SDL_SCANCODE_Q, SDL_SCANCODE_W, SDL_SCANCODE_RETURN,
                                                     SDL_SCANCODE_RSHIFT, SDL_SCANCODE_UP, SDL_SCANCODE_DOWN,
                                                     SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_E};
    static const int pads[PC_BIND_COUNT] = {SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X,
                                            SDL_CONTROLLER_BUTTON_Y, SDL_CONTROLLER_BUTTON_LEFTSHOULDER,
                                            SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, SDL_CONTROLLER_BUTTON_START,
                                            SDL_CONTROLLER_BUTTON_BACK, SDL_CONTROLLER_BUTTON_DPAD_UP,
                                            SDL_CONTROLLER_BUTTON_DPAD_DOWN, SDL_CONTROLLER_BUTTON_DPAD_LEFT,
                                            SDL_CONTROLLER_BUTTON_DPAD_RIGHT, -1};
    for (int i = 0; i < PC_BIND_COUNT; i++) {
        g_cfg.key[i] = keys[i];
        g_cfg.pad[i] = pads[i];
    }
}

static void config_path(char *out, size_t size) { snprintf(out, size, "%s\\mkds.ini", g_pc_dir); }

static void config_defaults(void) {
    memset(&g_cfg, 0, sizeof(g_cfg));
    uint8_t *s = g_cfg.s;
    // The PC's defaults: the most the game can show (a phone's are set for its battery).
    s[S_FRAME_RATE] = 1;
    s[S_QUALITY] = 2;
    s[S_DRAW] = 2;
    s[S_MAP_SIZE] = 2;
    s[S_RANKING] = 1;
    s[S_CPU_SHY_GUY] = 1;
    s[S_VOLUME] = 4;
    s[S_SHY_GUY] = 3;
    s[S_TEXTURES] = 1;
    g_cfg.scale = 3;
    g_cfg.vsync = 1;
    // The language of Windows, when the game has it.
    switch (PRIMARYLANGID(GetUserDefaultUILanguage())) {
    case LANG_FRENCH: s[S_LANGUAGE] = 2; break;
    case LANG_GERMAN: s[S_LANGUAGE] = 3; break;
    case LANG_ITALIAN: s[S_LANGUAGE] = 4; break;
    case LANG_SPANISH: s[S_LANGUAGE] = 5; break;
    default: s[S_LANGUAGE] = 1; break;
    }
    pc_default_keys();
}

static void config_load(void) {
    config_defaults();
    char path[MAX_PATH * 3];
    config_path(path, sizeof(path));
    FILE *f = _wfopen(pc_wide(path), L"rb");
    if (!f) return;
    char line[1200];
    while (fgets(line, sizeof(line), f)) {
        char *nl = strpbrk(line, "\r\n");
        if (nl) *nl = 0;
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        const char *k = line, *v = eq + 1;
        if (!strcmp(k, "rom")) snprintf(g_cfg.rom, sizeof(g_cfg.rom), "%s", v);
        else if (!strcmp(k, "mod")) snprintf(g_cfg.mod, sizeof(g_cfg.mod), "%s", v);
        else if (!strcmp(k, "name")) snprintf(g_cfg.name, sizeof(g_cfg.name), "%s", v);
        else if (!strcmp(k, "s")) {
            for (int i = 0; i < PORT_SETTINGS && v[2 * i] && v[2 * i + 1]; i++) {
                unsigned b;
                char h[3] = {v[2 * i], v[2 * i + 1], 0};
                if (sscanf(h, "%x", &b) == 1) g_cfg.s[i] = (uint8_t) b;
            }
        } else if (!strcmp(k, "layout")) g_cfg.layout = atoi(v);
        else if (!strcmp(k, "gap")) g_cfg.gap = atoi(v);
        else if (!strcmp(k, "swap")) g_cfg.swap = atoi(v);
        else if (!strcmp(k, "fps_corner")) g_cfg.fps_corner = atoi(v);
        else if (!strcmp(k, "analog")) g_cfg.analog = atoi(v);
        else if (!strcmp(k, "vsync")) g_cfg.vsync = atoi(v);
        else if (!strcmp(k, "fullscreen")) g_cfg.fullscreen = atoi(v);
        else if (!strcmp(k, "scale")) g_cfg.scale = atoi(v);
        else if (!strcmp(k, "mouse")) g_cfg.mouse_off = !atoi(v);
        else if (!strncmp(k, "key.", 4) || !strncmp(k, "pad.", 4)) {
            for (int i = 0; i < PC_BIND_COUNT; i++) {
                if (strcmp(k + 4, KEY_NAMES[i])) continue;
                if (k[0] == 'k') g_cfg.key[i] = atoi(v);
                else g_cfg.pad[i] = atoi(v);
            }
        }
    }
    fclose(f);
}

void pc_config_save(void) {
    char path[MAX_PATH * 3], tmp[MAX_PATH * 3 + 8];
    config_path(path, sizeof(path));
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE *f = _wfopen(pc_wide(tmp), L"wb");
    if (!f) return;
    fprintf(f, "rom=%s\nmod=%s\nname=%s\ns=", g_cfg.rom, g_cfg.mod, g_cfg.name);
    for (int i = 0; i < PORT_SETTINGS; i++) fprintf(f, "%02x", g_cfg.s[i]);
    fprintf(f, "\nlayout=%d\ngap=%d\nswap=%d\nfps_corner=%d\nanalog=%d\nvsync=%d\nfullscreen=%d\nscale=%d\nmouse=%d\n",
            g_cfg.layout, g_cfg.gap, g_cfg.swap, g_cfg.fps_corner, g_cfg.analog, g_cfg.vsync, g_cfg.fullscreen,
            g_cfg.scale, !g_cfg.mouse_off);
    for (int i = 0; i < PC_BIND_COUNT; i++) fprintf(f, "key.%s=%d\npad.%s=%d\n", KEY_NAMES[i], g_cfg.key[i],
                                                    KEY_NAMES[i], g_cfg.pad[i]);
    fclose(f);
    MoveFileExW(pc_wide(tmp), pc_wide(path), MOVEFILE_REPLACE_EXISTING);
}

// ---------------------------------------------------------------------------------------------- applying options
static int s_started;

static void version_bytes(void) {
    g_cfg.s[S_VERSION_MAJOR] = PC_VERSION_MAJOR;
    g_cfg.s[S_VERSION_MINOR] = PC_VERSION_MINOR;
}

// What the renderer and the game take while running (the rest is read at the start: pc_restart).
void pc_apply(void) {
    version_bytes();
    const uint8_t *s = g_cfg.s;
    static const int map_sizes[4] = {0, 70, 100, 130};
    present_set_hud(map_sizes[s[S_MAP_SIZE] & 3], s[S_MAP_CORNER] & 3, s[S_MENU_SCREENS] > 2 ? 0 : s[S_MENU_SCREENS]);
    extern void gl3d_set_texture_filter(int mode);
    gl3d_set_texture_filter(s[S_TEXTURES] > 2 ? 0 : s[S_TEXTURES]);
    guest_set_settings(g_cfg.s);
    pc_audio_volume(s[S_VOLUME] > 4 ? 100 : s[S_VOLUME] * 25);
    if (g_window) SDL_GL_SetSwapInterval(g_cfg.vsync ? 1 : 0);
    pc_layout_changed();
}

static void save_path(char *out, size_t size) {
    if (g_cfg.mod[0]) snprintf(out, size, "%s\\mods\\%s.sav", g_pc_dir, g_cfg.mod);
    else snprintf(out, size, "%s\\mkds.sav", g_pc_dir);
}

// The game reads its ROM, language and some options at its start: a new process takes the changes (the save file is
// written first).
void pc_restart(void) {
    pc_config_save();
    if (s_started) {
        guest_set_paused(true);
        guest_save_flush();
    }
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(NULL, exe, MAX_PATH);
    STARTUPINFOW si = {sizeof(si)};
    PROCESS_INFORMATION pi;
    if (CreateProcessW(exe, NULL, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    ExitProcess(0);
}

void pc_quit(void) {
    pc_config_save();
    if (s_started) {
        guest_set_paused(true);
        guest_save_flush();
    }
    ExitProcess(0);
}

// ------------------------------------------------------------------------------------------------------- dialogs
bool pc_pick_file(bool save, const wchar_t *title, const wchar_t *filter, const wchar_t *def_ext, char *out,
                  size_t size) {
    wchar_t file[MAX_PATH * 2] = L"";
    if (out[0]) wcsncpy(file, pc_wide(out), MAX_PATH * 2 - 1);
    OPENFILENAMEW o = {sizeof(o)};
    o.hwndOwner = g_hwnd;
    o.lpstrFilter = filter;
    o.lpstrFile = file;
    o.nMaxFile = MAX_PATH * 2;
    o.lpstrTitle = title;
    o.lpstrDefExt = def_ext;
    o.Flags = OFN_NOCHANGEDIR | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    if (!(save ? GetSaveFileNameW(&o) : GetOpenFileNameW(&o))) return false;
    narrow(file, out, size);
    return true;
}

void pc_message(const char *title, const char *text) {
    MessageBoxW(g_hwnd, pc_wide(text), pc_wide(title), MB_OK | MB_ICONINFORMATION);
}

bool pc_ask(const char *title, const char *text) {
    return MessageBoxW(g_hwnd, pc_wide(text), pc_wide(title), MB_YESNO | MB_ICONQUESTION) == IDYES;
}

static bool rom_ok(const char *path, char *why, size_t size) {
    FILE *f = _wfopen(pc_wide(path), L"rb");
    if (!f) {
        snprintf(why, size, "The file cannot be opened.");
        return false;
    }
    char code[5] = {0};
    fseek(f, 0x0c, SEEK_SET);
    size_t n = fread(code, 1, 4, f);
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fclose(f);
    if (n != 4 || memcmp(code, "AMCP", 4) != 0 || len < (16 << 20)) {
        snprintf(why, size, "This is not Mario Kart DS for Europe (game code AMCP)%s%s.", n == 4 ? ": its code is " : "",
                 n == 4 ? code : "");
        return false;
    }
    return true;
}

bool pc_choose_rom(void) {
    char path[MAX_PATH * 3] = "";
    for (;;) {
        if (!pc_pick_file(false, L"Choose your Mario Kart DS ROM (Europe)", L"DS ROM (*.nds)\0*.nds\0All files\0*.*\0",
                          L"nds", path, sizeof(path)))
            return false;
        char why[200];
        if (rom_ok(path, why, sizeof(why))) break;
        pc_message("Mario Kart DS", why);
    }
    // A copy next to the program: the game keeps it open, the original can move.
    char copy[MAX_PATH * 3];
    snprintf(copy, sizeof(copy), "%s\\rom.nds", g_pc_dir);
    if (_wcsicmp(pc_wide(path), pc_wide(copy)) != 0 && !CopyFileW(pc_wide(path), pc_wide(copy), FALSE)) {
        snprintf(g_cfg.rom, sizeof(g_cfg.rom), "%s", path);
    } else {
        snprintf(g_cfg.rom, sizeof(g_cfg.rom), "%s", copy);
    }
    pc_config_save();
    return true;
}

// The save file's place, for exporting and importing (a file the game is not writing: paused first).
void pc_export_save(void) {
    char from[MAX_PATH * 3], to[MAX_PATH * 3] = "mkds.sav";
    save_path(from, sizeof(from));
    guest_set_paused(true);
    guest_save_flush();
    if (pc_pick_file(true, L"Export the save file", L"Save file (*.sav)\0*.sav\0All files\0*.*\0", L"sav", to,
                     sizeof(to))) {
        if (!CopyFileW(pc_wide(from), pc_wide(to), FALSE)) pc_message("Export", "The save file could not be copied.");
    }
    guest_set_paused(false);
}

void pc_import_save(void) {
    char from[MAX_PATH * 3] = "";
    if (!pc_pick_file(false, L"Import a save file (export, DS or emulator)",
                      L"Save file (*.sav;*.dsv;*.bin)\0*.sav;*.dsv;*.bin\0All files\0*.*\0", L"sav", from, sizeof(from)))
        return;
    if (!pc_ask("Import", "The imported save replaces the current progress, and the game restarts. Continue?")) return;
    char to[MAX_PATH * 3], pending[MAX_PATH * 3 + 8];
    save_path(to, sizeof(to));
    snprintf(pending, sizeof(pending), "%s.import", to);
    if (!CopyFileW(pc_wide(from), pc_wide(pending), FALSE)) {
        pc_message("Import", "The file could not be read.");
        return;
    }
    pc_restart();
}

// An imported save replaces the current one before the game reads it (the old one kept as .before-import).
static void take_import(const char *save) {
    char pending[MAX_PATH * 3 + 8], old[MAX_PATH * 3 + 16];
    snprintf(pending, sizeof(pending), "%s.import", save);
    if (GetFileAttributesW(pc_wide(pending)) == INVALID_FILE_ATTRIBUTES) return;
    snprintf(old, sizeof(old), "%s.before-import", save);
    MoveFileExW(pc_wide(save), pc_wide(old), MOVEFILE_REPLACE_EXISTING);
    if (!MoveFileExW(pc_wide(pending), pc_wide(save), MOVEFILE_REPLACE_EXISTING))
        MoveFileExW(pc_wide(old), pc_wide(save), MOVEFILE_REPLACE_EXISTING);
}

void pc_open_folder(void) { ShellExecuteW(NULL, L"open", pc_wide(g_pc_dir), NULL, NULL, SW_SHOWNORMAL); }

void pc_open_log(void) {
    char p[MAX_PATH * 3];
    snprintf(p, sizeof(p), "%s\\log.txt", g_pc_dir);
    ShellExecuteW(NULL, L"open", pc_wide(p), NULL, NULL, SW_SHOWNORMAL);
}

// ------------------------------------------------------------------------------------------------------- audio
static SDL_AudioDeviceID s_audio;
static int s_audio_rate = 48000;
static volatile int s_volume = 256;

void pc_audio_volume(int percent) { s_volume = percent < 0 ? 0 : percent > 100 ? 256 : percent * 256 / 100; }

static void audio_callback(void *user, Uint8 *stream, int len) {
    (void) user;
    int frames = len / 4;
    int16_t *out = (int16_t *) stream;
    guest_snd_render(out, frames, s_audio_rate);
    int v = s_volume;
    if (v < 256)
        for (int i = 0; i < frames * 2; i++) out[i] = (int16_t) ((out[i] * v) >> 8);
}

static void audio_start(void) {
    SDL_AudioSpec want = {0}, have;
    want.freq = 48000;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 512;
    want.callback = audio_callback;
    s_audio = SDL_OpenAudioDevice(NULL, 0, &want, &have, SDL_AUDIO_ALLOW_FREQUENCY_CHANGE);
    if (!s_audio) {
        port_log("audio: %s", SDL_GetError());
        return;
    }
    s_audio_rate = have.freq;
    port_log("audio: %d Hz, %d frames", have.freq, have.samples);
    SDL_PauseAudioDevice(s_audio, 0);
}

static void audio_pause(bool paused) {
    if (s_audio) SDL_PauseAudioDevice(s_audio, paused);
}

// ------------------------------------------------------------------------------------------------------- layout
static int s_layout[8];
static int s_draw_w, s_draw_h;
static bool s_layout_dirty = true;

void pc_layout_changed(void) { s_layout_dirty = true; }

static void fit_screen(int *r, int at, int x, int y, int w, int h) {
    int sh = h < w * 3 / 4 ? h : w * 3 / 4, sw = sh * 4 / 3;
    r[at] = x + (w - sw) / 2;
    r[at + 1] = y + (h - sh) / 2;
    r[at + 2] = sw;
    r[at + 3] = sh;
}

// The layouts of the Android app (ControlsView.classicLayout): 0 widescreen (one picture made of both), 1 stacked,
// 2 side by side, 3 large top, 4 large bottom, 5 top only, 6 bottom only, 7 bottom inset, 8 top inset.
static void compute_layout(int w, int h) {
    int *r = s_layout;
    int layout = g_cfg.layout;
    present_set_wide(layout == 0 ? (float) w / (float) h : 4.0f / 3.0f);
    guest_set_aspect((int32_t) ((layout == 0 ? (float) w / (float) h : 4.0f / 3.0f) * 4096.0f + 0.5f));
    if (layout <= 0 || layout > 8) {
        int one[8] = {0, 0, w, h, 0, 0, w, h};
        memcpy(r, one, sizeof(one));
        return;
    }
    int mode = layout - 1;
    static const int gaps[4] = {0, 12, 24, 40};
    int gap = gaps[g_cfg.gap & 3] * w / 1280;
    memset(r, 0, 8 * sizeof(int));
    if (mode == 4 || mode == 5) {
        fit_screen(r, mode == 5 ? 4 : 0, 0, 0, w, h);
    } else if (mode == 6 || mode == 7) {
        int main = mode == 7 ? 4 : 0, inset = mode == 7 ? 0 : 4;
        fit_screen(r, main, 0, 0, w, h);
        int iw = r[main + 2] / 3, ih = iw * 3 / 4, g = gap > w / 100 ? gap : w / 100;
        fit_screen(r, inset, r[main] + r[main + 2] - iw - g, r[main + 1] + r[main + 3] - ih - g, iw, ih);
    } else if (mode == 0) {
        int split = (h - gap) / 2;
        fit_screen(r, 0, 0, 0, w, split);
        fit_screen(r, 4, 0, split + gap, w, h - split - gap);
    } else {
        int split = mode == 1 ? w / 2 : w * 2 / 3;
        int large = mode == 3 ? 4 : 0, small = mode == 3 ? 0 : 4;
        fit_screen(r, large, gap, 0, split - 2 * gap, h);
        fit_screen(r, small, split, 0, w - split - gap, h);
    }
    if (g_cfg.swap) {
        for (int i = 0; i < 4; i++) {
            int t = r[i];
            r[i] = r[i + 4];
            r[i + 4] = t;
        }
    }
}

// -------------------------------------------------------------------------------------------------------- input
static SDL_GameController *s_pads[4];
static uint32_t s_key_buttons, s_pad_buttons, s_stick_buttons;
static int s_pad_steer; // -127..127, the left stick (analog steering)
static bool s_mouse_down;
static int s_mouse_part = -1, s_touch_x, s_touch_y;
int g_binding = -1;      // the binding asked for (pc_ui.h), -1 none
bool g_binding_pad;      // a gamepad button (else a key)

static void send_input(void) {
    uint32_t buttons = s_key_buttons | s_pad_buttons | s_stick_buttons;
    if (g_binding >= 0) buttons = 0;
    // Auto-accelerate: A held while the player drives, except while braking.
    if (g_cfg.s[S_AUTO_ACCEL] && present_is_driving() && !present_is_sm64() && !(buttons & 0x002)) buttons |= 0x001;
    if (g_cfg.analog && (buttons & 0x030) && s_stick_buttons & 0x030 && s_pad_steer)
        buttons |= (uint32_t) (s_pad_steer & 0xff) << 16;
    static PortInput in;
    in = (PortInput) {(uint16_t) buttons, s_mouse_down && s_mouse_part >= 0, (uint16_t) s_touch_x,
                      (uint16_t) s_touch_y, false, (int8_t) (buttons >> 16)};
    guest_input_set(&in);
}

static void mouse_at(int x, int y, bool down) {
    // Window to drawable pixels (high-DPI displays).
    int ww, wh;
    SDL_GetWindowSize(g_window, &ww, &wh);
    float fx = ww ? (float) x * s_draw_w / ww : x, fy = wh ? (float) y * s_draw_h / wh : y;
    if (down && !s_mouse_down) {
        int part = -1, tx, ty;
        s_mouse_part = present_one_touch_at(fx, fy, &part, &tx, &ty) ? part : -1;
        if (s_mouse_part >= 0) s_touch_x = tx, s_touch_y = ty;
    } else if (down && s_mouse_part >= 0) {
        int part = s_mouse_part, tx, ty;
        if (present_one_touch_at(fx, fy, &part, &tx, &ty)) {
            s_touch_x = tx < 0 ? 0 : tx > 255 ? 255 : tx;
            s_touch_y = ty < 0 ? 0 : ty > 191 ? 191 : ty;
        }
    }
    s_mouse_down = down;
    if (!down) s_mouse_part = -1;
    send_input();
}

static void pad_state(void) {
    uint32_t b = 0, stick = 0;
    int steer = 0;
    for (int p = 0; p < 4; p++) {
        SDL_GameController *c = s_pads[p];
        if (!c) continue;
        for (int i = 0; i < PC_BIND_COUNT; i++)
            if (g_cfg.pad[i] >= 0 && SDL_GameControllerGetButton(c, (SDL_GameControllerButton) g_cfg.pad[i]))
                b |= g_bind_bits[i];
        // The triggers are L and R too; the left stick is the D-pad.
        if (SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 16000) b |= 0x200;
        if (SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 16000) b |= 0x100;
        int x = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTX),
            y = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTY);
        const int dead = 9000;
        if (x < -dead) stick |= 0x020;
        if (x > dead) stick |= 0x010;
        if (y < -16000) stick |= 0x040;
        if (y > 16000) stick |= 0x080;
        if (x < -dead || x > dead) {
            int v = (x < 0 ? x + dead : x - dead) * 127 / (32767 - dead);
            steer = v < -127 ? -127 : v > 127 ? 127 : v;
        }
    }
    if (b != s_pad_buttons || stick != s_stick_buttons || steer != s_pad_steer) {
        s_pad_buttons = b;
        s_stick_buttons = stick;
        s_pad_steer = steer;
        send_input();
    }
}

static void key_event(SDL_Scancode sc, bool down) {
    uint32_t b = 0;
    for (int i = 0; i < PC_BIND_COUNT; i++)
        if (g_cfg.key[i] == (int) sc) b |= g_bind_bits[i];
    if (!b) return;
    if (down) s_key_buttons |= b;
    else s_key_buttons &= ~b;
    send_input();
}

// Binding: the next key (or gamepad button) is the one asked for; Esc keeps the old one, Backspace clears it.
void pc_bind_start(bool pad) {
    g_binding = 0;
    g_binding_pad = pad;
    s_key_buttons = 0;
    send_input();
}

static void bind_take(int code) {
    if (code != -2) {
        if (g_binding_pad) g_cfg.pad[g_binding] = code;
        else g_cfg.key[g_binding] = code;
    }
    if (++g_binding >= PC_BIND_COUNT) {
        g_binding = -1;
        pc_config_save();
    }
    send_input();
}

// ------------------------------------------------------------------------------------------------- text overlay
// Text over the game (FPS counter, race clock, binding prompts): drawn by GDI into a bitmap, shown as a texture.
static GLuint s_text_prog, s_text_vao, s_text_vbo, s_text_tex;
static int s_text_w, s_text_h;
static char s_text_shown[512];
static int s_text_px;

static GLuint shader(GLenum type, const char *src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    return s;
}

static void text_init(void) {
    const char *vs = "#version 300 es\nlayout(location=0) in vec4 p; out vec2 uv;\n"
                     "void main(){ uv = p.zw; gl_Position = vec4(p.xy, 0.0, 1.0); }\n";
    const char *fs = "#version 300 es\nprecision mediump float; in vec2 uv; uniform sampler2D t; out vec4 o;\n"
                     "void main(){ o = texture(t, uv); }\n";
    s_text_prog = glCreateProgram();
    glAttachShader(s_text_prog, shader(GL_VERTEX_SHADER, vs));
    glAttachShader(s_text_prog, shader(GL_FRAGMENT_SHADER, fs));
    glLinkProgram(s_text_prog);
    glGenVertexArrays(1, &s_text_vao);
    glGenBuffers(1, &s_text_vbo);
    glGenTextures(1, &s_text_tex);
    glBindTexture(GL_TEXTURE_2D, s_text_tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

// The text (lines separated by '\n') in white with a dark outline, premultiplied alpha.
static void text_make(const char *text, int px) {
    if (!strcmp(text, s_text_shown) && px == s_text_px) return;
    snprintf(s_text_shown, sizeof(s_text_shown), "%s", text);
    s_text_px = px;
    HDC dc = CreateCompatibleDC(NULL);
    HFONT font = CreateFontW(-px, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0,
                             L"Segoe UI");
    HGDIOBJ old_font = SelectObject(dc, font);
    RECT rc = {0, 0, 4000, 4000};
    const wchar_t *w = pc_wide(text);
    DrawTextW(dc, w, -1, &rc, DT_CALCRECT | DT_NOPREFIX);
    int pad = px / 8 + 2;
    int bw = rc.right + 2 * pad, bh = rc.bottom + 2 * pad;
    BITMAPINFO bi = {{sizeof(BITMAPINFOHEADER), bw, -bh, 1, 32, BI_RGB}};
    uint32_t *bits;
    HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **) &bits, NULL, 0);
    HGDIOBJ old_bmp = SelectObject(dc, bmp);
    memset(bits, 0, (size_t) bw * bh * 4);
    SetBkMode(dc, TRANSPARENT);
    // The outline in red, the text in green: alpha = the larger, colour = the green.
    SetTextColor(dc, RGB(255, 0, 0));
    int o = px / 14 + 1;
    for (int dy = -o; dy <= o; dy++)
        for (int dx = -o; dx <= o; dx++) {
            RECT r = {pad + dx, pad + dy, pad + dx + rc.right, pad + dy + rc.bottom};
            DrawTextW(dc, w, -1, &r, DT_NOPREFIX);
        }
    SetTextColor(dc, RGB(0, 255, 0));
    RECT r = {pad, pad, pad + rc.right, pad + rc.bottom};
    DrawTextW(dc, w, -1, &r, DT_NOPREFIX);
    GdiFlush();
    for (int i = 0; i < bw * bh; i++) {
        uint32_t p = bits[i];
        uint32_t red = (p >> 16) & 0xff, green = (p >> 8) & 0xff, a = red > green ? red : green;
        a = a * 220 / 255 > green ? a * 220 / 255 : green; // the outline a little see-through
        bits[i] = green | green << 8 | green << 16 | a << 24;
    }
    glBindTexture(GL_TEXTURE_2D, s_text_tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, bw, bh, 0, GL_RGBA, GL_UNSIGNED_BYTE, bits);
    s_text_w = bw;
    s_text_h = bh;
    SelectObject(dc, old_bmp);
    SelectObject(dc, old_font);
    DeleteObject(bmp);
    DeleteObject(font);
    DeleteDC(dc);
}

// corner: 0 top right, 1 top left, 2 bottom right, 3 bottom left, 4 the middle.
static void text_draw(const char *text, int corner, int w, int h, int px) {
    if (!text[0]) return;
    text_make(text, px);
    float m = (float) h / 60;
    float x = corner == 4 ? (w - s_text_w) / 2.0f : (corner & 1) ? m : w - m - s_text_w;
    float y = corner == 4 ? (h - s_text_h) / 2.0f : corner >= 2 ? h - m - s_text_h : m;
    float x0 = x / w * 2 - 1, x1 = (x + s_text_w) / w * 2 - 1, y0 = 1 - y / h * 2, y1 = 1 - (y + s_text_h) / h * 2;
    float v[16] = {x0, y0, 0, 0, x1, y0, 1, 0, x0, y1, 0, 1, x1, y1, 1, 1};
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, w, h);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_SCISSOR_TEST);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(s_text_prog);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, s_text_tex);
    glUniform1i(glGetUniformLocation(s_text_prog, "t"), 0);
    glBindVertexArray(s_text_vao);
    glBindBuffer(GL_ARRAY_BUFFER, s_text_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(v), v, GL_STREAM_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 16, (void *) 0);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glDisable(GL_BLEND);
}

// ------------------------------------------------------------------------------------------------ game requests
// The game's Options menu: what it saves is kept, its rows' requests are carried out (as MainActivity does).
static void game_requests(void) {
    static uint32_t settings_seq, action_seq;
    static bool first = true;
    uint8_t v[PORT_SETTINGS];
    uint32_t seq = present_settings(v);
    uint32_t action;
    uint32_t aseq = present_action(&action);
    if (first) {
        settings_seq = seq, action_seq = aseq, first = false;
        return;
    }
    if (seq != settings_seq) {
        settings_seq = seq;
        memcpy(g_cfg.s, v, PORT_SETTINGS);
        version_bytes();
        pc_config_save();
        pc_apply();
        pc_menu_refresh();
    }
    if (aseq != action_seq) {
        action_seq = aseq;
        pc_game_action((int) (action & 0xff));
    }
}

// ------------------------------------------------------------------------------------------------------- start
static bool start_game(void) {
    char rom[MAX_PATH * 3];
    snprintf(rom, sizeof(rom), "%s", g_cfg.rom);
    if (g_cfg.mod[0]) {
        char mod[MAX_PATH * 3];
        pc_mod_path(g_cfg.mod, mod, sizeof(mod));
        if (GetFileAttributesW(pc_wide(mod)) == INVALID_FILE_ATTRIBUTES) {
            g_cfg.mod[0] = 0;
        } else {
            SDL_SetWindowTitle(g_window, "Mario Kart DS - preparing the mod...");
            const char *err = pc_mod_rom(g_cfg.rom, g_cfg.mod, rom, sizeof(rom));
            if (err) {
                port_log("mod: %s could not be prepared (%s), starting the original game", g_cfg.mod, err);
                snprintf(rom, sizeof(rom), "%s", g_cfg.rom);
                g_cfg.mod[0] = 0;
            }
        }
    }
    char save[MAX_PATH * 3];
    save_path(save, sizeof(save));
    take_import(save);
    if (!port_rom_open(rom)) return false;
    port_save_set_path(save);
    const uint8_t *s = g_cfg.s;
    int lang = s[S_LANGUAGE] >= 1 && s[S_LANGUAGE] <= 5 ? s[S_LANGUAGE] : 1;
    // As MainActivity: one screen (0x200), unlock all, a mod, X looks back, Shy Guy's colour, the draw distance, the
    // ranking beside the map.
    guest_set_language(lang | 0x200 | (s[S_UNLOCK] ? 0x100 : 0) | (g_cfg.mod[0] ? 0x400 : 0) |
                       (s[S_LOOK_BACK] ? 0x800 : 0) | (s[S_SHY_GUY] & 7) << 12 | (s[S_DRAW] & 3) << 16 |
                       (s[S_RANKING] ? 1 << 18 : 0));
    version_bytes();
    guest_set_settings(g_cfg.s);
    uint16_t name[PORT_PLAYER_NAME] = {0};
    wchar_t wname[32];
    MultiByteToWideChar(CP_UTF8, 0, g_cfg.name, -1, wname, 32);
    for (int i = 0; i < 10 && wname[i]; i++) name[i] = wname[i] >= 0x20 && wname[i] <= 0xff ? wname[i] : '?';
    guest_set_player_name(name);
    guest_set_vblank_rate(59826);
    guest_start_game();
    s_started = 1;
    audio_start();
    return true;
}

void pc_set_player_name(const char *n) {
    snprintf(g_cfg.name, sizeof(g_cfg.name), "%s", n);
    pc_config_save();
    uint16_t name[PORT_PLAYER_NAME] = {0};
    wchar_t wname[32];
    MultiByteToWideChar(CP_UTF8, 0, g_cfg.name, -1, wname, 32);
    for (int i = 0; i < 10 && wname[i]; i++) name[i] = wname[i] >= 0x20 && wname[i] <= 0xff ? wname[i] : '?';
    guest_set_player_name(name);
}

static void set_fullscreen(bool on) {
    g_cfg.fullscreen = on;
    SDL_SetWindowFullscreen(g_window, on ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
    SetMenu(g_hwnd, on ? NULL : pc_menu_handle());
    SDL_ShowCursor(on && g_cfg.mouse_off ? SDL_DISABLE : SDL_ENABLE);
    pc_layout_changed();
}

void pc_toggle_fullscreen(void) {
    set_fullscreen(!g_cfg.fullscreen);
    pc_config_save();
}

void pc_window_scale(int scale) {
    g_cfg.scale = scale;
    if (g_cfg.fullscreen) set_fullscreen(false);
    // Room for the screens as the layout places them: 256 x 192 each, two side by side or one wide picture.
    int w = 256 * scale, h = 192 * scale;
    if (g_cfg.layout == 0) w = h * 16 / 9;
    else if (g_cfg.layout == 1) h *= 2;
    else if (g_cfg.layout == 2) w *= 2;
    else if (g_cfg.layout == 3 || g_cfg.layout == 4) w = w * 3 / 2;
    SDL_SetWindowSize(g_window, w, h);
    SDL_SetWindowPosition(g_window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    pc_config_save();
}

// ------------------------------------------------------------------------------------------------------- main
static uint64_t now_ns(void) {
    static LARGE_INTEGER freq;
    LARGE_INTEGER c;
    if (!freq.QuadPart) QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&c);
    return (uint64_t) ((double) c.QuadPart * 1e9 / (double) freq.QuadPart);
}

// --check (CI on Windows): the DS's addresses reserved, a VRAM bank seen at its address and kept when it moves.
static int self_check(bool memory_ok) {
    FILE *f = fopen("check.txt", "w");
    int ok = memory_ok;
    if (memory_ok) {
        IO8(0x240) = 0x80; // bank A at the LCDC addresses
        port_vram_remap(0);
        *(volatile uint32_t *) (uintptr_t) 0x06800010 = 0x12345678;
        IO8(0x240) = 0x81; // bank A as main BG at 0x06000000
        port_vram_remap(0);
        uint32_t seen = *(volatile uint32_t *) (uintptr_t) 0x06000010;
        ok = seen == 0x12345678 && hapi_vram_banks()[0x10] == 0x78;
        if (f) fprintf(f, "memory reserved; VRAM bank A moved: %s (%08x)\n", ok ? "ok" : "WRONG", seen);
    } else if (f) {
        extern char g_port_mem_error[];
        fprintf(f, "memory NOT reserved\n%s", g_port_mem_error);
    }
    if (f) fclose(f);
    return ok ? 0 : 1;
}

int main(int argc, char **argv) {
    // The DS's address space first, before anything else takes low addresses (memory_win.c also does it at load).
    bool memory_ok = port_mem_init();
    if (argc > 1 && !strcmp(argv[1], "--check")) return self_check(memory_ok);
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(NULL, exe, MAX_PATH);
    wchar_t *slash = wcsrchr(exe, L'\\');
    if (slash) *slash = 0;
    narrow(exe, g_pc_dir, sizeof(g_pc_dir));
    // The data next to the program when it may write there (a portable folder), else in %APPDATA%\mkds-pc.
    char probe[MAX_PATH * 3];
    snprintf(probe, sizeof(probe), "%s\\mkds.ini", g_pc_dir);
    FILE *t = _wfopen(pc_wide(probe), L"ab");
    if (t) {
        fclose(t);
    } else {
        wchar_t app[MAX_PATH];
        if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_APPDATA, NULL, 0, app))) {
            wcscat(app, L"\\mkds-pc");
            CreateDirectoryW(app, NULL);
            narrow(app, g_pc_dir, sizeof(g_pc_dir));
        }
    }
    char log_path[MAX_PATH * 3];
    snprintf(log_path, sizeof(log_path), "%s\\log.txt", g_pc_dir);
    s_log = _wfopen(pc_wide(log_path), L"w");
    port_log("Mario Kart DS for Windows %d.%d (build %d), data in %s", PC_VERSION_MAJOR, PC_VERSION_MINOR, PC_BUILD,
             g_pc_dir);
    port_log("memory map %s", memory_ok ? "reserved" : "NOT reserved");
    config_load();

    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
    SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON, "1");
    SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON_SMALL, "1");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER | SDL_INIT_EVENTS) != 0) {
        MessageBoxA(NULL, SDL_GetError(), "Mario Kart DS", MB_OK | MB_ICONERROR);
        return 1;
    }
    if (!memory_ok) {
        MessageBoxW(NULL, L"Windows did not let the game reserve its memory at the addresses it needs "
                          L"(0x01FF0000-0x09000000).", L"Mario Kart DS", MB_OK | MB_ICONERROR);
        return 1;
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    int scale = g_cfg.scale < 1 || g_cfg.scale > 6 ? 3 : g_cfg.scale;
    g_window = SDL_CreateWindow("Mario Kart DS", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 192 * scale * 16 / 9,
                                192 * scale, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    SDL_GLContext ctx = g_window ? SDL_GL_CreateContext(g_window) : NULL;
    if (!ctx) {
        MessageBoxA(NULL, "OpenGL 3.3 is needed (update the graphics driver).", "Mario Kart DS", MB_OK | MB_ICONERROR);
        return 1;
    }
    SDL_SysWMinfo wm;
    SDL_VERSION(&wm.version);
    if (SDL_GetWindowWMInfo(g_window, &wm)) g_hwnd = wm.info.win.window;
    port_gl_load();
    port_log("gl: %s, %s", (const char *) glGetString(GL_RENDERER), (const char *) glGetString(GL_VERSION));
    SDL_GL_SetSwapInterval(g_cfg.vsync ? 1 : 0);
    present_init();
    text_init();
    pc_menu_build();
    SDL_EventState(SDL_SYSWMEVENT, SDL_ENABLE);

    // The ROM: the one chosen before, or ask.
    char why[200];
    if (!g_cfg.rom[0] || !rom_ok(g_cfg.rom, why, sizeof(why))) {
        pc_message("Mario Kart DS",
                   "Choose your own Mario Kart DS ROM (Europe, .nds), dumped from your cartridge. It is copied next to "
                   "the program; the save file, settings and mods are kept there too.");
        if (!pc_choose_rom()) return 0;
    }
    pc_apply();
    if (!start_game()) {
        pc_message("Mario Kart DS", "The ROM could not be opened.");
        g_cfg.rom[0] = 0;
        pc_config_save();
        return 1;
    }
    if (g_cfg.fullscreen) set_fullscreen(true);
    SDL_SetWindowTitle(g_window, g_cfg.mod[0] ? "Mario Kart DS (mod)" : "Mario Kart DS");

    uint64_t snap_time = 0, last_swap = 0, fps_since = 0;
    double swap_interval = 1.0 / 60;
    const double game_period = 1.0 / 59.8261;
    int games = 0, swaps = 0, fps_display = 0, fps_game = 0;
    uint64_t last_requests = 0;
    for (;;) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
            case SDL_QUIT: pc_quit(); break;
            case SDL_WINDOWEVENT:
                if (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) pc_layout_changed();
                if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
                    s_key_buttons = 0;
                    send_input();
                }
                break;
            case SDL_KEYDOWN:
            case SDL_KEYUP: {
                bool down = e.type == SDL_KEYDOWN;
                SDL_Scancode sc = e.key.keysym.scancode;
                if (g_binding >= 0 && !g_binding_pad) {
                    if (down && !e.key.repeat) {
                        if (sc == SDL_SCANCODE_ESCAPE) {
                            bind_take(-2);
                        } else if (sc == SDL_SCANCODE_BACKSPACE) {
                            bind_take(-1);
                        } else {
                            bind_take((int) sc);
                        }
                    }
                    break;
                }
                if (g_binding >= 0 && down && sc == SDL_SCANCODE_ESCAPE) {
                    bind_take(-2);
                    break;
                }
                if (down && !e.key.repeat) {
                    if (sc == SDL_SCANCODE_F11 || (sc == SDL_SCANCODE_RETURN && (e.key.keysym.mod & KMOD_ALT))) {
                        pc_toggle_fullscreen();
                        break;
                    }
                    if (sc == SDL_SCANCODE_ESCAPE && g_cfg.fullscreen) {
                        pc_toggle_fullscreen();
                        break;
                    }
                }
                if (!e.key.repeat) key_event(sc, down);
                break;
            }
            case SDL_MOUSEBUTTONDOWN:
            case SDL_MOUSEBUTTONUP:
                if (e.button.button == SDL_BUTTON_LEFT) mouse_at(e.button.x, e.button.y, e.type == SDL_MOUSEBUTTONDOWN);
                break;
            case SDL_MOUSEMOTION:
                if (s_mouse_down) mouse_at(e.motion.x, e.motion.y, true);
                break;
            case SDL_CONTROLLERDEVICEADDED:
                for (int p = 0; p < 4; p++) {
                    if (s_pads[p]) continue;
                    s_pads[p] = SDL_GameControllerOpen(e.cdevice.which);
                    if (s_pads[p]) port_log("gamepad: %s", SDL_GameControllerName(s_pads[p]));
                    break;
                }
                break;
            case SDL_CONTROLLERDEVICEREMOVED:
                for (int p = 0; p < 4; p++) {
                    if (s_pads[p] &&
                        SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(s_pads[p])) == e.cdevice.which) {
                        SDL_GameControllerClose(s_pads[p]);
                        s_pads[p] = NULL;
                    }
                }
                break;
            case SDL_CONTROLLERBUTTONDOWN:
                if (g_binding >= 0 && g_binding_pad) bind_take(e.cbutton.button);
                break;
            case SDL_SYSWMEVENT:
                if (e.syswm.msg->msg.win.msg == WM_COMMAND && HIWORD(e.syswm.msg->msg.win.wParam) == 0)
                    pc_menu_command(LOWORD(e.syswm.msg->msg.win.wParam));
                break;
            }
        }
        pad_state();
        // Auto-accelerate follows races starting and ending.
        if (g_cfg.s[S_AUTO_ACCEL]) send_input();
        uint64_t now = now_ns();
        if (now - last_requests > 150000000ull) {
            last_requests = now;
            game_requests();
        }

        int w, h;
        SDL_GL_GetDrawableSize(g_window, &w, &h);
        if (w <= 0 || h <= 0) {
            SDL_Delay(10);
            continue;
        }
        if (w != s_draw_w || h != s_draw_h || s_layout_dirty) {
            s_draw_w = w, s_draw_h = h;
            s_layout_dirty = false;
            compute_layout(w, h);
        }
        const FrameSnapshot *f = guest_frame_acquire();
        if (f) {
            games++;
            int rect_h = s_layout[3] > s_layout[7] ? s_layout[3] : s_layout[7];
            int sc = (rect_h + 191) / 192;
            if (sc < 1) sc = 1;
            if (sc > 8) sc = 8;
            int res = g_cfg.s[S_RESOLUTION];
            if (res >= 1 && res <= 5) sc = res == 5 ? 8 : res;
            present_update(f, sc);
            snap_time = f->time_ns;
        }
        // Above 60 Hz the 3D is drawn between the last two game frames, as on the phone.
        float tt = 1.0f;
        if (g_cfg.s[S_FRAME_RATE] && swap_interval < 1.0 / 75 && snap_time) {
            double since = (double) (int64_t) (now_ns() - snap_time) / 1e9;
            tt = (float) (since / game_period);
            if (tt < 0) tt = 0;
            if (tt > 1) tt = 1;
        }
        present_draw(s_layout, w, h, tt);
        // Text over the picture.
        int px = h / 28 < 14 ? 14 : h / 28;
        if (g_binding >= 0) {
            char b[160];
            snprintf(b, sizeof(b), "%s for %s\n(Esc: keep it%s)", g_binding_pad ? "Press the gamepad button" : "Press the key",
                     g_bind_labels[g_binding], g_binding_pad ? "" : ", Backspace: none");
            text_draw(b, 4, w, h, px * 3 / 2);
        } else {
            char hud[96] = "";
            int show = g_cfg.s[45] & 3;
            uint64_t info = show ? present_race_info() : 0;
            int time = (int) (uint32_t) info;
            if (time && present_is_race()) {
                int ms = time - 1, n = 0;
                if (show & 1) n += snprintf(hud + n, sizeof(hud) - n, "%d'%02d\"%03d", ms / 60000, ms / 1000 % 60, ms % 1000);
                if (show & 2) snprintf(hud + n, sizeof(hud) - n, "%s%d km/h", n ? "\n" : "", (int) (info >> 32));
                text_draw(hud, 2, w, h, px);
            }
            if (g_cfg.s[S_FPS]) {
                char fps[48];
                snprintf(fps, sizeof(fps), "%d fps  (game %d)", fps_display, fps_game);
                text_draw(fps, g_cfg.fps_corner & 3, w, h, px * 3 / 4);
            }
        }
        SDL_GL_SwapWindow(g_window);
        uint64_t after = now_ns();
        if (last_swap) {
            double d = (double) (after - last_swap) / 1e9;
            if (d < 0.1) swap_interval = swap_interval * 0.95 + d * 0.05;
        }
        last_swap = after;
        swaps++;
        if (!fps_since) fps_since = after;
        if (after - fps_since >= 1000000000ull) {
            double secs = (double) (after - fps_since) / 1e9;
            fps_display = (int) (swaps / secs + 0.5);
            fps_game = (int) (games / secs + 0.5);
            swaps = games = 0;
            fps_since = after;
        }
        // Without vertical sync, at most about 4x the game's rate.
        if (!g_cfg.vsync && after - snap_time < 4000000ull) SDL_Delay(1);
        (void) audio_pause;
    }
}
