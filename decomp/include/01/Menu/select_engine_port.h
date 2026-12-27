// The port's faster classes (200cc, 300cc, 500cc) on the class screen: a second page of the class buttons, reached with
// L / R or the "Extra cc" button left of the buttons ("^" on the faster page). Its three buttons are the 50cc, 100cc and
// 150cc ones with their mushrooms golden and crowned and their own labels, drawn here (the game has no such pictures); the top
// screen's label shows the class too. Included by select_engine.c only.
#pragma once

#ifdef PLATFORM_PORT

extern int gPortSpeed; // 0: the game's classes, 1..3: 200cc, 300cc, 500cc (over 150cc, see InitKartPhysicalParams)

#define PORT_SPEEDS 3
#define PORT_SUB_OBJ_TILES ((u8 *) 0x06600000)
#define PORT_MAIN_OBJ_TILES ((u8 *) 0x06400000)
#define PORT_SUB_OBJ_PLTT ((u16 *) 0x05000600)
#define PORT_MAIN_OBJ_PLTT ((u16 *) 0x05000200)
// Character space: the sprites' VRAM holds 0x200 tiles on each screen, nearly all the screen's own. The touch screen's
// three labels take the mirror button's label tiles (24, from 0x18a: that button is not on the faster page; put back
// when leaving it), the page sign the 12 free ones; the top screen's label the 44 free ones (one label at a time).
#define PORT_SUB_LABEL_TILE 0x18a   // 3 labels of 32x16 (8 tiles each), over the mirror button's label
#define PORT_SUB_LABEL_TILES 24
// The port's own characters after bank I's (port.h VRAM_PORT_EXTRA_OFFSET): the crown, then the "Extra cc" button of
// each page (80x32: a 64x32 and a 16x32 sprite).
#define PORT_SUB_CROWN_TILE 0x200   // 32x16
#define PORT_SUB_BUTTON_TILE 0x208  // page 0: 0x208 (64x32), 0x228 (16x32); page 1: 0x230, 0x250
#define PORT_BUTTON_X 4             // in the free column left of the buttons (issue #107)
#define PORT_BUTTON_Y 130
#define PORT_BUTTON_W 78
#define PORT_BUTTON_H 22
#define PORT_EXTRA_ROW 13           // the button's and the crowns' colours (PortMakeSpeedPictures)
#define PORT_MAIN_LABEL_TILE 0x1d4  // the top label, 64x32
#define PORT_SUB_SPEED_ROW 12       // row 12: the golden mushrooms (row 0's recoloured)
#define PORT_MAIN_LABEL_ROW 13      // the top label's colours (row 1 of the screen's own, copied: rows 13 is free)

static s32 sPortPage;      // 0 the game's classes, 1 the faster ones
static BOOL sPortReady;    // the pictures are made
static BOOL sPortTouching;
static s32 sPortShownPage = -1, sPortShownLabel = -1;
static const u8 *sPortSubChars; // the touch screen's sprite characters as loaded (to put the mirror's label back)

static const char *const sPortLabels[PORT_SPEEDS] = {"200", "300", "500"};

// The glyphs' filled pixels (5 x 7, the "c" 4 x 4 at the bottom); the outline is added around them.
static const char *const sPortDigits[10][7] = {
    {".###.", "##.##", "##.##", "##.##", "##.##", "##.##", ".###."},
    {"..##.", ".###.", "..##.", "..##.", "..##.", "..##.", ".####"},
    {"####.", "...##", "...##", ".###.", "##...", "##...", "#####"},
    {"####.", "...##", "...##", ".###.", "...##", "...##", "####."},
    {"##.##", "##.##", "##.##", "#####", "...##", "...##", "...##"},
    {"#####", "##...", "##...", "####.", "...##", "...##", "####."},
    {".###.", "##...", "##...", "####.", "##.##", "##.##", ".###."},
    {"#####", "...##", "..##.", "..##.", ".##..", ".##..", ".##.."},
    {".###.", "##.##", "##.##", ".###.", "##.##", "##.##", ".###."},
    {".###.", "##.##", "##.##", ".####", "...##", "...##", ".###."},
};
static const char *const sPortC[4] = {".###", "##..", "##..", ".###"};
// The "Extra cc" button's letters (caps 9 high, small letters 6) and arrows.
static const char *const sPortBigE[9] = {"######", "######", "##....", "##....", "#####.", "##....", "##....", "######", "######"};
static const char *const sPortSmallX[6] = {"##..##", ".####.", "..##..", "..##..", ".####.", "##..##"};
static const char *const sPortSmallT[8] = {".##..", ".##..", "#####", ".##..", ".##..", ".##..", ".##.#", "..##."};
static const char *const sPortSmallR[6] = {"##.##", "####.", "##...", "##...", "##...", "##..."};
static const char *const sPortSmallA[6] = {".####.", "....##", ".#####", "##..##", "##..##", ".#####"};
static const char *const sPortSmallC[5] = {".###", "##..", "##..", "##..", ".###"};
static const char *const sPortDown[4] = {"#######", ".#####.", "..###..", "...#..."};
static const char *const sPortUp[8] = {".......#.......", "......###......", ".....#####.....", "....#######....",
                                       "...#########...", "..###########..", ".#############.", "###############"};
