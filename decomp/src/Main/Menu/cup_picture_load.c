#include "Main/Menu/cup_picture_load.h"
#include "Main/System/heap_call.h"
#include "Main/System/heap.h"
#include "Main/System/thread_function_queue_run.h"
#include "Main/Race/race_start_battle.h"
#include "Main/Race/race_hud_keyboard_map_object_work.h"
#include "Main/System/archive_slots.h"
#include "Main/Race/graphic_file_loaders_and_matrix2x2.h"
#include "print_memory_multibyte_write.h"
#include "Main/Menu/menu_screen_callbacks.h"
#include "Main/Menu/cup_picture.h"

struct CupPicture *gCupPicture;

u32 CupPictureGetCurrentHeap(void) {
    u32 heap;
    heap = (u32) GetCurrentHeapCall();
    heap = (u32) GetHeap((void *) heap);
    return heap;
}

#pragma thumb on

void InitCupPicture(void) {
    int result;
    CupPicture *cupPicture;
    u32 heap;
    result = CupPictureMB_IsMultiBootChildWrapper();
    if (result == 0) {
        heap = CupPictureGetCurrentHeap();
        cupPicture = HeapAlloc((void *) heap, (0x0000185cu));
        gCupPicture = cupPicture;
        cupPicture->mCupPictureIndex = 0;
        TrySetCupPictureIndexAndQueueLoads(0x14);
    }
}

#pragma thumb off

#pragma opt_propagation off

#pragma thumb on
void ClearCupPicturePointer(void) {
    gCupPicture = NULL;
}

#ifdef PLATFORM_PORT
#include <string.h>
#include "Main/System/thread_function_queue.h"
// CTGP Nitro's course pictures (issue #117): one data/CupPicture/NNN.NPCS per course file, a "SCPN" file holding the
// palette, characters and screen sections of the game's three picture files; each is copied out behind a header of
// its own kind, as the game's files are.
int gPortCupPictureFile; // the CTGP course file whose picture is shown, or 0 (the game's pictures)
static BOOL PortLoadNpcsSection(const char *section, const char *fileMagic, void *out, u32 size) {
    static u32 npcs[0x2000 / 4];
    char path[48];
    const u8 *d = (const u8 *) npcs;
    u8 *o = (u8 *) out;
    u32 at, i, count;
    snprintf(path, sizeof(path), "/data/CupPicture/%03d.NPCS", gPortCupPictureFile);
    if (!ReadWholeFile(path, npcs, sizeof(npcs)) || memcmp(d, "SCPN", 4) != 0) return FALSE;
    at = d[12] | d[13] << 8;
    count = d[14] | d[15] << 8;
    for (i = 0; i < count && at + 8 <= sizeof(npcs); i++) {
        u32 length = d[at + 4] | d[at + 5] << 8 | d[at + 6] << 16 | (u32) d[at + 7] << 24;
        if (length < 8 || at + length > sizeof(npcs)) return FALSE;
        if (memcmp(d + at, section, 4) == 0) {
            if (16 + length > size) return FALSE;
            memcpy(o, fileMagic, 4);
            o[4] = 0xff, o[5] = 0xfe, o[6] = 0x00, o[7] = 0x01;
            o[8] = (u8) (16 + length), o[9] = (u8) ((16 + length) >> 8), o[10] = (u8) ((16 + length) >> 16), o[11] = 0;
            o[12] = 16, o[13] = 0, o[14] = 1, o[15] = 0;
            memcpy(o + 16, d + at, length);
            return TRUE;
        }
        at += length;
    }
    return FALSE;
}
// The game's picture index, or the first one when a CTGP picture could not be read.
static s32 PortCupPictureIndex(void) {
    return gPortCupPictureFile ? 0x14 : gCupPicture->mCupPictureIndex;
}
// Shows the picture of a CTGP course file (the menus call it in place of TrySetCupPictureIndexAndQueueLoads).
void PortQueueCtgpCupPicture(int file) {
    if (!IsCupPictureReady() || gPortCupPictureFile == file) return;
    gPortCupPictureFile = file;
    gCupPicture->mCupPictureIndex = -1; // the game's next picture is loaded again
    QueueThreadFunction(LoadCupPictureNclr);
    QueueThreadFunction(LoadCupPictureNcgr);
    QueueThreadFunction(LoadCupPictureNscr);
    RequestThreadFunctionQueueRun();
}
#endif

