// The menu bar: the Android app's options (OptionsScreen.java), without what only a phone has (touch buttons, tilt,
// vibration). Each change is kept in mkds.ini and given to the game at once; those the game reads at its start ask to
// restart it.
#include "pc_ui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <winhttp.h>
#include <shellapi.h>

#include "guest_if.h"
#include <SDL2/SDL.h>

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_ONLY_GIF
#define STBI_NO_STDIO
#include "stb_image.h"

enum { K_SUB, K_END, K_SEP, K_BIT, K_CHOICE, K_FBOOL, K_FCHOICE, K_ACTION, K_MODS, K_NOTE };
enum { ACT_ROM = 1, ACT_EXPORT, ACT_IMPORT, ACT_NAME, ACT_FOLDER, ACT_LOG, ACT_RESTART, ACT_QUIT, ACT_FULLSCREEN,
       ACT_SCALE1, ACT_SCALE2, ACT_SCALE3, ACT_SCALE4, ACT_SCALE5, ACT_KEYS, ACT_PAD, ACT_RESET_KEYS, ACT_UPDATES,
       ACT_ABOUT, ACT_CONTROLS, ACT_MOD_ADD, ACT_MOD_REMOVE, ACT_MOD_NONE };

typedef struct {
    uint8_t kind;
    uint8_t byte;    // K_BIT, K_CHOICE: the settings byte
    uint8_t mask;    // K_BIT: the bit; K_CHOICE: the field (0: the whole byte)
    uint8_t restart; // the game reads it at its start
    const char *label;
    const char *options; // K_CHOICE, K_FCHOICE: '|'-separated
    const uint8_t *map;  // K_CHOICE: the byte's value of each option (NULL: the option's index)
    int *front;          // K_FBOOL, K_FCHOICE
    int action;          // K_ACTION
} Item;

static const uint8_t SHY_ROWS[8] = {3, 0, 1, 2, 4, 5, 6, 7};
static const uint8_t LANGS[5] = {1, 2, 3, 4, 5};
#define ITEMS17 "Off|Green Shell|Red Shell|Banana|Fake Item Box|Mushroom|Triple Mushrooms|Bob-omb|Blue Shell|" \
                "Lightning|Triple Green Shells|Triple Bananas|Triple Red Shells|Star|Golden Mushroom|Bullet Bill|"  \
                "Blooper|Boo"

#define SUB(l) {K_SUB, 0, 0, 0, l, NULL, NULL, NULL, 0}
#define END {K_END, 0, 0, 0, NULL, NULL, NULL, NULL, 0}
#define SEP {K_SEP, 0, 0, 0, NULL, NULL, NULL, NULL, 0}
#define BIT(l, b, m) {K_BIT, b, m, 0, l, NULL, NULL, NULL, 0}
#define BITR(l, b, m) {K_BIT, b, m, 1, l, NULL, NULL, NULL, 0}
#define CHOICE(l, b, m, o) {K_CHOICE, b, m, 0, l, o, NULL, NULL, 0}
#define FBOOL(l, p) {K_FBOOL, 0, 0, 0, l, NULL, NULL, p, 0}
#define FCHOICE(l, p, o) {K_FCHOICE, 0, 0, 0, l, o, NULL, p, 0}
#define ACTION(l, a) {K_ACTION, 0, 0, 0, l, NULL, NULL, NULL, a}
#define NOTE(l) {K_NOTE, 0, 0, 0, l, NULL, NULL, NULL, 0}