// The crown on the golden mushrooms (1 dark gold, 2 gold, 3 light, 4 red, 5 dark red), 14 x 10.
static const char *const sPortCrown[10] = {".44...44...44.", ".45...45...45.", ".11...11...11.", ".121.1221.121.",
                                           ".122122221221.", ".122222222221.", ".132224422231.", ".122224522221.",
                                           "11222222222211", ".111111111111."};

// A bitmap of palette indices, then written as 4bpp tiles in 1D order (w and h in tiles).
#define PORT_BMP_W 128
#define PORT_BMP_H 32
static u8 sPortBmp[PORT_BMP_H][PORT_BMP_W];

static void PortBmpClear(void) { MI_CpuFill8(sPortBmp, 0, sizeof(sPortBmp)); }

// Fills a glyph scaled by sx, sy at x, y with `fill`; `slant`: one pixel to the right per that many rows up (italics).
static void PortBmpGlyph(const char *const *rows, s32 n, s32 x, s32 y, s32 sx, s32 sy, u8 fill, s32 slant) {
    s32 w = 0;
    while (rows[0][w]) w++;
    for (s32 r = 0; r < n; r++) {
        for (s32 c = 0; c < w; c++) {
            if (rows[r][c] != '#') continue;
            for (s32 j = 0; j < sy; j++) {
                s32 py = y + r * sy + j;
                s32 lean = slant ? (n * sy - 1 - (r * sy + j)) / slant : 0;
                for (s32 i = 0; i < sx; i++) {
                    s32 px = x + c * sx + i + lean;
                    if (px >= 0 && px < PORT_BMP_W && py >= 0 && py < PORT_BMP_H) sPortBmp[py][px] = fill;
                }
            }
        }
    }
}

// Pixels within `radius` of a filled one (not 0, not outline) become the outline.
static void PortBmpOutline(u8 outline, s32 radius) {
    static u8 copy[PORT_BMP_H][PORT_BMP_W];
    MI_CpuCopy8(sPortBmp, copy, sizeof(copy));
    for (s32 y = 0; y < PORT_BMP_H; y++) {
        for (s32 x = 0; x < PORT_BMP_W; x++) {
            if (copy[y][x]) continue;
            for (s32 dy = -radius; dy <= radius && !sPortBmp[y][x]; dy++) {
                for (s32 dx = -radius; dx <= radius; dx++) {
                    s32 yy = y + dy, xx = x + dx;
                    if (yy < 0 || yy >= PORT_BMP_H || xx < 0 || xx >= PORT_BMP_W) continue;
                    if (copy[yy][xx] && copy[yy][xx] != outline) {
                        sPortBmp[y][x] = outline;
                        break;
                    }
                }
            }
        }
    }
}

// Writes the bitmap's top-left w x h tiles (one OBJ's characters, 1D: row by row) at `dst`.
static void PortBmpToTiles(u8 *dst, s32 ox, s32 w, s32 h) {
    for (s32 ty = 0; ty < h; ty++) {
        for (s32 tx = 0; tx < w; tx++) {
            u8 *tile = dst + (ty * w + tx) * 32;
            for (s32 y = 0; y < 8; y++) {
                for (s32 x = 0; x < 8; x += 2) {
                    u8 lo = sPortBmp[ty * 8 + y][ox + tx * 8 + x], hi = sPortBmp[ty * 8 + y][ox + tx * 8 + x + 1];
                    tile[y * 4 + x / 2] = (u8) (lo | hi << 4);
                }
            }
        }
    }
}

