// The state of one displayed frame, captured at VBlank for the renderer thread.
#pragma once

#include "gx.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PORT_SETTINGS 48

// The app's Sound Test (platform/sound.c): one of the sound archive's sequences played alone, the game's own sound
// set aside. The app writes seq and mute and counts req; the sound driver answers with playing and ticks.
typedef struct PortSoundTest {
    volatile uint32_t req;     // counts the requests
    volatile int32_t seq;      // the sequence to play (its number in the archive), -1: end the test
    volatile uint32_t mute;    // tracks not heard, bit n for track n
    volatile uint32_t ticks;   // sequence ticks played
    volatile int32_t playing;  // the sequence playing, -1 none (ended, or it could not be loaded)
} PortSoundTest;
extern PortSoundTest g_port_sound_test;
#define PORT_CUP_THUMB_W 80 // as in decomp select_cup_grid.c
#define PORT_CUP_THUMB_H 88

typedef struct FrameSnapshot {
    uint8_t io[0x1070];          // 0x04000000..: both 2D engines' registers (engine B at 0x1000)
    uint8_t palette[0x800];      // 0x05000000
    uint8_t oam[0x800];          // 0x07000000
    uint8_t vram[0xa8000];       // banks A..I (see g_vram_bank_offset), then the port's extra (VRAM_PORT_EXTRA_OFFSET)
    uint8_t vramcnt[10];         // 0x04000240..0x04000249
    uint8_t scene;               // the game's scene number (2: race)
    uint8_t driving;             // the player drives a race (after the countdown, before the goal; not a demo)
    uint8_t net;                 // the wireless unit is on (local or online play: its menus can ask for A)
    uint8_t pause;               // a race's pause menu is open
    uint8_t sm64;                // Mario 64 mode: Mario, not a kart, is the player (no auto-accelerate)
    uint8_t menu_screen;
    uint8_t menu_dialog;         // the cup screen asks a question (OK / back)
    uint8_t locked_count;        // the character screen: the places of the characters still to unlock ("?")
    int16_t locked_xy[4][2];     // their centres on the touch screen
    uint8_t cup_thumb_count;     // the cup screen: the pictures of its courses (RGB555, bit 15 opaque), 0 or 4
    uint32_t cup_thumb_seq;      // changes with them
    uint16_t cup_thumbs[4][PORT_CUP_THUMB_W * PORT_CUP_THUMB_H];         // the menu scene's screen (Main/Menu/menu_screen_switch.h), 0xff elsewhere
    // The port's settings as the game's Options menu last saved them (PORT_SETTINGS bytes, see os.c), and the
    // request of an Options entry that the app carries out (an editor, a file picker, a restart).
    uint8_t settings[PORT_SETTINGS];
    uint32_t settings_seq; // counts the saves
    uint32_t action_seq;   // counts the requests
    uint32_t action;
    uint32_t race_time_ms; // the race clock + 1 (0: none) and the player's speed, for the app's race HUD
    uint32_t race_speed;
    // One-screen menus on one canvas (decomp Main/Graphics/port_canvas.c): canvas_h 0 none, else the canvas' size in DS
    // pixels and how far each OAM and background layer moves on it ([engine A, engine B]).
    int16_t canvas_h, canvas_w;
    int16_t canvas_oam[2][128][2];
    int16_t canvas_bg[2][4][3]; // shown, dx, dy
    uint8_t blur;                // of a boost: sixteenths of the frame before kept in this one (gl/post.c)
    uint64_t time_ns;            // when it was captured (CLOCK_MONOTONIC, host time)
    Gx3dFrame frame3d;           // displayed 3D list (only the used vertices and polygons are copied)
    uint64_t number;
    // Mario 64 mode (port_sm64.h): the texture of Mario's polygons (PORT_SM64_TEXIMAGE), 1024 x 64 RGBA; copied only
    // when sm64_atlas_seq changes (0: none).
    uint32_t sm64_atlas_seq;
    uint8_t sm64_atlas[1024 * 64 * 4];
} FrameSnapshot;

// Triple buffering between the game thread (writer) and the renderer thread (reader).
// Returns the newest complete snapshot not returned before, or NULL; it stays valid until the next call.
const FrameSnapshot *port_frame_acquire(void);
// Optional hook run on the game thread after each capture (tests).
extern void (*g_frame_hook)(const FrameSnapshot *snapshot);
extern void *g_lockstep_ready, *g_lockstep_done;

#ifdef __cplusplus
}
#endif
