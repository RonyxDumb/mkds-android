#include "Main/Menu/title_table_draw.h"
#include "Main/Menu/title_menu_input.h"
#include "Main/Menu/title_state_frames.h"
#include "Main/Graphics/layout_entry_angle.h"
#include "Main/Race/race_hud_keyboard_map_object_work.h"
#include "Main/Menu/title_blend_in.h"
#include "Main/Graphics/layout_table_entry.h"

#pragma optimize_for_size on
#pragma thumb on

#ifdef PLATFORM_PORT
// The port's "Look for updates" button (issue #106): a fourth wide button under Nintendo WFC, made of the game's own
// bar (the Nintendo WFC button without its text), an icon and a label in the game's font. The rows are brought closer
// to make room. Pressing it asks the app to look for a new version or build (port_request_action(A_UPDATES)); the app
// shows what it found in a dialog; the button reads "LOOKING FOR UPDATES..." for two seconds meanwhile.
#include <stdint.h>
#include "cpu_copy_fill.h"
#include "Main/System/heap.h"
#include "registers.h"
#include "vram_load_2d_graphics.h"
#include "Main/Sound/sound_seq.h"
#include "Main/Scene/scene_display_archive_work.h"
#include "archive_memory_load.h"
extern u8 g_port_settings[48];
extern void port_request_action(int action);
static s32 g_port_update_state; // frames left showing "LOOKING FOR UPDATES..."
int gPortTitleUpdates;   // the button is shown (the title's files are the ones expected)
static s32 sPortUpdatesShown = -1;

#define PORT_UPD_FIRST_ENTRY 15 // 15 shadow, 16 bar, 17 bar selected
#define PORT_UPD_ICON_TILE 392  // right after title_s.nce.ncgr's 392 tiles
#define PORT_UPD_PALETTE 12     // a palette the title's cells do not use

static const u8 sPortUpdatesIcon[128] = {
    0x20, 0x22, 0x22, 0x22, 0x12, 0x11, 0x11, 0x11, 0x12, 0x11, 0x31, 0x33, 0x12, 0x11, 0x43, 0x44,
    0x12, 0x31, 0x34, 0x33, 0x12, 0x43, 0x13, 0x11, 0x12, 0x43, 0x13, 0x11, 0x12, 0x33, 0x11, 0x11,
    0x22, 0x22, 0x22, 0x02, 0x11, 0x11, 0x11, 0x21, 0x33, 0x11, 0x11, 0x21, 0x44, 0x33, 0x31, 0x21,
    0x33, 0x44, 0x33, 0x21, 0x11, 0x43, 0x34, 0x21, 0x31, 0x44, 0x34, 0x21, 0x31, 0x33, 0x33, 0x21,
    0x12, 0x33, 0x33, 0x13, 0x12, 0x43, 0x44, 0x13, 0x12, 0x43, 0x34, 0x11, 0x12, 0x33, 0x44, 0x33,
    0x12, 0x13, 0x33, 0x44, 0x12, 0x11, 0x11, 0x33, 0x12, 0x11, 0x11, 0x11, 0x20, 0x22, 0x22, 0x22,
    0x11, 0x11, 0x33, 0x21, 0x11, 0x31, 0x34, 0x21, 0x11, 0x31, 0x34, 0x21, 0x33, 0x43, 0x13, 0x21,
    0x44, 0x34, 0x11, 0x21, 0x33, 0x13, 0x11, 0x21, 0x11, 0x11, 0x11, 0x21, 0x22, 0x22, 0x22, 0x02
};
static const u16 sPortUpdatesColors[16] = {0, 0x7fff, 0x18a5, 0x6523, 0x7e8c};

static const char *const sPortUpdatesTexts[2][5] = {
    {"LOOK FOR UPDATES", "MISES À JOUR", "UPDATES SUCHEN", "CERCA AGGIORNAMENTI", "BUSCAR ACTUALIZACIONES"},
    {"LOOKING FOR UPDATES...", "RECHERCHE...", "SUCHE...", "RICERCA IN CORSO...", "BUSCANDO..."},
};

static void PortTitleShiftY(LayoutAxis *axis, s32 delta) {
    axis->mPosition = axis->mPosition + delta;
}

