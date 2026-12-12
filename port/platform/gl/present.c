// Shared presentation on OpenGL ES 3 (Android and the host test build): turns frame snapshots into the two DS
// screens and draws them into rectangles of the current framebuffer.
//
// For each new frame snapshot: the 3D layer is rasterised on the GPU at a resolution that matches the screen
// (gl3d.c), the 2D engines are drawn in software at the native 256x192 and split into what is above and below the
// 3D layer, and a shader composites them with the colour effects and the master brightness. Frames with a display
// capture (dual-screen 3D, menu blur) are drawn entirely in software, because the capture writes into VRAM that the
// next frames display (the displayed frame itself still uses the GPU path when it has 3D).
//
// Dual-screen 3D (the race intros of the Grand Prix): the game draws its 3D on the two screens in turn, swapping the
// screens every frame (POWCNT bit 15) and showing on the other one the capture of the frame before. Here each
// screen is drawn from its own last frame instead (the GPU path, high resolution, widescreen on the top screen), and
// its 3D is interpolated between that screen's frames, two VBlanks apart.
#include "port.h"
#include "frame.h"
#include "gpu2d.h"
#include "gl3d.h"
#include "present.h"

#include <GLES3/gl3.h>
#include <string.h>
#include <time.h>

static const char *VS = "#version 300 es\n"
                        "layout(location = 0) in vec2 pos;\n"
                        "layout(location = 1) in vec2 uv;\n"
                        "out vec2 v_uv;\n"
                        "void main() { v_uv = uv; gl_Position = vec4(pos, 0.0, 1.0); }\n";
// A plain 2D screen.
static const char *FS_PLAIN = "#version 300 es\n"
                              "precision mediump float;\n"
                              "uniform sampler2D tex;\n"
                              // 0 opaque; 1 the texture's alpha; 2 also inside a soft-edged circle (centre and radius
                              // in DS pixels of a 256x192 picture), times `opacity`
                              "uniform int alpha_mode;\n"
                              "uniform vec3 circle;\n"
                              "uniform float opacity;\n"
                              "in vec2 v_uv;\n"
                              "out vec4 color;\n"
                              "void main() {\n"
                              "  vec4 t = texture(tex, v_uv);\n"
                              "  if (alpha_mode == 0) { color = vec4(t.rgb, 1.0); return; }\n"
                              "  float a = t.a * opacity;\n"
                              "  if (alpha_mode == 2) {\n"
                              "    float d = distance(v_uv * vec2(256.0, 192.0), circle.xy);\n"
                              "    a *= clamp((circle.z - d) / 10.0, 0.0, 1.0);\n"
                              "  }\n"
                              "  color = vec4(t.rgb, a);\n"
                              "}\n";
// Engine A with the 3D layer: below / 3D / above, then the master brightness.
static const char *FS_COMPOSE =
    "#version 300 es\n"
    "precision highp float;\n"
    "uniform sampler2D above;\n"
    "uniform sampler2D below;\n"
    "uniform sampler2D layer3d;\n"
    "uniform int bright_mode;\n"
    "uniform float bright;\n"
    // The screen is k2 times as wide as the 2D layers and k3 times as wide as the 3D layer, both centred.
    "uniform float k2;\n"
    "uniform float k3;\n"
    "uniform vec3 backdrop;\n"
    // One screen: what nothing is drawn on (below = the GPU2D_EMPTY marker, no 3D, nothing above) is transparent.
    "uniform int keyed;\n"
    "in vec2 v_uv;\n"
    "out vec4 color;\n"
    "void main() {\n"
    "  vec2 uv2 = vec2((v_uv.x - 0.5) * k2 + 0.5, v_uv.y);\n"
    "  bool inside = uv2.x >= 0.0 && uv2.x <= 1.0;\n"
    "  vec4 up = inside ? texture(above, uv2) : vec4(0.0);\n"
    "  vec4 dn = inside ? texture(below, uv2) : vec4(backdrop, 1.0);\n"
    "  float u3 = (v_uv.x - 0.5) * k3 + 0.5;\n"
    "  vec4 d3 = u3 >= 0.0 && u3 <= 1.0 ? texture(layer3d, vec2(u3, 1.0 - v_uv.y)) : vec4(0.0);\n"
    "  vec3 c;\n"
    "  if (d3.a <= 0.0) c = dn.rgb;\n"
    "  else if (dn.a <= 0.0) c = d3.rgb;\n"
    "  else if (d3.a < 0.99) c = mix(dn.rgb, d3.rgb, d3.a);\n"
    "  else c = mix(dn.rgb, d3.rgb, dn.a);\n"
    "  c = mix(c, up.rgb, up.a);\n"
    "  if (bright_mode == 1) c += (1.0 - c) * bright;\n"
    "  else if (bright_mode == 2) c -= c * bright;\n"
    "  float a = 1.0;\n"
    "  if (keyed == 1 && dn.a <= 0.0 && dn.r > 0.99 && dn.g < 0.01 && dn.b > 0.99) {\n"
    // nothing 2D under the 3D: the 3D alone, then what is above it
    "    float a3 = u3 >= 0.0 && u3 <= 1.0 ? d3.a : 0.0;\n"
    "    a = a3 + up.a * (1.0 - a3);\n"
    "    c = a > 0.0 ? (d3.rgb * a3 * (1.0 - up.a) + up.rgb * up.a) / a : vec3(0.0);\n"
    "    if (bright_mode == 1) c += (1.0 - c) * bright;\n"
    "    else if (bright_mode == 2) c -= c * bright;\n"
    "  }\n"
    "  color = vec4(c, a);\n"
    "}\n";

