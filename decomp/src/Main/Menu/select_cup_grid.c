#include "Main/Menu/select_cup_grid.h"
#include "Main/Menu/menu_entry_kind.h"

#include "Main/System/heap.h"
#include "Main/Scene/display_settings.h"
#include "Main/Graphics/oam.h"
#include "Main/Menu/cup_picture.h"
#include "Main/Menu/trophy_icon.h"
#include "Main/Menu/select_race_rule_wait_slide_out.h"
#include "Main/Menu/select_return.h"
#include "Main/Menu/kart_icon_row.h"
#include "00/Menu/wi_fi_vs_setting.h"
#include "vram_transfer_queue.h"
#include "Main/Menu/menu_screens_work.h"
#include "sound_player_control.h"
#include "sound_player_type.h"
#include "sound_stream_control.h"
#include "sound_capture_effect.h"
#include "Main/Graphics/layout_rect_table.h"
#include "Main/Graphics/layout_entry_angle.h"
#include "Main/Graphics/layout_table_entry.h"
#include "Main/Race/race_hud_sub_screen_cells.h"
#include "sound_archive_load.h"
#include "Main/Sound/sound_seq.h"
#include "sound_archive_load_result.h"
#include "Main/System/input_slots.h"
#include "Main/Menu/menu_screen_switch.h"
#include "Main/Menu/cup_mark.h"
#include "Main/Menu/select_cup_course.h"
#include "Main/Scene/scene_display_archive_work.h"
#include "archive_memory_load.h"
#include "heap_frame_allocator.h"
#include "thread_scheduler.h"
#include "Main/MapObjects/map_object_park.h"
#include "power_management_commands.h"
#include "registers.h"
#include "Main/Graphics/locate_bmg_sections.h"
#include "Main/Graphics/time_format.h"
#include "Main/Race/race_setup.h"
#include "Main/System/result_archive_path.h"
#include "Main/Save/buddy_record.h"
#include "Main/System/thread_function_queue_run.h"
#include "Main/Menu/select_race_rule_state.h"
#include "Main/Sound/sound_system.h"
#include "Main/Menu/menu_shared_clear.h"
#include "Main/System/init_after_startup.h"

#pragma thumb on

char *gSelectCupGridSBnblName = "common/select_cup_s.bnbl";
const u16 gSelectCupGridCourseLabelWidths[4] = {0xa3, 0xa3, 0xa3, 0xa3};
const u32 gSelectCupGridEngineFlagIndices[8][3] = {{0x1b, 0x1b, 0x1b}, {0x1b, 0x1b, 0x1b}, {0, 1, 2},
                                                   {4, 5, 6},          {0x1b, 0x1b, 0x1b}, {0x1b, 0x1b, 0x1b},
                                                   {8, 9, 0xa},        {0xc, 0xd, 0xe}};
const u32 gSelectCupGridMirrorFlagIndices[8] = {0x10, 0x10, 3, 7, 0x10, 0x10, 0xb, 0xf};
char *gSelectCupGridSNcgrName = "common/select_cup_s.nce.ncgr";
const s32 gSelectCupGridRecordEngineClasses[4] = {0, 1, 2, 3};
const u16 gSelectCupGridCourseLabelIndices[4] = {3, 2, 1, 0};
const s16 gSelectCupGridRightOffsets[8] = {1, 1, 1, 0, 1, 1, 1, 0};
char *gSelectCupGridMBNclrName = "common/select_cup_m_b.nclr";
const u16 gSelectCupGridCourseLabelCells[4] = {0x12, 0x11, 0x10, 0xf};
const u32 gSelectCupGridRectCupIndices[8] = {0, 1, 2, 3, 4, 5, 6, 7};
char *gSelectCupGridMONclrName = "common/select_cup_m_o.nclr";
const u16 gSelectCupGridRecordCells[8] = {7, 8, 9, 0xa, 0xb, 0xc, 0xd, 0xe};
char *gSelectCupGridMBnllName = "common/select_cup_m.bnll";
char *gSelectCupGridMNcgrName = "common/select_cup_m.nce.ncgr";
char *gSelectCupGridSONclrName = "common/select_cup_s_o.nclr";
char *gSelectCupGridSBnclName = "common/select_cup_s.bncl";
const u32 gSelectCupGridFirstCourseIds[8] = {0x14, 0x1b, 0x1e, 0x22, 0xa, 0x23, 0xf, 0x27};
char *gSelectCupGridMNscrName = "common/select_cup_m.nscr";
char *gSelectCupGridSNcerName = "common/select_cup_s.nce.ncer";
const u32 gSelectCupGridEngineSlots[3] = {0, 1, 2};
const u16 gSelectCupGridTrophyCells[4] = {3, 4, 5, 6};
const u32 gSelectCupGridIndicesByCup[8] = {0, 1, 2, 3, 4, 5, 6, 7};
const s16 gSelectCupGridUpOffsets[8] = {0, 0, 0, 0, -4, -4, -4, -4};
const u32 gSelectCupGridCupIndices[8] = {0, 1, 2, 3, 4, 5, 6, 7};
char *gSelectCupGridMNcerName = "common/select_cup_m.nce.ncer";
char *gSelectCupGridMBNcgrName = "common/select_cup_m_b.ncgr";
const u16 gSelectCupGridCupCellIndices[8][6] = {
    {0xb, 0x14, 0x1c, 0xc, 0x2c, 0x25}, {4, 0x15, 0x1d, 0xd, 0x2d, 0x28},   {5, 0x16, 0x1e, 0xe, 0x2e, 0x2b},
    {6, 0x17, 0x1f, 0xf, 0x2f, 0x27},   {7, 0x18, 0x20, 0x10, 0x30, 0x2a},  {8, 0x19, 0x21, 0x11, 0x31, 0x29},
    {9, 0x1a, 0x22, 0x12, 0x32, 0x26},  {0xa, 0x1b, 0x23, 0x13, 0x33, 0x24}};
char *gSelectCupGridMBnclName = "common/select_cup_m.bncl";
const u32 gSelectCupGridRecordCellSlots[8] = {0, 1, 2, 3, 4, 5, 6, 7};
const u32 gSelectCupGridCourseIds[8][4] = {{0x14, 0x16, 0x1f, 0x12}, {0x1b, 0x1c, 0x21, 0x18}, {0x1e, 0x11, 0x19, 0x13},
                                           {0x22, 0x1a, 0x20, 0x1d}, {0xa, 0xb, 0xd, 0xe},     {0x23, 0x10, 0xc, 9},
                                           {0xf, 0x24, 0x25, 0x26},  {0x27, 0x17, 0x28, 1}};
const u16 gSelectCupGridCupMessageIndices[8][4] = {
    {0x2d, 0x2e, 0x2f, 0x30}, {0x31, 0x32, 0x33, 0x34}, {0x35, 0x36, 0x37, 0x38}, {0x39, 0x3a, 0x3b, 0x3c},
    {0x3d, 0x3e, 0x3f, 0x40}, {0x41, 0x42, 0x43, 0x44}, {0x45, 0x46, 0x47, 0x48}, {0x49, 0x4a, 0x4b, 0x4c}};
const u16 gSelectCupGridCourseLabelHeights[4] = {0xd, 0xd, 0xd, 0xd};
const s16 gSelectCupGridDownOffsets[8] = {4, 4, 4, 4, 0, 0, 0, 0};
const s16 gSelectCupGridLeftOffsets[8] = {0, -1, -1, -1, 0, -1, -1, -1};
SelectCupGrid *gSelectCupGrid;

