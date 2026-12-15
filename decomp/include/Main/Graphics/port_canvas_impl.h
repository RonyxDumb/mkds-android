#pragma once
#ifdef PLATFORM_PORT
// The port's one-screen menus on one canvas as wide as the display (Main/Graphics/port_canvas.h; included once, by
// layout_table_entry.c). The game process
// works out, for each OAM it loads and each background layer, how far the renderer moves it on the canvas
// (g_port_canvas_*, captured with each frame: port/platform/frame.c, drawn by gpu2d and gl/present.c).
#include "Main/Graphics/port_canvas.h"
#include "Main/Graphics/oam_lists.h"
#include "Main/Menu/menu_screen_switch.h"
#include "Main/Scene/run_scenes.h"
#include "registers.h"

extern void *gMenuScene;
extern int g_port_aspect; // the display's aspect ratio (20.12)

// Read by the port when it captures a frame: [engine A, engine B].
short g_port_canvas_oam[2][128][2];
short g_port_canvas_bg[2][4][3]; // shown, dx, dy
int g_port_canvas_h, g_port_canvas_w;

// ------------------------------------------------------------------------------------------------ the menus' places
#define TOP PORT_CANVAS_TOP
#define TOUCH PORT_CANVAS_TOUCH
#define L PORT_CANVAS_LEFT
#define M PORT_CANVAS_MIDDLE
#define R PORT_CANVAS_RIGHT
#define ALL 0, 0, 256, 192
#define SPEC(h, w, places, layers) {h, w, sizeof(places) / sizeof(places[0]), sizeof(layers) / sizeof(layers[0]), places, layers}

// Most menus: the top screen's title in the middle at the top, what the top screen shows below it on the left, the
// touch screen's buttons and panels on the right below the title, its back button in the bottom left corner; the
// touch screen's own background is left out (the top screen's fills the display). The DS screens' top is the canvas'
// top; the canvas is MENU_H DS pixels tall.
#define MENU_H 232
#define BELOW_TITLE 40
#define TOP_X 8
#define TOP_Y (BELOW_TITLE - 36)
#define TOUCH_X -8
static const PortCanvasLayer sMenuLayers[] = {
    {TOUCH, 0, 1, R, TOUCH_X, BELOW_TITLE}, {TOUCH, 1, 0, M, 0, 0}, {TOUCH, 2, 1, L | PORT_CANVAS_BOTTOM, 0, 0},
    {TOUCH, 3, 1, R, TOUCH_X, BELOW_TITLE},
    {TOP, 0, 1, L, TOP_X, TOP_Y}, {TOP, 1, 1, L, TOP_X, TOP_Y}, {TOP, 2, 1, L, TOP_X, TOP_Y},
};

static const PortCanvasPlace sMenuPlaces[] = {
    {TOP, M, 0, 0, 256, 36, 0, 0},                       // the title
    {TOUCH, L | PORT_CANVAS_BOTTOM, 0, 150, 72, 192, 0, 0}, // back
    {TOP, L, ALL, TOP_X, TOP_Y},                         // the top screen's picture, model, list
    {TOUCH, R, ALL, TOUCH_X, BELOW_TITLE},               // the buttons, grids, panels
};

static const PortCanvasSpec sMenuSpec = SPEC(MENU_H, 480, sMenuPlaces, sMenuLayers);
static const PortCanvasSpec sCupSpec = SPEC(MENU_H, 528, sMenuPlaces, sMenuLayers); // the course list beside the cups

static const PortCanvasSpec *CurrentSpec(void) {
    switch (GetCurrentSceneNumber()) {
    case 1: break;
    case 4: case 6: return &sMenuSpec; // multiplayer
    case 7: return &sMenuSpec;         // options
    case 8: return &sMenuSpec;         // records
    case 10: return &sCupSpec;         // results: the top screen's panel beside the touch screen's
    default: return NULL;
    }
    if (gMenuScene == NULL) return NULL;
    switch (GetMenuScreenNumber()) {
    case 0: case 1: case 2: case 3: // mode
    case 4:                         // class
    case 5: case 8: case 15: case 21: // character
    case 6: case 9: case 22:        // kart
    case 7: case 11: case 23:       // cup
        return &sCupSpec;
    case 10: case 16:               // VS and battle rules
    case 14:                        // battle game
    case 18: case 19:               // mission levels, missions
    case 20:                        // Time Trials
        return &sMenuSpec;
    default: return NULL;
    }
}

// ------------------------------------------------------------------------------------------------ OAM lists
// The elements of the OAM lists drawn lately: an OAM keeps its element's place while the list still holds it as it
// was made (a list's slot reused by something else no longer matches).
#define LISTS 8
typedef struct NotedList {
    const void *mList;
    u32 mOam[128][2];
    s16 mCentre[128][2];
    u8 mNoted[128];
} NotedList;
static NotedList sLists[LISTS];
static u32 sNextList;

static NotedList *FindList(const void *list, BOOL add) {
    s32 i;
    for (i = 0; i < LISTS; i++) {
        if (sLists[i].mList == list) return &sLists[i];
    }
    if (!add) return NULL;
    NotedList *n = &sLists[sNextList++ % LISTS];
    n->mList = list;
    for (i = 0; i < 128; i++) n->mNoted[i] = 0;
    return n;
}