static GLuint compile(GLenum type, const char *src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    GLint ok;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetShaderInfoLog(s, sizeof(log), NULL, log);
        port_log("shader: %s", log);
    }
    return s;
}

static GLuint program(const char *fs) {
    GLuint p = glCreateProgram();
    glAttachShader(p, compile(GL_VERTEX_SHADER, VS));
    glAttachShader(p, compile(GL_FRAGMENT_SHADER, fs));
    glLinkProgram(p);
    return p;
}

static GLuint make_texture(void) {
    GLuint t;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 256, 192, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return t;
}

// Uploads a 192-line picture `width` wide (widescreen 2D), reallocating the texture when the width changes.
static double prof_now(void);
int g_present_prof;
static double s_prof[4];
static void upload(GLuint tex, const uint32_t *pixels, int width) {
    double pt = g_present_prof ? prof_now() : 0;
    static GLuint names[32];
    static int widths[32];
    int i = 0;
    while (i < 31 && names[i] && names[i] != tex) i++;
    names[i] = tex;
    glBindTexture(GL_TEXTURE_2D, tex);
    if (widths[i] != width) {
        widths[i] = width;
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, 192, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    } else {
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, 192, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    }
    if (g_present_prof) s_prof[2] += prof_now() - pt;
}

static void draw_quad_uvv(float x, float y, float w, float h, int surface_w, int surface_h, float u0, float u1,
                          float v0, float v1) {
    float x0 = x / surface_w * 2 - 1, x1 = (x + w) / surface_w * 2 - 1;
    float y0 = 1 - y / surface_h * 2, y1 = 1 - (y + h) / surface_h * 2;
    const float v[] = {x0, y0, u0, v0, x1, y0, u1, v0, x0, y1, u0, v1, x1, y1, u1, v1};
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0); // client-side arrays
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 16, v);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 16, v + 2);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

static void draw_quad_uv(float x, float y, float w, float h, int surface_w, int surface_h, float u0, float u1) {
    draw_quad_uvv(x, y, w, h, surface_w, surface_h, u0, u1, 0, 1);
}

static void draw_quad(int x, int y, int w, int h, int surface_w, int surface_h) {
    draw_quad_uv((float) x, (float) y, (float) w, (float) h, surface_w, surface_h, 0, 1);
}

typedef struct Presented {
    bool software; // both screens complete in s_tex_plain[0..1]
    bool a_on_top;
    bool race;       // a race frame
    int width_top, width_bottom; // of the 2D pictures of the top and bottom screens (top: widescreen)
    uint16_t bright; // engine A MASTER_BRIGHT
    float backdrop[3];
    int scale;
    const FrameSnapshot *snap; // for the textures; valid until the next snapshot is acquired
} Presented;

static GLuint s_prog_plain, s_prog_compose, s_tex_plain[2], s_tex_above, s_tex_below;

// Dual-screen 3D: engine A's picture of each screen (index 0 = top), from the last frame it was on that screen.
typedef struct Held {
    bool valid;
    uint64_t number;    // of its last frame
    int width;          // of its 2D (widescreen on the top screen)
    uint16_t bright;
    float backdrop[3];
    GLuint above, below;
    int cur;            // its last 3D list in s_alt3d[screen][cur], the one before in [cur ^ 1]
    bool have_prev;
} Held;
static bool s_alt; // dual-screen 3D
static bool s_prev_a_on_top;
static Held s_held[2];
static Gx3dFrame s_alt3d[2][2];
static GLint s_u_bright_mode, s_u_bright, s_u_k2, s_u_k3, s_u_backdrop, s_u_keyed;
static GLint s_u_alpha_mode, s_u_circle, s_u_opacity;
static Presented s_shown = {true, true, false, 256, 256, 0, {0, 0, 0}, 1, NULL};
static float s_wide = 1.0f; // the display's aspect ratio / (4/3)
// The 3D lists of the last two frames (interpolation), only the used parts copied.
static Gx3dFrame s_frames3d[2];
static int s_cur3d;
static bool s_have_prev;
static uint64_t s_last_number;

static void copy_list(Gx3dFrame *d, const Gx3dFrame *g) {
    memcpy(d->vertices, g->vertices, sizeof(GxVertex) * g->vertex_count);
    memcpy(d->polygons, g->polygons, sizeof(GxPolygon) * g->polygon_count);
    size_t header = offsetof(Gx3dFrame, vertex_count);
    memcpy((uint8_t *) d + header, (const uint8_t *) g + header, sizeof(Gx3dFrame) - header);
}