// Before InitLayoutTable: the title's layouts and cells with the button added.
void PortTitleUpdatesInit(void *heap) {
    LayoutEntryTable *cells = gTitleScene->mTitleSBncl, *rects = gTitleScene->mTitleSBnbl,
                     *labels = gTitleScene->mTitleSBnll;
    NNSG2dCellDataBank *bank = gTitleScene->mTitleSNceNcer;
    static const s8 sRowOf[15] = {0, 1, 2, 4, 4, 0, 1, 2, 4, 4, 0, 1, 2, 4, 4};
    static const s8 sRowDelta[5] = {-4, -14, -24, 12, 2}; // [3]: the new row, from the Nintendo WFC one
    LayoutEntryTable *newCells, *newRects, *newLabels;
    NNSG2dCellDataWithBR *newBank, *wfc;
    NNSG2dCellOAMAttrData *oams;
    s32 i, k;

    gPortTitleUpdates = 0;
    sPortUpdatesShown = -1;
    if (cells->mCount != 15 || rects->mCount != 5 || labels->mCount != 2 || bank->mNumCells != 15 ||
        (bank->mCellBankAttr & 1) == 0) {
        return; // a mod's title: left as it is
    }
    wfc = (NNSG2dCellDataWithBR *) (uintptr_t) bank->mPCellDataArrayHead + 7;
    if (wfc->mNumOAMAttrs != 13) return;

    newCells = HeapAlloc(heap, 8 + 18 * 8);
    MI_CpuCopy8(cells, newCells, 8 + 15 * 8);
    newCells->mCount = 18;
    for (i = 0; i < 15; i++) {
        PortTitleShiftY(&((CellLayoutEntry *) ((u8 *) newCells + 8))[i].mAxisY, sRowDelta[sRowOf[i]]);
    }
    for (k = 0; k < 3; k++) {
        CellLayoutEntry *entry = &((CellLayoutEntry *) ((u8 *) newCells + 8))[15 + k];
        *entry = ((CellLayoutEntry *) ((u8 *) cells + 8))[2 + k * 5];
        PortTitleShiftY(&entry->mAxisY, sRowDelta[3]);
        if (k > 0) entry->mCellIndex = 15 + k - 1;
    }

    newRects = HeapAlloc(heap, 8 + 6 * 6);
    MI_CpuCopy8(rects, newRects, 8 + 5 * 6);
    newRects->mCount = 6;
    for (i = 0; i < 5; i++) {
        PortTitleShiftY(&((RectTableEntry *) ((u8 *) newRects + 8))[i].mAxisY, sRowDelta[i < 3 ? i : 4]);
    }
    ((RectTableEntry *) ((u8 *) newRects + 8))[5] = ((RectTableEntry *) ((u8 *) rects + 8))[2];
    PortTitleShiftY(&((RectTableEntry *) ((u8 *) newRects + 8))[5].mAxisY, sRowDelta[3]);

    newLabels = HeapAlloc(heap, 8 + 3 * 12);
    MI_CpuCopy8(labels, newLabels, 8 + 2 * 12);
    newLabels->mCount = 3;
    for (i = 0; i < 2; i++) PortTitleShiftY(&((LabelLayoutEntry *) ((u8 *) newLabels + 8))[i].mAxisY, sRowDelta[4]);
    {
        LabelLayoutEntry *label = &((LabelLayoutEntry *) ((u8 *) newLabels + 8))[2];
        RectTableEntry *rect = &((RectTableEntry *) ((u8 *) newRects + 8))[5];
        *label = ((LabelLayoutEntry *) ((u8 *) labels + 8))[0];
        label->mAxisX.mPosition = rect->mAxisX.mPosition + 40; // where the other buttons' text starts
        label->mAxisX.mAlign = LAYOUT_ALIGN_START;
        label->mAxisX.mLineAlign = 0;
        label->mAxisY.mPosition = rect->mAxisY.mPosition + rect->mHeight / 2;
        label->mAxisY.mAlign = LAYOUT_ALIGN_CENTER;
    }

    // Cells 15 and 16: the Nintendo WFC bar (normal, selected) without its text, with the icon.
    newBank = HeapAlloc(heap, 17 * sizeof(NNSG2dCellDataWithBR));
    MI_CpuCopy8((void *) (uintptr_t) bank->mPCellDataArrayHead, newBank, 15 * sizeof(NNSG2dCellDataWithBR));
    for (k = 0; k < 2; k++) {
        NNSG2dCellDataWithBR *from = wfc + k;
        oams = HeapAlloc(heap, 6 * sizeof(NNSG2dCellOAMAttrData));
        oams[0] = from->mPOamAttrArray[7]; // the icon
        oams[0].mAttr2 = (oams[0].mAttr2 & ~0xf3ff) | PORT_UPD_ICON_TILE | (PORT_UPD_PALETTE << 12);
        MI_CpuCopy8(&from->mPOamAttrArray[8], &oams[1], 5 * sizeof(NNSG2dCellOAMAttrData)); // the bar
        newBank[15 + k] = *from;
        newBank[15 + k].mNumOAMAttrs = 6;
        newBank[15 + k].mPOamAttrArray = oams;
    }
    bank->mPCellDataArrayHead = (u32) (uintptr_t) newBank;
    bank->mNumCells = 17;

    gTitleScene->mTitleSBncl = newCells;
    gTitleScene->mTitleSBnbl = newRects;
    gTitleScene->mTitleSBnll = newLabels;
    gPortTitleUpdates = 1;
}

