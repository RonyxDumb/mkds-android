// VBlank: what the DS shows during a frame is captured here for the renderer, then the geometry engine swaps its
// lists and the input registers are updated, before the game's VBlank interrupt handler runs (os.c).
#include "port.h"
#include "frame.h"

#include "hostapi.h"
#include <stdatomic.h>
#include <string.h>

void port_tp_vblank(void);
int GetCurrentSceneNumber(void);

// Aspect ratio of the race cameras (20.12): 4:3 on the DS, the screen's for widescreen (tools/portify.py points the
// camera setup here).
int g_port_aspect = 0x1555;

void (*g_frame_hook)(const FrameSnapshot *snapshot);
// Tests: when set, each captured frame posts `ready` and waits for `done` (host semaphores).
void *g_lockstep_ready, *g_lockstep_done;

// Triple buffer: the writer fills `s_write`, publishes it as `s_ready`; the reader swaps `s_ready` with `s_read`.
static FrameSnapshot s_buffers[3];
static int s_write = 0, s_read = 2;
static _Atomic int s_ready = 1;
int g_port_test_thunder; // tests: see decomp race.c
int g_port_course; // tests: a course to race instead of the chosen one (decomp menu.c)
int g_port_vram_trace; // tests: MKDS_VRAMTRACE, the VRAM transfer tasks
int g_port_look_back; // X held with the look-back option (decomp camera.c)
int g_port_turbo;     // the app's Turbo button is held (decomp port_cheats_impl.h)
int g_port_steer;     // analog steering, -127..127, 0: digital (decomp kart_motion.c)
int g_port_mission; // tests: MKDS_MISSION (decomp next.c)
uint16_t g_port_cup_thumbs[4][PORT_CUP_THUMB_W * PORT_CUP_THUMB_H]; // decomp select_cup_grid.c
uint32_t g_port_cup_thumb_count, g_port_cup_thumb_seq;
static atomic_bool s_fresh;
static uint64_t s_number;

static void capture(FrameSnapshot *f) {
    memcpy(f->io, (const void *) (uintptr_t) DS_IO_BASE, 0x70);
    memcpy(f->io + 0x1000, (const void *) (uintptr_t) (DS_IO_BASE + 0x1000), 0x70);
    memcpy(f->io + 0x200, (const void *) (uintptr_t) (DS_IO_BASE + 0x200), 0x60); // VRAMCNT, POWCNT
    memcpy(f->io + 0x300, (const void *) (uintptr_t) (DS_IO_BASE + 0x300), 0x10); // POWCNT1
    memcpy(f->palette, (const void *) (uintptr_t) DS_PLTT_BASE, sizeof(f->palette));
    memcpy(f->oam, (const void *) (uintptr_t) DS_OAM_BASE, sizeof(f->oam));
    memcpy(f->vram, hapi_vram_banks(), sizeof(f->vram));
    memcpy(f->vramcnt, (const void *) (uintptr_t) (DS_IO_BASE + 0x240), sizeof(f->vramcnt));
    const Gx3dFrame *g = gx3d_displayed();
    Gx3dFrame *d = &f->frame3d;
    memcpy(d->vertices, g->vertices, sizeof(GxVertex) * g->vertex_count);
    memcpy(d->polygons, g->polygons, sizeof(GxPolygon) * g->polygon_count);
    size_t header = offsetof(Gx3dFrame, vertex_count);
    memcpy((uint8_t *) d + header, (const uint8_t *) g + header, sizeof(Gx3dFrame) - header);
    f->scene = (uint8_t) GetCurrentSceneNumber();
    extern int port_race_driving(void); // decomp Main/Race/race.c
    f->driving = f->scene == 2 && port_race_driving();
    extern bool port_wm7_active(void);
    // Also after the wireless unit stops, until the scene changes (an error shown after the connection ends).
    static int net_scene = -1;
    if (port_wm7_active()) net_scene = f->scene;
    else if (f->scene != net_scene) net_scene = -1;
    f->net = net_scene >= 0;
    extern int port_race_pause(void); // decomp Main/Race/race.c
    f->pause = f->scene == 2 && port_race_pause();
    extern int gPortSm64DrawKart; // decomp Main/Kart/port_sm64_impl.h
    f->sm64 = f->scene == 2 && gPortSm64DrawKart >= 0;
    extern void *gMenuScene;
    extern unsigned GetMenuScreenNumber(void);
    f->menu_screen = gMenuScene ? (uint8_t) GetMenuScreenNumber() : 0xff;
    extern int PortSelectCupGridDialog(void);
    f->menu_dialog = (f->menu_screen == 7 || f->menu_screen == 11 || f->menu_screen == 23) && PortSelectCupGridDialog();
    f->cup_thumb_count = (uint8_t) g_port_cup_thumb_count;
    extern int32_t g_port_locked_count;
    extern int16_t g_port_locked_xy[4][2];
    bool characters = f->menu_screen == 5 || f->menu_screen == 8 || f->menu_screen == 15 || f->menu_screen == 21;
    extern int PortSelectCharacterLockedShown(void);
    f->locked_count = characters && PortSelectCharacterLockedShown() ? (uint8_t) g_port_locked_count : 0;
    memcpy(f->locked_xy, g_port_locked_xy, sizeof(f->locked_xy));
    if (f->cup_thumb_seq != g_port_cup_thumb_seq || !f->cup_thumb_seq) {
        f->cup_thumb_seq = g_port_cup_thumb_seq;
        memcpy(f->cup_thumbs, g_port_cup_thumbs, sizeof(f->cup_thumbs));
    }
    extern short g_port_canvas_oam[2][128][2], g_port_canvas_bg[2][4][3];
    extern int g_port_canvas_h, g_port_canvas_w;
    f->canvas_h = (int16_t) (f->scene != 2 ? g_port_canvas_h : 0);
    f->canvas_w = (int16_t) g_port_canvas_w;
    if (f->canvas_h) {
        memcpy(f->canvas_oam, g_port_canvas_oam, sizeof(f->canvas_oam));
        memcpy(f->canvas_bg, g_port_canvas_bg, sizeof(f->canvas_bg));
    }
    static int last_screen = -1;
    if (f->menu_screen != last_screen) port_log("menu screen %d (scene %d) at %llu", last_screen = f->menu_screen, f->scene, (unsigned long long) s_number);
    extern uint8_t g_port_settings[PORT_SETTINGS];
    extern uint32_t g_port_settings_seq, g_port_action_seq, g_port_action;
    memcpy(f->settings, g_port_settings, sizeof(f->settings));
    f->settings_seq = g_port_settings_seq;
    f->action_seq = g_port_action_seq;
    f->action = g_port_action;
    extern uint32_t g_port_race_time_ms, g_port_race_speed;
    f->race_time_ms = f->scene == 2 ? g_port_race_time_ms : 0;
    f->race_speed = g_port_race_speed;
    extern uint8_t g_port_blur; // decomp disp_cap.c
    f->blur = f->scene == 2 ? g_port_blur : 0;
    f->time_ns = hapi_now_ns();
    f->number = ++s_number;
    extern uint8_t g_port_sm64_atlas[1024 * 64 * 4];
    extern uint32_t g_port_sm64_atlas_seq;
    if (f->sm64_atlas_seq != g_port_sm64_atlas_seq) {
        f->sm64_atlas_seq = g_port_sm64_atlas_seq;
        memcpy(f->sm64_atlas, g_port_sm64_atlas, sizeof(f->sm64_atlas));
    }
}