// ------------------------------------------------------------------------------------------------ one screen
// The app fills the display with the game (the layout's two rectangles are the same):
//  - races (and the 3D intros, the pause): the top screen fills it; from the touch screen, its map shows as a round
//    map in a corner (only around the player) and its sprites (time, ranking) over it, as part of the race display;
//    after the goal, the results and their menu as a panel to touch;
//  - elsewhere (menus): the two screens side by side in their proportions, the touch screen larger, on the right;
//    touches go to it.
enum { ONE_MAP, ONE_HUD, ONE_TEXTURES };
static GLuint s_one_tex[ONE_TEXTURES];
static bool s_one;           // the last layout asked for one screen
static bool s_stretch;       // present_draw_screens fills the rectangles (no fitting)
static int s_one_kind;       // 0 race, 1 menus
static bool s_one_hud;     // races: the touch screen is shown
static bool s_one_map_valid; // s_one_tex[ONE_MAP] holds the map drawn from the current registers
static bool s_one_hud_map; // as the map (else as a panel to touch: the results after the goal)
static int s_one_hud_dy;   // the panel: how far down to move it (DS pixels) to centre what it shows
static bool s_one_pause;   // the panel is the pause menu: below the middle, under the top screen's PAUSE
static bool s_one_course;  // the panel is the whole course's map (Y during a race): in the map's corner (issue #75)
static float s_one_touch[4]; // the touch screen's part, surface pixels (x, y, w, h)

void present_one_touch_rect(float *out) { memcpy(out, s_one_touch, sizeof(s_one_touch)); }

static void one_update(const FrameSnapshot *f, bool race, int canvas_w) {
    static uint32_t buf[GPU2D_MAX_W * 192];
    bool a_top = gpu2d_engine_a_on_top(f);
    s_one_kind = race ? 0 : 1;
    if (race) {
        // The touch screen's engine: its map (backgrounds) and its sprites, apart; only while it shows the race's map
        // (not during the intros, which draw 3D on it).
        bool eng = !a_top;
        const uint8_t *io = f->io + (eng ? 0 : 0x1000);
        uint32_t dc = (uint32_t) io[0] | io[1] << 8 | io[2] << 16 | (uint32_t) io[3] << 24;
        s_one_hud = !s_alt && f->scene == 2 && ((dc >> 16) & 3) == 1 && !(dc & 0x80) && !(eng && (dc & 8));
        if (!s_one_hud) {
            s_one_map_valid = false;
            return;
        }
        // The map is a bitmap (BG mode 5); after the goal the touch screen shows the results and their menu instead:
        // without its background, to be touched.
        // The pause menu too, though the map is still behind it: in the middle of the display, as large as the results.
        s_one_hud_map = (dc & 7) == 5 && !f->pause;
        if (!s_one_hud_map) {
            s_one_map_valid = false;
            int b = gpu2d_back_layer_2d(f, eng);
            // The pause menu: its list alone (BG 0; the map and its karts stay out of it).
            uint32_t keep = f->pause ? GPU2D_KEEP_BG(0)
                                     : GPU2D_KEEP_ALL & ~GPU2D_KEEP_BD & ~(b >= 0 ? GPU2D_KEEP_BG(b) : 0);
            gpu2d_render_part(f, eng, keep, buf, NULL, 0);
            // What is drawn is centred on the display: the middle of its rows (DS pixels from the screen's middle).
            int top = -1, bottom = -1;
            for (int y = 0; y < 192; y++) {
                for (int x = 0; x < 256; x += 2) {
                    if (buf[y * 256 + x] >> 24) {
                        if (top < 0) top = y;
                        bottom = y;
                        break;
                    }
                }
            }
            s_one_hud_dy = top < 0 ? 0 : 96 - (top + bottom + 1) / 2;
            s_one_pause = f->pause;
            s_one_course = !f->pause && f->driving;
            upload(s_one_tex[ONE_HUD], buf, 256);
            return;
        }
        // The map's picture changes less often than the sprites on it (the karts): drawn again only when the engine's
        // registers, palette or background VRAM change.
        static uint8_t last_io[0x70], last_pal[0x200]; // up to the master brightness (0x6c)
        static bool last_lit;
        const uint8_t *pal = f->palette + (eng ? 0 : 0x400);
        static uint64_t last_hash;
        uint64_t hash = gpu2d_bg_vram_hash(f, eng);
        bool same = s_one_map_valid && hash == last_hash &&
                    !memcmp(last_io, io, sizeof(last_io)) && !memcmp(last_pal, pal, sizeof(last_pal));
        if (!same) {
            gpu2d_render_part(f, eng, GPU2D_KEEP_BG(0) | GPU2D_KEEP_BG(1) | GPU2D_KEEP_BG(2) | GPU2D_KEEP_BG(3) |
                                          GPU2D_KEEP_BD, buf, NULL, 0);
            // No map yet (black: the battle intros): nothing is shown.
            int lit = 0;
            for (int i = 0; i < 256 * 192; i += 97) {
                uint32_t c = buf[i];
                lit += (c & 0xff) + ((c >> 8) & 0xff) + ((c >> 16) & 0xff) > 90;
            }
            last_lit = lit >= 256 * 192 / 97 / 20;
            memcpy(last_io, io, sizeof(last_io));
            last_hash = hash;
            memcpy(last_pal, pal, sizeof(last_pal));
            s_one_map_valid = true;
            if (last_lit) upload(s_one_tex[ONE_MAP], buf, 256);
        }
        if (!last_lit) {
            s_one_hud = false;
            return;
        }
        gpu2d_render_part(f, eng, GPU2D_KEEP_OBJ, buf, NULL, 0);
        upload(s_one_tex[ONE_HUD], buf, 256);
        return;
    }
    // Menus: the two screens side by side, as they are (present_draw): nothing to prepare.
}