// After the labels 0 and 1 and the title's graphics are loaded: the button's label, icon and palette.
void PortTitleUpdatesLoad(void *heap, s32 charOffset) {
    if (!gPortTitleUpdates) return;
    InitLabelCanvas(heap, 2, gTitleScene->mTitleSBnll, 0xb8, 0xd, PORT_UPD_FIRST_ENTRY + 2,
                    gTitleScene->mTitleSNceNcer, gTitleScene->mTitleSBncl, gTitleScene->mTitleTable, charOffset);
    GXS_LoadOBJ(sPortUpdatesIcon, PORT_UPD_ICON_TILE * 32, sizeof(sPortUpdatesIcon));
    GXS_LoadOBJPltt(sPortUpdatesColors, PORT_UPD_PALETTE * 32, sizeof(sPortUpdatesColors));
}

static void PortTitleUpdatesText(void) {
    static u16 text[40];
    s32 language = g_port_settings[0] >= 1 && g_port_settings[0] <= 5 ? g_port_settings[0] - 1 : 0;
    const u8 *from = (const u8 *) sPortUpdatesTexts[g_port_update_state ? 1 : 0][language];
    s32 n = 0;
    while (*from && n < 39) {
        u32 c = *from++;
        if (c >= 0xc0 && *from) c = ((c & 0x1f) << 6) | (*from++ & 0x3f); // UTF-8, two bytes
        text[n++] = (u16) c;
    }
    text[n] = 0;
    ClearAndQueueLabelLayoutText(1, 2, gTitleScene->mTitleSBnll, gTitleScene->mTitleSBncl, gTitleScene->mTitleTable);
    PrintLabelLayoutTextNoFixedAdvance(1, 2, gTitleScene->mTitleSBnll, text, gTitleScene->mTitleSBncl,
                                       gTitleScene->mTitleTable);
}

// SetupTitleTable: the button's entries follow the Nintendo WFC button's offset; its highlight; its text.
static void PortTitleUpdatesSetup(LayoutTableEntry *titleTable, u32 layoutCount) {
    s32 offset, k;
    if (!gPortTitleUpdates) return;
    if (g_port_update_state > 0) g_port_update_state--;
    if (sPortUpdatesShown != (g_port_update_state != 0)) {
        sPortUpdatesShown = g_port_update_state != 0;
        PortTitleUpdatesText();
    }
    offset = gTitleScene->mSelectedIndex == TITLE_ENTRY_WL_MENU ? titleTable[0].mOffsetX : titleTable[1].mOffsetX;
    for (k = 0; k < 3; k++) titleTable[PORT_UPD_FIRST_ENTRY + k].mOffsetX = offset;
    titleTable[layoutCount + 2].mOffsetX = offset;
    titleTable[layoutCount + 2].mVisible = 1;
    titleTable[PORT_UPD_FIRST_ENTRY].mVisible = 1;
    titleTable[PORT_UPD_FIRST_ENTRY + 1].mVisible = gTitleScene->mSelectedIndex != PORT_TITLE_ENTRY_UPDATES;
    titleTable[PORT_UPD_FIRST_ENTRY + 2].mVisible = gTitleScene->mSelectedIndex == PORT_TITLE_ENTRY_UPDATES;
    SetLabelPaletteIndex(2, gTitleScene->mSelectedIndex == PORT_TITLE_ENTRY_UPDATES ? 14 : 15,
                         gTitleScene->mTitleSBnll, titleTable, gTitleScene->mTitleSBncl);
}

// The menu's input: A or a touch on the button looks for updates, and the title stays.
void PortTitleUpdatesPress(void) {
    StartSoundOncePerFrame(9);
    gTitleScene->mNoInputFrames = 0;
    if (g_port_update_state > 0) return; // already looking
    g_port_update_state = 120;
    port_request_action(8); // A_UPDATES (01/Menu/option_port_settings_impl.h)
}
#endif

