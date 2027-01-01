// The PC front end's options and menu bar.
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <windows.h>

#include "frame.h"
#include "pc.h"

#ifndef PC_VERSION_MAJOR
#define PC_VERSION_MAJOR 0
#define PC_VERSION_MINOR 0
#define PC_BUILD 0
#endif

// The game's settings bytes (decomp include/01/Menu/option_port_settings_impl.h, the S_* numbers; Android's
// GameSettings.java).
enum {
    S_LANGUAGE = 0, S_STEERING, S_AUTO_ACCEL, S_BUTTON_SIZE, S_OPACITY, S_HAPTICS, S_MENU_BUTTONS, S_LOOK_BACK,
    S_DPAD_A, S_FRAME_RATE, S_RESOLUTION, S_TEXTURES, S_MENU_SCREENS, S_MAP_SIZE, S_MAP_CORNER, S_RANKING, S_DRAW,
    S_FPS, S_SHY_GUY, S_UNLOCK, S_ICON, S_STICK, S_BIG_DRIFT, S_TOUCH_ALWAYS, S_SETTINGS_BUTTON, S_VOLUME,
    S_CPU_SHY_GUY, S_MUSIC_VOLUME, S_SOUND_VOLUME, S_UNLISTED_MISSION, S_VERSION_MAJOR, S_VERSION_MINOR, S_QUALITY,
    S_ZONE_LIGHT = 51, S_SKY_GLOW = 52,
};

// The game's Options menu requests (port_request_action).
enum { A_EDIT_LAYOUT = 1, A_GAMEPAD, A_EXPORT_SAVE, A_IMPORT_SAVE, A_MODS, A_SHARE_LOG, A_RESTART, A_UPDATES,
       A_EMBLEM, A_SM64_ROM };

#define PC_BIND_COUNT 13
extern const char *const g_bind_labels[PC_BIND_COUNT];
extern const uint16_t g_bind_bits[PC_BIND_COUNT];

typedef struct {
    uint8_t s[PORT_SETTINGS]; // the game's settings
    char rom[MAX_PATH * 3];
    char mod[PC_NAME];
    char name[48];            // the player's name (empty: the save file's nickname)
    int layout, gap, swap;    // screen layout (0 widescreen .. 8), spacing, swapped
    int fps_corner;
    int analog;               // analog steering with the gamepad's stick
    int vsync, fullscreen, scale;
    int mouse_off;            // hide the mouse pointer in full screen
    int key[PC_BIND_COUNT];   // SDL scancodes
    int pad[PC_BIND_COUNT];   // SDL gamepad buttons (-1 none)
} PcConfig;

extern PcConfig g_cfg;
extern HWND g_hwnd;
extern int g_binding;
extern bool g_binding_pad;

void pc_config_save(void);
void pc_apply(void);
void pc_restart(void);
void pc_quit(void);
void pc_layout_changed(void);
void pc_audio_volume(int percent);
void pc_default_keys(void);
void pc_bind_start(bool pad);
void pc_toggle_fullscreen(void);
void pc_window_scale(int scale);
void pc_set_player_name(const char *name);
bool pc_choose_rom(void);
void pc_export_save(void);
void pc_import_save(void);
void pc_open_folder(void);
void pc_open_log(void);
void pc_message(const char *title, const char *text);
bool pc_ask(const char *title, const char *text);
bool pc_pick_file(bool save, const wchar_t *title, const wchar_t *filter, const wchar_t *def_ext, char *out,
                  size_t size);

// menu.c
void pc_menu_build(void);
HMENU pc_menu_handle(void);
void pc_menu_refresh(void);
void pc_menu_command(int id);
void pc_game_action(int action);

// GL (windows/gl_loader.c)
void port_gl_load(void);

// The touch screen (gl/present.c)
bool present_one_touch_at(float x, float y, int *part, int *out_x, int *out_y);
uint32_t present_settings(uint8_t *out);
uint32_t present_action(uint32_t *action);
bool present_is_driving(void);
uint64_t present_race_info(void);
void present_set_hud(int size_percent, int corner, int menu_mode);