void present_set_wide(float aspect) { s_wide = aspect > 4.0f / 3.0f ? aspect / (4.0f / 3.0f) : 1.0f; }
bool present_is_race(void) { return s_shown.race; }
static bool s_driving, s_net, s_race_paused;
// The port's settings and the Options menu's requests, from the newest snapshot (jni.c hands them to the app).
static uint8_t s_settings[PORT_SETTINGS];
static uint32_t s_settings_seq, s_action_seq, s_action;
static void note_settings(const FrameSnapshot *f) {
    memcpy(s_settings, f->settings, sizeof(s_settings));
    s_settings_seq = f->settings_seq;
    s_action = f->action;
    s_action_seq = f->action_seq;
}
uint32_t present_settings(uint8_t *out) {
    memcpy(out, s_settings, sizeof(s_settings));
    return s_settings_seq;
}
uint32_t present_action(uint32_t *action) {
    *action = s_action;
    return s_action_seq;
}
bool present_is_driving(void) { return s_driving; }
bool present_race_paused(void) { return s_race_paused; }
bool present_is_net(void) { return s_net; }

void present_init(void) {
    s_prog_plain = program(FS_PLAIN);
    s_prog_compose = program(FS_COMPOSE);
    glUseProgram(s_prog_compose);
    glUniform1i(glGetUniformLocation(s_prog_compose, "above"), 0);
    glUniform1i(glGetUniformLocation(s_prog_compose, "below"), 1);
    glUniform1i(glGetUniformLocation(s_prog_compose, "layer3d"), 2);
    s_u_bright_mode = glGetUniformLocation(s_prog_compose, "bright_mode");
    s_u_bright = glGetUniformLocation(s_prog_compose, "bright");
    s_u_k2 = glGetUniformLocation(s_prog_compose, "k2");
    s_u_k3 = glGetUniformLocation(s_prog_compose, "k3");
    s_u_backdrop = glGetUniformLocation(s_prog_compose, "backdrop");
    s_u_keyed = glGetUniformLocation(s_prog_compose, "keyed");
    s_u_alpha_mode = glGetUniformLocation(s_prog_plain, "alpha_mode");
    s_u_circle = glGetUniformLocation(s_prog_plain, "circle");
    s_u_opacity = glGetUniformLocation(s_prog_plain, "opacity");
    for (int i = 0; i < ONE_TEXTURES; i++) s_one_tex[i] = make_texture();
    s_tex_plain[0] = make_texture();
    s_tex_plain[1] = make_texture();
    s_tex_above = make_texture();
    s_tex_below = make_texture();
    for (int i = 0; i < 2; i++) {
        s_held[i].above = make_texture();
        s_held[i].below = make_texture();
    }
    gl3d_init();
}

// Tests (MKDS_PROF): the CPU time of the 2D work per frame, printed every 300 frames.
static int s_prof_n;
static double prof_now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1e3 + ts.tv_nsec / 1e6;
}
static void present_update_impl(const FrameSnapshot *f, int scale);
void present_update(const FrameSnapshot *f, int scale) {
    double t0 = g_present_prof ? prof_now() : 0;
    present_update_impl(f, scale);
    if (!g_present_prof) return;
    s_prof[0] += prof_now() - t0;
    if (++s_prof_n == 300) {
        extern double g_gpu2d_prof[4];
        port_log("prof: present_update %.2f ms (one_update %.2f; bg %.2f, obj %.2f, line %.2f, upload %.2f) per frame",
                 s_prof[0] / 300, s_prof[1] / 300, g_gpu2d_prof[0] / 300, g_gpu2d_prof[1] / 300,
                 g_gpu2d_prof[2] / 300, s_prof[2] / 300);
        memset(g_gpu2d_prof, 0, sizeof(double) * 4);
        memset(s_prof, 0, sizeof(s_prof));
        s_prof_n = 0;
    }
}