static const Item ITEMS[] = {
    SUB("&File"),
        ACTION("Choose the &ROM...", ACT_ROM),
        {K_MODS, 0, 0, 0, "&Mods", NULL, NULL, NULL, 0},
        SEP,
        ACTION("&Export the save file...", ACT_EXPORT),
        ACTION("&Import a save file...", ACT_IMPORT),
        ACTION("Player &name...", ACT_NAME),
        NOTE("Emblem from a picture: in the game, Options > Settings"),
        SEP,
        ACTION("Open the data &folder", ACT_FOLDER),
        ACTION("Game &log", ACT_LOG),
        SEP,
        ACTION("Re&start the game", ACT_RESTART),
        ACTION("&Quit", ACT_QUIT),
    END,
    SUB("&Display"),
        ACTION("&Full screen\tF11", ACT_FULLSCREEN),
        SUB("&Window size"),
            ACTION("1x", ACT_SCALE1), ACTION("2x", ACT_SCALE2), ACTION("3x", ACT_SCALE3), ACTION("4x", ACT_SCALE4),
            ACTION("5x", ACT_SCALE5),
        END,
        SEP,
        FCHOICE("Screen &layout", &g_cfg.layout, "Widescreen|Stacked|Side by side|Large top|Large bottom|Top only|"
                                                 "Bottom only|Bottom inset|Top inset"),
        FCHOICE("Screen &spacing", &g_cfg.gap, "None|Narrow|Medium|Wide"),
        FBOOL("S&wap screens", &g_cfg.swap),
        CHOICE("&Menus", S_MENU_SCREENS, 0, "Both screens|Touch screen|One screen"),
        SEP,
        CHOICE("&Frame rate", S_FRAME_RATE, 0, "60 fps|Display max"),
        FBOOL("&Vertical sync", &g_cfg.vsync),
        CHOICE("3D &resolution", S_RESOLUTION, 0, "Auto|1x|2x|3x|4x|8x"),
        CHOICE("&Textures", S_TEXTURES, 0, "Original|Smooth|HD"),
        CHOICE("&Quality", S_QUALITY, 0, "DS|High|Ultra"),
        CHOICE("&Zone light", S_ZONE_LIGHT, 0, "Off|Smooth|Cel shading"),
        CHOICE("Sky &glow", S_SKY_GLOW, 0, "Off|On"),
        {K_CHOICE, S_DRAW, 0, 1, "&Objects drawn", "As on DS|Farther|Always", NULL, NULL, 0},
        SEP,
        BIT("Show &FPS", S_FPS, 0xff),
        FCHOICE("FPS counter &position", &g_cfg.fps_corner, "Top right|Top left|Bottom right|Bottom left"),
        FBOOL("&Hide the mouse in full screen", &g_cfg.mouse_off),
    END,
    SUB("&Race view"),
        BIT("&First-person view", 43, 0xff),
        CHOICE("Field of &view", 44, 0, "Normal|+5%|+10%|+15%|+20%|+25%|+30%"),
        SEP,
        CHOICE("&Map and ranking", S_MAP_SIZE, 0, "Hidden|S|M|L"),
        CHOICE("Map &corner", S_MAP_CORNER, 0, "Bottom right|Bottom left|Top right|Top left"),
        BITR("&Ranking beside the map", S_RANKING, 0xff),
        BIT("Race &timer", 45, 1),
        BIT("&Speedometer", 45, 2),
        BIT("&Beta look", 45, 4),
    END,
    SUB("&Audio"),
        CHOICE("&Master volume", S_VOLUME, 0, "0%|25%|50%|75%|100%"),
        CHOICE("M&usic volume", S_MUSIC_VOLUME, 0, "100%|75%|50%|25%|0%"),
        CHOICE("&Sound effects volume", S_SOUND_VOLUME, 0, "100%|75%|50%|25%|0%"),
    END,
    SUB("&Controls"),
        ACTION("Set the &keyboard keys...", ACT_KEYS),
        ACTION("Set the &gamepad buttons...", ACT_PAD),
        ACTION("&Default keys and buttons", ACT_RESET_KEYS),
        ACTION("&Show the controls", ACT_CONTROLS),
        SEP,
        BIT("&Auto-accelerate", S_AUTO_ACCEL, 0xff),
        FBOOL("A&nalog steering (gamepad stick)", &g_cfg.analog),
        CHOICE("&Turbo button", 47, 3, "Off|On"),
        BIT("S&wap item and drift", 47, 4),
        BITR("X &looks back", S_LOOK_BACK, 0xff),
    END,
    SUB("C&heats"),
        SUB("Your &kart"),
            BIT("Permanent star", 33, 1), BIT("No terrain slowdown", 33, 2), BIT("Easy mini-turbo", 33, 4),
            BIT("No spinouts", 33, 8), BIT("No lightning shrink", 33, 16), BIT("No Blooper ink", 33, 32),
            CHOICE("Top speed", 36, 0, "100%|125%|150%|175%|200%|225%|250%|275%|300%|325%|350%|375%|400%|75%|50%|25%"),
            CHOICE("CPU speed", 48, 0, "As the game|75%|50%|25%|Frozen"),
            BIT("Slippery karts", 49, 2),
            CHOICE("Push between karts", 50, 0, "As the game|None|50%|150%|200%"),
            BIT("Moon jump", 33, 64), BIT("Quick respawn", 33, 128), BIT("Perfect rocket start", 34, 1),
            BIT("Always turbo", 34, 8), BIT("Drive through traffic", 34, 2), BIT("Drive through racers", 34, 4),
            CHOICE("VS lap count", 37, 0, "Course|1|2|3|4|5"),
        END,
        SUB("Your &items"),
            BIT("Infinite mushrooms", 34, 16), BIT("Instant roulette", 34, 32),
            CHOICE("Item box override", 38, 0, ITEMS17), CHOICE("Refill item", 39, 0, ITEMS17),
            BIT("Rapid fire", 34, 64), BIT("Longer Boo", 35, 1), BIT("Longer Bullet Bill", 35, 2),
            BIT("Blue shell shield", 35, 4), BIT("Fast blue shells", 35, 32), BIT("Mega Bob-ombs", 35, 64),
            BIT("Short Bob-omb fuse", 35, 128),
        END,
        SUB("&CPU rivals"),
            BIT("No CPU items", 34, 128), CHOICE("CPU item boxes", 40, 0, ITEMS17),
        END,
        SUB("C&haracters"),
            CHOICE("Player size", 41, 0, "100%|50%|75%|125%|150%|200%"),
            CHOICE("CPU size", 42, 0, "100%|50%|75%|125%|150%|200%"),
            BIT("Bouncing Yaris", 35, 8),
            BIT("Everyone celebrates", 49, 1),
            BIT("100% completed", 35, 16),
        END,
        NOTE("Cheats are for races on this PC: not online"),
    END,
    SUB("&Game"),
        {K_CHOICE, S_LANGUAGE, 0, 1, "&Language", "English|Fran\xc3\xa7" "ais|Deutsch|Italiano|Espa\xc3\xb1" "ol", LANGS, NULL, 0},
        BITR("&Unlock everything", S_UNLOCK, 0xff),
        SEP,
        BIT("Random &seed from the clock", 46, 1),
        CHOICE("&Items on the track", 46, 6, "1x (DS)|2x|4x"),
        BIT("&Extreme CPUs", 46, 8),
        BIT("&Randomizer", 46, 0x10),
        BIT("Random i&tems", 46, 0x20),
        SEP,
        {K_CHOICE, S_SHY_GUY, 0, 1, "Shy &Guy's colour", "Red|Green|Blue|Yellow|Black|Light blue|Pink|White", SHY_ROWS, NULL, 0},
        BIT("Shy Guy among the &CPU rivals", S_CPU_SHY_GUY, 0xff),
    END,
    SUB("Unused &Developer Stuff"), // decomp include/Main/System/port_unused.h
        BIT("Boost &blur (next race)", 47, 0x08),
        BIT("Moving &paintings (Luigi's Mansion)", 47, 0x10),
        BIT("&Trees without collision (Desert Hills)", 45, 0x10),
        BIT("Unused Block &City stage (for N64 Block Fort)", 47, 0x80),
        CHOICE("Unlisted &mission", 29, 0, "Off|1|2|3|4|5|6|7|8|9|10|11|12|13|14|15|16|17|18|19|20|21|22|23|24|25"),
        SEP,
        BIT("Test &scene (in the place of Records)", 47, 0x40),
        BIT("&Japanese keyboard", 45, 0x20),
        SEP,
        BIT("&Unused menu music (records)", 45, 0x08),
        BIT("Music &only", 47, 0x20),
    END,
    SUB("&Help"),
        ACTION("&Look for updates", ACT_UPDATES),
        ACTION("&About", ACT_ABOUT),
    END,
};
#define ITEM_COUNT ((int) (sizeof(ITEMS) / sizeof(ITEMS[0])))
#define ID_ITEM 0x1000 // + item * 32 + option
#define ID_ACTION 0x100
#define ID_MOD 0x800 // + the mod's index