// A label: the digits, then "cc" (smaller); returns its width.
static s32 PortBmpLabel(const char *digits, s32 x, s32 y, s32 sx, s32 sy, u8 fill, u8 fillC, s32 slant) {
    for (const char *d = digits; *d; d++) {
        PortBmpGlyph(sPortDigits[*d - '0'], 7, x, y, sx, sy, fill, slant);
        x += 6 * sx;
    }
    s32 cs = sx > 1 ? sx - 1 : 1;
    for (s32 k = 0; k < 2; k++) {
        PortBmpGlyph(sPortC, 4, x, y + 7 * sy - 4 * cs, cs, cs, fillC, 0);
        x += 5 * cs;
    }
    return x;
}

// A colour turned to the speed's: reds only (the mushrooms' caps), the rest (the button) kept.
static u16 PortRecolour(u16 c, s32 speed) {
    s32 r = c & 31, g = (c >> 5) & 31, b = (c >> 10) & 31;
    if (!(r > g + 4 && r > b + 4)) return c;
    s32 v = r;
    switch (speed) {
        case 0: // gold
            r = v;
            g = v * 27 / 31;
            b = v / 6;
            break;
        case 1: // purple
            r = v * 22 / 31;
            g = v / 6;
            b = v;
            break;
        default: // dark, with a red glow
            r = v * 12 / 31 + 4;
            g = v / 10;
            b = v * 8 / 31;
            break;
    }
    return (u16) (r | g << 5 | b << 10);
}

static void PortMakeExtraPictures(void);
// The recoloured palettes, once the screen's own are in VRAM: golden mushrooms for every faster class (issue #107).
static void PortMakeSpeedPictures(void) {
    for (s32 i = 0; i < 16; i++) {
        PORT_SUB_OBJ_PLTT[PORT_SUB_SPEED_ROW * 16 + i] = PortRecolour(PORT_SUB_OBJ_PLTT[i], 0);
    }
    static const u8 rgb[13][3] = {{0, 0, 0},    {2, 2, 9},   {5, 9, 27},  {13, 19, 31}, {3, 5, 18},
                                  {31, 31, 30}, {31, 29, 17}, {1, 1, 6},  {31, 25, 4},  {17, 10, 0},
                                  {29, 4, 7},   {31, 31, 19}, {15, 0, 2}};
    for (s32 i = 1; i < 13; i++) {
        PORT_SUB_OBJ_PLTT[PORT_EXTRA_ROW * 16 + i] = (u16) (rgb[i][0] | rgb[i][1] << 5 | rgb[i][2] << 10);
    }
    PortMakeExtraPictures();
    sPortReady = TRUE;
    sPortShownPage = sPortShownLabel = -1;
}

// The pictures of the page shown: the touch screen's labels (or the mirror's back), the page sign, the top label.
static void PortShowPagePictures(void) {
    if (sPortShownPage != sPortPage) {
        sPortShownPage = sPortPage;
        if (sPortPage) {
            // Small labels in palette 1's colours (8 the letters, 7 their outline), as the game's.
            for (s32 sp = 0; sp < PORT_SPEEDS; sp++) {
                PortBmpClear();
                PortBmpLabel(sPortLabels[sp], 1, 1, 1, 1, 8, 8, 0);
                PortBmpOutline(7, 1);
                PortBmpToTiles(PORT_SUB_OBJ_TILES + (PORT_SUB_LABEL_TILE + sp * 8) * 32, 0, 4, 2);
            }
        } else if (sPortSubChars) {
            MI_CpuCopy8(sPortSubChars + PORT_SUB_LABEL_TILE * 32, PORT_SUB_OBJ_TILES + PORT_SUB_LABEL_TILE * 32,
                        PORT_SUB_LABEL_TILES * 32);
        }
    }
    s32 label = sPortPage ? gSelectEngine->mIndex : -1;
    if (label >= PORT_SPEEDS) label = -1;
    if (label >= 0 && label != sPortShownLabel) {
        // Large, leaning digits in the 50cc label's colours (4 the digits, 5 the "cc", 1 the outline).
        PortBmpClear();
        PortBmpLabel(sPortLabels[label], 2, 3, 2, 3, 4, 5, 6);
        PortBmpOutline(1, 1);
        PortBmpToTiles(PORT_MAIN_OBJ_TILES + PORT_MAIN_LABEL_TILE * 32, 0, 8, 4);
    }
    sPortShownLabel = label;
}

