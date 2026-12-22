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
#include <stdlib.h>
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
                              // alpha modes 1 and 2: faded out towards x = fade.x (left) and fade.y (right) over
                              // fade.z (texture coordinates; a side out of 0..1 fades nothing)
                              "uniform vec3 fade;\n"
                              "in vec2 v_uv;\n"
                              "out vec4 color;\n"
                              "void main() {\n"
                              "  vec4 t = texture(tex, v_uv);\n"
                              "  if (alpha_mode == 0) { color = vec4(t.rgb, 1.0); return; }\n"
                              "  float a = t.a * opacity;\n"
                              "  a *= clamp((v_uv.x - fade.x) / fade.z, 0.0, 1.0) * clamp((fade.y - v_uv.x) / fade.z, 0.0, 1.0);\n"
                              "  if (alpha_mode == 2) {\n"
                              "    float d = distance(v_uv * vec2(256.0, 192.0), circle.xy);\n"
                              "    a *= clamp((circle.z - d) / 10.0, 0.0, 1.0);\n"
                              "  }\n"
                              // RG Rotate fork, 3: inside a sharp circle with a light outline (the small map)
                              "  if (alpha_mode == 3) {\n"
                              "    float d = distance(v_uv * vec2(256.0, 192.0), circle.xy);\n"
                              "    float rim = clamp(d - circle.z + 3.0, 0.0, 1.0);\n"
                              "    t.rgb = mix(t.rgb, vec3(0.93, 0.97, 1.0), rim);\n"
                              "    a = mix(a, 0.95, rim) * clamp(circle.z - d, 0.0, 1.0);\n"
                              "  }\n"
                              // RG Rotate fork, 4: the texture's alpha inside a sharp circle (the icons on that map)
                              "  if (alpha_mode == 4) {\n"
                              "    a *= clamp(circle.z - distance(v_uv * vec2(256.0, 192.0), circle.xy), 0.0, 1.0);\n"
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
    // the opacity of the 2D where no 3D is drawn (menus as one screen: their parts fading in)
    "uniform float fg;\n"
    // 0 all, 1 the 2D only, 2 the 3D only
    "uniform int layers;\n"
    // canvas menus: how far the 3D layer is moved (its own width and height)
    "uniform vec2 off3;\n"
    "uniform float s3y;\n"
    // keyed 2: where no 3D is drawn and the 2D is the background alone (bgonly), transparent
    "uniform sampler2D bgonly;\n"
    "in vec2 v_uv;\n"
    "out vec4 color;\n"
    "void main() {\n"
    "  vec2 uv2 = vec2((v_uv.x - 0.5) * k2 + 0.5, v_uv.y);\n"
    "  bool inside = uv2.x >= 0.0 && uv2.x <= 1.0;\n"
    "  vec4 up = inside ? texture(above, uv2) : vec4(0.0);\n"
    "  vec4 dn = inside ? texture(below, uv2) : vec4(backdrop, 1.0);\n"
    "  float u3 = (v_uv.x - 0.5) * k3 + 0.5 - off3.x;\n"
    "  float v3 = v_uv.y * s3y - off3.y;\n"
    "  vec4 d3 = u3 >= 0.0 && u3 <= 1.0 && v3 >= 0.0 && v3 <= 1.0 ? texture(layer3d, vec2(u3, 1.0 - v3)) : vec4(0.0);\n"
    "  if (layers == 1) d3 = vec4(0.0);\n"
    "  if (layers == 2) {\n"
    "    vec3 m = d3.rgb;\n"
    "    if (bright_mode == 1) m += (1.0 - m) * bright;\n"
    "    else if (bright_mode == 2) m -= m * bright;\n"
    "    color = vec4(m, d3.a * fg);\n"
    "    return;\n"
    "  }\n"
    "  vec3 c;\n"
    "  if (d3.a <= 0.0) c = dn.rgb;\n"
    "  else if (dn.a <= 0.0) c = d3.rgb;\n"
    "  else if (d3.a < 0.99) c = mix(dn.rgb, d3.rgb, d3.a);\n"
    "  else c = mix(dn.rgb, d3.rgb, dn.a);\n"
    "  c = mix(c, up.rgb, up.a);\n"
    "  bool clear = false;\n"
    "  if (keyed == 2 && d3.a <= 0.0) {\n"
    "    vec3 b = texture(bgonly, uv2).rgb;\n"
    "    clear = all(lessThan(abs(c - b), vec3(0.01)));\n"
    "  }\n"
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
    "  if (clear) a = 0.0;\n"
    "  a *= fg;\n"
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
static int s_upload_h = 192; // the pictures' height (a canvas taller than the DS screen)
static void upload(GLuint tex, const uint32_t *pixels, int width) {
    double pt = g_present_prof ? prof_now() : 0;
    static GLuint names[32];
    static int widths[32], heights[32];
    int i = 0;
    while (i < 31 && names[i] && names[i] != tex) i++;
    names[i] = tex;
    glBindTexture(GL_TEXTURE_2D, tex);
    if (widths[i] != width || heights[i] != s_upload_h) {
        widths[i] = width;
        heights[i] = s_upload_h;
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, s_upload_h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    } else {
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, s_upload_h, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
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
    int tall_rows; // RG Rotate fork: rows added above and below the top screen's race picture (fill), 0 none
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
    int tall_rows;      // RG Rotate fork: as Presented.tall_rows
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
static GLint s_u_alpha_mode, s_u_circle, s_u_opacity, s_u_fade, s_u_fg, s_u_layers, s_u_off3, s_u_s3y;
static Presented s_shown = {true, true, false, 256, 256, 0, 0, {0, 0, 0}, 1, NULL};
static float s_wide = 1.0f; // the display's aspect ratio / (4/3)
// RG Rotate fork: race layout 2 (fill): rows added above and below the DS screen's 192, for a 256 x 256 (1:1) race.
#define RACE_FILL_ROWS 32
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
enum { ONE_MAP, ONE_HUD, ONE_BG, ONE_TOUCH, ONE_TOP, ONE_TOPBG, ONE_THUMBS, ONE_TEXT, ONE_TEXTURES }; // ONE_TEXT: RG Rotate fork (draw_square_map)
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
static bool s_square;        // RG Rotate fork: the display is square, near enough (as render.c pace_game)
static bool s_one_split;     // RG Rotate fork: ONE_HUD holds the map's icons and ONE_TEXT the text (draw_square_map)
static volatile int s_race_layout; // RG Rotate fork (present_set_race_layout)
// Menus as one screen: one background across the display (the touch screen's back layer, repeated), the touch
// screen's and the top screen's pictures over it without their own backgrounds.
static bool s_one_unified;   // the textures below hold this frame's pictures
static volatile int s_hud_size = 100, s_hud_corner, s_menu_mode; // see present_set_hud
static int s_one_top_kind;   // the top screen: 0 opaque (its background is a picture of its own), 1 ONE_TOP with
                             // alpha, 2 the 3D compositing with ONE_TOPBG as its background to leave out

// Menus as one screen, laid out like a handheld with one wide screen: parts of both screens (their pictures without
// their backgrounds) placed on a canvas of 432x240 DS pixels over one background, the top screen's stretched across
// the display. A screen of the menus that has no layout of its own shows both screens whole, side by side.
typedef struct MenuPiece {
    uint8_t touch;               // 0 the top screen, 1 the touch screen, 2 the cup's course pictures (side by side)
    int16_t sx, sy, sw, sh;      // the part (DS pixels)
    int16_t dx, dy;              // where it goes on the canvas
    uint8_t percent;             // its size
    uint8_t when;                // 0 always, 1 while a question is open, 2 with the course pictures, 3 without them,
                                 // 4 while no question is open
    uint8_t layers;              // the top screen's: 0 all, 1 its 2D only, 2 its 3D only (models crossing other parts)
} MenuPiece;
#define MENU_CANVAS_W 432
#define MENU_CANVAS_H 240
#define MENU_HEADER {0, 0, 0, 256, 34, 88, 2, 100, 0, 1}
#define MENU_BACK {1, 0, 156, 56, 36, 2, 202, 100}
static const MenuPiece MENU_TITLE[] = {
    {0, 0, 0, 256, 192, 10, 44, 76},
    {1, 8, 0, 248, 184, 210, 36, 88},
};
// The start: the Nintendo logo (top screen) over the copyright notice (touch screen).
static const MenuPiece MENU_BOOT[] = {{1, 0, 72, 256, 70, 88, 122, 100}, {0, 0, 70, 256, 52, 88, 52, 100}};
static const MenuPiece MENU_MODE[] = {MENU_HEADER, {1, 56, 0, 200, 180, 116, 42, 100}, MENU_BACK};
static const MenuPiece MENU_CLASS[] = {
    MENU_HEADER, {0, 48, 40, 160, 136, 28, 62, 100}, {1, 0, 0, 256, 192, 222, 34, 84}};
// The model, as large as the part under the title: what of it rises over the title's height (a kart's arm) carries on
// above it (3D only), not in the title moved aside.
static const MenuPiece MENU_CHARACTER[] = {
    {0, 0, 0, 232, 36, 0, 39, 86, 0, 2}, MENU_HEADER, {0, 0, 36, 232, 156, 0, 70, 86},
    {1, 0, 0, 256, 157, 202, 44, 88}, MENU_BACK};
// VS and Battle: the top screen has the players' list down its left side and the title beside it.
#define VS_TOP \
    {0, 64, 0, 192, 26, 64, 40, 84, 0, 2},       /* the model over the title's height (3D) */ \
    {0, 88, 0, 168, 26, 132, 4, 100, 0, 1},      /* the title */ \
    {0, 64, 26, 192, 166, 64, 62, 84},           /* the model */ \
    {0, 0, 0, 88, 184, 2, 34, 90, 0, 1}          /* the players, over it */
static const MenuPiece MENU_CHARACTER_VS[] = {VS_TOP, {1, 0, 0, 256, 157, 226, 46, 80}, MENU_BACK};
static const MenuPiece MENU_KART_VS[] = {VS_TOP, {1, 0, 0, 256, 192, 226, 40, 80}};
static const MenuPiece MENU_KART[] = {
    {0, 0, 0, 224, 36, 0, 39, 86, 0, 2}, MENU_HEADER, {0, 0, 36, 224, 156, 0, 70, 86},
    {1, 0, 0, 256, 192, 196, 36, 92}};
// The cup screen: the two rows of cups in one row, the cup's name, its courses' pictures with their names under them.
#define CUP_COURSE(k) {2, (k) * 80 + 2, 0, 64, 88, 26 + (k) * 108, 116, 85, 2}, \
    {0, 0, 76 + (k) * 20, 174, 16, 4 + (k) * 108, 193, 58, 2}
static const MenuPiece MENU_CUP[] = {
    MENU_HEADER,
    {1, 2, 24, 210, 54, 6, 38, 100, 4},    // Nitro Grand Prix
    {1, 46, 106, 210, 54, 216, 38, 100, 4}, // Retro Grand Prix
    {0, 0, 46, 172, 22, 130, 92, 100},     // the cup's name
    CUP_COURSE(0), CUP_COURSE(1), CUP_COURSE(2), CUP_COURSE(3),
    {0, 0, 76, 256, 80, 0, 116, 86, 3}, // without the pictures: the list and its picture
    {1, 0, 156, 56, 36, 2, 205, 100, 4}, // back
    {1, 0, 0, 256, 192, 101, 40, 90, 1}, // a question (OK / back): the touch screen whole
};
// Time trials (its top menu) and the missions' levels: the title, the buttons under it in the middle.
static const MenuPiece MENU_TT_TOP[] = {MENU_HEADER, {1, 56, 16, 200, 140, 116, 52, 100}, MENU_BACK};
static const MenuPiece MENU_LEVELS[] = {MENU_HEADER, {1, 0, 16, 256, 136, 88, 56, 100}, MENU_BACK};
// VS and Battle rules: the players down the left, the title over the settings on the right.
static const MenuPiece MENU_RULES[] = {
    {0, 96, 0, 160, 24, 171, 4, 100, 0, 1}, {0, 0, 0, 90, 190, 8, 34, 100}, {1, 0, 0, 256, 192, 116, 32, 107}};
// Battle game: the games' descriptions on the left, their buttons on the right.
static const MenuPiece MENU_GAME[] = {
    MENU_HEADER, {0, 0, 44, 256, 134, 2, 54, 80}, {1, 24, 26, 232, 110, 218, 58, 90}, MENU_BACK};
// Missions: the mission's box on the left, the missions and OK/back on the right.
static const MenuPiece MENU_MISSION[] = {
    MENU_HEADER, {0, 0, 28, 256, 146, 2, 50, 85}, {1, 0, 0, 256, 192, 226, 44, 80}};
#define MENU_LAYOUT(l) l, (int) (sizeof(l) / sizeof(l[0]))
static const MenuPiece *s_menu_layout; // NULL: both screens whole
static int s_menu_pieces;
static bool s_menu_bg_top;             // the background is the top screen's (else the touch screen's)
static bool s_menu_dialog, s_menu_thumbs;
static bool s_top_whole; // the top screen is a picture of its own (not the menus' pattern): its parts are not shown // a question is open; the course pictures are there
// The touch screen's parts as last drawn (surface pixels), to map touches back.
typedef struct TouchPart { float x, y, w, h; int16_t sx, sy, sw, sh; } TouchPart;
static TouchPart s_touch_parts[8];
static volatile int s_touch_part_count;
static bool s_drew_parts;                // this frame drew them
static volatile bool s_touch_parts_live; // the last frame drew them (else the touch screen is s_one_touch, whole)

static void set_menu_layout(const MenuPiece *l, int n) {
    s_menu_layout = l;
    s_menu_pieces = n;
}
static void menu_layout_for(const FrameSnapshot *f) {
    s_menu_layout = NULL;
    s_menu_pieces = 0;
    if (f->scene == 9) {
        set_menu_layout(MENU_LAYOUT(MENU_BOOT));
        return;
    }
    if (f->scene == 0) {
        set_menu_layout(MENU_LAYOUT(MENU_TITLE));
        return;
    }
    if (f->scene != 1) return;
    switch (f->menu_screen) {
    case 0: case 1: case 2: case 3: set_menu_layout(MENU_LAYOUT(MENU_MODE)); break;
    case 4: set_menu_layout(MENU_LAYOUT(MENU_CLASS)); break;
    case 5: case 21: set_menu_layout(MENU_LAYOUT(MENU_CHARACTER)); break;
    case 8: case 15: set_menu_layout(MENU_LAYOUT(MENU_CHARACTER_VS)); break;
    case 6: case 22: set_menu_layout(MENU_LAYOUT(MENU_KART)); break;
    case 9: set_menu_layout(MENU_LAYOUT(MENU_KART_VS)); break;
    case 7: case 11: case 23: set_menu_layout(MENU_LAYOUT(MENU_CUP)); break;
    case 10: case 16: set_menu_layout(MENU_LAYOUT(MENU_RULES)); break;
    case 14: set_menu_layout(MENU_LAYOUT(MENU_GAME)); break;
    case 18: set_menu_layout(MENU_LAYOUT(MENU_LEVELS)); break;
    case 19: set_menu_layout(MENU_LAYOUT(MENU_MISSION)); break;
    case 20: set_menu_layout(MENU_LAYOUT(MENU_TT_TOP)); break;
    default: break;
    }
}

static void touch_parts_one(const float *r) {
    s_touch_parts[0] = (TouchPart) {r[0], r[1], r[2], r[3], 0, 0, 256, 192};
    s_touch_part_count = r[2] > 0 ? 1 : 0;
}

// Where a touch on the display falls on the touch screen: false outside its parts. `part`: -1 any part (the part found
// is stored there), else that part, the point kept inside it (a finger that slides out).
bool present_one_touch_at(float x, float y, int *part, int *out_x, int *out_y) {
    if (!s_touch_parts_live) touch_parts_one(s_one_touch);
    int n = s_touch_part_count;
    int i = *part;
    if (i < 0 || i >= n) {
        for (i = n - 1; i >= 0; i--) {
            const TouchPart *t = &s_touch_parts[i];
            if (x >= t->x && x < t->x + t->w && y >= t->y && y < t->y + t->h) break;
        }
        if (i < 0) return false;
        *part = i;
    }
    const TouchPart *t = &s_touch_parts[i];
    if (t->w <= 0 || t->h <= 0) return false;
    float u = (x - t->x) / t->w, v = (y - t->y) / t->h;
    u = u < 0 ? 0 : u > 0.999f ? 0.999f : u;
    v = v < 0 ? 0 : v > 0.999f ? 0.999f : v;
    *out_x = t->sx + (int) (u * t->sw);
    *out_y = t->sy + (int) (v * t->sh);
    return true;
}

void present_one_touch_rect(float *out) { memcpy(out, s_one_touch, sizeof(s_one_touch)); }

// Menus as one screen: the touch screen's back layer becomes the display's background; the pixels of each screen that
// show only their own background are left out, so both screens' contents stand on that one background. The top
// screen's background is left out only when it looks like the touch screen's (the menus' pattern), not when it is a
// picture of its own (the title screen).
static uint64_t average_rgb(const uint32_t *p) {
    uint64_t r = 0, g = 0, b = 0;
    for (int i = 0; i < 256 * 192; i += 7) {
        r += p[i] & 0xff;
        g += (p[i] >> 8) & 0xff;
        b += (p[i] >> 16) & 0xff;
    }
    uint64_t n = (256 * 192 + 6) / 7;
    return (r / n) | (g / n) << 8 | (b / n) << 16;
}
static bool similar_rgb(uint64_t a, uint64_t b) {
    int d = 0;
    for (int i = 0; i < 3; i++) {
        int x = (int) ((a >> (i * 8)) & 0xff) - (int) ((b >> (i * 8)) & 0xff);
        d += x < 0 ? -x : x;
    }
    return d < 60;
}
static void key_out(uint32_t *full, const uint32_t *bg) {
    for (int i = 0; i < 256 * 192; i++) {
        full[i] = ((full[i] ^ bg[i]) & 0xffffff) == 0 ? 0 : full[i] | 0xff000000u;
    }
}
// The place of a character still to unlock: a light box with a "?" (the game shows none there, decomp
// select_character.c), centred at (cx, cy) on the touch screen.
static void paint_locked_w(uint32_t *px, int width, int height, int cx, int cy) {
    static const char *glyph[16] = {
        "..XXXXXXXX..", ".XXXXXXXXXX.", "XXX......XXX", "XXX......XXX", ".........XXX", "........XXX.",
        "......XXXX..", ".....XXXX...", ".....XXX....", ".....XXX....", ".....XXX....", "............",
        ".....XXX....", ".....XXX....", ".....XXX....", "............"};
#define RGB(r, g, b) (0xff000000u | (uint32_t) (b) << 16 | (uint32_t) (g) << 8 | (uint32_t) (r))
    int x0 = cx - 13, y0 = cy - 13;
    for (int y = 0; y < 26; y++) {
        for (int x = 0; x < 26; x++) {
            int X = x0 + x, Y = y0 + y;
            if (X < 0 || X >= width || Y < 0 || Y >= height) continue;
            bool corner = (x == 0 || x == 25) && (y == 0 || y == 25);
            if (corner) continue;
            bool edge = x == 0 || x == 25 || y == 0 || y == 25;
            int shade = 248 - y * 2;
            px[Y * width + X] = edge ? RGB(32, 48, 112) : RGB(shade, shade, 255 - y);
        }
    }
    for (int y = -1; y <= 16; y++) {
        for (int x = -1; x <= 12; x++) {
            bool on = y >= 0 && y < 16 && x >= 0 && x < 12 && glyph[y][x] == 'X';
            bool near = false;
            for (int dy = -1; dy <= 1 && !on && !near; dy++) {
                for (int dx = -1; dx <= 1; dx++) {
                    int gy = y + dy, gx = x + dx;
                    if (gy >= 0 && gy < 16 && gx >= 0 && gx < 12 && glyph[gy][gx] == 'X') near = true;
                }
            }
            int X = cx - 6 + x, Y = cy - 8 + y;
            if (X < 0 || X >= width || Y < 0 || Y >= height) continue;
            if (on) px[Y * width + X] = RGB(72, 168, 248);
            else if (near) px[Y * width + X] = RGB(24, 40, 120);
        }
    }
#undef RGB
}

static void paint_locked(uint32_t *px, int cx, int cy) { paint_locked_w(px, 256, 192, cx, cy); }

// Menus as one screen: their parts show while what they hold stands still. While it moves (sliding in or out, scaling)
// or when the layout changes, the parts fade out, and fade in once it stands still: the game's own slides would be cut
// at the screens' edges, which are in the middle of the display here.
static float s_menu_opacity = 1.0f;
static float s_part_opacity = 1.0f; // what the menu's parts are drawn with
static void content_box_w(const uint32_t *px, int width, int *box) {
    int x0 = width, y0 = 192, x1 = -1, y1 = -1;
    for (int y = 0; y < 192; y += 2) {
        for (int x = 0; x < width; x += 2) {
            if (!(px[y * width + x] >> 24)) continue;
            if (x < x0) x0 = x;
            if (x > x1) x1 = x;
            if (y < y0) y0 = y;
            if (y > y1) y1 = y;
        }
    }
    box[0] = x0, box[1] = y0, box[2] = x1, box[3] = y1;
}
static void content_box(const uint32_t *px, int *box) { content_box_w(px, 256, box); }
static void menu_motion(const int *touch_box, const int *top_box) {
    static int last[8], still, moving, hidden;
    static bool hiding, moved_before;
    static const MenuPiece *last_layout;
    int now[8];
    memcpy(now, touch_box, 4 * sizeof(int));
    memcpy(now + 4, top_box, 4 * sizeof(int));
    bool switched = s_menu_layout != last_layout;
    bool moved = false;
    for (int i = 0; i < 8; i++) moved |= now[i] - last[i] > 3 || last[i] - now[i] > 3;
    memcpy(last, now, sizeof(last));
    last_layout = s_menu_layout;
    // The menus animate at 30 frames a second: a move shows every other frame.
    bool active = moved || moved_before;
    moved_before = moved;
    still = active ? 0 : still + 1;
    moving = active ? moving + 1 : 0;
    // Hidden on a new layout, or once something slides (moves two frames running: a cursor's single step or a
    // blink does not); shown again once all stands still a while, or after a long animation of its own. No flicker:
    // once hiding, it stays hidden until then.
    if (!hiding && (switched || moving >= 4)) {
        hiding = true;
        hidden = 0;
    }
    if (hiding && (still >= 8 || ++hidden > 90)) hiding = false;
    s_menu_opacity += hiding ? -0.34f : 0.125f;
    s_menu_opacity = s_menu_opacity < 0 ? 0 : s_menu_opacity > 1 ? 1 : s_menu_opacity;
}

// Menus on one canvas (decomp Main/Graphics/port_canvas.c): each screen drawn whole, as wide as the canvas, its
// sprites and layers where the menu puts them; the top screen's background stretched behind both.
static bool s_canvas_on;      // this frame is drawn on a canvas (gpu2d_set_canvas)
static bool s_canvas_drawn;   // the textures hold a canvas
static int s_canvas_w, s_canvas_h;
static float s_canvas_off3[2]; // the 3D layer's move (its width, height)
typedef struct CanvasZone { int x0, y0, x1, y1, dx, dy; } CanvasZone; // touch screen DS pixels, its move on the canvas
static CanvasZone s_canvas_zones[8];
static int s_canvas_zone_count;
static const uint8_t OBJ_W[3][4] = {{8, 16, 32, 64}, {16, 32, 32, 64}, {8, 8, 16, 32}};
static const uint8_t OBJ_H[3][4] = {{8, 16, 32, 64}, {8, 8, 16, 32}, {16, 32, 32, 64}};
// Where touches go: the touch screen's sprites grouped by how far they move, each group's box; then its layers'.
static void canvas_zones(const FrameSnapshot *f, bool touch_a) {
    int e = touch_a ? 0 : 1, n = 0;
    const uint16_t *oam = (const uint16_t *) (f->oam + (touch_a ? 0 : 0x400));
    for (int i = 0; i < 128; i++) {
        const uint16_t *a = oam + i * 4;
        bool affine = a[0] & 0x100;
        if (!affine && (a[0] & 0x200)) continue;
        int shape = (a[0] >> 14) & 3, size = (a[1] >> 14) & 3;
        if (shape == 3) continue;
        int w = OBJ_W[shape][size], h = OBJ_H[shape][size];
        if (affine && (a[0] & 0x200)) w *= 2, h *= 2;
        int x = a[1] & 0x1ff, y = a[0] & 0xff;
        if (x >= 256) x -= 512;
        if (y >= 192) y -= 256;
        if (x >= 256 || y >= 192 || x + w <= 0 || y + h <= 0) continue; // not on the DS screen: not to touch
        if (x < 0) w += x, x = 0;
        if (y < 0) h += y, y = 0;
        if (x + w > 256) w = 256 - x;
        if (y + h > 192) h = 192 - y;
        int dx = f->canvas_oam[e][i][0], dy = f->canvas_oam[e][i][1];
        int k = 0;
        while (k < n && (s_canvas_zones[k].dx != dx || s_canvas_zones[k].dy != dy)) k++;
        if (k == n) {
            if (n == 6) continue;
            s_canvas_zones[n++] = (CanvasZone) {x, y, x + w, y + h, dx, dy};
            continue;
        }
        CanvasZone *z = &s_canvas_zones[k];
        if (x < z->x0) z->x0 = x;
        if (y < z->y0) z->y0 = y;
        if (x + w > z->x1) z->x1 = x + w;
        if (y + h > z->y1) z->y1 = y + h;
    }
    // A layer moved (the back button's bar): the whole screen, found after the sprites.
    for (int bg = 0; bg < 4 && n < 8; bg++) {
        const int16_t *c = f->canvas_bg[e][bg];
        if (!c[0] || (!c[1] && !c[2])) continue;
        CanvasZone z = {0, 0, 256, 192, c[1], c[2]};
        memmove(s_canvas_zones + 1, s_canvas_zones, (size_t) n * sizeof(CanvasZone));
        s_canvas_zones[0] = z;
        n++;
    }
    s_canvas_zone_count = n;
}

static void one_update_canvas(const FrameSnapshot *f, bool a_top, bool has_3d) {
    static uint32_t full[GPU2D_MAX_W * GPU2D_MAX_H], bg[GPU2D_MAX_W * GPU2D_MAX_H], below[GPU2D_MAX_W * GPU2D_MAX_H];
    int W = f->canvas_w, m = (W - 256) / 2;
    s_canvas_w = W;
    s_canvas_h = f->canvas_h;
    bool touch_a = !a_top;
    s_upload_h = f->canvas_h;
    // The touch screen: all but what it hides (its background), nothing elsewhere.
    gpu2d_render_part(f, touch_a, GPU2D_KEEP_ALL & ~GPU2D_KEEP_BD, full, NULL, m);
    canvas_zones(f, touch_a);
    // The characters still to unlock: a "?" where the grid is on the canvas.
    for (int i = 0; i < f->locked_count && i < 4; i++) {
        int cx = f->locked_xy[i][0], cy = f->locked_xy[i][1], dx = 0, dy = 0;
        for (int z = s_canvas_zone_count - 1; z >= 0; z--) {
            const CanvasZone *c = &s_canvas_zones[z];
            if (cx >= c->x0 && cx < c->x1 && cy >= c->y0 && cy < c->y1) {
                dx = c->dx, dy = c->dy;
                break;
            }
        }
        paint_locked_w(full, W, f->canvas_h, cx + m + dx, cy + dy);
    }
    upload(s_one_tex[ONE_TOUCH], full, W);
    int touch_box[4], top_box[4] = {0, 0, 0, 0};
    content_box_w(full, W, touch_box);
    // The top screen: its background layer across the canvas (the display's background), the rest over it.
    int bp = gpu2d_back_layer_2d(f, a_top);
    const int16_t *c3 = f->canvas_bg[0][0];
    s_canvas_off3[0] = a_top && has_3d && c3[0] ? c3[1] / 256.0f : 0;
    s_canvas_off3[1] = a_top && has_3d && c3[0] ? c3[2] / 192.0f : 0;
    if (a_top && has_3d) {
        if (bp >= 0) gpu2d_render_part(f, true, GPU2D_KEEP_BG(bp) | GPU2D_KEEP_BD, bg, below, m);
        else gpu2d_render_part(f, true, GPU2D_KEEP_BD, bg, below, m);
        for (int i = 0; i < W * s_canvas_h; i++) bg[i] = (bg[i] >> 24) == 0xff ? bg[i] : below[i] | 0xff000000u;
        upload(s_one_tex[ONE_TOPBG], bg, W);
        uint16_t mb = (uint16_t) (f->io[0x6c] | f->io[0x6d] << 8);
        int mode = mb >> 14, k = mb & 31;
        if (k > 16) k = 16;
        if (mode == 1 || mode == 2) {
            for (int i = 0; i < W * s_canvas_h; i++) {
                uint32_t c = bg[i], o = 0xff000000u;
                for (int sh = 0; sh < 24; sh += 8) {
                    int v = (int) ((c >> sh) & 0xff);
                    v = mode == 1 ? v + (255 - v) * k / 16 : v - v * k / 16;
                    o |= (uint32_t) v << sh;
                }
                bg[i] = o;
            }
        }
        upload(s_one_tex[ONE_BG], bg, W);
        s_one_top_kind = 2;
    } else {
        gpu2d_render_part(f, a_top, bp >= 0 ? GPU2D_KEEP_BG(bp) | GPU2D_KEEP_BD : GPU2D_KEEP_BD, bg, NULL, m);
        for (int i = 0; i < W * s_canvas_h; i++) bg[i] |= 0xff000000u;
        upload(s_one_tex[ONE_BG], bg, W);
        gpu2d_render_part(f, a_top, GPU2D_KEEP_ALL & ~GPU2D_KEEP_BD & ~(bp >= 0 ? GPU2D_KEEP_BG(bp) : 0), full, NULL, m);
        upload(s_one_tex[ONE_TOP], full, W);
        content_box_w(full, W, top_box);
        s_one_top_kind = 1;
    }
    s_upload_h = 192;
    s_menu_bg_top = true;
    s_top_whole = false;
    menu_motion(touch_box, top_box);
    s_one_unified = true;
    s_canvas_drawn = true;
}

static void one_update_menus(const FrameSnapshot *f) {
    static uint32_t full[256 * 192], bg[256 * 192], below[256 * 192];
    s_one_unified = false;
    s_canvas_drawn = false;
    if (s_menu_mode != 2 || s_alt) return; // 2: one screen made of both (0: the two screens side by side)
    menu_layout_for(f);
    s_menu_dialog = f->menu_dialog;
    s_menu_thumbs = f->cup_thumb_count == 4;
    static uint32_t thumbs_seq;
    if (s_menu_thumbs && f->cup_thumb_seq != thumbs_seq) {
        thumbs_seq = f->cup_thumb_seq;
        static uint32_t px[320 * 192];
        for (int k = 0; k < 4; k++) {
            for (int y = 0; y < PORT_CUP_THUMB_H; y++) {
                for (int x = 0; x < PORT_CUP_THUMB_W; x++) {
                    uint16_t c = f->cup_thumbs[k][y * PORT_CUP_THUMB_W + x];
                    uint32_t r = (c & 31) * 255 / 31, g = ((c >> 5) & 31) * 255 / 31, b = ((c >> 10) & 31) * 255 / 31;
                    px[y * 320 + k * 80 + x] = (c & 0x8000) ? 0xff000000u | b << 16 | g << 8 | r : 0;
                }
            }
        }
        upload(s_one_tex[ONE_THUMBS], px, 320);
    }
    bool a_top = gpu2d_engine_a_on_top(f);
    uint32_t dispcnt_a = (uint32_t) f->io[0] | f->io[1] << 8 | f->io[2] << 16 | (uint32_t) f->io[3] << 24;
    bool has_3d = (dispcnt_a & 8) && ((dispcnt_a >> 16) & 3) == 1;
    bool touch_a = !a_top;
    if (touch_a && has_3d) return; // 3D on the touch screen: as two screens
    s_canvas_drawn = false;
    if (s_canvas_on) {
        one_update_canvas(f, a_top, has_3d);
        return;
    }
    int bt = gpu2d_back_layer_2d(f, touch_a);
    if (bt < 0) return;
    gpu2d_render_part(f, touch_a, GPU2D_KEEP_BG(bt) | GPU2D_KEEP_BD, bg, NULL, 0);
    for (int i = 0; i < 256 * 192; i++) bg[i] = s_menu_layout == MENU_BOOT ? 0xff000000u : bg[i] | 0xff000000u; // the boot: black
    uint64_t touch_avg = average_rgb(bg);
    upload(s_one_tex[ONE_BG], bg, 256);
    s_menu_bg_top = false;
    gpu2d_render_part(f, touch_a, GPU2D_KEEP_ALL, full, NULL, 0);
    for (int i = 0; i < f->locked_count && i < 4 && s_menu_layout; i++) paint_locked(full, f->locked_xy[i][0], f->locked_xy[i][1]);
    if (s_menu_layout == MENU_BOOT) {
        for (int i = 0; i < 256 * 192; i++) full[i] |= 0xff000000u; // the notice is its background
    } else {
        key_out(full, bg);
    }
    upload(s_one_tex[ONE_TOUCH], full, 256);
    int touch_box[4], top_box[4] = {0, 0, 0, 0};
    content_box(full, touch_box);

    // The top screen.
    bool top_a = a_top;
    int bp = gpu2d_back_layer_2d(f, top_a);
    s_one_top_kind = 0;
    s_top_whole = false;
    if (top_a && has_3d) {
        if (bp >= 0) {
            // Its background as the compositing shader sees it (no master brightness: the shader applies it).
            gpu2d_render_part(f, true, GPU2D_KEEP_BG(bp) | GPU2D_KEEP_BD, bg, below, 0);
            for (int i = 0; i < 256 * 192; i++) bg[i] = (bg[i] >> 24) == 0xff ? bg[i] : below[i] | 0xff000000u;
            // The 3D (models) is there: the background is left out.
            upload(s_one_tex[ONE_TOPBG], bg, 256);
            s_one_top_kind = 2;
            if (s_menu_layout) {
                // The display's background, with the master brightness (fades) the shader gives the rest.
                uint16_t mb = (uint16_t) (f->io[0x6c] | f->io[0x6d] << 8);
                int mode = mb >> 14, k = mb & 31;
                if (k > 16) k = 16;
                if (mode == 1 || mode == 2) {
                    for (int i = 0; i < 256 * 192; i++) {
                        uint32_t c = bg[i], o = 0xff000000u;
                        for (int sh = 0; sh < 24; sh += 8) {
                            int v = (int) ((c >> sh) & 0xff);
                            v = mode == 1 ? v + (255 - v) * k / 16 : v - v * k / 16;
                            o |= (uint32_t) v << sh;
                        }
                        bg[i] = o;
                    }
                }
                upload(s_one_tex[ONE_BG], bg, 256);
                s_menu_bg_top = true;
            }
        }
    } else {
        gpu2d_render_part(f, top_a, GPU2D_KEEP_ALL, full, NULL, 0);
        if (bp >= 0) {
            gpu2d_render_part(f, top_a, GPU2D_KEEP_BG(bp) | GPU2D_KEEP_BD, bg, NULL, 0);
            static uint32_t keyed[256 * 192];
            memcpy(keyed, full, sizeof(keyed));
            key_out(keyed, bg);
            // Something over the background (a title, a list): the background is left out. A picture alone (the
            // title screen's) stays whole, unless it looks like the menus' pattern.
            int shown = 0;
            for (int i = 0; i < 256 * 192; i += 3) shown += keyed[i] != 0;
            // The title screen's picture and the Nintendo logo stay whole, in their boxes.
            bool picture = s_menu_layout == MENU_TITLE || s_menu_layout == MENU_BOOT; // the logo is a background
            if (!picture && (shown > 256 * 192 / 3 / 100 || similar_rgb(average_rgb(bg), touch_avg))) {
                memcpy(full, keyed, sizeof(keyed));
                s_one_top_kind = 1;
                if (s_menu_layout) {
                    for (int i = 0; i < 256 * 192; i++) bg[i] |= 0xff000000u;
                    upload(s_one_tex[ONE_BG], bg, 256);
                    s_menu_bg_top = true;
                }
            }
        }
        s_top_whole = s_one_top_kind == 0;
        if (s_one_top_kind == 0) {
            for (int i = 0; i < 256 * 192; i++) full[i] |= 0xff000000u;
            s_one_top_kind = 1; // opaque, the same way
        }
        if (!s_top_whole) content_box(full, top_box);
        upload(s_one_tex[ONE_TOP], full, 256);
    }
    menu_motion(touch_box, top_box);
    s_one_unified = true;
}

static bool s_race_driven; // RG Rotate fork: this race has been driven (cleared by its intro and by the menus)
static void one_update(const FrameSnapshot *f, bool race, int canvas_w) {
    if (!race || s_alt) s_race_driven = false;
    else if (f->driving) s_race_driven = true;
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
            // RG Rotate fork: also in the countdown (Y pressed there), which is not driving yet: any time before the
            // race's first driven frame; after it, not driving is the results.
            s_one_course = !f->pause && (f->driving || (!s_race_driven && (s_square || s_shown.tall_rows)));
            // RG Rotate fork: a square display shows the course's map and the time in two places (draw_square_map),
            // unless they have the band below the race.
            s_one_split = s_one_course && (s_shown.tall_rows || (s_square && s_race_layout != 1));
            if (s_one_split) {
                gpu2d_render_part(f, eng, keep | GPU2D_KEEP_OBJ_ICONS, buf, NULL, 0);
                upload(s_one_tex[ONE_HUD], buf, 256);
                gpu2d_render_part(f, eng, GPU2D_KEEP_OBJ | GPU2D_KEEP_OBJ_TEXT, buf, NULL, 0);
                upload(s_one_tex[ONE_TEXT], buf, 256);
                return;
            }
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
        // RG Rotate fork: a square display: the icons on the map apart from the text (draw_square_map).
        s_one_split = s_shown.tall_rows || (s_square && s_race_layout != 1);
        gpu2d_render_part(f, eng, GPU2D_KEEP_OBJ | (s_one_split ? GPU2D_KEEP_OBJ_ICONS : 0), buf, NULL, 0);
        upload(s_one_tex[ONE_HUD], buf, 256);
        if (s_one_split) {
            gpu2d_render_part(f, eng, GPU2D_KEEP_OBJ | GPU2D_KEEP_OBJ_TEXT, buf, NULL, 0);
            upload(s_one_tex[ONE_TEXT], buf, 256);
        }
        return;
    }
    // Menus: one screen made of both (present_draw).
    one_update_menus(f);
}

void present_set_wide(float aspect) { s_wide = aspect > 4.0f / 3.0f ? aspect / (4.0f / 3.0f) : 1.0f; }
bool present_is_race(void) { return s_shown.race; }
static bool s_driving, s_net, s_race_paused;
static bool s_map_hidden; // RG Rotate fork: FrameSnapshot.map_hidden (Y)
// The port's settings and the Options menu's requests, from the newest snapshot (jni.c hands them to the app).
static uint8_t s_settings[PORT_SETTINGS];
static uint32_t s_settings_seq, s_action_seq, s_action, s_race_time, s_race_speed;
static void note_settings(const FrameSnapshot *f) {
    s_map_hidden = f->map_hidden;
    // RG Rotate fork: a change of RACE LAYOUT in the game's own Settings applies at once (as the app's does).
    static int last_layout = -1;
    if (f->settings[29] != last_layout) {
        if (last_layout >= 0) s_race_layout = f->settings[29];
        last_layout = f->settings[29];
    }
    memcpy(s_settings, f->settings, sizeof(s_settings));
    s_settings_seq = f->settings_seq;
    gl3d_set_post_level(s_settings[32]); // Graphics quality (gl/post.c)
    s_action = f->action;
    s_action_seq = f->action_seq;
    s_race_time = f->race_time_ms;
    s_race_speed = f->race_speed;
}
// The race clock (ms + 1, 0 none) in the low 32 bits and the player's speed above.
uint64_t present_race_info(void) { return (uint64_t) s_race_speed << 32 | s_race_time; }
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
    glUniform1i(glGetUniformLocation(s_prog_compose, "bgonly"), 3);
    s_u_bright_mode = glGetUniformLocation(s_prog_compose, "bright_mode");
    s_u_bright = glGetUniformLocation(s_prog_compose, "bright");
    s_u_k2 = glGetUniformLocation(s_prog_compose, "k2");
    s_u_k3 = glGetUniformLocation(s_prog_compose, "k3");
    s_u_backdrop = glGetUniformLocation(s_prog_compose, "backdrop");
    s_u_keyed = glGetUniformLocation(s_prog_compose, "keyed");
    s_u_fg = glGetUniformLocation(s_prog_compose, "fg");
    s_u_layers = glGetUniformLocation(s_prog_compose, "layers");
    s_u_off3 = glGetUniformLocation(s_prog_compose, "off3");
    s_u_s3y = glGetUniformLocation(s_prog_compose, "s3y");
    glUseProgram(s_prog_compose);
    glUniform1f(s_u_s3y, 1.0f);
    glUseProgram(s_prog_compose);
    glUniform1f(s_u_fg, 1.0f);
    s_u_alpha_mode = glGetUniformLocation(s_prog_plain, "alpha_mode");
    s_u_circle = glGetUniformLocation(s_prog_plain, "circle");
    s_u_opacity = glGetUniformLocation(s_prog_plain, "opacity");
    s_u_fade = glGetUniformLocation(s_prog_plain, "fade");
    for (int i = 0; i < ONE_TEXTURES; i++) s_one_tex[i] = make_texture();
    glBindTexture(GL_TEXTURE_2D, s_one_tex[ONE_BG]); // repeated across the display (both screens whole)
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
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
    static uint32_t buf_a[GPU2D_MAX_W * GPU2D_MAX_H], buf_b[GPU2D_MAX_W * GPU2D_MAX_H], buf_below[GPU2D_MAX_W * GPU2D_MAX_H],
        layer3d[256 * 192];
    s_shown.a_on_top = gpu2d_engine_a_on_top(f);
    // Widescreen: the top screen's 2D is drawn as wide as the display (DS columns added on both sides).
    int top_w = (int) (192 * 4.0f / 3.0f * s_wide + 0.5f) & ~1;
    if (top_w < 256) top_w = 256;
    if (top_w > GPU2D_MAX_W) top_w = GPU2D_MAX_W;
    if (s_one && f->scene != 2) top_w = 256; // one screen, menus: the two screens side by side, as they are
    // One-screen menus on a canvas: the top screen as wide as the canvas, its sprites and layers moved.
    s_canvas_on = s_one && f->scene != 2 && f->canvas_h >= 192 && f->canvas_w >= 256 && f->canvas_w <= GPU2D_MAX_W &&
                  s_menu_mode == 2;
    gpu2d_set_canvas(s_canvas_on);
    if (s_canvas_on) top_w = f->canvas_w;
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
        // RG Rotate fork: a square display (race layout 2): these views too are 1:1 (RefreshCameraProjection).
        h->tall_rows = s_one && f->scene == 2 && f->settings[29] == 2 ? RACE_FILL_ROWS : 0;
        gpu2d_set_tall(h->tall_rows);
        gpu2d_render_split(f, buf_a, buf_below, buf_b, margin_a, s_shown.a_on_top ? 0 : margin);
        gpu2d_set_tall(0);
        h->width = wa;
        s_upload_h = 192 + 2 * h->tall_rows;
        upload(h->above, buf_a, wa);
        upload(h->below, buf_below, wa);
        s_upload_h = 192;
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
        s_shown.tall_rows = 0;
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
        s_shown.tall_rows = 0;
        if (!capture) gpu2d_render(f, NULL, buf_a, buf_b, margin); // buf_a: top screen, buf_b: bottom
        s_upload_h = s_canvas_on ? f->canvas_h : 192;
        upload(s_tex_plain[0], buf_a, top_w);
        s_upload_h = 192;
        upload(s_tex_plain[1], buf_b, 256);
    } else {
        s_shown.software = false;
        // One screen in a race: engine B (the touch screen) is not shown as a screen, one_update draws what it needs
        // of it.
        bool skip_b = s_one && f->scene == 2;
        // RG Rotate fork: races filling a square display (race layout 2): the top screen's picture 256 rows tall,
        // as the game's 1:1 view (decomp kart_model_menu.c RefreshCameraProjection), its HUD at the square's edges.
        // The game's own setting decides, as it does for its camera (the app's settings reach it at the start).
        int tall = s_one && f->scene == 2 && s_shown.a_on_top && f->settings[29] == 2 ? RACE_FILL_ROWS : 0;
        gpu2d_set_tall(tall);
        gpu2d_render_split(f, buf_a, buf_below, skip_b ? NULL : buf_b, s_shown.a_on_top ? margin : 0,
                           s_shown.a_on_top ? 0 : margin);
        gpu2d_set_tall(0);
        s_shown.tall_rows = tall;
        s_upload_h = s_canvas_on && s_shown.a_on_top ? f->canvas_h : 192;
        if (tall) s_upload_h = 192 + 2 * tall;
        upload(s_tex_above, buf_a, width_a);
        upload(s_tex_below, buf_below, width_a);
        s_upload_h = 192;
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
        float tall = (192.0f + 2 * hd->tall_rows) / 192.0f;
        GLuint tex3d = gl3d_render(cur, prev, prev ? ts : 1.0f, s_shown.snap, s_shown.scale, wide, tall);
        gl3d_use_target(0);
        glBindFramebuffer(GL_FRAMEBUFFER, s_target);
        glViewport(0, 0, w, h);
        float wq = (float) hd->width;
        fit(&layout[screen * 4], wq / (192.0f * tall), r);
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
    glUniform3f(s_u_fade, -1.0f, 2.0f, 1.0f); // no fading
}