static HMENU s_bar, s_mods;
static char s_mod_names[64][PC_NAME];
static int s_mod_count;

static int field_shift(uint8_t mask) {
    int n = 0;
    while (mask && !(mask & 1)) mask >>= 1, n++;
    return n;
}

static int choice_value(const Item *it) {
    int raw = it->mask ? (g_cfg.s[it->byte] & it->mask) >> field_shift(it->mask) : g_cfg.s[it->byte];
    if (it->map) {
        for (int i = 0; i < 32; i++)
            if (it->map[i] == raw) return i;
        return 0;
    }
    return raw;
}

static int option_count(const char *o) {
    int n = 1;
    for (; *o; o++) n += *o == '|';
    return n;
}

static void option_text(const char *o, int index, char *out, size_t size) {
    while (index > 0 && *o)
        if (*o++ == '|') index--;
    size_t n = 0;
    while (*o && *o != '|' && n + 1 < size) out[n++] = *o++;
    out[n] = 0;
}

static void add_text(HMENU m, UINT flags, UINT_PTR id, const char *text) { AppendMenuW(m, flags, id, pc_wide(text)); }

static void build_mods(void) {
    while (GetMenuItemCount(s_mods) > 0) DeleteMenu(s_mods, 0, MF_BYPOSITION);
    s_mod_count = pc_mod_list(s_mod_names, 64);
    add_text(s_mods, MF_STRING | (g_cfg.mod[0] ? 0 : MF_CHECKED), ID_ACTION + ACT_MOD_NONE, "None (the original game)");
    for (int i = 0; i < s_mod_count; i++)
        add_text(s_mods, MF_STRING | (strcmp(g_cfg.mod, s_mod_names[i]) ? 0 : MF_CHECKED), ID_MOD + i, s_mod_names[i]);
    AppendMenuW(s_mods, MF_SEPARATOR, 0, NULL);
    add_text(s_mods, MF_STRING, ID_ACTION + ACT_MOD_ADD, "Add a mod (.xdelta)...");
    add_text(s_mods, MF_STRING | (g_cfg.mod[0] ? 0 : MF_GRAYED), ID_ACTION + ACT_MOD_REMOVE, "Remove the active mod");
}