void SetupTitleTable(void) {
    LayoutTableEntry *titleTable;
    u32 layoutCount;
    s32 cellIndex;

    titleTable = gTitleScene->mTitleTable;
    layoutCount = TitleGetCellLayoutCount(gTitleScene->mTitleSBncl);
    for (cellIndex = 0; cellIndex <= 9; cellIndex++) {
        titleTable[cellIndex].mVisible = 1;
    }
    for (cellIndex = 10; cellIndex <= 14; cellIndex++) {
        titleTable[cellIndex].mVisible = 0;
    }
    for (cellIndex = 0; cellIndex <= 1; cellIndex++) {
        titleTable[layoutCount + cellIndex].mVisible = 1;
    }
    SetLabelPaletteIndex(0, 15, gTitleScene->mTitleSBnll, titleTable, gTitleScene->mTitleSBncl);
    SetLabelPaletteIndex(1, 15, gTitleScene->mTitleSBnll, titleTable, gTitleScene->mTitleSBncl);
#ifdef PLATFORM_PORT
    PortTitleUpdatesSetup(titleTable, layoutCount);
#endif
    switch (gTitleScene->mSelectedIndex) {
        case TITLE_ENTRY_FIRST:
            if (gTitleScene->mState == TITLE_STATE_SELECT_PRESS) {
                titleTable[0].mOffsetX = gTitleScene->mSelectedOffset;
                titleTable[5].mOffsetX = gTitleScene->mSelectedOffset;
                titleTable[10].mOffsetX = gTitleScene->mSelectedOffset;
            }
            if (gTitleScene->mState != TITLE_STATE_SELECT_PRESS || gTitleScene->mStartedOnSelected == FALSE ||
                GetTitleStateFrames() >= 5) {
                titleTable[5].mVisible = 0;
                titleTable[10].mVisible = 1;
            }
            break;
        case TITLE_ENTRY_WL_MENU:
            if (gTitleScene->mState == TITLE_STATE_SELECT_PRESS) {
                titleTable[1].mOffsetX = gTitleScene->mSelectedOffset;
                titleTable[6].mOffsetX = gTitleScene->mSelectedOffset;
                titleTable[11].mOffsetX = gTitleScene->mSelectedOffset;
            }
            if (gTitleScene->mState != TITLE_STATE_SELECT_PRESS || gTitleScene->mStartedOnSelected == FALSE ||
                GetTitleStateFrames() >= 5) {
                titleTable[6].mVisible = 0;
                titleTable[11].mVisible = 1;
            }
            break;
        case TITLE_ENTRY_WIFI_MENU:
            if (gTitleScene->mState == TITLE_STATE_SELECT_PRESS) {
                titleTable[2].mOffsetX = gTitleScene->mSelectedOffset;
                titleTable[7].mOffsetX = gTitleScene->mSelectedOffset;
                titleTable[12].mOffsetX = gTitleScene->mSelectedOffset;
            }
            if (gTitleScene->mState != TITLE_STATE_SELECT_PRESS || gTitleScene->mStartedOnSelected == FALSE ||
                GetTitleStateFrames() >= 5) {
                titleTable[7].mVisible = 0;
                titleTable[12].mVisible = 1;
            }
            break;
        case TITLE_ENTRY_OPTION:
            if (gTitleScene->mState != TITLE_STATE_SELECT_PRESS || gTitleScene->mStartedOnSelected == FALSE ||
                GetTitleStateFrames() >= 5) {
                titleTable[8].mVisible = 0;
                titleTable[13].mVisible = 1;
                SetLabelPaletteIndex(0, 14, gTitleScene->mTitleSBnll, titleTable, gTitleScene->mTitleSBncl);
            }
            break;
        case TITLE_ENTRY_RECORD:
            if (gTitleScene->mState != TITLE_STATE_SELECT_PRESS || gTitleScene->mStartedOnSelected == FALSE ||
                GetTitleStateFrames() >= 5) {
                titleTable[9].mVisible = 0;
                titleTable[14].mVisible = 1;
                SetLabelPaletteIndex(1, 14, gTitleScene->mTitleSBnll, titleTable, gTitleScene->mTitleSBncl);
            }
            break;
    }
}

#pragma thumb off

#pragma thumb on

void SetupAndDrawTitleTable(void) {
    TitleScene *titleScene;
    SetupTitleTable();
    titleScene = gTitleScene;
    DrawLayoutTable(titleScene->mTitleSBncl, titleScene->mTitleSNceNcer, titleScene->mTitleSBnll, &titleScene->mSubOam,
                    titleScene->mTitleTable);
}

#pragma thumb off

#pragma thumb on
u32 TitleSlideInReturnArgumentWrapper(u32 value) {
    return TitleReturnArgument(value);
}
#pragma thumb off
