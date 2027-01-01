// Mario 64 mode, game side of the platform layer: the setting, the atlas for the renderers and the calls into the
// host side (hostside/sm64.c). The game logic is in decomp Main/Kart/port_sm64_impl.h.
#include "port.h"
#include "hostapi.h"
#include "frame.h"
#include "port_sm64.h"

#include <stdlib.h>

#define SM64_BYTE 46 // bit 0x80: Mario 64 mode (the app's Game settings; not released)

uint8_t g_port_sm64_atlas[1024 * 64 * 4];
uint32_t g_port_sm64_atlas_seq;
extern uint8_t g_port_settings[PORT_SETTINGS];

// The setting is on and the ROM is ready (asked again at each race: the ROM may have been chosen meanwhile).
int port_sm64_ready(void) {
    if (!(g_port_settings[SM64_BYTE] & 0x80)) return 0;
    if (!g_port_sm64_atlas_seq) {
        if (!hapi_sm64_init(g_port_sm64_atlas)) return 0;
        g_port_sm64_atlas_seq = 1;
    }
    return 1;
}

int port_sm64_start(const PortSm64Surface *surfaces, unsigned count, int x, int y, int z) {
    return hapi_sm64_start(surfaces, count, x, y, z);
}

void port_sm64_stop(void) { hapi_sm64_stop(); }

void port_sm64_place(int x, int y, int z, int yaw) { hapi_sm64_place(x, y, z, yaw); }

void port_sm64_tick(const PortSm64Input *in, PortSm64Output *out) { hapi_sm64_tick(in, out); }

// The player's buttons (DS KEYINPUT bits as port.h PAD_*).
unsigned port_sm64_buttons(void) {
    PortInput in;
    port_input_get(&in);
    return in.buttons;
}

// The course's collision (KCL: points 20.12, normals 4.12, prisms of 16 bytes from index 1) as SM64 surfaces, scaled
// by `scale` (SM64 units per course unit), and Mario at (x, y, z) in SM64 units.
typedef struct KclPrism {
    int32_t height;
    uint16_t point, face, edge1, edge2, edge3, attr;
} KclPrism;

static void cross(const float *a, const float *b, float *r) {
    r[0] = a[1] * b[2] - a[2] * b[1];
    r[1] = a[2] * b[0] - a[0] * b[2];
    r[2] = a[0] * b[1] - a[1] * b[0];
}

int port_sm64_start_course(const int32_t *points, const int16_t *normals, const void *prisms, unsigned count, float scale,
                           int x, int y, int z) {
    PortSm64Surface *s = malloc(sizeof(PortSm64Surface) * count);
    if (!s) return 0;
    const KclPrism *pr = prisms;
    unsigned n = 0;
    float lo = 1e30f, hi = -1e30f;
    for (unsigned i = 1; i <= count; i++) {
        const KclPrism *t = &pr[i];
        float p[3], fn[3], e1[3], e2[3], e3[3], ca[3], cb[3], v[3][3];
        for (int k = 0; k < 3; k++) {
            p[k] = points[t->point * 3 + k] / 4096.0f;
            fn[k] = normals[t->face * 3 + k] / 4096.0f;
            e1[k] = normals[t->edge1 * 3 + k] / 4096.0f;
            e2[k] = normals[t->edge2 * 3 + k] / 4096.0f;
            e3[k] = normals[t->edge3 * 3 + k] / 4096.0f;
        }
        float h = t->height / 4096.0f;
        cross(e1, fn, ca);
        cross(e2, fn, cb);
        float da = ca[0] * e3[0] + ca[1] * e3[1] + ca[2] * e3[2];
        float db = cb[0] * e3[0] + cb[1] * e3[1] + cb[2] * e3[2];
        if (da == 0 || db == 0) continue;
        for (int k = 0; k < 3; k++) {
            v[0][k] = p[k];
            v[1][k] = p[k] + cb[k] * (h / db);
            v[2][k] = p[k] + ca[k] * (h / da);
        }
        // SM64 takes the normal from the winding: (v2 - v1) x (v3 - v2) along the face normal.
        float a[3] = {v[1][0] - v[0][0], v[1][1] - v[0][1], v[1][2] - v[0][2]};
        float b[3] = {v[2][0] - v[1][0], v[2][1] - v[1][1], v[2][2] - v[1][2]}, c[3];
        cross(a, b, c);
        float d = c[0] * fn[0] + c[1] * fn[1] + c[2] * fn[2];
        if (d == 0) continue;
        int i1 = d > 0 ? 1 : 2, i2 = d > 0 ? 2 : 1;
        PortSm64Surface *o = &s[n++];
        unsigned kind = (t->attr >> 8) & 31;
        o->type = 0; // SURFACE_DEFAULT
        o->terrain = 1; // TERRAIN_STONE
        o->force = (0x8c00u >> kind) & 1 ? PORT_SM64_FORCE_FALL : 0; // the fall boundaries (decomp kart_with_course.c)
        o->pad = 0;
        const int order[3] = {0, i1, i2};
        for (int j = 0; j < 3; j++) {
            for (int k = 0; k < 3; k++) {
                float u = v[order[j]][k] * scale;
                o->v[j][k] = (int) (u < 0 ? u - 0.5f : u + 0.5f);
            }
            if (o->v[j][1] < lo) lo = (float) o->v[j][1];
            if (o->v[j][1] > hi) hi = (float) o->v[j][1];
        }
    }
    port_log("sm64: %u of %u course triangles, heights %d..%d", n, count, (int) lo, (int) hi);
    int ok = hapi_sm64_start(s, n, x, y, z);
    free(s);
    return ok;
}