void pc_menu_build(void) {
    s_bar = CreateMenu();
    HMENU stack[8] = {s_bar};
    int depth = 0;
    for (int i = 0; i < ITEM_COUNT; i++) {
        const Item *it = &ITEMS[i];
        HMENU m = stack[depth];
        switch (it->kind) {
        case K_SUB: {
            HMENU sub = CreatePopupMenu();
            add_text(m, MF_POPUP, (UINT_PTR) sub, it->label);
            stack[++depth] = sub;
            break;
        }
        case K_END: depth--; break;
        case K_SEP: AppendMenuW(m, MF_SEPARATOR, 0, NULL); break;
        case K_NOTE: add_text(m, MF_STRING | MF_GRAYED, 0, it->label); break;
        case K_BIT:
        case K_FBOOL: add_text(m, MF_STRING, ID_ITEM + i * 32, it->label); break;
        case K_ACTION: add_text(m, MF_STRING, ID_ACTION + it->action, it->label); break;
        case K_MODS:
            s_mods = CreatePopupMenu();
            add_text(m, MF_POPUP, (UINT_PTR) s_mods, it->label);
            break;
        case K_CHOICE:
        case K_FCHOICE: {
            HMENU sub = CreatePopupMenu();
            int n = option_count(it->options);
            for (int o = 0; o < n && o < 32; o++) {
                char t[64];
                option_text(it->options, o, t, sizeof(t));
                add_text(sub, MF_STRING, ID_ITEM + i * 32 + o, t);
            }
            add_text(m, MF_POPUP, (UINT_PTR) sub, it->label);
            break;
        }
        }
    }
    build_mods();
    pc_menu_refresh();
    if (g_hwnd) SetMenu(g_hwnd, s_bar);
}

HMENU pc_menu_handle(void) { return s_bar; }

// The checks: each option's state from the config.
void pc_menu_refresh(void) {
    for (int i = 0; i < ITEM_COUNT; i++) {
        const Item *it = &ITEMS[i];
        switch (it->kind) {
        case K_BIT:
            CheckMenuItem(s_bar, ID_ITEM + i * 32, (g_cfg.s[it->byte] & it->mask) ? MF_CHECKED : MF_UNCHECKED);
            break;
        case K_FBOOL: CheckMenuItem(s_bar, ID_ITEM + i * 32, *it->front ? MF_CHECKED : MF_UNCHECKED); break;
        case K_CHOICE:
        case K_FCHOICE: {
            int v = it->kind == K_CHOICE ? choice_value(it) : *it->front, n = option_count(it->options);
            for (int o = 0; o < n && o < 32; o++)
                CheckMenuItem(s_bar, ID_ITEM + i * 32 + o, o == v ? MF_CHECKED : MF_UNCHECKED);
            break;
        }
        }
    }
    CheckMenuItem(s_bar, ID_ACTION + ACT_FULLSCREEN, g_cfg.fullscreen ? MF_CHECKED : MF_UNCHECKED);
    if (s_mods) build_mods();
    DrawMenuBar(g_hwnd);
}