void LoadCupPictureNclr(void) {
    char buf[0x100];
    s32 pictureIndex;
    s32 nitroOrRetro;
    s32 pictureNumber;

#ifdef PLATFORM_PORT
    if (gPortCupPictureFile && PortLoadNpcsSection("TTLP", "RLCN", gCupPicture->mCupPictureNclrFile, 0x228)) {
        LoadNclrData(&gCupPicture->mCupPictureNclr, gCupPicture->mCupPictureNclrFile);
        return;
    }
    pictureIndex = PortCupPictureIndex();
#else
    pictureIndex = gCupPicture->mCupPictureIndex;
#endif
    nitroOrRetro = gCupPictureNitroOrRetroTable[pictureIndex * 2];
    pictureNumber = gCupPictureNumberTable[pictureIndex * 2];
    snprintf(buf, 0x100, "%s%s%02d%s", gCupPicturePrefix, nitroOrRetro == 0 ? gCupPictureNitro : gCupPictureRetro,
             pictureNumber, "_m_b.NCLR");
    ReadWholeFile(buf, gCupPicture->mCupPictureNclrFile, 0x228);
    LoadNclrData(&gCupPicture->mCupPictureNclr, gCupPicture->mCupPictureNclrFile);
}

void LoadCupPictureNcgr(void) {
    char buf[0x100];
    s32 pictureIndex;
    s32 nitroOrRetro;
    s32 pictureNumber;

#ifdef PLATFORM_PORT
    if (gPortCupPictureFile && PortLoadNpcsSection("RAHC", "RGCN", gCupPicture->mCupPictureNcgrFile, 0xe00)) {
        LoadNcgrData(&gCupPicture->mCupPictureNcgr, gCupPicture->mCupPictureNcgrFile);
        return;
    }
    pictureIndex = PortCupPictureIndex();
#else
    pictureIndex = gCupPicture->mCupPictureIndex;
#endif
    nitroOrRetro = gCupPictureNitroOrRetroTable[pictureIndex * 2];
    pictureNumber = gCupPictureNumberTable[pictureIndex * 2];
    snprintf(buf, 0x100, "%s%s%02d%s", gCupPicturePrefix, nitroOrRetro == 0 ? gCupPictureNitro : gCupPictureRetro,
             pictureNumber, "_m_b.NCGR");
    ReadWholeFile(buf, gCupPicture->mCupPictureNcgrFile, 0xe00);
    LoadNcgrData(&gCupPicture->mCupPictureNcgr, gCupPicture->mCupPictureNcgrFile);
}

void LoadCupPictureNscr(void) {
    char buf[0x100];
    s32 pictureIndex;
    s32 nitroOrRetro;
    s32 pictureNumber;

#ifdef PLATFORM_PORT
    if (gPortCupPictureFile && PortLoadNpcsSection("NRCS", "RCSN", gCupPicture->mCupPictureNscrFile, 0x824)) {
        LoadNscrData(&gCupPicture->mCupPictureNscr, gCupPicture->mCupPictureNscrFile);
        return;
    }
    pictureIndex = PortCupPictureIndex();
#else
    pictureIndex = gCupPicture->mCupPictureIndex;
#endif
    nitroOrRetro = gCupPictureNitroOrRetroTable[pictureIndex * 2];
    pictureNumber = gCupPictureNumberTable[pictureIndex * 2];
    snprintf(buf, 0x100, "%s%s%02d%s", gCupPicturePrefix, nitroOrRetro == 0 ? gCupPictureNitro : gCupPictureRetro,
             pictureNumber, "_m_picture.NSCR");
    ReadWholeFile(buf, gCupPicture->mCupPictureNscrFile, 0x824);
    LoadNscrData(&gCupPicture->mCupPictureNscr, gCupPicture->mCupPictureNscrFile);
}
#pragma thumb off