// OAMs: y in attr0's low byte, x in attr1's low 9 bits (signed).
static s32 PortOamX(const GXOamAttr *o) { return (s32) ((o->mAttrs[1] & 0x1ff) ^ 0x100) - 0x100; }
static s32 PortOamY(const GXOamAttr *o) { return (s32) ((o->mAttrs[0] & 0xff) ^ 0x80) - 0x80; }
static void PortOamSet(GXOamAttr *o, s32 x, s32 y, u16 shape, u16 size, u16 tile, u16 pal, u16 prio) {
    o->mAttrs[0] = (u16) ((y & 0xff) | shape << 14);
    o->mAttrs[1] = (u16) ((x & 0x1ff) | size << 14);
    o->mAttrs[2] = (u16) (tile | prio << 10 | pal << 12);
    o->mAttrs[3] = 0;
}

// The touch screen's buttons on the second page: each button's mushrooms recoloured, its label replaced.
static void PortDrawSpeedButtons(RaceHudOamBuffer *list) {
    for (s32 index = gSelectEngine->mSelectEngineAOrBSBncl->mCount - 1; index >= 0; index--) {
        s32 slot = -1, part = -1;
        for (s32 i = 0; i < 4 && slot < 0; i++) {
            for (s32 k = 0; k < 3; k++) {
                if (gSelectEngineAOrBSTableIndices[i][k] == index) {
                    slot = i;
                    part = k;
                }
            }
        }
        if (slot == SELECT_ENGINE_ENTRY_MIRROR) continue; // no fourth button
        u16 first = list->mOamCount;
        DrawLayoutTableEntry(index, gSelectEngine->mSelectEngineAOrBSBncl, gSelectEngine->mSelectEngineSNcer, NULL, list,
                             gSelectEngine->mSelectEngineAOrBSTable);
        if (slot < 0 || !sPortReady) continue;
        if (part == 0) continue; // the buttons' translucent shade
        // The label: the button's small sprites in palette 1 (2 when lit) on one line; one 32x16 in their place. The mushrooms
        // (palette 0) take the speed's colours.
        s32 lx = 0x7fff, ly = 0, found = 0, mx = 0x7fff, my = 0;
        u16 kept = first;
        u16 pal = 1, prio = 1;
        for (u16 o = first; o < list->mOamCount; o++) {
            GXOamAttr *oam = &list->mOams[o];
            // The label sprites are the button's first ones whose palette is not the frame's (0) nor the mushrooms'.
            if ((oam->mAttrs[2] >> 12) == 0) {
                if (mx == 0x7fff && (oam->mAttrs[0] >> 14) == 0 && (oam->mAttrs[1] >> 14) == 3) { // the 64x64 picture
                    mx = PortOamX(oam);
                    my = PortOamY(oam);
                }
                oam->mAttrs[2] = (u16) ((oam->mAttrs[2] & 0x0fff) | PORT_SUB_SPEED_ROW << 12);
            }
            u16 shape = (u16) (oam->mAttrs[0] >> 14), size = (u16) (oam->mAttrs[1] >> 14);
            BOOL small = shape == 1 ? size <= 2 : size <= 1; // the button's own parts are larger
            if (small && ((oam->mAttrs[2] >> 12) == 1 || (oam->mAttrs[2] >> 12) == 2) &&
                (found == 0 || (PortOamY(oam) - ly <= 8 && ly - PortOamY(oam) <= 8))) {
                if (PortOamX(oam) < lx) lx = PortOamX(oam);
                ly = PortOamY(oam);
                pal = (u16) (oam->mAttrs[2] >> 12);
                prio = (u16) ((oam->mAttrs[2] >> 10) & 3);
                found++;
                continue;
            }
            list->mOams[kept++] = *oam;
        }
        list->mOamCount = kept;
        if (found) {
            // In front of the button's own sprites (the earlier a sprite, the nearer).
            for (u16 o = list->mOamCount; o > first; o--) list->mOams[o] = list->mOams[o - 1];
            list->mOamCount++;
            PortOamSet(&list->mOams[first], lx, ly - 4, 1, 2, (u16) (PORT_SUB_LABEL_TILE + slot * 8), pal, prio);
        }
        if (mx != 0x7fff) {
            // A crown on each mushroom's cap: where their tops are in the 64x64 picture (x of the middle, y of the top).
            static const s8 tops[3][3][2] = {{{34, 9}}, {{25, 9}, {47, 8}}, {{24, 8}, {71, 8}, {47, 11}}};
            for (s32 k = 0; k <= slot && list->mOamCount < 0x7f; k++) {
                for (u16 o = list->mOamCount; o > first; o--) list->mOams[o] = list->mOams[o - 1];
                list->mOamCount++;
                PortOamSet(&list->mOams[first], mx + tops[slot][k][0] - 15, my + tops[slot][k][1] - 13, 1, 2,
                           PORT_SUB_CROWN_TILE, PORT_EXTRA_ROW, 0); // over the stripes between the buttons too
            }
        }
    }
}