static void one_update_timed(const FrameSnapshot *f, bool race, int canvas_w);
static void present_update_impl(const FrameSnapshot *f, int scale) {
    static uint32_t buf_a[GPU2D_MAX_W * 192], buf_b[GPU2D_MAX_W * 192], buf_below[GPU2D_MAX_W * 192],
        layer3d[256 * 192];
    s_shown.a_on_top = gpu2d_engine_a_on_top(f);
    // Widescreen: the top screen's 2D is drawn as wide as the display (DS columns added on both sides).
    int top_w = (int) (192 * 4.0f / 3.0f * s_wide + 0.5f) & ~1;
    if (top_w < 256) top_w = 256;
    if (top_w > GPU2D_MAX_W) top_w = GPU2D_MAX_W;
    if (s_one && f->scene != 2) top_w = 256; // one screen, menus: the two screens side by side, as they are
    int margin = (top_w - 256) / 2;
    s_shown.width_top = top_w;
    s_shown.width_bottom = 256;
    int width_a = s_shown.a_on_top ? top_w : 256, width_b = s_shown.a_on_top ? 256 : top_w;
    bool capture = f->io[0x67] & 0x80;
    uint32_t dispcnt_a = (uint32_t) f->io[0] | f->io[1] << 8 | f->io[2] << 16 | (uint32_t) f->io[3] << 24;
    bool has_3d = (dispcnt_a & 8) && ((dispcnt_a >> 16) & 3) == 1;

    // Dual-screen 3D: a whole-screen capture of engine A (256x192, source A only) while the screens swap. It goes
    // on while the capture does, even if a frame was skipped here.
    uint32_t capcnt = (uint32_t) f->io[0x64] | f->io[0x65] << 8 | f->io[0x66] << 16 | (uint32_t) f->io[0x67] << 24;
    bool whole_capture = capture && has_3d && ((capcnt >> 20) & 3) == 3 && ((capcnt >> 29) & 3) == 0;
    // The capture bit can be seen already cleared (the game process clears it when the app has drawn the capture,
    // while the next frame is being taken): the mode ends only when the screens stop swapping or a few frames in a
    // row have no capture.
    static int s_alt_misses;
    bool swapped = f->number == s_last_number + 1 && s_shown.a_on_top != s_prev_a_on_top;
    if (s_alt && has_3d && !whole_capture && (swapped || ++s_alt_misses < 4)) {
        whole_capture = true;
    } else if (whole_capture) {
        s_alt_misses = 0;
    }
    if (!whole_capture) {
        s_held[0].valid = s_held[1].valid = false;
        s_alt = false;
        s_alt_misses = 0;
    } else if (!s_alt && f->number == s_last_number + 1 && s_shown.a_on_top != s_prev_a_on_top) {
        s_alt = true;
        s_held[0].valid = s_held[1].valid = false;
    }
    s_prev_a_on_top = s_shown.a_on_top;
    if (s_alt) {
        // No capture needed: the other screen is drawn from its own frame.
        Held *h = &s_held[s_shown.a_on_top ? 0 : 1];
        // One screen: both screens' frames are shown on the one, widescreen.
        int margin_a = s_one || s_shown.a_on_top ? margin : 0;
        int wa = 256 + 2 * margin_a;
        gpu2d_render_split(f, buf_a, buf_below, buf_b, margin_a, s_shown.a_on_top ? 0 : margin);
        h->width = wa;
        upload(h->above, buf_a, wa);
        upload(h->below, buf_below, wa);
        h->bright = (uint16_t) (f->io[0x6c] | f->io[0x6d] << 8);
        uint16_t bd = (uint16_t) (f->palette[0] | f->palette[1] << 8);
        h->backdrop[0] = (bd & 31) / 31.0f;
        h->backdrop[1] = ((bd >> 5) & 31) / 31.0f;
        h->backdrop[2] = ((bd >> 10) & 31) / 31.0f;
        h->have_prev = h->valid && f->number == h->number + 2;
        h->cur ^= 1;
        copy_list(&s_alt3d[s_shown.a_on_top ? 0 : 1][h->cur], &f->frame3d);
        h->number = f->number;
        h->valid = true;
        s_shown.software = false;
        upload(s_tex_plain[1], buf_b, width_b); // engine B: shown until the other screen has a frame of its own
        // A capture that is not one of the swapping screens' (no 3D drawn: the race map, made at the end of the
        // intros from a 2D picture) is still made, in software: the game shows it later. gpu2d_capture tells the game
        // it is done.
        if (capture && f->frame3d.polygon_count == 0) {
            static uint32_t scratch_a[GPU2D_MAX_W * 192], scratch_b[GPU2D_MAX_W * 192];
            soft3d_render(&f->frame3d, f, layer3d);
            gpu2d_render(f, layer3d, scratch_a, scratch_b, 0);
        } else if (g_capture_done) {
            g_capture_done();
        }
        s_have_prev = false;
        s_shown.race = f->scene == 2;
        s_driving = f->driving;
        s_race_paused = f->pause;
        note_settings(f);
    s_net = f->net;
        s_shown.scale = scale;
        s_shown.snap = f;
        s_last_number = f->number;
        if (s_one) one_update_timed(f, true, top_w);
        return;
    }
    if (capture) {
        // The capture writes the frame into VRAM for later frames (the game shows it again, blends with it): it is
        // made in software at the DS resolution. With 3D, what is displayed still comes from the GPU path below.
        soft3d_render(&f->frame3d, f, layer3d);
        gpu2d_render(f, layer3d, buf_a, buf_b, margin);
    }
    if (!has_3d) {
        s_shown.software = true;
        if (!capture) gpu2d_render(f, NULL, buf_a, buf_b, margin); // buf_a: top screen, buf_b: bottom
        upload(s_tex_plain[0], buf_a, top_w);
        upload(s_tex_plain[1], buf_b, 256);
    } else {
        s_shown.software = false;
        // One screen in a race: engine B (the touch screen) is not shown as a screen, one_update draws what it needs
        // of it.
        bool skip_b = s_one && f->scene == 2;
        gpu2d_render_split(f, buf_a, buf_below, skip_b ? NULL : buf_b, s_shown.a_on_top ? margin : 0,
                           s_shown.a_on_top ? 0 : margin);
        upload(s_tex_above, buf_a, width_a);
        upload(s_tex_below, buf_below, width_a);
        if (!skip_b) upload(s_tex_plain[1], buf_b, width_b); // engine B
        s_shown.bright = (uint16_t) (f->io[0x6c] | f->io[0x6d] << 8);
        uint16_t bd = (uint16_t) (f->palette[0] | f->palette[1] << 8);
        s_shown.backdrop[0] = (bd & 31) / 31.0f;
        s_shown.backdrop[1] = ((bd >> 5) & 31) / 31.0f;
        s_shown.backdrop[2] = ((bd >> 10) & 31) / 31.0f;
        s_have_prev = f->number == s_last_number + 1;
        s_cur3d ^= 1;
        copy_list(&s_frames3d[s_cur3d], &f->frame3d);
    }
    s_shown.race = f->scene == 2;
    s_driving = f->driving;
    s_race_paused = f->pause;
    note_settings(f);
    s_net = f->net;
    s_shown.scale = scale;
    s_shown.snap = f;
    s_last_number = f->number;
    if (s_one) one_update_timed(f, s_shown.race || s_alt, top_w);
}

