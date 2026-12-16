// Mario 64 mode, host side: libsm64 with the player's own Super Mario 64 ROM (US, any byte order). The game side
// (platform sm64.c, decomp Main/Kart/port_sm64_impl.h) hands it the course and the inputs and draws what it returns.
#include "port.h"
#include "hostapi.h"
#include "port_sm64.h"

#include "libsm64.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char s_rom_path[600];
static int s_state; // 0 not tried, 1 ready, -1 no ROM
static uint8_t *s_rom;
static uint8_t s_atlas[4 * SM64_TEXTURE_WIDTH * SM64_TEXTURE_HEIGHT];
static int32_t s_mario = -1;
static float s_pos[3 * 3 * SM64_GEO_MAX_TRIANGLES], s_normal[3 * 3 * SM64_GEO_MAX_TRIANGLES];
static float s_color[3 * 3 * SM64_GEO_MAX_TRIANGLES], s_uv[2 * 3 * SM64_GEO_MAX_TRIANGLES];

void port_sm64_set_rom_path(const char *path) { snprintf(s_rom_path, sizeof(s_rom_path), "%s", path); }

static void debug_print(const char *line) { port_log("sm64: %s", line); }

// The ROM in big-endian order (.z64), from .z64, .v64 (16-bit swapped) or .n64 (32-bit little-endian).
static bool load_rom(void) {
    const char *path = s_rom_path[0] ? s_rom_path : getenv("MKDS_SM64_ROM");
    if (!path || !path[0]) return false;
    FILE *f = fopen(path, "rb");
    if (!f) {
        port_log("sm64: no ROM at %s", path);
        return false;
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (size < 0x800000 || size > 0x4000000) {
        fclose(f);
        port_log("sm64: %s is not a Super Mario 64 ROM (size %ld)", path, size);
        return false;
    }
    uint8_t *rom = malloc((size_t) size);
    size_t n = rom ? fread(rom, 1, (size_t) size, f) : 0;
    fclose(f);
    if (n != (size_t) size) {
        free(rom);
        return false;
    }
    if (rom[0] == 0x37 && rom[1] == 0x80) { // .v64
        for (long i = 0; i + 1 < size; i += 2) {
            uint8_t t = rom[i];
            rom[i] = rom[i + 1];
            rom[i + 1] = t;
        }
    } else if (rom[0] == 0x40 && rom[1] == 0x12) { // .n64
        for (long i = 0; i + 3 < size; i += 4) {
            uint8_t a = rom[i], b = rom[i + 1];
            rom[i] = rom[i + 3];
            rom[i + 1] = rom[i + 2];
            rom[i + 2] = b;
            rom[i + 3] = a;
        }
    }
    if (rom[0] != 0x80 || rom[1] != 0x37 || memcmp(rom + 0x20, "SUPER MARIO 64", 14) != 0 || rom[0x3e] != 'E') {
        port_log("sm64: %s is not Super Mario 64 (USA)", path);
        free(rom);
        return false;
    }
    s_rom = rom;
    return true;
}

int32_t hapi_sm64_init(void *atlas_out) {
    if (s_state == 0) {
        s_state = -1;
        if (load_rom()) {
            sm64_register_debug_print_function(debug_print);
            sm64_global_init(s_rom, s_atlas);
            s_state = 1;
            port_log("sm64: ready");
        }
    }
    if (s_state > 0 && atlas_out) {
        // RGBA, 1024 x 64 (the atlas at the left, transparent at the right).
        uint8_t *out = atlas_out;
        for (int y = 0; y < SM64_TEXTURE_HEIGHT; y++) {
            memcpy(out + y * 1024 * 4, s_atlas + y * SM64_TEXTURE_WIDTH * 4, SM64_TEXTURE_WIDTH * 4);
            memset(out + (y * 1024 + SM64_TEXTURE_WIDTH) * 4, 0, (1024 - SM64_TEXTURE_WIDTH) * 4);
        }
    }
    return s_state > 0;
}

int32_t hapi_sm64_start(const void *surfaces, uint32_t count, int32_t x, int32_t y, int32_t z) {
    if (s_state <= 0) return 0;
    if (s_mario >= 0) {
        sm64_mario_delete(s_mario);
        s_mario = -1;
    }
    _Static_assert(sizeof(PortSm64Surface) == sizeof(struct SM64Surface), "PortSm64Surface");
    sm64_static_surfaces_load(surfaces, count);
    s_mario = sm64_mario_create((float) x, (float) y, (float) z);
    port_log("sm64: course of %u triangles, Mario %d at %d %d %d", count, s_mario, x, y, z);
    return s_mario >= 0;
}

void hapi_sm64_stop(void) {
    if (s_mario >= 0) sm64_mario_delete(s_mario);
    s_mario = -1;
}

void hapi_sm64_place(int32_t x, int32_t y, int32_t z, int32_t yaw) {
    if (s_mario < 0) return;
    sm64_set_mario_position(s_mario, (float) x, (float) y, (float) z);
    sm64_set_mario_velocity(s_mario, 0, 0, 0);
    sm64_set_mario_forward_velocity(s_mario, 0);
    sm64_set_mario_faceangle(s_mario, (float) yaw * (3.14159265f / 32768.0f));
    sm64_set_mario_action(s_mario, 0x0C400201); // ACT_IDLE
}

static int16_t clamp16(float v) { return (int16_t) (v < -32768.0f ? -32768 : v > 32767.0f ? 32767 : v); }

void hapi_sm64_tick(const PortSm64Input *in, PortSm64Output *out) {
    out->tri_count = 0;
    if (s_mario < 0) return;
    struct SM64MarioInputs mi = {in->cam_look_x, in->cam_look_z, in->stick_x, in->stick_y, in->a, in->b, in->z};
    struct SM64MarioState st;
    struct SM64MarioGeometryBuffers g = {s_pos, s_normal, s_color, s_uv, 0};
    sm64_mario_tick(s_mario, &mi, &st, &g);
    memcpy(out->pos, st.position, sizeof(out->pos));
    memcpy(out->vel, st.velocity, sizeof(out->vel));
    out->face_angle = st.faceAngle;
    out->forward_vel = st.forwardVelocity;
    out->action = st.action;
    out->health = st.health;
    out->particle_flags = st.particleFlags;

    struct SM64SurfaceCollisionData *floor = NULL;
    float fy = sm64_surface_find_floor(st.position[0], st.position[1] + 100.0f, st.position[2], &floor);
    out->floor_y = fy;
    out->floor_kind = !floor ? -1 : floor->force == PORT_SM64_FORCE_FALL ? 1 : 0;

    // The mesh: relative to Mario, lit by one light from above and in front.
    const float lx = 0.32f, ly = 0.86f, lz = 0.40f;
    int nv = g.numTrianglesUsed * 3;
    for (int i = 0; i < nv; i++) {
        PortSm64Vertex *v = &out->v[i];
        v->x = clamp16((s_pos[i * 3] - st.position[0]) * 8.0f);
        v->y = clamp16((s_pos[i * 3 + 1] - st.position[1]) * 8.0f);
        v->z = clamp16((s_pos[i * 3 + 2] - st.position[2]) * 8.0f);
        v->s = clamp16(s_uv[i * 2] * SM64_TEXTURE_WIDTH * 16.0f);
        v->t = clamp16(s_uv[i * 2 + 1] * SM64_TEXTURE_HEIGHT * 16.0f);
        float d = s_normal[i * 3] * lx + s_normal[i * 3 + 1] * ly + s_normal[i * 3 + 2] * lz;
        float light = 0.55f + 0.5f * (d > 0 ? d : 0);
        for (int c = 0; c < 3; c++) {
            float k = s_color[i * 3 + c] * light * 31.0f + 0.5f;
            (&v->r)[c] = (uint8_t) (k > 31.0f ? 31 : k < 0 ? 0 : k);
        }
        v->pad = 0;
    }
    out->tri_count = (uint16_t) g.numTrianglesUsed;
}