// One screen, races: over the top screen (drawn already), the touch screen's map round in the lower right corner and
// its sprites over it.
// The options (issue #23): the map's size in percent of the usual one (0: hidden; the results after the goal are
// still shown) and its corner (0 lower right, 1 lower left, 2 upper right, 3 upper left).
// Menus (issue #13): the two screens side by side (0) or the touch screen alone, whole, in the middle (1).

void present_set_hud(int size_percent, int corner, int menu_mode) {
    s_hud_size = size_percent < 0 ? 0 : size_percent > 200 ? 200 : size_percent;
    s_hud_corner = corner & 3;
    s_menu_mode = menu_mode;
}

// RG Rotate fork: races on one screen. 0: the race view fills the display, the map over it in a corner (upstream).
// 1: stacked, for displays narrower than the race view (square ones): the race view at the top, as wide as the
// display, and the touch screen's picture (the map, the ranking, the time) whole in the band left below it, so
// nothing covers the race. On a 720 x 720 display: the race 720 x 540, the map 240 x 180 in the 720 x 180 band.
void present_set_race_layout(int layout) { s_race_layout = layout; }

// The race view's rectangle in `layout` (its proportions, centred) and, stacked, the band below it. False: not
// stacked (the option is off, or the display is not narrow enough to leave a band worth using).
static bool race_rects(const int *layout, int *race, int *band) {
    float aspect = 4.0f / 3.0f * s_wide;
    fit(layout, aspect, race);
    if (s_race_layout != 1) return false;
    int rh = (int) ((float) layout[2] / aspect + 0.5f);
    int bh = layout[3] - rh;
    if (rh <= 0 || bh < layout[3] / 8) return false; // under an eighth of the display: as an overlay
    race[0] = layout[0], race[1] = layout[1], race[2] = layout[2], race[3] = rh;
    band[0] = layout[0], band[1] = layout[1] + rh, band[2] = layout[2], band[3] = bh;
    return true;
}