// The "Extra cc" button of both pages, made once (page 0: "Extra cc" and a down arrow; page 1: an up arrow), and the
// crown: written after bank I's characters (VRAM_PORT_EXTRA_OFFSET), in row PORT_EXTRA_ROW's colours.
static void PortMakeExtraPictures(void) {
    static const u8 crownColour[6] = {0, 9, 8, 11, 10, 12};
    for (s32 page = 0; page < 2; page++) {
        PortBmpClear();
        if (page == 0) {
            s32 x = 11;
            PortBmpGlyph(sPortBigE, 9, x, 6, 1, 1, 5, 0);
            PortBmpGlyph(sPortSmallX, 6, x += 7, 9, 1, 1, 5, 0);
            PortBmpGlyph(sPortSmallT, 8, x += 7, 7, 1, 1, 5, 0);
            PortBmpGlyph(sPortSmallR, 6, x += 6, 9, 1, 1, 5, 0);
            PortBmpGlyph(sPortSmallA, 6, x += 6, 9, 1, 1, 5, 0);
            PortBmpGlyph(sPortSmallC, 5, x += 11, 10, 1, 1, 5, 0);
            PortBmpGlyph(sPortSmallC, 5, x += 5, 10, 1, 1, 5, 0);
            PortBmpGlyph(sPortDown, 4, x + 9, 9, 1, 1, 6, 0);
        } else {
            PortBmpGlyph(sPortUp, 8, (PORT_BUTTON_W - 15) / 2, 7, 1, 1, 6, 0);
        }
        PortBmpOutline(7, 1);
        // The button under the text: outline, blue, light top-left edge, darker bottom.
        for (s32 y = 0; y < PORT_BUTTON_H; y++) {
            for (s32 x = 0; x < PORT_BUTTON_W; x++) {
                if (sPortBmp[y][x]) continue;
                BOOL edgeX = x == 0 || x == PORT_BUTTON_W - 1, edgeY = y == 0 || y == PORT_BUTTON_H - 1;
                u8 c;
                if (edgeX && edgeY) c = 0;
                else if (edgeX || edgeY) c = 1;
                else if (y == 1 || x == 1 || x + y < 7) c = 3;
                else if (y >= PORT_BUTTON_H - 4 || x == PORT_BUTTON_W - 2) c = 4;
                else c = 2;
                sPortBmp[y][x] = c;
            }
        }
        u16 tile = (u16) (PORT_SUB_BUTTON_TILE + page * 40);
        PortBmpToTiles(PORT_SUB_OBJ_TILES + tile * 32, 0, 8, 4);
        PortBmpToTiles(PORT_SUB_OBJ_TILES + (tile + 32) * 32, 64, 2, 4);
    }
    // One and a half times the drawing (21 x 15), in a 32x16 sprite, its middle at x 15.
    PortBmpClear();
    for (s32 y = 0; y < 15; y++) {
        for (s32 x = 0; x < 21; x++) {
            char ch = sPortCrown[y * 2 / 3][x * 2 / 3];
            if (ch != '.') sPortBmp[y + 1][x + 5] = crownColour[ch - '0'];
        }
    }
    PortBmpToTiles(PORT_SUB_OBJ_TILES + PORT_SUB_CROWN_TILE * 32, 0, 4, 2);
}