static void one_update_timed(const FrameSnapshot *f, bool race, int canvas_w) {
    double t0 = g_present_prof ? prof_now() : 0;
    one_update(f, race, canvas_w);
    if (g_present_prof) s_prof[1] += prof_now() - t0;
}

// The largest rectangle of the given aspect ratio centred in r.
static void fit(const int *r, float aspect, int *out) {
    float w = (float) r[2], h = (float) r[3];
    if (w / h > aspect) w = h * aspect;
    else h = w / aspect;
    out[0] = r[0] + (int) ((r[2] - w) / 2);
    out[1] = r[1] + (int) ((r[3] - h) / 2);
    out[2] = (int) w;
    out[3] = (int) h;
}

bool present_engine_a_on_top(void) { return s_shown.a_on_top; }

static GLuint s_target; // the framebuffer present_draw draws into (0: the window)
void present_set_target(uint32_t framebuffer) { s_target = framebuffer; }

static void draw_alt(const int layout[8], int w, int h, float t) {
    glBindFramebuffer(GL_FRAMEBUFFER, s_target);
    glViewport(0, 0, w, h);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    int live = s_shown.a_on_top ? 0 : 1;
    for (int screen = 0; screen < 2; screen++) {
        if (layout[screen * 4 + 2] <= 0 || layout[screen * 4 + 3] <= 0) continue; // hidden
        // One screen (only the first rectangle): the game draws the same view on both screens in turn (see
        // PORT_OPTION_ONE_SCREEN): the latest one is shown.
        const Held *hd = &s_held[s_one && s_held[live].valid ? live : screen];
        int r[4];
        if (!hd->valid) {
            fit(&layout[screen * 4], 256.0f / 192.0f, r);
            glUseProgram(s_prog_plain);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, s_tex_plain[1]);
            draw_quad(r[0], r[1], r[2], r[3], w, h);
            continue;
        }
        // Each screen's frames are two VBlanks apart: the live one is half way from its previous frame, the other
        // one goes on from there (the picture lags its frame by two VBlanks, and moves without pauses).
        float ts = screen == live ? t * 0.5f : 0.5f + t * 0.5f;
        if (ts > 1.0f) ts = 1.0f;
        float wide = (float) hd->width / 256.0f;
        const Gx3dFrame *cur = &s_alt3d[screen][hd->cur], *prev = hd->have_prev ? &s_alt3d[screen][hd->cur ^ 1] : NULL;
        if (hd != &s_held[screen]) {
            // One screen: the live screen's frame, from the other screen's (one VBlank before, the same view).
            const Held *other = &s_held[live ^ 1];
            cur = &s_alt3d[live][hd->cur];
            prev = other->valid && other->number + 1 == hd->number ? &s_alt3d[live ^ 1][other->cur] : NULL;
            ts = t;
        }
        gl3d_use_target(screen);
        GLuint tex3d = gl3d_render(cur, prev, prev ? ts : 1.0f, s_shown.snap, s_shown.scale, wide);
        gl3d_use_target(0);
        glBindFramebuffer(GL_FRAMEBUFFER, s_target);
        glViewport(0, 0, w, h);
        float wq = (float) hd->width;
        fit(&layout[screen * 4], wq / 192.0f, r);
        glUseProgram(s_prog_compose);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, hd->above);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, hd->below);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, tex3d);
        glUniform1f(s_u_k2, 1.0f);
        glUniform1f(s_u_k3, 1.0f);
        glUniform3fv(s_u_backdrop, 1, hd->backdrop);
        uint32_t mode = hd->bright >> 14, factor = hd->bright & 31;
        if (factor > 16) factor = 16;
        glUniform1i(s_u_bright_mode, (mode == 1 || mode == 2) ? (int) mode : 0);
        glUniform1f(s_u_bright, factor / 16.0f);
        glActiveTexture(GL_TEXTURE0);
        draw_quad(r[0], r[1], r[2], r[3], w, h);
    }
}