// RG Rotate fork: the touch screen's part over the race on a square display, clear of the road and of the player's kart: the
// time under the lap counter, at the top right, and the map in its corner, by default the upper right one, under the
// time. The round map's circle (DS x 50..206, y 26..182 of its picture) goes by the view's edge, not its picture.
// The upper left corner is under the item. With the ranking (the picture's left side) the picture stays whole.
// map false: hidden (by Y or in the Settings): the time alone.
static void draw_square_map(const int *r, float k, int w, int h, bool map) {
    float px = r[2] / 256.0f; // a DS pixel of the race view
    float gap = 3 * px, size = s_hud_size / 100.0f;
    float u = (s_one_hud_map ? 0.44f : 0.5f) * size * k; // a DS pixel of the map
    float ut = 0.54f * k;                                // and of the time, whatever the map's size
    bool left = s_hud_corner & 1, upper = s_hud_corner & 2, ranking = s_settings[15] != 0;
    const float time_x = 116, time_h = 24; // the time's part of the text: x 116..256, y 0..24
    // Its digits end at x 249 and stand at y 9..17: under the lap counter (which ends at y 25 of the view).
    float tx = r[0] + r[2] - gap - (249 - time_x) * ut, ty = r[1] + 27 * px - 8 * ut;
    float top = upper ? r[1] + (left ? 45 : 36) * px : 0; // where the map may start
    float x0 = ranking ? 0 : s_one_hud_map ? 50 : 24, x1 = s_one_hud_map ? 206 : 236, y0 = 26, y1 = 182;
    float x = left ? r[0] + gap - x0 * u : r[0] + r[2] - gap - x1 * u;
    float y = upper ? top - y0 * u : r[1] + r[3] - gap - y1 * u;
    float pw = 256 * u, ph = 192 * u, v = time_h / 192;
    glBindFramebuffer(GL_FRAMEBUFFER, s_target);
    glViewport(0, 0, w, h);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glActiveTexture(GL_TEXTURE0);
    if (map && s_one_hud_map) {
        set_plain(3, 0.92f);
        glUniform3f(s_u_circle, 128.0f, 104.0f, 78.0f);
        glBindTexture(GL_TEXTURE_2D, s_one_tex[ONE_MAP]);
        draw_quad_uv(x, y, pw, ph, w, h, 0, 1);
    }
    // The karts and the item boxes: on the round map only inside it (the DS shows them on its whole screen).
    if (map) {
        set_plain(s_one_hud_map ? 4 : 1, 1);
        if (s_one_hud_map) glUniform3f(s_u_circle, 128.0f, 104.0f, 75.0f);
        glBindTexture(GL_TEXTURE_2D, s_one_tex[ONE_HUD]);
        draw_quad_uv(x, y, pw, ph, w, h, 0, 1);
    }
    set_plain(1, 1);
    glBindTexture(GL_TEXTURE_2D, s_one_tex[ONE_TEXT]);
    if (map && ranking) draw_quad_uvv(x, y + ph * v, pw, ph * (1 - v), w, h, 0, 1, v, 1);
    draw_quad_uvv(tx, ty, (256 - time_x) * ut, time_h * ut, w, h, time_x / 256, 1, 0, v);
    glDisable(GL_BLEND);
}