void PortCanvasNoteOams(const void *list, u32 first, u32 count, s32 x, s32 y) {
    NotedList *n = FindList(list, TRUE);
    const u32 *oam = (const u32 *) list;
    u32 i;
    for (i = first; i < first + count && i < 128; i++) {
        n->mOam[i][0] = oam[i * 2];
        n->mOam[i][1] = oam[i * 2 + 1] & 0xffff;
        n->mCentre[i][0] = (s16) x;
        n->mCentre[i][1] = (s16) y;
        n->mNoted[i] = 1;
    }
}

static const u8 sObjW[3][4] = {{8, 16, 32, 64}, {16, 32, 32, 64}, {8, 8, 16, 32}};
static const u8 sObjH[3][4] = {{8, 16, 32, 64}, {8, 8, 16, 32}, {16, 32, 32, 64}};

static s32 sExtraY; // the canvas' height beyond the spec's, half of it: above the content

static s32 AnchorX(s32 anchor, s32 dx) {
    s32 m = (g_port_canvas_w - 256) / 2;
    anchor &= 3;
    return (anchor == PORT_CANVAS_LEFT ? -m : anchor == PORT_CANVAS_RIGHT ? m : 0) + dx;
}

static s32 AnchorY(s32 anchor, s32 dy) {
    return anchor & PORT_CANVAS_BOTTOM ? g_port_canvas_h - 192 + dy : sExtraY + dy;
}

static void Place(const PortCanvasSpec *spec, s32 screen, s32 x, s32 y, short *out) {
    s32 i;
    out[0] = out[1] = 0;
    for (i = 0; i < spec->mPlaceCount; i++) {
        const PortCanvasPlace *p = &spec->mPlaces[i];
        if (p->mScreen != screen || x < p->mX0 || x >= p->mX1 || y < p->mY0 || y >= p->mY1) continue;
        out[0] = (short) AnchorX(p->mAnchor, p->mDx);
        out[1] = (short) AnchorY(p->mAnchor, p->mDy);
        return;
    }
}

void PortCanvasLoadOam(BOOL sub, const void *src, u32 offset, u32 size) {
    const PortCanvasSpec *spec = CurrentSpec();
    s32 engine = sub ? 1 : 0;
    s32 i;
    if (spec == NULL) {
        g_port_canvas_h = 0;
        return;
    }
    {
        // As tall as the spec says, or taller on a narrow display so that it is wide enough (at most 384).
        s32 h = spec->mHeight, w;
        if (g_port_aspect > 0 && ((h * g_port_aspect) >> 12) < spec->mMinWidth) {
            h = ((spec->mMinWidth << 12) + g_port_aspect - 1) / g_port_aspect;
        }
        if (h > 384) h = 384;
        w = ((h * g_port_aspect + 2048) >> 12) & ~1;
        g_port_canvas_w = w < 256 ? 256 : w > 1024 ? 1024 : w;
        g_port_canvas_h = h;
        sExtraY = (h - spec->mHeight) / 2;
    }
    // The screen this engine shows: engine A is on top when POWCNT1 bit 15 is set.
    BOOL aTop = (reg_GX_POWCNT & 0x8000) != 0;
    s32 screen = (engine == 0) == aTop ? PORT_CANVAS_TOP : PORT_CANVAS_TOUCH;
    for (i = 0; i < 4; i++) {
        g_port_canvas_bg[engine][i][0] = 1;
        g_port_canvas_bg[engine][i][1] = 0;
        g_port_canvas_bg[engine][i][2] = 0;
    }
    for (i = 0; i < spec->mLayerCount; i++) {
        const PortCanvasLayer *l = &spec->mLayers[i];
        if (l->mScreen != screen) continue;
        g_port_canvas_bg[engine][l->mBg & 3][0] = l->mShown;
        g_port_canvas_bg[engine][l->mBg & 3][1] = (short) AnchorX(l->mAnchor, l->mDx);
        g_port_canvas_bg[engine][l->mBg & 3][2] = (short) AnchorY(l->mAnchor, l->mDy);
    }
    NotedList *n = FindList(src, FALSE);
    const u32 *oam = (const u32 *) src;
    u32 first = offset / 8, count = size / 8;
    for (i = 0; i < (s32) count && first + i < 128; i++) {
        u32 a = oam[i * 2], b = oam[i * 2 + 1] & 0xffff;
        s32 x, y;
        if (n != NULL && n->mNoted[i] && n->mOam[i][0] == a && n->mOam[i][1] == b) {
            x = n->mCentre[i][0];
            y = n->mCentre[i][1];
        } else {
            // Not drawn by a layout table: its own centre.
            u32 shape = (a >> 14) & 3, sz = (a >> 30) & 3;
            s32 ox = (a >> 16) & 0x1ff, oy = a & 0xff;
            if (shape == 3) shape = 0;
            if (ox >= 256) ox -= 512;
            if (oy >= 192) oy -= 256;
            x = ox + sObjW[shape][sz] / 2;
            y = oy + sObjH[shape][sz] / 2;
        }
        Place(spec, screen, x, y, g_port_canvas_oam[engine][first + i]);
    }
}
#endif