static void set_plain(int alpha_mode, float opacity) {
    glUseProgram(s_prog_plain);
    glUniform1i(s_u_alpha_mode, alpha_mode);
    glUniform1f(s_u_opacity, opacity);
}


// One screen, races: over the top screen (drawn already), the touch screen's map round in the lower right corner and
// its sprites over it.
// The options (issue #23): the map's size in percent of the usual one (0: hidden; the results after the goal are
// still shown) and its corner (0 lower right, 1 lower left, 2 upper right, 3 upper left).
// Menus (issue #13): the two screens side by side (0) or the touch screen alone, whole, in the middle (1).
static volatile int s_hud_size = 100, s_hud_corner, s_menu_mode;

void present_set_hud(int size_percent, int corner, int menu_mode) {
    s_hud_size = size_percent < 0 ? 0 : size_percent > 200 ? 200 : size_percent;
    s_hud_corner = corner & 3;
    s_menu_mode = menu_mode;
}

static void draw_one_race_hud(const int *r, int w, int h) {
    s_one_touch[2] = s_one_touch[3] = 0; // nothing to touch in races
    if (!s_one_hud) return;
    bool corner_panel = s_one_hud_map || s_one_course; // the map, round, or the whole course's map
    if (corner_panel && s_hud_size == 0) return;
    float k = r[3] / 192.0f;
    float scale = corner_panel ? 0.62f * s_hud_size / 100.0f : 0.8f, pw = 256 * scale * k, ph = 192 * scale * k;
    int corner = corner_panel ? s_hud_corner : 0;
    float x = (corner & 1) ? r[0] : r[0] + r[2] - pw, y = (corner & 2) ? r[1] : r[1] + r[3] - ph;
    if (!corner_panel) { // the pause menu, the results after the goal: in the middle, larger
        x = r[0] + (r[2] - pw) / 2;
        y = r[1] + r[3] * (s_one_pause ? 0.69f : 0.5f) - ph / 2 + s_one_hud_dy * scale * k;
    }
    if (!s_one_hud_map) {
        glEnable(GL_BLEND);
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        set_plain(1, 1);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, s_one_tex[ONE_HUD]);
        draw_quad_uv(x, y, pw, ph, w, h, 0, 1);
        glDisable(GL_BLEND);
        if (s_one_course) return; // nothing to touch on it
        s_one_touch[0] = x;
        s_one_touch[1] = y;
        s_one_touch[2] = pw;
        s_one_touch[3] = ph;
        return;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, s_target);
    glViewport(0, 0, w, h);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    set_plain(2, 0.85f);
    glUniform3f(s_u_circle, 128.0f, 104.0f, 78.0f);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, s_one_tex[ONE_MAP]);
    draw_quad_uv(x, y, pw, ph, w, h, 0, 1);
    set_plain(1, 1);
    glBindTexture(GL_TEXTURE_2D, s_one_tex[ONE_HUD]);
    draw_quad_uv(x, y, pw, ph, w, h, 0, 1);
    glDisable(GL_BLEND);
    // The pause menu (Continue, Quit) shows there too: it can be touched (the on-screen buttons come first).
    s_one_touch[0] = x;
    s_one_touch[1] = y;
    s_one_touch[2] = pw;
    s_one_touch[3] = ph;
}