// r: the race view's rectangle (RG Rotate fork: upstream passed the whole display, the same on phones, where the race
// view fills it; on a square display the panels were sized for 720 rows instead of the view's 540). band: stacked
// (present_set_race_layout), the band below the race view where the map goes whole; NULL: the map over the race.
static void draw_one_race_hud(const int *r, const int *band, int w, int h) {
    s_one_touch[2] = s_one_touch[3] = 0; // nothing to touch in races
    if (!s_one_hud) return;
    bool corner_panel = s_one_hud_map || s_one_course; // the map, round, or the whole course's map
    if (corner_panel && s_hud_size == 0 && (band || !s_one_split)) return;
    if (corner_panel && s_map_hidden && !band && !s_one_split) return; // RG Rotate fork
    if (corner_panel && band) {
        // Stacked: the touch screen whole (the map with its karts, the ranking and the time), as large as the band
        // allows in its proportions, centred in it. The map size option scales it down from there (S, M; L = M).
        int m[4];
        fit(band, 256.0f / 192.0f, m);
        float sc = s_hud_size >= 100 ? 1.0f : s_hud_size / 100.0f;
        float pw = m[2] * sc, ph = m[3] * sc, x = m[0] + (m[2] - pw) / 2, y = m[1] + (m[3] - ph) / 2;
        glBindFramebuffer(GL_FRAMEBUFFER, s_target);
        glViewport(0, 0, w, h);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_STENCIL_TEST);
        glEnable(GL_BLEND);
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        glActiveTexture(GL_TEXTURE0);
        if (s_one_hud_map) {
            set_plain(0, 1); // the map's picture is opaque (its backdrop)
            glBindTexture(GL_TEXTURE_2D, s_one_tex[ONE_MAP]);
            draw_quad_uv(x, y, pw, ph, w, h, 0, 1);
        }
        set_plain(1, 1);
        glBindTexture(GL_TEXTURE_2D, s_one_tex[ONE_HUD]);
        draw_quad_uv(x, y, pw, ph, w, h, 0, 1);
        glDisable(GL_BLEND);
        if (s_one_course) return; // nothing to touch on it
        s_one_touch[0] = x, s_one_touch[1] = y, s_one_touch[2] = pw, s_one_touch[3] = ph;
        return;
    }
    // RG Rotate fork: the DS screen's height in the view (a square race view: its width's 4:3 height).
    float k = (r[3] < r[2] * 0.75f ? r[3] : r[2] * 0.75f) / 192.0f;
    // RG Rotate fork: a square display (Fill, and the map over a 4:3 race) has its own places (draw_square_map).
    if (corner_panel && s_one_split) {
        draw_square_map(r, k, w, h, s_hud_size > 0 && !s_map_hidden);
        return;
    }
    float scale = corner_panel ? 0.62f * s_hud_size / 100.0f : 0.8f;
    float pw = 256 * scale * k, ph = 192 * scale * k;
    int corner = corner_panel ? s_hud_corner : 0;
    float x = (corner & 1) ? r[0] : r[0] + r[2] - pw, y = (corner & 2) ? r[1] : r[1] + r[3] - ph;
    if (!corner_panel) { // the pause menu, the results after the goal: in the middle, larger
        x = r[0] + (r[2] - pw) / 2;
        y = r[1] + r[3] * (s_one_pause ? 0.69f : 0.5f) - ph / 2 + s_one_hud_dy * scale * k;
        // RG Rotate fork: a square view: the results' list (its picture's rows 20 to 190) between the lap times at the
        // top right, which it hid from the third lap on, and the driver's portrait at the bottom right.
        if (s_shown.tall_rows && !s_one_pause && g_gpu2d_tall_right > 64) {
            float px = r[2] / 256.0f, top = (g_gpu2d_tall_right + 2) * px, room = 210 * px - top;
            scale = room / (170 * k);
            scale = scale > 0.8f ? 0.8f : scale < 0.6f ? 0.6f : scale;
            pw = 256 * scale * k, ph = 192 * scale * k;
            x = r[0] + (r[2] - pw) / 2;
            y = r[1] + top - 20 * scale * k;
        }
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

// Menus as one screen (one_update_menus): the background across the display, then the top screen's and the touch
// screen's parts over it: as laid out for this screen (s_menu_layout), else both screens whole at `sides`, the
// background lined up with the touch screen's own.
static void draw_top_part(float x, float y, float w, float h, float u0, float u1, float v0, float v1, int sw, int sh,
                          GLuint tex3d, int layers) {
    if (s_one_top_kind == 1) {
        if (layers == 2) return;
        set_plain(1, s_part_opacity);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, s_one_tex[ONE_TOP]);
        draw_quad_uvv(x, y, w, h, sw, sh, u0, u1, v0, v1);
        return;
    }
    if (!tex3d) return;
    // The top screen with 3D: the compositing, its background left out (2) or not (0).
    glUseProgram(s_prog_compose);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, s_tex_above);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, s_tex_below);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, tex3d);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, s_one_tex[ONE_TOPBG]);
    glUniform1f(s_u_k2, 1.0f);
    glUniform1f(s_u_k3, s_canvas_drawn ? s_canvas_w / 256.0f : 1.0f);
    glUniform2f(s_u_off3, s_canvas_drawn ? s_canvas_off3[0] : 0.0f, s_canvas_drawn ? s_canvas_off3[1] : 0.0f);
    glUniform1f(s_u_s3y, s_canvas_drawn ? s_canvas_h / 192.0f : 1.0f);
    glUniform3fv(s_u_backdrop, 1, s_shown.backdrop);
    uint32_t mode = s_shown.bright >> 14, factor = s_shown.bright & 31;
    if (factor > 16) factor = 16;
    glUniform1i(s_u_bright_mode, (mode == 1 || mode == 2) ? (int) mode : 0);
    glUniform1f(s_u_bright, factor / 16.0f);
    glUniform1i(s_u_keyed, s_one_top_kind == 2 ? 2 : 0);
    glUniform1f(s_u_fg, s_part_opacity);
    glUniform1i(s_u_layers, layers);
    glActiveTexture(GL_TEXTURE0);
    draw_quad_uvv(x, y, w, h, sw, sh, u0, u1, v0, v1);
    glUniform1f(s_u_fg, 1.0f);
    glUniform1i(s_u_layers, 0);
    glUniform1i(s_u_keyed, 0);
    glUniform1f(s_u_k3, 1.0f);
    glUniform2f(s_u_off3, 0.0f, 0.0f);
    glUniform1f(s_u_s3y, 1.0f);
}