// The "Extra cc" button, on both pages; pressed, it is drawn lit for a moment.
static s32 sPortButtonPressed;
static void PortDrawExtraButton(RaceHudOamBuffer *list) {
    if (!sPortReady || list->mOamCount > 0x7d) return;
    u16 tile = (u16) (PORT_SUB_BUTTON_TILE + sPortPage * 40);
    s32 y = PORT_BUTTON_Y + (sPortButtonPressed > 0 ? 1 : 0);
    if (sPortButtonPressed > 0) sPortButtonPressed--;
    PortOamSet(&list->mOams[list->mOamCount++], PORT_BUTTON_X, y, 1, 3, tile, PORT_EXTRA_ROW, 1);
    PortOamSet(&list->mOams[list->mOamCount++], PORT_BUTTON_X + 64, y, 2, 2, (u16) (tile + 32), PORT_EXTRA_ROW, 1);
}

static const u8 sPortOamW[3][4] = {{8, 16, 32, 64}, {16, 32, 32, 64}, {8, 8, 16, 32}};

// The top screen's class label (its entry is shown at mSelectEngineMTable[gSelectEngineMTableIndices[2]], the 150cc
// one): replaced by the speed's.
static void PortDrawSpeedLabel(RaceHudOamBuffer *list, u16 first) {
    if (!sPortReady) return;
    s32 lx = 0x7fff, ly = 0x7fff, rx = -0x7fff, by = -0x7fff;
    u16 kept = first, pal = 1, prio = 1;
    for (u16 o = first; o < list->mOamCount; o++) {
        GXOamAttr *oam = &list->mOams[o];
        s32 x = PortOamX(oam), y = PortOamY(oam);
        if (x < lx) lx = x;
        if (y < ly) ly = y;
        u16 shape = (u16) (oam->mAttrs[0] >> 14), size = (u16) (oam->mAttrs[1] >> 14);
        if (shape < 3 && x + sPortOamW[shape][size] > rx) rx = x + sPortOamW[shape][size];
        if (y > by) by = y;
        pal = (u16) (oam->mAttrs[2] >> 12);
        prio = (u16) ((oam->mAttrs[2] >> 10) & 3);
    }
    list->mOamCount = kept;
    if (lx == 0x7fff) return;
    // In the original's middle: the label is 64 x 32, its text about 62 wide.
    s32 cx = (lx + rx) / 2, cy = ly;
    PortOamSet(&list->mOams[list->mOamCount++], cx - 31, cy - 2, 1, 3, PORT_MAIN_LABEL_TILE, pal, prio);
}

// Input on the class screen, before the game's: L / R and a sideways swipe turn the page.
static void PortSpeedInput(void) {
    InputSlot *slot = &gInputSlots[INPUT_SLOT_PAD_OR_PARTICIPANT];
    BOOL turn = (slot->mPressedBits & (PAD_KEY_L | PAD_KEY_R)) != 0;
    // A touch on the page sign.
    if (slot->mPair.mHasPair && !sPortTouching) {
        s32 x = slot->mPair.mPairX, y = slot->mPair.mPairY;
        if (x >= PORT_BUTTON_X && x < PORT_BUTTON_X + PORT_BUTTON_W && y >= PORT_BUTTON_Y && y < PORT_BUTTON_Y + PORT_BUTTON_H) {
            turn = TRUE;
            sPortButtonPressed = 6;
        }
    }
    sPortTouching = slot->mPair.mHasPair != 0;
    if (!turn || IsSelectEngineIndexChangeRunning()) return;
    sPortPage ^= 1;
    if (sPortPage && gSelectEngine->mIndex == SELECT_ENGINE_ENTRY_MIRROR) gSelectEngine->mIndex = SELECT_ENGINE_ENTRY_FAST;
    gSelectEngine->mLastChangeIndex = -1; // the top screen's label slides as for a new class
    NNS_SndArcPlayerStartSeqArc(&gSharedSeqHandle, 0, 0);
}

#endif