#ifdef PLATFORM_PORT
// The port's extra page (R on the cup screen, Grand Prix and VS): the Retro row becomes the extra row, whose first cup
// is the extra cup (gPortExtraCupCourseIds, oam.c). It keeps no records.
extern int gPortExtraPage, gPortExtraCup;
const u16 *PortExtraCourseName(s32 extraCup, s32 courseIndex);
// The extra cup shown (1 or 2: the cups at 4 and 5 on the extra page), or 0.
#include "Main/System/port_ctgp.h"
// Pages: 0 the game's cups, 1 the extra cups, 2..4 CTGP Nitro's 18 cups (8, 8 and 2), when it is the active mod.
static s32 PortPageCount(void) { return PortCtgpActive() ? 2 + (PORT_CTGP_CUPS + 7) / 8 : 2; }
// The CTGP cup at a slot of the page shown (0..17), or -1.
static s32 PortCtgpCupAt(s32 slot) {
    s32 cup = (gPortExtraPage - 2) * 8 + slot;
    return gPortExtraPage >= 2 && slot >= 0 && slot < 8 && cup < PORT_CTGP_CUPS ? cup : -1;
}
static s32 PortShowsExtraCup(void) {
    return gPortExtraPage == 1 && (gSelectCupGrid->mIndex == 4 || gSelectCupGrid->mIndex == 5) ? gSelectCupGrid->mIndex - 3
                                                                                           : 0;
}
// Grand Prix (SHOW_RECORDS) and VS on this console (NO_CONNECTION); not Time Trial (NO_RECORDS: its records are per
// course) nor multiplayer.
static BOOL PortExtraPageAllowedFor(s32 mode) {
    return gBootInfo->mBootType != BOOT_TYPE_MULTIBOOT &&
           (mode == SELECT_CUP_GRID_MODE_SHOW_RECORDS || mode == SELECT_CUP_GRID_MODE_NO_CONNECTION);
}
static BOOL PortExtraPageAllowed(void) { return PortExtraPageAllowedFor(gSelectCupGrid->mMode); }
void UpdateSelectCupGridCupCells(void);
// The extra cups' icons: the Shell and Banana Cups' in other colors (a red shell, a cyan banana) on the extra page.
static void PortTintExtraCupIcons(void) {
    static u16 saved[2][16];
    static u16 *tinted[2];
    s32 cup, i;
    for (cup = 0; cup < 2; cup++) { // back to the colors they had
        if (tinted[cup] != NULL) {
            for (i = 0; i < 16; i++) tinted[cup][i] = saved[cup][i];
            tinted[cup] = NULL;
        }
    }
    if (gPortExtraPage == 0) return;
    for (cup = 0; cup < 2; cup++) {
        u16 cell = gSelectCupGridCupCellIndices[4 + cup][4];
        u16 *palette = (u16 *) 0x05000600 +
                       GetCellPaletteIndex(cell, gSelectCupGrid->mSelectCupSNcer, gSelectCupGrid->mSelectCupSBncl) * 16;
        if (cup == 1 && palette == tinted[0]) break; // the same palette
        for (i = 0; i < 16; i++) {
            u16 c = palette[i];
            saved[cup][i] = c;
            u16 r = c & 0x1f, g = (c >> 5) & 0x1f, b = (c >> 10) & 0x1f;
            if (cup == 0) palette[i] = (u16) ((c & 0x8000) | (b << 10) | (r << 5) | g); // red and green swapped
            else palette[i] = (u16) ((c & 0x8000) | (g << 10) | (r << 5) | b);          // a yellow banana turns cyan
        }
        tinted[cup] = palette;
    }
}
#include "print_memory_multibyte_write.h"
#include "cell_data_unpack.h"
// CTGP Nitro's cup icons (issue #117): the mod's Menu.carc has them, 8 a page (common/morecups_NN.ncg.bin, 32x32 at
// 4 bits each, and .ncl.bin, a 16-colour palette each); they are painted over the game's marks of the page's cups
// each frame while a CTGP page shows (the game's marks are queued again when the page changes).
static void PortPaintCtgpCupIcons(void) {
    char name[40];
    const u8 *chars, *palettes;
    s32 slot, page;
    if (gPortExtraPage < 2 || gSelectCupGrid == NULL || !PortCtgpActive()) return;
    page = gPortExtraPage - 2;
    snprintf(name, sizeof(name), "common/morecups_%02d.ncg.bin", page);
    chars = (const u8 *) FindSceneFile(name);
    snprintf(name, sizeof(name), "common/morecups_%02d.ncl.bin", page);
    palettes = (const u8 *) FindSceneFile(name);
    if (chars == NULL || palettes == NULL) return;
    for (slot = 0; slot < 8; slot++) {
        u16 cell = gSelectCupGridCupCellIndices[slot][4];
        CellLayoutEntry *entry = (CellLayoutEntry *) (gSelectCupGrid->mSelectCupSBncl + 1) + cell;
        NNSG2dCellDataWithBR *data = NNS_G2dGetCellDataByIdx(gSelectCupGrid->mSelectCupSNcer, (u16) entry->mCellIndex);
        u32 tile, i;
        u16 *palette;
        if (PortCtgpCupAt(slot) < 0 || data == NULL || data->mNumOAMAttrs < 1) continue;
        tile = data->mPOamAttrArray[0].mAttr2 & LAYOUT_OAM_CHAR_NAME_MASK;
        for (i = 0; i < 512; i++) ((u8 *) 0x06600000)[(tile << 5) + i] = chars[slot * 512 + i];
        palette = (u16 *) 0x05000600 + GetCellPaletteIndex(cell, gSelectCupGrid->mSelectCupSNcer,
                                                           gSelectCupGrid->mSelectCupSBncl) * 16;
        for (i = 0; i < 16; i++) palette[i] = ((const u16 *) palettes)[slot * 16 + i];
    }
}
static void PortToggleExtraPage(void) {
    gPortExtraPage = (gPortExtraPage + 1) % PortPageCount();
    PortTintExtraCupIcons();
    RefreshSelectCupGridCupsEnabled();
    if (gPortExtraPage == 1 && gSelectCupGrid->mIndex >= 4) gSelectCupGrid->mIndex = 4;
    if (gPortExtraPage >= 2 && PortCtgpCupAt(gSelectCupGrid->mIndex) < 0) gSelectCupGrid->mIndex = 0;
    gSelectCupGrid->mShownIndex = -1; // shown again: names, records, picture
    ResetSelectCupGridShownCourse();
    UpdateSelectCupGridCupCells();
    NNS_SndArcPlayerStartSeqArc(&gSharedSeqHandle, 0, 0);
}
#endif

void RefreshSelectCupGridCupsEnabled(void) {
    int cupIndex;
    u32 enabled;
    cupIndex = 0;
    do {
        enabled = GetSelectCupGridCupEnabled(cupIndex);
        gSelectCupGrid->mCupsEnabled[cupIndex] = enabled;
        cupIndex = cupIndex + 1;
    } while (cupIndex < 8);
}

#pragma thumb off

#pragma thumb on
void InitSelectCupGridCells(void) {
    s32 cupCellIndex;
    s32 index;
    u16 mainCellCount;
    const u16 *cellIndices;
    SelectCupGrid *grid;

    if (gBootInfo->mBootType != BOOT_TYPE_MULTIBOOT) {
        mainCellCount = gSelectCupGrid->mSelectCupMBncl->mCount;
        for (index = 0; index < 4; index++) {
            gSelectCupGrid->mSelectCupMTable[gSelectCupGridCourseLabelCells[index]].mVisible = 0;
            gSelectCupGrid->mSelectCupMTable[mainCellCount + gSelectCupGridCourseLabelIndices[index]].mVisible = 1;
        }
        for (index = 0; index < 8; index++) {
            for (cupCellIndex = 0, cellIndices = gSelectCupGridCupCellIndices[index]; cupCellIndex < 6;
                 cupCellIndex++) {
                gSelectCupGrid->mSelectCupSTable[cellIndices[cupCellIndex]].mVisible = 0;
            }
        }
        gSelectCupGrid->mSelectCupMTable[0x14].mVisible = 1;
        gSelectCupGrid->mSelectCupMTable[0x13].mVisible = 1;
        gSelectCupGrid->mSelectCupSTable[2].mVisible = 1;
        gSelectCupGrid->mSelectCupSTable[3].mVisible = 1;
        for (index = 0; index < 8; index++) {
            gSelectCupGrid->mSelectCupSTable[gSelectCupGridCupCellIndices[index][0]].mVisible = 1;
        }
        for (index = 0; index < 8; index++) {
            grid = gSelectCupGrid;
            QueueCupMark(index, grid->mSelectCupSNcer, grid->mSelectCupSBncl, gSelectCupGridCupCellIndices[index][4],
                         GetCellPaletteIndex(gSelectCupGridCupCellIndices[index][4], grid->mSelectCupSNcer,
                                             grid->mSelectCupSBncl),
                         1);
        }
    }
}

void UpdateSelectCupGridCupCells(void) {
    s32 cupIndex;
    BOOL visible;

    if (gBootInfo->mBootType != BOOT_TYPE_MULTIBOOT) {
        visible = FALSE;
        for (cupIndex = 0; cupIndex < 8; cupIndex++) {
            const u16 *cellIndices = gSelectCupGridCupCellIndices[cupIndex];
            gSelectCupGrid->mSelectCupSTable[cellIndices[1]].mVisible = 0;
            gSelectCupGrid->mSelectCupSTable[cellIndices[2]].mVisible = 0;
            gSelectCupGrid->mSelectCupSTable[cellIndices[3]].mVisible = 0;
            gSelectCupGrid->mSelectCupSTable[cellIndices[4]].mVisible = 0;
            gSelectCupGrid->mSelectCupSTable[cellIndices[5]].mVisible = 0;
            if (gSelectCupGrid->mCupsEnabled[cupIndex] == 0) {
                gSelectCupGrid->mSelectCupSTable[cellIndices[3]].mVisible = 1;
                gSelectCupGrid->mSelectCupSTable[cellIndices[5]].mVisible = 1;
            } else {
                if (gSelectCupGrid->mIndex == cupIndex && gSelectCupGrid->mHighlightShown != FALSE) {
                    gSelectCupGrid->mSelectCupSTable[cellIndices[2]].mVisible = 1;
                } else {
                    gSelectCupGrid->mSelectCupSTable[cellIndices[1]].mVisible = 1;
                }
                gSelectCupGrid->mSelectCupSTable[cellIndices[4]].mVisible = 1;
            }
            if (gSelectCupGrid->mMode == SELECT_CUP_GRID_MODE_MULTI_SIMPLE) {
                gSelectCupGrid->mSelectCupSTable[cellIndices[5]].mVisible = visible;
            }
        }
    }
}