const FrameSnapshot *port_frame_acquire(void) {
    if (!atomic_exchange(&s_fresh, false)) {
        return NULL;
    }
    s_read = atomic_exchange(&s_ready, s_read);
    return &s_buffers[s_read];
}

static PortInput s_input;
static void *s_input_lock;
static void input_lock(void) {
    if (!s_input_lock) s_input_lock = hapi_mutex_new();
    hapi_mutex_lock(s_input_lock);
}

void port_input_set(const PortInput *in) {
    input_lock();
    s_input = *in;
    hapi_mutex_unlock(s_input_lock);
}

void port_input_get(PortInput *out) {
    input_lock();
    *out = s_input;
    hapi_mutex_unlock(s_input_lock);
}

extern int port_race_driving(void); // decomp Main/Race/race.c
static void update_input_registers(void) {
    PortInput in;
    port_input_get(&in);
    // Look back (an option): X turns the race camera round instead of reaching the game (decomp camera.c).
    extern int port_option(int option);
    // The Settings' Turbo button (bit 14 from the app, decomp port_cheats_impl.h) and Swap item and drift (byte 47
    // bit 2): L and R trade places while the player drives.
    extern int port_setting(int id);
    g_port_turbo = (in.buttons & 0x4000) != 0;
    g_port_steer = (in.buttons & (PAD_LEFT | PAD_RIGHT)) ? in.steer : 0;
    in.buttons &= (uint16_t) ~0x7000;
    if ((port_setting(47) & 4) && port_race_driving()) {
        uint16_t l = in.buttons & PAD_L, r = in.buttons & PAD_R;
        in.buttons = (uint16_t) ((in.buttons & ~(PAD_L | PAD_R)) | (l ? PAD_R : 0) | (r ? PAD_L : 0));
    }
    g_port_look_back = port_option(8) && (in.buttons & PAD_X);
    if (g_port_look_back) in.buttons &= (uint16_t) ~PAD_X;
    IO16(0x130) = (uint16_t) (~in.buttons & 0x3ff); // KEYINPUT, active low
    // What the ARM7 leaves at 0x027fffa8, in KEYINPUT positions: X (bit 10), Y (bit 11) and debug (bit 13), active
    // low, and the hinge (bit 15, set when closed).
    uint16_t xy = 0x2000;
    if (!(in.buttons & PAD_X)) xy |= 0x0400;
    if (!(in.buttons & PAD_Y)) xy |= 0x0800;
    if (in.lid_closed) xy |= 0x8000;
    *(volatile uint16_t *) (uintptr_t) 0x027fffa8 = xy;
}

void port_frame_vblank(void) {
    FrameSnapshot *f = &s_buffers[s_write];
    capture(f);
    if (g_frame_hook) {
        g_frame_hook(f);
    }
    s_write = atomic_exchange(&s_ready, s_write);
    atomic_store(&s_fresh, true);
    if (g_lockstep_ready) {
        hapi_sem_post(g_lockstep_ready);
        hapi_sem_wait(g_lockstep_done);
    }

    gx3d_vblank();
    update_input_registers();
    port_tp_vblank();
    IO16(0x006) = 192;              // VCOUNT
    IO16(0x004) |= 1;               // DISPSTAT: in VBlank
    if (g_frame_count % 120 == 119) {
        port_save_flush();
    }
}