static void ask_restart(const char *what) {
    char t[300];
    snprintf(t, sizeof(t), "%s takes effect when the game starts again (progress is saved). Restart now?", what);
    if (pc_ask("Mario Kart DS", t)) pc_restart();
}

// --------------------------------------------------------------------------------------------- the player's name
// A small dialog with one text field (built in memory: no resource file).
static char s_input[48];

static INT_PTR CALLBACK input_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp) {
    (void) lp;
    switch (msg) {
    case WM_INITDIALOG:
        SetDlgItemTextW(dlg, 100, pc_wide(s_input));
        SendDlgItemMessageW(dlg, 100, EM_LIMITTEXT, 10, 0);
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK) {
            wchar_t w[48];
            GetDlgItemTextW(dlg, 100, w, 48);
            WideCharToMultiByte(CP_UTF8, 0, w, -1, s_input, sizeof(s_input), NULL, NULL);
            EndDialog(dlg, 1);
            return TRUE;
        }
        if (LOWORD(wp) == IDCANCEL) {
            EndDialog(dlg, 0);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

static WORD *dlg_align(WORD *p) { return (WORD *) (((uintptr_t) p + 3) & ~(uintptr_t) 3); }
static WORD *dlg_text(WORD *p, const wchar_t *s) {
    while ((*p++ = *s++)) {}
    return p;
}
static WORD *dlg_item(WORD *p, DWORD style, short x, short y, short cx, short cy, WORD id, WORD cls,
                      const wchar_t *text) {
    p = dlg_align(p);
    DLGITEMTEMPLATE *it = (DLGITEMTEMPLATE *) p;
    it->style = style | WS_CHILD | WS_VISIBLE;
    it->dwExtendedStyle = 0;
    it->x = x, it->y = y, it->cx = cx, it->cy = cy, it->id = id;
    p = (WORD *) (it + 1);
    *p++ = 0xffff;
    *p++ = cls;
    p = dlg_text(p, text);
    *p++ = 0;
    return p;
}

static bool ask_name(void) {
    static WORD buf[512];
    memset(buf, 0, sizeof(buf));
    DLGTEMPLATE *d = (DLGTEMPLATE *) dlg_align(buf);
    d->style = DS_MODALFRAME | DS_CENTER | DS_SETFONT | WS_POPUP | WS_CAPTION | WS_SYSMENU;
    d->cdit = 4;
    d->cx = 200, d->cy = 70;
    WORD *p = (WORD *) (d + 1);
    *p++ = 0; // no menu
    *p++ = 0; // the dialog class
    p = dlg_text(p, L"Player name");
    *p++ = 9;
    p = dlg_text(p, L"Segoe UI");
    p = dlg_item(p, SS_LEFT, 8, 6, 184, 18, 101, 0x0082,
                 L"Your name in races and multiplayer (10 letters). Empty: the save file's nickname.");
    p = dlg_item(p, ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, 8, 28, 184, 13, 100, 0x0081, L"");
    p = dlg_item(p, BS_DEFPUSHBUTTON | WS_TABSTOP, 88, 48, 50, 14, IDOK, 0x0080, L"OK");
    dlg_item(p, BS_PUSHBUTTON | WS_TABSTOP, 142, 48, 50, 14, IDCANCEL, 0x0080, L"Cancel");
    snprintf(s_input, sizeof(s_input), "%s", g_cfg.name);
    return DialogBoxIndirectParamW(GetModuleHandleW(NULL), d, g_hwnd, input_proc, 0) == 1;
}

// ------------------------------------------------------------------------------------------------------- emblem
// The picture's middle square at 32 x 32 (each pixel the average of its square), made into the emblem by the
// game's Options menu (it is open: the request came from its EMBLEM IMAGE row).
static void choose_emblem(void) {
    char path[MAX_PATH * 3] = "";
    if (!pc_pick_file(false, L"A picture for your emblem",
                      L"Pictures (*.png;*.jpg;*.jpeg;*.bmp;*.gif)\0*.png;*.jpg;*.jpeg;*.bmp;*.gif\0All files\0*.*\0",
                      NULL, path, sizeof(path)))
        return;
    FILE *f = _wfopen(pc_wide(path), L"rb");
    if (!f) return;
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *data = len > 0 && len < (64 << 20) ? malloc((size_t) len) : NULL;
    if (data && fread(data, 1, (size_t) len, f) != (size_t) len) {
        free(data);
        data = NULL;
    }
    fclose(f);
    int w, h, n;
    uint8_t *img = data ? stbi_load_from_memory(data, (int) len, &w, &h, &n, 4) : NULL;
    free(data);
    if (!img) {
        pc_message("Emblem", "This picture cannot be read.");
        return;
    }
    int side = w < h ? w : h, x0 = (w - side) / 2, y0 = (h - side) / 2;
    uint8_t rgba[4096];
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++) {
            int sx0 = x0 + x * side / 32, sx1 = x0 + (x + 1) * side / 32, sy0 = y0 + y * side / 32,
                sy1 = y0 + (y + 1) * side / 32;
            if (sx1 <= sx0) sx1 = sx0 + 1;
            if (sy1 <= sy0) sy1 = sy0 + 1;
            unsigned sum[4] = {0}, count = 0;
            for (int yy = sy0; yy < sy1; yy++)
                for (int xx = sx0; xx < sx1; xx++) {
                    const uint8_t *p = img + ((size_t) yy * w + xx) * 4;
                    for (int c = 0; c < 4; c++) sum[c] += p[c];
                    count++;
                }
            for (int c = 0; c < 4; c++) rgba[(y * 32 + x) * 4 + c] = (uint8_t) (sum[c] / count);
        }
    stbi_image_free(img);
    guest_set_emblem(rgba);
}

// ------------------------------------------------------------------------------------------------------ updates
// The latest release on GitHub: its version.json says the build; a newer one opens the release's page.
static char *http_get(const wchar_t *host, const wchar_t *path) {
    HINTERNET s = WinHttpOpen(L"mkds-pc", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, NULL, NULL, 0);
    HINTERNET c = s ? WinHttpConnect(s, host, INTERNET_DEFAULT_HTTPS_PORT, 0) : NULL;
    HINTERNET r = c ? WinHttpOpenRequest(c, L"GET", path, NULL, NULL, NULL, WINHTTP_FLAG_SECURE) : NULL;
    char *out = NULL;
    size_t len = 0;
    if (r) {
        DWORD redirect = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
        WinHttpSetOption(r, WINHTTP_OPTION_REDIRECT_POLICY, &redirect, sizeof(redirect));
    }
    if (r && WinHttpSendRequest(r, L"Accept: application/vnd.github+json\r\n", (DWORD) -1, NULL, 0, 0, 0) &&
        WinHttpReceiveResponse(r, NULL)) {
        DWORD n;
        while (WinHttpQueryDataAvailable(r, &n) && n > 0 && len < (4u << 20)) {
            out = realloc(out, len + n + 1);
            DWORD got = 0;
            if (!WinHttpReadData(r, out + len, n, &got) || !got) break;
            len += got;
        }
        if (out) out[len] = 0;
    }
    if (r) WinHttpCloseHandle(r);
    if (c) WinHttpCloseHandle(c);
    if (s) WinHttpCloseHandle(s);
    return out;
}

static bool json_string(const char *json, const char *key, char *out, size_t size, const char **from) {
    char k[64];
    snprintf(k, sizeof(k), "\"%s\"", key);
    const char *p = strstr(from && *from ? *from : json, k);
    if (!p) return false;
    p = strchr(p + strlen(k), '"');
    if (!p) return false;
    p++;
    size_t n = 0;
    while (*p && *p != '"' && n + 1 < size) out[n++] = *p++;
    out[n] = 0;
    if (from) *from = p;
    return true;
}

static void check_updates(void) {
    char *json = http_get(L"api.github.com", L"/repos/RonyxDumb/mkds-android/releases/latest");
    if (!json) {
        pc_message("Updates", "GitHub could not be reached.");
        return;
    }
    char tag[32] = "", page[300] = "", url[400] = "";
    json_string(json, "tag_name", tag, sizeof(tag), NULL);
    json_string(json, "html_url", page, sizeof(page), NULL);
    int build = 0;
    const char *at = json;
    while (json_string(json, "browser_download_url", url, sizeof(url), &at)) {
        size_t l = strlen(url);
        if (l > 13 && !strcmp(url + l - 13, "/version.json") && !strncmp(url, "https://github.com/", 19)) {
            char *v = http_get(L"github.com", pc_wide(url + 18));
            const char *b = v ? strstr(v, "\"build\"") : NULL;
            if (b && (b = strchr(b, ':'))) build = atoi(b + 1);
            free(v);
            break;
        }
    }
    free(json);
    int major = 0, minor = 0;
    sscanf(tag, "v%d.%d", &major, &minor);
    bool newer = major > PC_VERSION_MAJOR || (major == PC_VERSION_MAJOR && minor > PC_VERSION_MINOR) ||
                 (major == PC_VERSION_MAJOR && minor == PC_VERSION_MINOR && build > PC_BUILD);
    char t[300];
    if (!newer) {
        snprintf(t, sizeof(t), "This is the latest version (%d.%d, build %d).", PC_VERSION_MAJOR, PC_VERSION_MINOR,
                 PC_BUILD);
        pc_message("Updates", t);
        return;
    }
    snprintf(t, sizeof(t), "A new %s is available: %s, build %d (this is %d.%d, build %d). Open its page to download "
             "the Windows zip?", build > PC_BUILD && major == PC_VERSION_MAJOR && minor == PC_VERSION_MINOR ? "build" :
             "version", tag, build, PC_VERSION_MAJOR, PC_VERSION_MINOR, PC_BUILD);
    if (page[0] && pc_ask("Updates", t)) ShellExecuteW(NULL, L"open", pc_wide(page), NULL, NULL, SW_SHOWNORMAL);
}

// ------------------------------------------------------------------------------------------------------- mods
static void add_mod(void) {
    char patch[MAX_PATH * 3] = "";
    if (!pc_pick_file(false, L"Add a mod (.xdelta patch for Mario Kart DS, Europe)",
                      L"xdelta patches (*.xdelta;*.vcdiff;*.delta)\0*.xdelta;*.vcdiff;*.delta\0All files\0*.*\0", NULL,
                      patch, sizeof(patch)))
        return;
    char name[PC_NAME];
    pc_mod_name_for(patch, name, sizeof(name));
    SetCursor(LoadCursor(NULL, IDC_WAIT));
    const char *err = pc_mod_add(patch, g_cfg.rom, name);
    SetCursor(LoadCursor(NULL, IDC_ARROW));
    if (err) {
        char t[300];
        snprintf(t, sizeof(t), "The mod could not be added: %s.", err);
        pc_message("Mods", t);
        return;
    }
    snprintf(g_cfg.mod, sizeof(g_cfg.mod), "%s", name);
    pc_config_save();
    build_mods();
    char t[300];
    snprintf(t, sizeof(t), "%s is added. It has its own save file. Start it now?", name);
    if (pc_ask("Mods", t)) pc_restart();
}

static void choose_mod(const char *name) {
    if (!strcmp(name, g_cfg.mod)) return;
    snprintf(g_cfg.mod, sizeof(g_cfg.mod), "%s", name);
    pc_config_save();
    build_mods();
    pc_restart();
}

// --------------------------------------------------------------------------------------------------- commands
static void show_controls(void) {
    char t[1400];
    int n = snprintf(t, sizeof(t), "Keyboard:\n");
    for (int i = 0; i < PC_BIND_COUNT; i++) {
        const char *k = g_cfg.key[i] > 0 ? SDL_GetScancodeName((SDL_Scancode) g_cfg.key[i]) : "-";
        n += snprintf(t + n, sizeof(t) - n, "   %s: %s\n", g_bind_labels[i], k);
    }
    snprintf(t + n, sizeof(t) - n,
             "\nGamepad: as set in Controls; the triggers are L and R too, the left stick steers.\nMouse: the touch "
             "screen (the stylus).\nF11 or Alt+Enter: full screen. Esc: leave full screen.\n\nThe game's own Options > "
             "Settings has the same options as this menu.");
    pc_message("Controls", t);
}

static void action(int a) {
    switch (a) {
    case ACT_ROM:
        if (pc_choose_rom()) pc_restart();
        break;
    case ACT_EXPORT: pc_export_save(); break;
    case ACT_IMPORT: pc_import_save(); break;
    case ACT_NAME:
        if (ask_name()) pc_set_player_name(s_input);
        break;
    case ACT_FOLDER: pc_open_folder(); break;
    case ACT_LOG: pc_open_log(); break;
    case ACT_RESTART: pc_restart(); break;
    case ACT_QUIT: pc_quit(); break;
    case ACT_FULLSCREEN: pc_toggle_fullscreen(); break;
    case ACT_SCALE1:
    case ACT_SCALE2:
    case ACT_SCALE3:
    case ACT_SCALE4:
    case ACT_SCALE5: pc_window_scale(a - ACT_SCALE1 + 1); break;
    case ACT_KEYS: pc_bind_start(false); break;
    case ACT_PAD: pc_bind_start(true); break;
    case ACT_RESET_KEYS:
        pc_default_keys();
        pc_config_save();
        break;
    case ACT_CONTROLS: show_controls(); break;
    case ACT_UPDATES: check_updates(); break;
    case ACT_ABOUT: {
        char t[400];
        snprintf(t, sizeof(t), "Mario Kart DS for Windows %d.%d (build %d)\n\nA port of the decompiled game, from "
                 "the Android app (github.com/RonyxDumb/mkds-android). Your own ROM is needed.", PC_VERSION_MAJOR,
                 PC_VERSION_MINOR, PC_BUILD);
        pc_message("About", t);
        break;
    }
    case ACT_MOD_ADD: add_mod(); break;
    case ACT_MOD_NONE: choose_mod(""); break;
    case ACT_MOD_REMOVE:
        if (g_cfg.mod[0]) {
            char t[200];
            snprintf(t, sizeof(t), "Remove %s? Its save file is kept.", g_cfg.mod);
            if (pc_ask("Mods", t)) {
                pc_mod_remove(g_cfg.mod);
                choose_mod("");
            }
        }
        break;
    }
}

void pc_menu_command(int id) {
    if (id >= ID_MOD && id < ID_MOD + 64) {
        if (id - ID_MOD < s_mod_count) choose_mod(s_mod_names[id - ID_MOD]);
        return;
    }
    if (id >= ID_ACTION && id < ID_ITEM) {
        action(id - ID_ACTION);
        pc_menu_refresh();
        return;
    }
    if (id < ID_ITEM) return;
    int i = (id - ID_ITEM) / 32, o = (id - ID_ITEM) % 32;
    if (i >= ITEM_COUNT) return;
    const Item *it = &ITEMS[i];
    switch (it->kind) {
    case K_BIT: g_cfg.s[it->byte] ^= it->mask; break;
    case K_FBOOL: *it->front = !*it->front; break;
    case K_FCHOICE: *it->front = o; break;
    case K_CHOICE: {
        int raw = it->map ? it->map[o] : o;
        if (it->mask) {
            int sh = field_shift(it->mask);
            g_cfg.s[it->byte] = (uint8_t) ((g_cfg.s[it->byte] & ~it->mask) | ((raw << sh) & it->mask));
        } else {
            g_cfg.s[it->byte] = (uint8_t) raw;
        }
        break;
    }
    default: return;
    }
    pc_config_save();
    pc_apply();
    pc_menu_refresh();
    if (it->restart) {
        char what[96], t[64];
        option_text(it->label, 0, t, sizeof(t));
        size_t k = 0;
        for (const char *p = t; *p && k + 1 < sizeof(what); p++)
            if (*p != '&') what[k++] = *p;
        what[k] = 0;
        ask_restart(what);
    }
}

// The game's Options menu rows that ask the app for something.
void pc_game_action(int a) {
    switch (a) {
    case A_EDIT_LAYOUT: pc_message("Button layout", "The PC has no touch buttons: set the keys in Controls."); break;
    case A_GAMEPAD: pc_bind_start(true); break;
    case A_EXPORT_SAVE: pc_export_save(); break;
    case A_IMPORT_SAVE: pc_import_save(); break;
    case A_MODS: add_mod(); break;
    case A_SHARE_LOG: pc_open_log(); break;
    case A_RESTART: pc_restart(); break;
    case A_UPDATES: check_updates(); break;
    case A_EMBLEM: choose_emblem(); break;
    default: break;
    }
}