#ifdef PLATFORM_PORT
#include "Main/System/archive_slots.h"
#include "Main/Race/graphic_file_loaders_and_matrix2x2.h"
#include "Main/Graphics/font_and_player_character.h"
#include "print_memory_multibyte_write.h"
void port_log(const char *fmt, ...);
#define PORT_CUP_THUMB_W 80 // as in port/platform/frame.h
#define PORT_CUP_THUMB_H 88
// One screen (the renderer's menus as one wide screen): the pictures of the four courses of the chosen cup, side by
// side like the course list, decoded from the files the top screen shows one of (frame.c hands them to the renderer).
extern u16 g_port_cup_thumbs[4][PORT_CUP_THUMB_W * PORT_CUP_THUMB_H];
extern u32 g_port_cup_thumb_count, g_port_cup_thumb_seq;
extern s32 gCupPictureNitroOrRetroTable[], gCupPictureNumberTable[];
extern char gCupPictureRetro[], gCupPictureNitro[], gCupPicturePrefix[];
static void PortDecodeCupThumb(s32 course, u16 *out) {
    static u32 nclrFile[0x228 / 4], ncgrFile[0x2000 / 4], nscrFile[0x900 / 4];
    static const char *suffix[3] = {"_m_b.NCLR", "_m_b.NCGR", "_m_picture.NSCR"};
    void *files[3] = {nclrFile, ncgrFile, nscrFile};
    u32 sizes[3] = {sizeof(nclrFile), sizeof(ncgrFile), sizeof(nscrFile)};
    char path[0x100];
    for (s32 i = 0; i < 3; i++) {
        snprintf(path, sizeof(path), "%s%s%02d%s", gCupPicturePrefix,
                 gCupPictureNitroOrRetroTable[course * 2] == 0 ? gCupPictureNitro : gCupPictureRetro,
                 gCupPictureNumberTable[course * 2], suffix[i]);
        if (!ReadWholeFile(path, files[i], sizes[i])) return;
    }
    Nclr *nclr;
    Ncgr *ncgr;
    Nscr *nscr;
    LoadNclrData(&nclr, nclrFile);
    LoadNcgrData(&ncgr, ncgrFile);
    LoadNscrData(&nscr, nscrFile);
    const u16 *pal = nclr->mData;
    const u8 *chars = (const u8 *) ncgr->mData;
    u32 charBytes = ncgr->mDataSize;
    BOOL bpp8 = *(const u32 *) ncgr->mUnk_04 == 4;
    u32 tileBytes = bpp8 ? 64 : 32;
    u32 mapW = *(const u16 *) &nscr->mUnk_00[0] / 8, mapH = *(const u16 *) &nscr->mUnk_00[2] / 8;
    const u16 *map = nscr->mData;
    // The picture's part of the map: the entries with a tile other than the first (empty) one.
    s32 x0 = mapW, y0 = mapH, x1 = -1, y1 = -1;
    for (u32 ty = 0; ty < mapH; ty++) {
        for (u32 tx = 0; tx < mapW; tx++) {
            if ((map[ty * mapW + tx] & 0x3ff) == 0) continue;
            if ((s32) tx < x0) x0 = tx;
            if ((s32) ty < y0) y0 = ty;
            if ((s32) tx > x1) x1 = tx;
            if ((s32) ty > y1) y1 = ty;
        }
    }
    static s32 logged;
    if (logged++ < 4) port_log("cup thumbs: map %ux%u tiles, picture %d,%d-%d,%d, %s, chars %u", mapW, mapH, x0, y0, x1, y1,
                               bpp8 ? "8bpp" : "4bpp", charBytes);
    if (x1 < 0) return;
    for (s32 y = 0; y < PORT_CUP_THUMB_H; y++) {
        for (s32 x = 0; x < PORT_CUP_THUMB_W; x++) {
            s32 tx = x0 + x / 8, ty = y0 + y / 8;
            u16 color = 0;
            if (tx <= x1 && ty <= y1) {
                u16 e = map[ty * mapW + tx];
                u32 tile = e & 0x3ff;
                s32 px = x & 7, py = y & 7;
                if (e & 0x400) px = 7 - px;
                if (e & 0x800) py = 7 - py;
                u32 at = tile * tileBytes, index;
                if (bpp8) {
                    index = at + py * 8 + px < charBytes ? chars[at + py * 8 + px] : 0;
                } else {
                    u8 b = at + py * 4 + px / 2 < charBytes ? chars[at + py * 4 + px / 2] : 0;
                    index = (px & 1) ? b >> 4 : b & 15;
                    if (index) index += (e >> 12) * 16;
                }
                color = (u16) (pal[index] | 0x8000); // the picture's empty pixels in its first colour
            }
            out[y * PORT_CUP_THUMB_W + x] = color;
        }
    }
}
static void PortUpdateCupThumbs(void) {
    static s32 shownCup = -1;
    s32 cup = PortShowsExtraCup() || gPortExtraPage >= 2 || gBootInfo->mBootType == BOOT_TYPE_MULTIBOOT ? -1 : gSelectCupGrid->mIndex;
    if (cup == shownCup) return;
    shownCup = cup;
    g_port_cup_thumb_count = 0;
    if (cup >= 0 && cup < 8) {
        for (s32 i = 0; i < 4; i++) PortDecodeCupThumb(gSelectCupGridCourseIds[cup][i], g_port_cup_thumbs[i]);
        g_port_cup_thumb_count = 4;
    }
    g_port_cup_thumb_seq++;
}

// A question is open on the touch screen (OK / back, or leaving).
int PortSelectCupGridDialog(void) {
    return gSelectCupGrid && gSelectCupGrid->mState >= SELECT_CUP_GRID_STATE_WAIT_CONFIRM_OPEN &&
           gSelectCupGrid->mState <= SELECT_CUP_GRID_STATE_WAIT_EXIT_ANSWER;
}
#endif

void RequestSelectCupGridCupPicture(void) {
#ifdef PLATFORM_PORT
    PortUpdateCupThumbs();
    if (gPortExtraPage >= 2 && PortCtgpCupAt(gSelectCupGrid->mIndex) >= 0 && gBootInfo->mBootType != BOOT_TYPE_MULTIBOOT) {
        // CTGP Nitro's cups: the mod's picture of the course (issue #117)
        extern void PortQueueCtgpCupPicture(int file);
        PortQueueCtgpCupPicture(
            gPortCtgpCupCourses[PortCtgpCupAt(gSelectCupGrid->mIndex) * 4 + gSelectCupGrid->mShownCourseIndex]);
        gSelectCupGrid->mCupPicturePending = TRUE;
        return;
    }
    if (PortShowsExtraCup() || gPortExtraPage >= 2) return; // no pictures of these courses
#endif
    if (gBootInfo->mBootType != BOOT_TYPE_MULTIBOOT) {
        TrySetCupPictureIndexAndQueueLoads(
            gSelectCupGridCourseIds[gSelectCupGrid->mIndex][gSelectCupGrid->mShownCourseIndex]);
        gSelectCupGrid->mCupPicturePending = TRUE;
    }
}