static void draw_menus_unified(const int *layout, const int *sides, int w, int h, float t) {
    GLuint tex3d = 0;
    if (s_one_top_kind != 1 && s_shown.snap) {
        tex3d = gl3d_render(&s_frames3d[s_cur3d], s_have_prev ? &s_frames3d[s_cur3d ^ 1] : NULL, t, s_shown.snap,
                            s_shown.scale, 1.0f, 1.0f);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, s_target);
    glViewport(0, 0, w, h);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    float X = (float) layout[0], Y = (float) layout[1], W = (float) layout[2], H = (float) layout[3];
    set_plain(0, 1);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, s_one_tex[ONE_BG]);
    if (s_menu_layout || s_canvas_drawn) {
        // The background picture covers the display in its own proportions (the middle of it, nothing stretched).
        float ta = s_canvas_drawn ? (float) s_canvas_w / (float) s_canvas_h : 256.0f / 192.0f, da = W / H;
        float cu = da > ta ? 0.0f : (1.0f - da / ta) / 2, cv = da > ta ? (1.0f - ta / da) / 2 : 0.0f;
        draw_quad_uvv(X, Y, W, H, w, h, cu, 1.0f - cu, cv, 1.0f - cv);
    } else {
        float tx = (float) sides[4], ty = (float) sides[5], tw = (float) sides[6], th = (float) sides[7];
        draw_quad_uvv(X, Y, W, H, w, h, (X - tx) / tw, (X + W - tx) / tw, (Y - ty) / th, (Y + H - ty) / th);
    }
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    int parts = 0;
    if (s_canvas_drawn) {
        // The canvas fits the display; both screens across it, at the same place (their sprites moved down into the
        // canvas' height by the menu).
        float cw = (float) s_canvas_w, ch = (float) s_canvas_h;
        float k = W / cw < H / ch ? W / cw : H / ch;
        float ox = X + (W - cw * k) / 2, oy = Y + (H - ch * k) / 2; // the DS screens' top at the canvas' top
        s_part_opacity = s_menu_opacity;
        draw_top_part(ox, oy, cw * k, ch * k, 0, 1, 0, 1, w, h, tex3d, 0);
        set_plain(1, s_part_opacity);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, s_one_tex[ONE_TOUCH]);
        draw_quad_uvv(ox, oy, cw * k, ch * k, w, h, 0, 1, 0, 1);
        // Touches: each zone of the touch screen where its sprites are on the canvas.
        float m = (cw - 256) / 2;
        for (int i = 0; i < s_canvas_zone_count && parts < 8; i++) {
            const CanvasZone *z = &s_canvas_zones[i];
            s_touch_parts[parts++] = (TouchPart) {ox + (m + z->dx + z->x0) * k, oy + (z->dy + z->y0) * k,
                                                  (z->x1 - z->x0) * k, (z->y1 - z->y0) * k, z->x0, z->y0,
                                                  z->x1 - z->x0, z->y1 - z->y0};
        }
    } else if (s_menu_layout) {
        float k = W / MENU_CANVAS_W < H / MENU_CANVAS_H ? W / MENU_CANVAS_W : H / MENU_CANVAS_H;
        float ox = X + (W - MENU_CANVAS_W * k) / 2, oy = Y + (H - MENU_CANVAS_H * k) / 2;
        s_part_opacity = s_menu_layout == MENU_BOOT ? 1.0f : s_menu_opacity;
        for (int i = 0; i < s_menu_pieces; i++) {
            const MenuPiece *p = &s_menu_layout[i];
            if ((p->when == 1 && !s_menu_dialog) || (p->when == 2 && !s_menu_thumbs) || (p->when == 3 && s_menu_thumbs) ||
                (p->when == 4 && s_menu_dialog)) {
                continue;
            }
            float q = k * p->percent / 100.0f;
            float x = ox + p->dx * k, y = oy + p->dy * k, pw = p->sw * q, ph = p->sh * q;
            float tw = p->touch == 2 ? 320.0f : 256.0f;
            float u0 = p->sx / tw, u1 = (p->sx + p->sw) / tw, v0 = p->sy / 192.0f, v1 = (p->sy + p->sh) / 192.0f;
            if (p->touch == 2) {
                set_plain(1, s_part_opacity);
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, s_one_tex[ONE_THUMBS]);
                draw_quad_uvv(x, y, pw, ph, w, h, u0, u1, v0, v1);
                continue;
            }
            if (!p->touch) {
                // Between two screens (a loading picture): only the title screen shows the top screen whole.
                if (s_top_whole && s_menu_layout != MENU_TITLE && s_menu_layout != MENU_BOOT) continue;
                draw_top_part(x, y, pw, ph, u0, u1, v0, v1, w, h, tex3d, p->layers);
                continue;
            }
            set_plain(1, s_part_opacity);
            // What slides out of the screen fades out at its edges instead of being cut.
            glUniform3f(s_u_fade, p->sx == 0 ? 0.0f : -1.0f, p->sx + p->sw >= 256 ? 1.0f : 2.0f, 10.0f / 256.0f);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, s_one_tex[ONE_TOUCH]);
            draw_quad_uvv(x, y, pw, ph, w, h, u0, u1, v0, v1);
            glUniform3f(s_u_fade, -1.0f, 2.0f, 1.0f);
            if (parts < 8) s_touch_parts[parts++] = (TouchPart) {x, y, pw, ph, p->sx, p->sy, p->sw, p->sh};
        }
    } else {
        draw_top_part(sides[0], sides[1], sides[2], sides[3], 0, 1, 0, 1, w, h, tex3d, 0);
        set_plain(1, 1);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, s_one_tex[ONE_TOUCH]);
        draw_quad(sides[4], sides[5], sides[6], sides[7], w, h);
        s_touch_parts[parts++] = (TouchPart) {sides[4], sides[5], sides[6], sides[7], 0, 0, 256, 192};
    }
    s_part_opacity = 1.0f;
    s_touch_part_count = parts;
    s_drew_parts = true;
    glDisable(GL_BLEND);
}