void present_draw(const int layout[8], int w, int h, float t) {
    bool one = layout[2] > 0 && !memcmp(layout, layout + 4, 4 * sizeof(int));
    if (one != s_one) {
        s_one = one;
        if (one && s_shown.snap) one_update(s_shown.snap, s_shown.race || s_alt, s_shown.width_top);
    }
    if (one) {
        int only_top[8] = {layout[0], layout[1], layout[2], layout[3], 0, 0, 0, 0};
        if (s_one_kind == 1 && !s_alt && s_menu_mode == 1) {
            // Menus, touch screen only: as large as the display's height allows, in its proportions, centred.
            float bw = s_shown.width_bottom > 0 ? (float) s_shown.width_bottom : 256.0f;
            int ph = layout[3], pw = (int) (bw / 192.0f * (float) ph + 0.5f);
            if (pw > layout[2]) {
                pw = layout[2];
                ph = (int) (192.0f / bw * (float) pw + 0.5f);
            }
            int bottom[8] = {0, 0, 0, 0, layout[0] + (layout[2] - pw) / 2, layout[1] + (layout[3] - ph) / 2, pw, ph};
            s_stretch = true;
            present_draw_screens(bottom, w, h, t);
            s_stretch = false;
            for (int i = 0; i < 4; i++) s_one_touch[i] = (float) bottom[4 + i];
            return;
        }
        if (s_one_kind == 1 && !s_alt) {
            // Menus: the two screens side by side in their own proportions. The touch screen, the one to play
            // with, is as large as the display's height allows (at most 62% of the width), on the right; the top
            // screen fills what is left of the width, centred in the height, a small gap between them.
            float bw = s_shown.width_bottom > 0 ? (float) s_shown.width_bottom : 256.0f;
            float tw = s_shown.width_top > 0 ? (float) s_shown.width_top : 256.0f;
            int W = layout[2], H = layout[3], gap = W / 64;
            int pw = (int) (bw / 192.0f * (float) H + 0.5f), ph = H;
            if (pw > W * 62 / 100) {
                pw = W * 62 / 100;
                ph = (int) (192.0f / bw * (float) pw + 0.5f);
            }
            int qw = W - pw - gap, qh = (int) (192.0f / tw * (float) qw + 0.5f);
            if (qh > H) {
                qh = H;
                qw = (int) (tw / 192.0f * (float) qh + 0.5f);
            }
            // The pair in the middle of the display.
            int x0 = layout[0] + (W - qw - gap - pw) / 2;
            int sides[8] = {x0, layout[1] + (H - qh) / 2, qw, qh, x0 + qw + gap, layout[1] + (H - ph) / 2, pw, ph};
            s_stretch = true;
            present_draw_screens(sides, w, h, t);
            s_stretch = false;
            s_one_touch[0] = (float) sides[4];
            s_one_touch[1] = (float) sides[5];
            s_one_touch[2] = (float) sides[6];
            s_one_touch[3] = (float) sides[7];
            return;
        }
        if (s_alt && s_shown.snap) draw_alt(only_top, w, h, t);
        else present_draw_screens(only_top, w, h, t);
        draw_one_race_hud(layout, w, h);
        return;
    }
    if (s_alt && s_shown.snap) {
        draw_alt(layout, w, h, t);
        return;
    }
    present_draw_screens(layout, w, h, t);
}

void present_draw_screens(const int layout[8], int w, int h, float t) {
    GLuint tex3d = 0;
    // The 3D layer is as wide as the 2D of its screen (widescreen on the top screen).
    // (Each polygon keeps the proportions of its own projection: gl3d narrows those projected for 4:3.)
    float wide = (float) (s_shown.a_on_top ? s_shown.width_top : 256) / 256.0f;
    if (!s_shown.software && s_shown.snap) {
        tex3d = gl3d_render(&s_frames3d[s_cur3d], s_have_prev ? &s_frames3d[s_cur3d ^ 1] : NULL, t, s_shown.snap,
                            s_shown.scale, wide);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, s_target);
    glViewport(0, 0, w, h);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    for (int screen = 0; screen < 2; screen++) { // 0 = top rectangle, 1 = bottom rectangle
        bool engine_a = (screen == 0) == s_shown.a_on_top;
        int r[4];
        if (layout[screen * 4 + 2] <= 0 || layout[screen * 4 + 3] <= 0) continue; // hidden
        float w2 = (float) (screen == 0 ? s_shown.width_top : s_shown.width_bottom), w3 = 256.0f * wide;
        float wq = engine_a && !s_shown.software && w3 > w2 ? w3 : w2; // the screen's width in DS pixels
        fit(&layout[screen * 4], wq / 192.0f, r);
        if (s_stretch) memcpy(r, &layout[screen * 4], sizeof(r));
        if (s_shown.software) {
            glUseProgram(s_prog_plain);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, s_tex_plain[screen]);
        } else if (!engine_a) {
            glUseProgram(s_prog_plain);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, s_tex_plain[1]);
        } else {
            glUseProgram(s_prog_compose);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, s_tex_above);
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, s_tex_below);
            glActiveTexture(GL_TEXTURE2);
            glBindTexture(GL_TEXTURE_2D, tex3d);
            glUniform1f(s_u_k2, wq / w2);
            glUniform1f(s_u_k3, wq / w3);
            glUniform3fv(s_u_backdrop, 1, s_shown.backdrop);
            uint32_t mode = s_shown.bright >> 14, factor = s_shown.bright & 31;
            if (factor > 16) factor = 16;
            glUniform1i(s_u_bright_mode, (mode == 1 || mode == 2) ? (int) mode : 0);
            glUniform1f(s_u_bright, factor / 16.0f);
            glActiveTexture(GL_TEXTURE0);
        }
        draw_quad(r[0], r[1], r[2], r[3], w, h);
    }
}