void SetupSelectCupGridIndex(void) {
    u32 value;
    s32 recordSlot;
    s32 grade;
    s32 courseIndex;
    const u16 *cellIndexCursor;
    s32 cellIndex;
    SelectCupGrid *grid;
    u32 engineOrMirrorSlot;

    value = 0;
    if (gBootInfo->mBootType == BOOT_TYPE_MULTIBOOT) {
        return;
    }
    QueueSelectCupNameM(gSelectCupGrid->mIndex, gSelectCupGrid->mSelectCupMNcer, gSelectCupGrid->mSelectCupMBncl, 0x13,
                        value);
    cellIndex = 0;
    for (courseIndex = 0; courseIndex < 4; courseIndex++) {
        grid = gSelectCupGrid;
        PrintLabelLayoutTextNoFixedAdvance(
            cellIndex, gSelectCupGridCourseLabelIndices[courseIndex], gSelectCupGrid->mSelectCupMBnll,
#ifdef PLATFORM_PORT
            PortShowsExtraCup() ? (void *) PortExtraCourseName(PortShowsExtraCup(), courseIndex) :
            PortCtgpCupAt(grid->mIndex) >= 0
                ? GetBmgEntry(grid->mCommonMessages,
                              PortCtgpNameMessage(gPortCtgpCupCourses[PortCtgpCupAt(grid->mIndex) * 4 + courseIndex])) :
#endif
            GetBmgEntry(grid->mCommonMessages, gSelectCupGridCupMessageIndices[grid->mIndex][courseIndex]),
            grid->mSelectCupMBncl, grid->mSelectCupMTable);
    }
    for (cellIndex = 0, cellIndexCursor = gSelectCupGridRecordCells; cellIndex < 8; cellIndexCursor++, cellIndex++) {
        gSelectCupGrid->mSelectCupMTable[*cellIndexCursor].mVisible = 0;
    }
    for (courseIndex = 0; courseIndex < 4; courseIndex++) {
        gSelectCupGrid->mSelectCupMTable[gSelectCupGridTrophyCells[courseIndex]].mVisible = 0;
    }
#ifdef PLATFORM_PORT
    gSelectCupGrid->mSelectCupMTable[0x13].mVisible = !PortShowsExtraCup() && gPortExtraPage < 2; // the cup's name
    if (gSelectCupGrid->mMode == SELECT_CUP_GRID_MODE_SHOW_RECORDS && !PortShowsExtraCup() && gPortExtraPage < 2) {
#else
    if (gSelectCupGrid->mMode == SELECT_CUP_GRID_MODE_SHOW_RECORDS) {
#endif
        if (GetMirrorMode() != 0) {
            engineOrMirrorSlot = 3;
        } else {
            engineOrMirrorSlot = gSelectCupGridEngineSlots[GetEngineIndex()];
        }
        recordSlot = gSelectCupGridRecordEngineClasses[engineOrMirrorSlot];
        if (IsGrandPrixRecordFilled(gSelectCupGridCupIndices[gSelectCupGrid->mIndex], recordSlot) != 0) {
            grade = GetGrandPrixRecordGrade(gSelectCupGridCupIndices[gSelectCupGrid->mIndex], recordSlot);
            gSelectCupGrid->mSelectCupMTable[gSelectCupGridRecordCells[gSelectCupGridRecordCellSlots[grade]]].mVisible =
                1;
            switch (grade) {
                case 0:
                case 1:
                case 2:
                case 3:
                case 4:
                    value = gSelectCupGridTrophyCells[0];
                    break;
                case 5:
                    value = gSelectCupGridTrophyCells[1];
                    break;
                case 6:
                    value = gSelectCupGridTrophyCells[2];
                    break;
                case 7:
                    value = gSelectCupGridTrophyCells[3];
                    break;
            }
            gSelectCupGrid->mSelectCupMTable[value].mVisible = 1;
            grade = GetGrandPrixRecordCupRank(gSelectCupGridCupIndices[gSelectCupGrid->mIndex], recordSlot);
            grid = gSelectCupGrid;
            QueueTrophyIcon(gSelectCupGridCupIndices[grid->mIndex], grade, grid->mSelectCupMNcer, grid->mSelectCupMBncl,
                            value, 4, 0);
        }
    }
    RequestSelectCupGridCupPicture();
}

// Stores the cup at mIndex and the first course of that cup in the race setup record.
void SetCupFromSelectCupGrid(void) {
#ifdef PLATFORM_PORT
    gPortExtraCup = PortShowsExtraCup();
    gPortCtgpCup = PortCtgpCupAt(gSelectCupGrid->mIndex);
    if (gPortCtgpCup >= 0) { // a CTGP cup: in the slot's place, as the extra cups
        SetCupIndex(gSelectCupGrid->mIndex);
        SetCourseId(GetCupCourseId(gSelectCupGrid->mIndex, 0));
        return;
    }
    if (gPortExtraCup) {
        SetCupIndex(gSelectCupGrid->mIndex);
        SetCourseId(GetCupCourseId(gSelectCupGrid->mIndex, 0));
        return;
    }
#endif
    SetCupIndex(gSelectCupGridCupIndices[gSelectCupGrid->mIndex]);
    SetCourseId(gSelectCupGridFirstCourseIds[gSelectCupGrid->mIndex]);
}
#pragma thumb off

#pragma thumb on

u32 IsSelectCupGridIndexChangeRunning(void) {
    if (gSelectCupGrid->mIndexChangeTimer != 0) {
        return 1;
    }
    return 0;
}

#pragma thumb off

#pragma thumb on

void AdvanceSelectCupGridIndexChange(void) {
    u16 mainCellCount;
    s16 offsetY;
    int index;

    if (IsSelectCupGridIndexChangeRunning() != 0) {
        if (gSelectCupGrid->mIndexChangeTimer == MENU_INDEX_CHANGE_FRAMES) {
            gSelectCupGrid->mShownIndex = gSelectCupGrid->mIndex;
            SetupSelectCupGridIndex();
        } else if (gBootInfo->mBootType != BOOT_TYPE_MULTIBOOT) {
            mainCellCount = gSelectCupGrid->mSelectCupMBncl->mCount;
            offsetY = LookupIndexChangeOffset(MENU_INDEX_CHANGE_FRAMES - gSelectCupGrid->mIndexChangeTimer, 1);
            gSelectCupGrid->mBg0Offset = offsetY;
            gSelectCupGrid->mSelectCupMTable[19].mOffsetY = offsetY;
            gSelectCupGrid->mSelectCupMTable[2].mOffsetY = offsetY;
            gSelectCupGrid->mSelectCupMTable[1].mOffsetY = offsetY;
            gSelectCupGrid->mSelectCupMTable[0].mOffsetY = offsetY;
            for (index = 0; index < 8; index++) {
                gSelectCupGrid->mSelectCupMTable[gSelectCupGridRecordCells[index]].mOffsetY = offsetY;
            }
            for (index = 0; index < 4; index++) {
                gSelectCupGrid->mSelectCupMTable[gSelectCupGridTrophyCells[index]].mOffsetY = offsetY;
            }
            for (index = 0; index < 4; index++) {
                gSelectCupGrid->mSelectCupMTable[gSelectCupGridCourseLabelCells[index]].mOffsetY = offsetY;
                gSelectCupGrid->mSelectCupMTable[mainCellCount + gSelectCupGridCourseLabelIndices[index]].mOffsetY =
                    offsetY;
            }
        }
        gSelectCupGrid->mIndexChangeTimer = gSelectCupGrid->mIndexChangeTimer - 1;
    } else if (gSelectCupGrid->mIndex != gSelectCupGrid->mShownIndex) {
        gSelectCupGrid->mIndexChangeTimer = MENU_INDEX_CHANGE_FRAMES;
    }
}

void UpdateSelectCupGridCourseCells(void) {
    int courseIndex;

    if (gBootInfo->mBootType != BOOT_TYPE_MULTIBOOT) {
        for (courseIndex = 0; courseIndex < 4; courseIndex++) {
            if (gSelectCupGrid->mShownCourseIndex == courseIndex) {
                gSelectCupGrid->mSelectCupMTable[gSelectCupGridCourseLabelCells[courseIndex]].mVisible = 1;
                SetLabelPaletteIndex(gSelectCupGridCourseLabelIndices[courseIndex], 0xe,
                                     gSelectCupGrid->mSelectCupMBnll, gSelectCupGrid->mSelectCupMTable,
                                     gSelectCupGrid->mSelectCupMBncl);
            } else {
                gSelectCupGrid->mSelectCupMTable[gSelectCupGridCourseLabelCells[courseIndex]].mVisible = 0;
                SetLabelPaletteIndex(gSelectCupGridCourseLabelIndices[courseIndex], 0xf,
                                     gSelectCupGrid->mSelectCupMBnll, gSelectCupGrid->mSelectCupMTable,
                                     gSelectCupGrid->mSelectCupMBncl);
            }
        }
    }
}

void AdvanceSelectCupGridShownCourse(void) {
    gSelectCupGrid->mShownCourseFrames = gSelectCupGrid->mShownCourseFrames + 1;
    if (gSelectCupGrid->mShownCourseFrames >= SELECT_CUP_GRID_COURSE_SHOW_FRAMES) {
        gSelectCupGrid->mShownCourseIndex = gSelectCupGrid->mShownCourseIndex + 1;
        if (gSelectCupGrid->mShownCourseIndex >= 4) {
            gSelectCupGrid->mShownCourseIndex = 0;
        }
        gSelectCupGrid->mShownCourseFrames = 0;
        RequestSelectCupGridCupPicture();
    }
}

void ResetSelectCupGridShownCourse(void) {
    gSelectCupGrid->mShownCourseIndex = 0;
    gSelectCupGrid->mShownCourseFrames = 0;
}

void RequestSelectCupGridWaitFade(void) {
    u16 mainCellCount;
    s32 offsetY;
    s32 offsetX;
    int index;
    int cellIndex;

    gSelectCupGrid->mNextState = SELECT_CUP_GRID_STATE_WAIT_FADE;
    gSelectCupGrid->mStateFrames = 0;
    if (gBootInfo->mBootType != BOOT_TYPE_MULTIBOOT) {
        mainCellCount = gSelectCupGrid->mSelectCupMBncl->mCount;
        if (GetPreviousMenuScreenNumber() == 0x18 || GetPreviousMenuScreenNumber() == 0xc) {
            offsetY = 0;
            gSelectCupGrid->mBg0Offset = offsetY;
            gSelectCupGrid->mSelectCupMTable[20].mOffsetY = offsetY;
            gSelectCupGrid->mSelectCupMTable[19].mOffsetY = offsetY;
            gSelectCupGrid->mSelectCupMTable[2].mOffsetY = offsetY;
            gSelectCupGrid->mSelectCupMTable[1].mOffsetY = offsetY;
            gSelectCupGrid->mSelectCupMTable[0].mOffsetY = offsetY;
            for (index = 0; index < 8; index++) {
                gSelectCupGrid->mSelectCupMTable[gSelectCupGridRecordCells[index]].mOffsetY = offsetY;
            }
            for (index = 0; index < 4; index++) {
                gSelectCupGrid->mSelectCupMTable[gSelectCupGridTrophyCells[index]].mOffsetY = offsetY;
            }
            for (index = 0; index < 4; index++) {
                gSelectCupGrid->mSelectCupMTable[gSelectCupGridCourseLabelCells[index]].mOffsetY = offsetY;
                gSelectCupGrid->mSelectCupMTable[mainCellCount + gSelectCupGridCourseLabelIndices[index]].mOffsetY =
                    offsetY;
            }
        } else {
            offsetY = -192;
            gSelectCupGrid->mBg0Offset = offsetY;
            gSelectCupGrid->mSelectCupMTable[20].mOffsetY = offsetY;
            gSelectCupGrid->mSelectCupMTable[19].mOffsetY = offsetY;
            gSelectCupGrid->mSelectCupMTable[2].mOffsetY = offsetY;
            gSelectCupGrid->mSelectCupMTable[1].mOffsetY = offsetY;
            gSelectCupGrid->mSelectCupMTable[0].mOffsetY = offsetY;
            for (index = 0; index < 8; index++) {
                gSelectCupGrid->mSelectCupMTable[gSelectCupGridRecordCells[index]].mOffsetY = offsetY;
            }
            for (index = 0; index < 4; index++) {
                gSelectCupGrid->mSelectCupMTable[gSelectCupGridTrophyCells[index]].mOffsetY = offsetY;
            }
            for (index = 0; index < 4; index++) {
                gSelectCupGrid->mSelectCupMTable[gSelectCupGridCourseLabelCells[index]].mOffsetY = offsetY;
                gSelectCupGrid->mSelectCupMTable[mainCellCount + gSelectCupGridCourseLabelIndices[index]].mOffsetY =
                    offsetY;
            }
        }
        offsetY = -192;
        gSelectCupGrid->mSelectCupMTable[20].mOffsetY = offsetY;
        offsetX = -224;
        gSelectCupGrid->mSelectCupSTable[0].mOffsetX = offsetX;
        gSelectCupGrid->mSelectCupSTable[1].mOffsetX = SELECT_CUP_GRID_OFFSCREEN_X;
        gSelectCupGrid->mSelectCupSTable[2].mOffsetX = offsetX;
        gSelectCupGrid->mSelectCupSTable[3].mOffsetX = SELECT_CUP_GRID_OFFSCREEN_X;
        for (index = 0; index < 4; index++) {
            for (cellIndex = 0; cellIndex < 6; cellIndex++) {
                gSelectCupGrid->mSelectCupSTable[gSelectCupGridCupCellIndices[index][cellIndex]].mOffsetX = offsetX;
            }
        }
        for (index = 4; index < 8; index++) {
            for (cellIndex = 0; cellIndex < 6; cellIndex++) {
                gSelectCupGrid->mSelectCupSTable[gSelectCupGridCupCellIndices[index][cellIndex]].mOffsetX =
                    SELECT_CUP_GRID_OFFSCREEN_X;
            }
        }
    }
}

void RequestSelectCupGridSlideIn(void) {
    gSelectCupGrid->mNextState = SELECT_CUP_GRID_STATE_SLIDE_IN;
    gSelectCupGrid->mStateFrames = 0;
}

void RequestSelectCupGridWaitReturn(void) {
    gSelectCupGrid->mNextState = SELECT_CUP_GRID_STATE_WAIT_RETURN;
    gSelectCupGrid->mStateFrames = 0;
    RequestSelectReturnSlideIn();
}

void RequestSelectCupGridChoose(void) {
    gSelectCupGrid->mNextState = SELECT_CUP_GRID_STATE_CHOOSE;
    gSelectCupGrid->mStateFrames = 0;
}

void RequestSelectCupGridWaitChosen(void) {
    gSelectCupGrid->mNextState = SELECT_CUP_GRID_STATE_WAIT_CHOSEN;
    gSelectCupGrid->mStateFrames = 0;
    if (gBootInfo->mBootType != BOOT_TYPE_MULTIBOOT) {
        NNS_SndArcPlayerStartSeqArc(&gSharedSeqHandle, 0, 5);
    }
}

void RequestSelectCupGridWaitConfirmOpen(void) {
    void *firstChoiceText;

    gSelectCupGrid->mNextState = SELECT_CUP_GRID_STATE_WAIT_CONFIRM_OPEN;
    gSelectCupGrid->mStateFrames = 0;
    firstChoiceText = GetBmgEntry(gSelectCupGrid->mCommonMessages, 4);
    StartSelectChoises(firstChoiceText, GetBmgEntry(gSelectCupGrid->mCommonMessages, 2), 0);
}

#pragma thumb off

#pragma thumb on

void RequestSelectCupGridWaitConfirmChoices(void) {
    gSelectCupGrid->mNextState = SELECT_CUP_GRID_STATE_WAIT_CONFIRM_CHOICES;
    gSelectCupGrid->mStateFrames = 0;
    SetSelectChoisesSoundId(0, 7);
    SetSelectChoisesSoundId(1, 0x10);
    SetSelectChoisesSoundId(0xffffffff, 0x10);
}

#pragma thumb off

#pragma thumb on

void RequestSelectCupGridWaitConfirmAnswer(void) {
    gSelectCupGrid->mNextState = SELECT_CUP_GRID_STATE_WAIT_CONFIRM_ANSWER;
    gSelectCupGrid->mStateFrames = 0;
    RequestSelectChoisesHidden();
}

void RequestSelectCupGridWaitExitOpen(void) {
    void *firstChoiceText;

    gSelectCupGrid->mNextState = SELECT_CUP_GRID_STATE_WAIT_EXIT_OPEN;
    gSelectCupGrid->mStateFrames = 0;
    if (gBootInfo->mBootType == BOOT_TYPE_MULTIBOOT) {
        firstChoiceText = GetBmgEntry(gSelectCupGrid->mCommonMessages, 0x5d);
        StartSelectChoises(firstChoiceText, GetBmgEntry(gSelectCupGrid->mCommonMessages, 0x5f), 0);
    } else {
        firstChoiceText = GetBmgEntry(gSelectCupGrid->mMenuMessages, 0x14);
        StartSelectChoises(firstChoiceText, GetBmgEntry(gSelectCupGrid->mMenuMessages, 0x15), 0);
    }
}

#pragma thumb off

#pragma thumb on

void RequestSelectCupGridWaitExitChoices(void) {
    gSelectCupGrid->mNextState = SELECT_CUP_GRID_STATE_WAIT_EXIT_CHOICES;
    gSelectCupGrid->mStateFrames = 0;
    SetSelectChoisesSoundId(0, 5);
    SetSelectChoisesSoundId(1, 0xf);
    SetSelectChoisesSoundId(0xffffffff, 0x10);
}

#pragma thumb off

#pragma thumb on

void RequestSelectCupGridWaitExitAnswer(void) {
    gSelectCupGrid->mNextState = SELECT_CUP_GRID_STATE_WAIT_EXIT_ANSWER;
    gSelectCupGrid->mStateFrames = 0;
    RequestSelectChoisesHidden();
}

void RequestSelectCupGridSlideOut(void) {
    gSelectCupGrid->mNextState = SELECT_CUP_GRID_STATE_SLIDE_OUT;
    gSelectCupGrid->mStateFrames = 0;
}

void InitSelectCupGrid(void *heap, void *mainOam, void *subOam, s32 mode) {
    s32 remainingSize;
    int index;

    reg_G2_BG0CNT = (reg_G2_BG0CNT & ~REG_G2_BG0CNT_PRIORITY_MASK) | 1;
    reg_G2_BG0CNT = (reg_G2_BG0CNT & (REG_G2_BG0CNT_PRIORITY_MASK | REG_G2_BG0CNT_MOSAIC_MASK)) | 0x9004;
    if (GetPreviousMenuScreenNumber() != 0x18 && GetPreviousMenuScreenNumber() != 0xc) {
        reg_GX_DISPCNT = (reg_GX_DISPCNT & ~REG_GX_DISPCNT_DISPLAY_MASK) | 0x1800;
    }
    heap = CreateFrmHeapFromMaxFree(heap);
#ifdef PLATFORM_PORT
    gPortExtraCup = 0;
    gPortCtgpCup = -1;
    gPortCtgpCourse = 0;
    gPortExtraPage = 0; // the screen opens on the usual page
#endif
    gSelectCupGrid = HeapAlloc(heap, sizeof(*gSelectCupGrid));
    gSelectCupGrid->mHeap = heap;
    gSelectCupGrid->mState = SELECT_CUP_GRID_STATE_WAIT_FADE;
    gSelectCupGrid->mIndex = gSelectCupGridIndicesByCup[GetCupIndex()];
    gSelectCupGrid->mHighlightShown = TRUE;
    gSelectCupGrid->mIndexChangeTimer = 0;
    gSelectCupGrid->mMode = mode;
    gSelectCupGrid->mShownIndex = gSelectCupGrid->mIndex;
    gSelectCupGrid->mCupPicturePending = FALSE;
    gSelectCupGrid->mMainOam = mainOam;
    gSelectCupGrid->mSubOam = subOam;
    gSelectCupGrid->mResult = 0;
    ResetSelectCupGridShownCourse();
    RefreshSelectCupGridCupsEnabled();
    LocateAndQueueSelectCupGrid();
    if (GetPreviousMenuScreenNumber() != 0x18 && GetPreviousMenuScreenNumber() != 0xc) {
        ResetOamLists(gSelectCupGrid->mMainOam, gSelectCupGrid->mSubOam);
    }
    gSelectCupGrid->mCommonMessages = FindFileInLoadedArchives("common.bmg");
    if (gBootInfo->mBootType != BOOT_TYPE_MULTIBOOT) {
        gSelectCupGrid->mMenuMessages = FindSceneFile("menu.bmg");
        InitLayoutTable(gSelectCupGrid->mHeap, gSelectCupGrid->mSelectCupMBncl, gSelectCupGrid->mSelectCupMBnll,
                        &gSelectCupGrid->mSelectCupMTable);
        InitLayoutTable(gSelectCupGrid->mHeap, gSelectCupGrid->mSelectCupSBncl, NULL,
                        &gSelectCupGrid->mSelectCupSTable);
        remainingSize = 0x8000;
        for (index = 0; index < 4; index++) {
            remainingSize -= InitLabelCanvas(
                gSelectCupGrid->mHeap, gSelectCupGridCourseLabelIndices[index], gSelectCupGrid->mSelectCupMBnll,
                gSelectCupGridCourseLabelWidths[index], gSelectCupGridCourseLabelHeights[index],
                gSelectCupGridCourseLabelCells[index], gSelectCupGrid->mSelectCupMNcer, gSelectCupGrid->mSelectCupMBncl,
                gSelectCupGrid->mSelectCupMTable, remainingSize);
        }
        CreateSelectCupNameM(gSelectCupGrid->mHeap);
        CreateCommonCupMark(gSelectCupGrid->mHeap);
        CreateTrophyIcon(gSelectCupGrid->mHeap);
    } else {
        InitSelectRaceRuleWait(gSelectCupGrid->mHeap, gSelectCupGrid->mSubOam);
        if (GetPreviousMenuScreenNumber() != 0xc) {
            SlideInSelectRaceRuleWait();
        } else {
            PlaceSelectRaceRuleWait();
        }
    }
    InitSelectCupGridCells();
    SetupSelectCupGridIndex();
    RequestSelectCupGridWaitFade();
    FrmHeapShrinkInParent(gSelectCupGrid->mHeap);
    if (gStartupWork->mConnectionKind == CONNECTION_KIND_WL_MENU) {
        ClearSelectReturnDisplayBitOn();
    }
}

void ReleaseSelectCupGrid(void) {
    if ((gSelectCupGrid->mMode == SELECT_CUP_GRID_MODE_SHOW_RECORDS &&
         gSelectCupGrid->mResult == MENU_SCREEN_RESULT_NEXT) ||
        gSelectCupGrid->mResult == MENU_SCREEN_RESULT_BACK) {
        reg_GX_DISPCNT = (reg_GX_DISPCNT & ~REG_GX_DISPCNT_DISPLAY_MASK) | 0x1800;
    }
    if (gBootInfo->mBootType != BOOT_TYPE_MULTIBOOT) {
        ClearSelectCupNameMPointer();
        ClearCupMarkPointer();
        ClearTrophyIconPointer();
    } else {
        ClearSelectRaceRuleWaitPointer();
    }
    HeapDestroy(gSelectCupGrid->mHeap);
    gSelectCupGrid = NULL;
}

#pragma thumb off

#pragma thumb on

void AdvanceSelectCupGridWaitFade(void) {
    int fadesClear;
    fadesClear = AreBrightnessFadesClear();
    if (fadesClear != 0) {
        RequestSelectCupGridSlideIn();
    }
}

#pragma thumb off

#pragma thumb on

void AdvanceSelectCupGridSlideIn(void) {
    u16 mainCellCount;
    s16 offsetX;
    s16 offsetY;
    s16 negatedOffsetX;
    int index;
    int cellIndex;

    gSelectCupGrid->mStateFrames = gSelectCupGrid->mStateFrames + 1;
    if (gBootInfo->mBootType != BOOT_TYPE_MULTIBOOT) {
        mainCellCount = gSelectCupGrid->mSelectCupMBncl->mCount;
        offsetX = InterpolateS16(1, SELECT_CUP_GRID_OFFSCREEN_X, 0, gSelectCupGrid->mStateFrames,
                                 SELECT_CUP_GRID_SLIDE_STEPS);
        offsetY = InterpolateS16(1, -192, 0, gSelectCupGrid->mStateFrames, SELECT_CUP_GRID_SLIDE_STEPS);
        if (GetPreviousMenuScreenNumber() != 0x18 && GetPreviousMenuScreenNumber() != 0xc) {
            gSelectCupGrid->mBg0Offset = offsetY;
            gSelectCupGrid->mSelectCupMTable[19].mOffsetY = offsetY;
            gSelectCupGrid->mSelectCupMTable[2].mOffsetY = offsetY;
            gSelectCupGrid->mSelectCupMTable[1].mOffsetY = offsetY;
            gSelectCupGrid->mSelectCupMTable[0].mOffsetY = offsetY;
            for (index = 0; index < 8; index++) {
                gSelectCupGrid->mSelectCupMTable[gSelectCupGridRecordCells[index]].mOffsetY = offsetY;
            }
            for (index = 0; index < 4; index++) {
                gSelectCupGrid->mSelectCupMTable[gSelectCupGridTrophyCells[index]].mOffsetY = offsetY;
            }
            for (index = 0; index < 4; index++) {
                gSelectCupGrid->mSelectCupMTable[gSelectCupGridCourseLabelCells[index]].mOffsetY = offsetY;
                gSelectCupGrid->mSelectCupMTable[mainCellCount + gSelectCupGridCourseLabelIndices[index]].mOffsetY =
                    offsetY;
            }
        }
        gSelectCupGrid->mSelectCupMTable[20].mOffsetY = offsetY;
        negatedOffsetX = -offsetX;
        gSelectCupGrid->mSelectCupSTable[0].mOffsetX = negatedOffsetX;
        gSelectCupGrid->mSelectCupSTable[1].mOffsetX = offsetX;
        gSelectCupGrid->mSelectCupSTable[2].mOffsetX = negatedOffsetX;
        gSelectCupGrid->mSelectCupSTable[3].mOffsetX = offsetX;
        for (index = 0; index < 4; index++) {
            for (cellIndex = 0; cellIndex < 6; cellIndex++) {
                gSelectCupGrid->mSelectCupSTable[gSelectCupGridCupCellIndices[index][cellIndex]].mOffsetX = -offsetX;
            }
        }
        for (index = 4; index < 8; index++) {
            for (cellIndex = 0; cellIndex < 6; cellIndex++) {
                gSelectCupGrid->mSelectCupSTable[gSelectCupGridCupCellIndices[index][cellIndex]].mOffsetX = offsetX;
            }
        }
    }
    if (gSelectCupGrid->mStateFrames >= SELECT_CUP_GRID_SLIDE_STEPS) {
        RequestSelectCupGridWaitReturn();
    }
}

#pragma thumb off

#pragma thumb on

void AdvanceSelectCupGridWaitReturn(void) {
    int isReturnShownNoRequest;
    isReturnShownNoRequest = IsSelectReturnShownNoRequest();
    if (isReturnShownNoRequest != 0) {
        RequestSelectCupGridChoose();
    }
}

#pragma thumb off

#pragma thumb on

void AdvanceSelectCupGridChoose(void) {
    InputSlotIndex inputIndex;
    s32 touchedRectIndex;
    s32 neighborIndex;
    s32 touchedCupIndex;
    int pressedFlag;
    int releasedFlag;
    u16 pressedBits;
    InputSlotAtHasPair *hasPairSlot;
    InputSlot *inputSlot;

    touchedRectIndex = -1;
    inputIndex = INPUT_SLOT_PAD_OR_PARTICIPANT;
    AdvanceSelectCupGridIndexChange();
    AdvanceSelectCupGridShownCourse();
    pressedFlag = 0;
    releasedFlag = 0;
    hasPairSlot = &gInputHasPairs[inputIndex];
    pressedBits = gInputHasPairs[inputIndex].mHasPair;
    if (pressedBits == 0 && gInputNoPairCounts[inputIndex].mNoPairCount < INPUT_PAIR_LOSS_SAMPLES) {
        releasedFlag = 1;
    }
    if (releasedFlag == 0 && gInputPrevHasPairs[inputIndex].mPrevHasPair == 0 && pressedBits != 0) {
        pressedFlag = 1;
    }
    if (pressedFlag != 0) {
        touchedRectIndex = RectTableFindContaining(gSelectCupGrid->mSelectCupSBnbl, gInputPairXs[inputIndex].mPairX,
                                                   gInputPairYs[inputIndex].mPairY);
    }
#ifdef PLATFORM_PORT
    // The extra page by touch too (phones show no R in menus): the "RETRO GRAND PRIX" label.
    if (pressedFlag != 0 && (touchedRectIndex < 0 || touchedRectIndex > 7) && PortExtraPageAllowed()) {
        s32 touchX = gInputPairXs[inputIndex].mPairX, touchY = gInputPairYs[inputIndex].mPairY;
        if (touchY >= 84 && touchY < 106 && touchX >= 50 && touchX < 200) {
            PortToggleExtraPage();
            return;
        }
    }
#endif
    inputSlot = &gInputSlots[inputIndex];
    if ((u16) (gInputSlots[inputIndex].mPressedBits & PAD_KEY_B) != 0) {
        goto runReturnRequest;
    }
    pressedFlag = 0;
    releasedFlag = 0;
    pressedBits = hasPairSlot->mHasPair;
    if (pressedBits == 0 && gInputNoPairCounts[inputIndex].mNoPairCount < INPUT_PAIR_LOSS_SAMPLES) {
        releasedFlag = 1;
    }
    if (releasedFlag == 0 && gInputPrevHasPairs[inputIndex].mPrevHasPair == 0 && pressedBits != 0) {
        pressedFlag = 1;
    }
    if (pressedFlag == 0) {
        goto checkCupTouch;
    }
    if (IsSelectReturnShownNoRequestAndInRect(gInputPairXs[inputIndex].mPairX,
                                                        gInputPairYs[inputIndex].mPairY) == FALSE) {
        goto checkCupTouch;
    }
runReturnRequest:
    if (IsSelectCupGridIndexChangeRunning() != 0) {
        return;
    }
    SetSelectReturnSoundId(0xe);
    switch (gSelectCupGrid->mMode) {
        case SELECT_CUP_GRID_MODE_SHOW_RECORDS:
        case SELECT_CUP_GRID_MODE_NO_RECORDS:
            RequestSelectCupGridSlideOut();
            gSelectCupGrid->mResult = MENU_SCREEN_RESULT_BACK;
            RequestSelectReturnPressWithSound(0);
            return;
        case SELECT_CUP_GRID_MODE_NO_CONNECTION:
        case SELECT_CUP_GRID_MODE_MULTI_SIMPLE:
        case SELECT_CUP_GRID_MODE_MULTI_OTHER:
            if (gMenuShared->mMenuEntryKind == MENU_ENTRY_COURSE_SELECT ||
                gMenuShared->mMenuEntryKind == MENU_ENTRY_MISSION_SELECT) {
                RequestSelectCupGridWaitExitOpen();
                if (gBootInfo->mBootType == BOOT_TYPE_MULTIBOOT) {
                    SetSelectReturnSoundId(-1);
                }
                RequestSelectReturnPressWithSound(0);
                return;
            }
            RequestSelectCupGridSlideOut();
            gSelectCupGrid->mResult = MENU_SCREEN_RESULT_BACK;
            if (gSelectCupGrid->mMode != SELECT_CUP_GRID_MODE_NO_CONNECTION) {
                RequestSelectReturnPressWithSound(1);
                if (gBootInfo->mBootType == BOOT_TYPE_MULTIBOOT) {
                    SlideOutSelectRaceRuleWait();
                }
            } else {
                RequestSelectReturnPressWithSound(0);
            }
            return;
    }
    return;
checkCupTouch:
    if ((u32) touchedRectIndex <= 7) {
        touchedCupIndex = gSelectCupGridRectCupIndices[touchedRectIndex];
        if (gSelectCupGrid->mCupsEnabled[touchedCupIndex] == 0) {
            if (gBootInfo->mBootType != BOOT_TYPE_MULTIBOOT) {
                NNS_SndArcPlayerStartSeqArc(&gSharedSeqHandle, 0, 0x16);
            }
            return;
        }
        if (gSelectCupGrid->mIndex == touchedCupIndex) {
            gSelectCupGrid->mHighlightShown = FALSE;
        }
        gSelectCupGrid->mIndex = touchedCupIndex;
        RequestSelectCupGridWaitChosen();
        return;
    }
#ifdef PLATFORM_PORT
    if ((u16) (inputSlot->mPressedBits & PAD_KEY_R) != 0 && PortExtraPageAllowed()) {
        PortToggleExtraPage();
        return;
    }
#endif
    if ((u16) (inputSlot->mPressedBits & PAD_KEY_A) != 0) {
        RequestSelectCupGridWaitChosen();
        gSelectCupGrid->mHighlightShown = FALSE;
        return;
    }
    if (GetNewOrRepeatBits(8, PAD_KEY_UP) != 0) {
        releasedFlag = gSelectCupGrid->mIndex;
        pressedFlag = gSelectCupGridUpOffsets[releasedFlag];
        if (pressedFlag != 0) {
            neighborIndex = releasedFlag + pressedFlag;
            if (gSelectCupGrid->mCupsEnabled[neighborIndex] != 0) {
                gSelectCupGrid->mIndex = neighborIndex;
                ResetSelectCupGridShownCourse();
                if (gBootInfo->mBootType != BOOT_TYPE_MULTIBOOT) {
                    NNS_SndArcPlayerStartSeqArc(&gSharedSeqHandle, 0, 0);
                }
            }
        }
    } else if (GetNewOrRepeatBits(8, PAD_KEY_DOWN) != 0) {
        releasedFlag = gSelectCupGrid->mIndex;
        pressedFlag = gSelectCupGridDownOffsets[releasedFlag];
        if (pressedFlag != 0) {
            neighborIndex = releasedFlag + pressedFlag;
            if (gSelectCupGrid->mCupsEnabled[neighborIndex] != 0) {
                gSelectCupGrid->mIndex = neighborIndex;
                ResetSelectCupGridShownCourse();
                if (gBootInfo->mBootType != BOOT_TYPE_MULTIBOOT) {
                    NNS_SndArcPlayerStartSeqArc(&gSharedSeqHandle, 0, 0);
                }
            }
        }
    } else if (GetNewOrRepeatBits(8, PAD_KEY_LEFT) != 0) {
        releasedFlag = gSelectCupGrid->mIndex;
        pressedFlag = gSelectCupGridLeftOffsets[releasedFlag];
        if (pressedFlag != 0) {
            neighborIndex = releasedFlag + pressedFlag;
            if (gSelectCupGrid->mCupsEnabled[neighborIndex] != 0) {
                gSelectCupGrid->mIndex = neighborIndex;
                ResetSelectCupGridShownCourse();
                if (gBootInfo->mBootType != BOOT_TYPE_MULTIBOOT) {
                    NNS_SndArcPlayerStartSeqArc(&gSharedSeqHandle, 0, 0);
                }
            }
        }
    } else if (GetNewOrRepeatBits(8, PAD_KEY_RIGHT) != 0) {
        releasedFlag = gSelectCupGrid->mIndex;
        pressedFlag = gSelectCupGridRightOffsets[releasedFlag];
        if (pressedFlag != 0) {
            neighborIndex = releasedFlag + pressedFlag;
            if (gSelectCupGrid->mCupsEnabled[neighborIndex] != 0) {
                gSelectCupGrid->mIndex = neighborIndex;
                ResetSelectCupGridShownCourse();
                if (gBootInfo->mBootType != BOOT_TYPE_MULTIBOOT) {
                    NNS_SndArcPlayerStartSeqArc(&gSharedSeqHandle, 0, 0);
                }
            }
        }
    }
}

void AdvanceSelectCupGridWaitChosen(void) {
    AdvanceSelectCupGridIndexChange();
    AdvanceSelectCupGridShownCourse();
    if (gSelectCupGrid->mStateFrames == SELECT_CUP_GRID_HIGHLIGHT_STEP) {
        gSelectCupGrid->mHighlightShown = TRUE;
    }
    gSelectCupGrid->mStateFrames = gSelectCupGrid->mStateFrames + 1;
    if (gSelectCupGrid->mStateFrames >= SELECT_CUP_GRID_SLIDE_STEPS && IsSelectCupGridIndexChangeRunning() == 0) {
        if (gSelectCupGrid->mMode == SELECT_CUP_GRID_MODE_SHOW_RECORDS) {
            RequestSelectCupGridWaitConfirmOpen();
            return;
        }
        SetCupFromSelectCupGrid();
        gSelectCupGrid->mResult = MENU_SCREEN_RESULT_NEXT;
        RequestSelectCupGridSlideOut();
    }
}

#pragma thumb off

#pragma thumb on

void AdvanceSelectCupGridWaitConfirmOpen(void) {
    int isChooseNoRequest;
    AdvanceSelectCupGridShownCourse();
    isChooseNoRequest = IsSelectChoisesChooseNoRequest();
    if (isChooseNoRequest != 0) {
        RequestSelectCupGridWaitConfirmChoices();
    }
}

void AdvanceSelectCupGridWaitConfirmChoices(void) {
    int isDone;
    AdvanceSelectCupGridShownCourse();
    isDone = GetSelectChoisesDone();
    if (isDone != 0) {
        RequestSelectCupGridWaitConfirmAnswer();
    }
}

#pragma thumb off

#pragma thumb on

void AdvanceSelectCupGridWaitConfirmAnswer(void) {
    s32 choiceIndex;

    AdvanceSelectCupGridShownCourse();
    if (IsSelectChoisesHiddenNoRequest() != 0) {
        choiceIndex = GetSelectChoisesIndex();
        switch (choiceIndex) {
            case 0:
                SetCupFromSelectCupGrid();
                gSelectCupGrid->mResult = MENU_SCREEN_RESULT_NEXT;
                RequestSelectCupGridSlideOut();
                RequestSelectReturnSlideOut();
                break;
            case -1:
            case 1:
                RequestSelectCupGridChoose();
                break;
        }
    }
}

#pragma thumb off

#pragma thumb on

void AdvanceSelectCupGridWaitExitOpen(void) {
    int isChooseNoRequest;
    AdvanceSelectCupGridShownCourse();
    isChooseNoRequest = IsSelectChoisesChooseNoRequest();
    if (isChooseNoRequest != 0) {
        RequestSelectCupGridWaitExitChoices();
    }
}

#pragma thumb off

#pragma thumb on

void AdvanceSelectCupGridWaitExitChoices(void) {
    s32 choiceIndex;

    AdvanceSelectCupGridShownCourse();
    if (GetSelectChoisesDone() != 0) {
        RequestSelectCupGridWaitExitAnswer();
        if (gBootInfo->mBootType == BOOT_TYPE_MULTIBOOT) {
            choiceIndex = GetSelectChoisesIndex();
            switch (choiceIndex) {
                case -1:
                case 0:
                    break;
                case 1:
                    NNS_SndArcPlayerStartSeqArc(&gSharedSeqHandle, 0, 0xf);
                    break;
            }
        }
    }
}

void AdvanceSelectCupGridWaitExitAnswer(void) {
    s32 choiceIndex;

    AdvanceSelectCupGridShownCourse();
    if (IsSelectChoisesHiddenNoRequest() != 0) {
        choiceIndex = GetSelectChoisesIndex();
        switch (choiceIndex) {
            case -1:
            case 0:
                RequestSelectCupGridChoose();
                break;
            case 1:
                gSelectCupGrid->mResult = MENU_SCREEN_RESULT_LEAVE;
                RequestSelectCupGridSlideOut();
                if (gBootInfo->mBootType == BOOT_TYPE_MULTIBOOT) {
                    SlideOutSelectRaceRuleWait();
                }
                break;
        }
    }
}

void AdvanceSelectCupGridSlideOut(void) {
    s16 offsetX;
    s16 offsetY;
    s16 negatedOffsetX;
    u16 mainCellCount;
    int index;
    int cellIndex;
    int labelIndex;

    gSelectCupGrid->mStateFrames = gSelectCupGrid->mStateFrames + 1;
    if (gBootInfo->mBootType != BOOT_TYPE_MULTIBOOT) {
        mainCellCount = gSelectCupGrid->mSelectCupMBncl->mCount;
        offsetX = InterpolateS16(1, 0, SELECT_CUP_GRID_OFFSCREEN_X, gSelectCupGrid->mStateFrames,
                                 SELECT_CUP_GRID_SLIDE_STEPS);
        offsetY = InterpolateS16(1, 0, -192, gSelectCupGrid->mStateFrames, SELECT_CUP_GRID_SLIDE_STEPS);
        if (gSelectCupGrid->mResult == MENU_SCREEN_RESULT_BACK || gSelectCupGrid->mResult == MENU_SCREEN_RESULT_LEAVE ||
            gSelectCupGrid->mMode == SELECT_CUP_GRID_MODE_SHOW_RECORDS) {
            gSelectCupGrid->mBg0Offset = offsetY;
            gSelectCupGrid->mSelectCupMTable[19].mOffsetY = offsetY;
            gSelectCupGrid->mSelectCupMTable[2].mOffsetY = offsetY;
            gSelectCupGrid->mSelectCupMTable[1].mOffsetY = offsetY;
            gSelectCupGrid->mSelectCupMTable[0].mOffsetY = offsetY;
            for (index = 0; index < 8; index++) {
                gSelectCupGrid->mSelectCupMTable[gSelectCupGridRecordCells[index]].mOffsetY = offsetY;
            }
            for (index = 0; index < 4; index++) {
                gSelectCupGrid->mSelectCupMTable[gSelectCupGridTrophyCells[index]].mOffsetY = offsetY;
            }
            for (index = 0; index < 4; index++) {
                gSelectCupGrid->mSelectCupMTable[gSelectCupGridCourseLabelCells[index]].mOffsetY = offsetY;
                gSelectCupGrid->mSelectCupMTable[mainCellCount + gSelectCupGridCourseLabelIndices[index]].mOffsetY =
                    offsetY;
            }
        }
        gSelectCupGrid->mSelectCupMTable[20].mOffsetY = offsetY;
        negatedOffsetX = -offsetX;
        gSelectCupGrid->mSelectCupSTable[0].mOffsetX = negatedOffsetX;
        gSelectCupGrid->mSelectCupSTable[1].mOffsetX = offsetX;
        gSelectCupGrid->mSelectCupSTable[2].mOffsetX = negatedOffsetX;
        gSelectCupGrid->mSelectCupSTable[3].mOffsetX = offsetX;
        for (index = 0; index < 4; index++) {
            for (cellIndex = 0; cellIndex < 6; cellIndex++) {
                gSelectCupGrid->mSelectCupSTable[gSelectCupGridCupCellIndices[index][cellIndex]].mOffsetX = -offsetX;
            }
        }
        for (index = 4; index < 8; index++) {
            for (cellIndex = 0; cellIndex < 6; cellIndex++) {
                gSelectCupGrid->mSelectCupSTable[gSelectCupGridCupCellIndices[index][cellIndex]].mOffsetX = offsetX;
            }
        }
    }
}

s32 AdvanceSelectCupGrid(void) {
    int rowIndex;
    int screenMapIndex;
    u16 *screenMap;

    gSelectCupGrid->mState = gSelectCupGrid->mNextState;
#ifdef PLATFORM_PORT
    PortPaintCtgpCupIcons();
#endif
    switch (gSelectCupGrid->mState) {
        case SELECT_CUP_GRID_STATE_WAIT_FADE:
            AdvanceSelectCupGridWaitFade();
            break;
        case SELECT_CUP_GRID_STATE_SLIDE_IN:
            AdvanceSelectCupGridSlideIn();
            break;
        case SELECT_CUP_GRID_STATE_WAIT_RETURN:
            AdvanceSelectCupGridWaitReturn();
            break;
        case SELECT_CUP_GRID_STATE_CHOOSE:
            AdvanceSelectCupGridChoose();
            break;
        case SELECT_CUP_GRID_STATE_WAIT_CHOSEN:
            AdvanceSelectCupGridWaitChosen();
            break;
        case SELECT_CUP_GRID_STATE_WAIT_CONFIRM_OPEN:
            AdvanceSelectCupGridWaitConfirmOpen();
            break;
        case SELECT_CUP_GRID_STATE_WAIT_CONFIRM_CHOICES:
            AdvanceSelectCupGridWaitConfirmChoices();
            break;
        case SELECT_CUP_GRID_STATE_WAIT_CONFIRM_ANSWER:
            AdvanceSelectCupGridWaitConfirmAnswer();
            break;
        case SELECT_CUP_GRID_STATE_WAIT_EXIT_OPEN:
            AdvanceSelectCupGridWaitExitOpen();
            break;
        case SELECT_CUP_GRID_STATE_WAIT_EXIT_CHOICES:
            AdvanceSelectCupGridWaitExitChoices();
            break;
        case SELECT_CUP_GRID_STATE_WAIT_EXIT_ANSWER:
            AdvanceSelectCupGridWaitExitAnswer();
            break;
        case SELECT_CUP_GRID_STATE_SLIDE_OUT:
            AdvanceSelectCupGridSlideOut();
            break;
    }
    UpdateSelectCupGridCupCells();
    UpdateSelectCupGridCourseCells();
    if (gBootInfo->mBootType != BOOT_TYPE_MULTIBOOT) {
        if (gSelectCupGrid->mCupPicturePending != FALSE && IsCupPictureReady() != FALSE) {
            screenMap = GetCupPictureNscrData();
            NNS_GfdRegisterNewVramTransferTask(VRAM_TARGET_ENGINE_A_BG_PALETTE, 0, GetCupPictureNclrData(), 0xe0);
            NNS_GfdRegisterNewVramTransferTask(VRAM_TARGET_ENGINE_A_BG0_TILES, 0x20, GetCupPictureNcgrData(), 0xdc0);
            for (rowIndex = 0; rowIndex < 11; rowIndex++) {
                screenMapIndex = (rowIndex + 8) * 0x20 + 0x16;
                NNS_GfdRegisterNewVramTransferTask(VRAM_TARGET_ENGINE_A_BG0_MAP, screenMapIndex * 2,
                                                   screenMap + screenMapIndex, 0x14);
            }
            gSelectCupGrid->mCupPicturePending = FALSE;
        }
        DrawLayoutTable(gSelectCupGrid->mSelectCupMBncl, gSelectCupGrid->mSelectCupMNcer,
                        gSelectCupGrid->mSelectCupMBnll, gSelectCupGrid->mMainOam, gSelectCupGrid->mSelectCupMTable);
        DrawLayoutTable(gSelectCupGrid->mSelectCupSBncl, gSelectCupGrid->mSelectCupSNcer, NULL, gSelectCupGrid->mSubOam,
                        gSelectCupGrid->mSelectCupSTable);
    } else {
        AdvanceSelectRaceRuleWait();
    }
    if (gSelectCupGrid->mState == SELECT_CUP_GRID_STATE_SLIDE_OUT &&
        gSelectCupGrid->mStateFrames >= SELECT_CUP_GRID_SLIDE_STEPS) {
        return gSelectCupGrid->mResult;
    }
    return 0;
}

#pragma thumb off

#pragma thumb on
void WriteSelectCupGridRegisters(void) {
    u32 scratchValue;
    u32 registerValue;
    u32 controlValue;
    scratchValue = gSelectCupGrid->mBg0Offset;
    scratchValue = 0u - (scratchValue);
    registerValue = (scratchValue << 16);
    scratchValue = 0x1ff0000u;
    registerValue = (registerValue) & (scratchValue);
    scratchValue = 0x4000010u;
    *(u32 *) ((scratchValue) + 0u) = registerValue;
    registerValue = 0x4000000u;
    controlValue = *(const u32 *) ((registerValue) + 0u);
    scratchValue = 0xffff1fffu;
    controlValue = (controlValue) & (scratchValue);
    *(u32 *) ((registerValue) + 0u) = controlValue;
}
#pragma thumb off