static void present_draw_one(const int layout[8], int w, int h, float t);
void present_draw(const int layout[8], int w, int h, float t) {
    s_drew_parts = false;
    present_draw_one(layout, w, h, t);
    s_touch_parts_live = s_drew_parts;
}

static void present_draw_one(const int layout[8], int w, int h, float t) {
    s_square = abs(w - h) * 100 <= 8 * h; // RG Rotate fork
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
        if (s_one_kind == 1 && !s_alt && s_menu_mode == 3) {
            // RG Rotate fork. Menus stacked: the top screen above the touch screen, as on a DS (without its gap),
            // both whole, the same size, as large as the display allows, centred. On a square display this is the
            // largest the two screens can be shown together: 480 x 360 each on 720 x 720 (side by side: 360 x 270).
            float bw = s_shown.width_bottom > 0 ? (float) s_shown.width_bottom : 256.0f;
            float tw = s_shown.width_top > 0 ? (float) s_shown.width_top : 256.0f;
            float wmax = tw > bw ? tw : bw;
            float k = (float) layout[2] / wmax < (float) layout[3] / 384.0f ? (float) layout[2] / wmax
                                                                             : (float) layout[3] / 384.0f;
            int qw = (int) (tw * k + 0.5f), qh = (int) (192.0f * k + 0.5f), pw = (int) (bw * k + 0.5f), ph = qh;
            int y0 = layout[1] + (layout[3] - qh - ph) / 2;
            int sides[8] = {layout[0] + (layout[2] - qw) / 2, y0, qw, qh, layout[0] + (layout[2] - pw) / 2, y0 + qh,
                            pw, ph};
            s_stretch = true;
            present_draw_screens(sides, w, h, t);
            s_stretch = false;
            for (int i = 0; i < 4; i++) s_one_touch[i] = (float) sides[4 + i];
            return;
        }
        if (s_one_kind == 1 && !s_alt) {
            // Menus: the two screens side by side, whole, as large as the display allows (in their proportions,
            // the same size, touching, centred). With one screen made of both (menu mode 2): as they were, the touch
            // screen larger, for the canvas' fallback.
            float bw = s_shown.width_bottom > 0 ? (float) s_shown.width_bottom : 256.0f;
            float tw = s_shown.width_top > 0 ? (float) s_shown.width_top : 256.0f;
            int W = layout[2], H = layout[3], gap = s_menu_mode == 2 ? W / 64 : 0;
            int pw, ph, qw, qh;
            if (s_menu_mode == 2) {
                pw = (int) (bw / 192.0f * (float) H + 0.5f), ph = H;
                if (pw > W * 62 / 100) {
                    pw = W * 62 / 100;
                    ph = (int) (192.0f / bw * (float) pw + 0.5f);
                }
                qw = W - pw - gap, qh = (int) (192.0f / tw * (float) qw + 0.5f);
                if (qh > H) {
                    qh = H;
                    qw = (int) (tw / 192.0f * (float) qh + 0.5f);
                }
            } else {
                // The whole display, without black bars: both screens stretched to its height, its width shared
                // between them in their proportions.
                qw = (int) ((float) W * tw / (tw + bw) + 0.5f), qh = H;
                pw = W - qw, ph = H;
            }
            // The pair in the middle of the display.
            int x0 = layout[0] + (W - qw - gap - pw) / 2;
            int sides[8] = {x0, layout[1] + (H - qh) / 2, qw, qh, x0 + qw + gap, layout[1] + (H - ph) / 2, pw, ph};
            if (s_one_unified) {
                draw_menus_unified(layout, sides, w, h, t);
            } else {
                s_stretch = true;
                present_draw_screens(sides, w, h, t);
                s_stretch = false;
            }
            s_one_touch[0] = (float) sides[4];
            s_one_touch[1] = (float) sides[5];
            s_one_touch[2] = (float) sides[6];
            s_one_touch[3] = (float) sides[7];
            return;
        }
        // RG Rotate fork: a race filling a square display (race layout 2): the 1:1 view over the whole display, the
        // map over it in a corner, sized as for a 4:3 view as wide.
        if (s_shown.tall_rows && !s_alt) {
            int race[4];
            fit(layout, 256.0f * s_wide / (192.0f + 2 * s_shown.tall_rows), race);
            present_draw_screens(only_top, w, h, t);
            draw_one_race_hud(race, NULL, w, h);
            return;
        }
        // RG Rotate fork: the race view stacked above a band for the map (square displays), else as upstream.
        int race[4], band[4];
        bool stacked = race_rects(layout, race, band);
        if (stacked) memcpy(only_top, race, sizeof(race));
        if (s_alt && s_shown.snap) draw_alt(only_top, w, h, t);
        else present_draw_screens(only_top, w, h, t);
        draw_one_race_hud(race, stacked ? band : NULL, w, h);
        return;
    }
    if (s_alt && s_shown.snap) {
        draw_alt(layout, w, h, t);
        return;
    }
    // The classic DS layouts of the Settings (stacked, side by side, one large, one alone, an inset; the app gives
    // the rectangles, already in the screens' proportions): touches go to the touch screen's rectangle.
    for (int i = 0; i < 4; i++) s_one_touch[i] = (float) layout[4 + i];
    present_draw_screens(layout, w, h, t);
}

void present_draw_screens(const int layout[8], int w, int h, float t) {
    GLuint tex3d = 0;
    // The 3D layer is as wide as the 2D of its screen (widescreen on the top screen).
    // (Each polygon keeps the proportions of its own projection: gl3d narrows those projected for 4:3.)
    float wide = (float) (s_shown.a_on_top ? s_shown.width_top : 256) / 256.0f;
    // RG Rotate fork: and as tall as it (a race filling a square display).
    float tall = s_shown.a_on_top && s_shown.tall_rows ? (192.0f + 2 * s_shown.tall_rows) / 192.0f : 1.0f;
    if (!s_shown.software && s_shown.snap) {
        tex3d = gl3d_render(&s_frames3d[s_cur3d], s_have_prev ? &s_frames3d[s_cur3d ^ 1] : NULL, t, s_shown.snap,
                            s_shown.scale, wide, tall);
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
        fit(&layout[screen * 4], wq / (192.0f * (engine_a && !s_shown.software ? tall : 1.0f)), r);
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
