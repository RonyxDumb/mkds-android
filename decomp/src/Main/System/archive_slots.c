#include "Main/System/archive_slots.h"
#include "Main/System/heap.h"
#include "Main/Kart/kart_effect_param_tables.h"
#include "Main/Menu/second_menu_scene.h"
#include "Main/Scene/scene_display_archive_work.h"
#include "Main/Scene/display_settings.h"
#include "archive_memory_load.h"
#include "heap_frame_allocator.h"
#include "thread_scheduler.h"
#include "Main/MapObjects/map_object_park.h"
#include "power_management_commands.h"
#include "Main/Sound/sound_seq.h"
#include "Main/Kart/kart_name_tags.h"
#include "Main/System/backup_net_camera_work.h"

#include "formatted_text_to_buffer.h"
#include "file_archive_access.h"
#include "overlay_rom_loader.h"
#include "file_handle_setup.h"
#include "arena_cache_init.h"
#include "Main/System/heap_call.h"
#include "Main/System/archive_buffer.h"
#include "Main/Menu/select_race_rule_state.h"
#include "Main/Race/race_scene_callbacks.h"
#include "Main/System/result_archive_path.h"


#pragma thumb on

void InitArchiveSlots(void *heap) {
    s32 index;

    gArchiveSlots = HeapAlloc(heap, sizeof(ArchiveSlots));
    gArchiveSlots->mLoadRequest.mReadBuffer = HeapAllocAligned(heap, 0x400, HEAP_ALIGN_CACHE_LINE);
    for (index = 0; index < 20; index++) {
        gArchiveSlots->mSlots[index].mLoaded = 0;
    }
    if (gBootInfo->mBootType != BOOT_TYPE_MULTIBOOT) {
        gArchiveSlots->mFileTableSize = FS_TryLoadTable(0, 0);
        gArchiveSlots->mFileTable = HeapAlloc(heap, gArchiveSlots->mFileTableSize);
        FS_TryLoadTable((u32) gArchiveSlots->mFileTable, gArchiveSlots->mFileTableSize);
    }
    for (index = 0; index < 16; index++) {
        ResetArchiveBuffer(index);
    }
    gArchiveSlots->mCourseId = NULL;
    gArchiveSlots->mFirstHeap = NULL;
    gArchiveSlots->mCourseBufferHeap = NULL;
    FS_InitFile(&gArchiveSlots->mFile);
}

int ReadWholeFile(const char *path, void *buffer, u32 maxSize) {
    FSFile file;
    u32 opened;
    u32 size;

    FS_InitFile(&file);
    opened = FS_OpenFile(&file, (const u8 *) path);
    if (opened != 0) {
        size = file.mProp.p.mUnk_08 - file.mProp.p.mUnk_04;
        if (maxSize != 0 && size > maxSize) {
            opened = 0;
        } else {
            if (FS_ReadFile(&file, buffer, size) < 0) {
                opened = 0;
            }
            FS_CloseFile(&file);
        }
    }
    return opened;
}

u32 ReadFileBytes(void *path, void *buffer, u32 size) {
    FSFile file;
    u32 opened;

    FS_InitFile(&file);
    opened = FS_OpenFile(&file, path);
    if (opened != 0) {
        if (size <= (file.mProp.p.mUnk_08 - file.mProp.p.mUnk_04)) {
            if (FS_ReadFile(&file, buffer, size) < 0) {
                opened = 0;
            }
            FS_CloseFile(&file);
        }
    }
    return opened;
}

#ifdef PLATFORM_PORT
#include "cpu_copy_fill.h"
static u32 PortStrLen(const char *s) {
    u32 n = 0;
    while (s[n]) n++;
    return n;
}
static const char *PortStrChr(const char *s, char c) {
    for (; *s; s++) {
        if (*s == c) return s;
    }
    return NULL;
}
static BOOL PortSameBytes(const void *a, const void *b, u32 n) {
    const u8 *x = a, *y = b;
    for (u32 i = 0; i < n; i++) {
        if (x[i] != y[i]) return FALSE;
    }
    return TRUE;
}
static BOOL PortContains(const char *s, const char *what) {
    u32 n = PortStrLen(what);
    for (; *s; s++) {
        if (PortSameBytes(s, what, n)) return TRUE;
    }
    return FALSE;
}
// Shy Guy in the menus (issue #41): the menus' model folder (data/KartModelMenu) has no files of him; they are taken
// from the race's model archive (data/KartModelMainB.carc, LZ-compressed NARC), unpacked once into memory of the
// port's own. (data/KartModelMain.carc has files of his name too, but its menu model is another character's.)
static u8 *sKartModelMain;
static u32 sKartModelMainSize;

static const u8 *PortKartModelMainMember(const char *name, u32 *sizeOut) {
    if (sKartModelMain == NULL) {
        static u8 packed[0x20000], unpacked[0x28000];
        FSFile carc;
        FS_InitFile(&carc);
        if (!FS_OpenFile(&carc, (const u8 *) "data/KartModelMainB.carc")) return NULL;
        u32 packedSize = carc.mProp.p.mUnk_08 - carc.mProp.p.mUnk_04;
        s32 read = packedSize <= sizeof(packed) ? FS_ReadFile(&carc, packed, (s32) packedSize) : -1;
        FS_CloseFile(&carc);
        u32 size = packed[1] | packed[2] << 8 | packed[3] << 16;
        if (read != (s32) packedSize || packed[0] != 0x10 || size > sizeof(unpacked)) return NULL;
        MI_UncompressLZ8(packed, unpacked);
        sKartModelMain = unpacked;
        sKartModelMainSize = size;
    }
    const u8 *d = sKartModelMain;
    // NARC: BTAF (file table), BTNF (names), GMIF (data), after the 16-byte header.
    u32 at = 0x10, btaf = 0, btnf = 0, gmif = 0;
    while (at + 8 <= sKartModelMainSize) {
        u32 tag = d[at] | d[at + 1] << 8 | d[at + 2] << 16 | (u32) d[at + 3] << 24;
        u32 len = d[at + 4] | d[at + 5] << 8 | d[at + 6] << 16 | (u32) d[at + 7] << 24;
        if (tag == 0x46415442) btaf = at; // "BTAF"
        if (tag == 0x464e5442) btnf = at + 8; // "BTNF"
        if (tag == 0x46494d47) gmif = at + 8; // "GMIF"
        if (len < 8) break;
        at += len;
    }
    if (!btaf || !btnf || !gmif) return NULL;
    // Walk the name table, one directory level per '/' of the name.
    u32 dir = 0;
    const char *part = name;
    for (;;) {
        const char *slash = PortStrChr(part, '/');
        u32 partLen = slash ? (u32) (slash - part) : PortStrLen(part);
        const u8 *entry = d + btnf + dir * 8;
        u32 p = btnf + (entry[0] | entry[1] << 8 | entry[2] << 16 | (u32) entry[3] << 24);
        u32 fileId = entry[4] | entry[5] << 8;
        BOOL found = FALSE;
        for (;;) {
            u32 len = d[p++];
            if (len == 0) break;
            BOOL isDir = (len & 0x80) != 0;
            len &= 0x7f;
            BOOL same = len == partLen && PortSameBytes(d + p, part, len);
            p += len;
            if (isDir) {
                u32 sub = d[p] | d[p + 1] << 8;
                p += 2;
                if (same && slash) {
                    dir = sub & 0xfff;
                    found = TRUE;
                    break;
                }
            } else {
                if (same && !slash) {
                    const u8 *fat = d + btaf + 12 + fileId * 8;
                    u32 start = fat[0] | fat[1] << 8 | fat[2] << 16 | (u32) fat[3] << 24;
                    u32 end = fat[4] | fat[5] << 8 | fat[6] << 16 | (u32) fat[7] << 24;
                    *sizeOut = end - start;
                    return d + gmif + start;
                }
                fileId++;
            }
        }
        if (!found) return NULL;
        part = slash + 1;
    }
}

// A file of Shy Guy missing from the menus' folder, from the race archive.
static u32 PortLoadShyGuyMenuFile(const char *path, NNSiFndHeapHead *heap, void **outData) {
    static const char menuDir[] = "/data/KartModelMenu/";
    if (!PortSameBytes(path, menuDir, sizeof(menuDir) - 1) || !PortContains(path, "heyho")) {
        return (u32) -1;
    }
    u32 size = 0;
    const u8 *member = PortKartModelMainMember(path + sizeof(menuDir) - 1, &size);
    if (member == NULL) return (u32) -1;
    void *data = HeapAlloc(heap, size);
    if (data == NULL) return (u32) -1;
    MI_CpuCopy8(member, data, size);
    *outData = data;
    {
        extern void port_log(const char *fmt, ...);
        port_log("menu: %s from the race archive (%u bytes)", path, (unsigned) size);
    }
    return size;
}
#endif

u32 LoadFileIntoHeap(char *path, NNSiFndHeapHead *heap, void **outData) {
    u32 opened;
    FSFile *file;
    u32 size;
    void *data;

    file = &gArchiveSlots->mFile;
    if (((file->mStat & FILE_RECORD_BUSY) ? 1 : 0) != 0) {
        return 0;
    }
    if (((file->mStat & FILE_RECORD_OPEN) ? 1 : 0) != 0) {
        FS_CloseFile(file);
    }
    opened = FS_OpenFile(file, (const u8 *) path);
    if (opened != 0) {
        size = file->mProp.p.mUnk_08 - file->mProp.p.mUnk_04;
        data = HeapAlloc(heap, size);
        *outData = data;
        if (data == NULL) {
            opened = 0;
        }
        if (opened != 0) {
            if (FS_ReadFile(file, data, size) < 0) {
                opened = 0;
                HeapFree(heap, data);
            }
        }
        FS_CloseFile(file);
    }
    if (opened == 0) {
#ifdef PLATFORM_PORT
        size = PortLoadShyGuyMenuFile(path, heap, outData);
        if (size != (u32) -1) return size;
#endif
        size = -1;
        *outData = NULL;
    }
    return size;
}

void *LoadFileAligned(const char *path, s32 alignment) {
    FSFile file;
    u32 opened;
    void *data;
    u32 size;

    data = NULL;
    if (FS_IsAvailable() == 0) {
        return NULL;
    }
    FS_InitFile(&file);
    opened = FS_OpenFile(&file, (const u8 *) path);
    if (opened != 0) {
        size = file.mProp.p.mUnk_08 - file.mProp.p.mUnk_04;
        data = HeapAllocAligned(GetHeap(GetCurrentHeapCall()), size, alignment);
        DC_StoreRange(data, size);
        if (data == NULL) {
            opened = 0;
        } else {
            if (FS_ReadFile(&file, data, size) < 0) {
                HeapFree(GetHeap(GetCurrentHeapCall()), data);
                opened = 0;
            }
            FS_CloseFile(&file);
        }
    }
    if (opened == 0) {
        data = NULL;
    }
    return data;
}

void BuildCourseArchivePath(char *path, s32 courseId, s32 useTexture) {
    BOOL useDSuffix;
    const char *textureSuffix;
    const char *dSuffix;

    useDSuffix = FALSE;
    if (gBootInfo->mBootType == BOOT_TYPE_MULTIBOOT && gCourseArchiveNames[courseId].mMultibootVariant == 1) {
        useDSuffix = TRUE;
    }
    if (useTexture != 0) {
        textureSuffix = "Tex";
    } else {
        textureSuffix = "";
    }
    if (useDSuffix != FALSE) {
        dSuffix = "D";
    } else {
        dSuffix = "";
    }
#ifdef PLATFORM_PORT
    {
        // A CTGP course raced as this one (port_ctgp.h): its own archive, named by its file number.
        extern int gPortCtgpCourse;
        extern u32 PortCtgpResolve(u32 courseOrFile);
        if (gPortCtgpCourse) {
            int file = gPortCtgpCourse;
            if (PortCtgpResolve((u32) file) == (u32) courseId) {
                OS_SNPrintf(path, 0x80, "/data/Course/%02X%s.carc", file, textureSuffix);
                return;
            }
            gPortCtgpCourse = 0;
        }
    }
#endif
    OS_SNPrintf(path, 0x80, "/data/Course/%s%s%s.carc", gCourseArchiveNames[courseId].mName, dSuffix, textureSuffix);
}

u32 GetLanguageCode(void) {
    s32 languageIndex;

    languageIndex = gStartupWork->mLanguageIndex;
    if (gStartupWork->mRegion == REGION_EUROPE && languageIndex == LANGUAGE_ENGLISH) {
        languageIndex += 5;
    }
    return (u32) gLanguageCodes[languageIndex];
}

#pragma thumb off

#pragma thumb on

u32 GetMPLanguageCode(void) {
    u32 languageIndex;
    languageIndex = gConnectionWork->mLanguageIndex;
    if ((gStartupWork->mRegion == REGION_EUROPE) && (gStartupWork->mLanguageIndex == LANGUAGE_ENGLISH)) {
        languageIndex = languageIndex + 5;
    }
    return (u32) gLanguageCodes[languageIndex];
}

void BuildSceneArchivePathWithLanguage(char *path, const char *sceneName) {
    u32 languageCode;
    if (*sceneName != 0) {
        languageCode = GetLanguageCode();
        OS_SNPrintf(path, 0x80, "/data/Scene/%s_%s%s", sceneName, languageCode, ".carc");
    }
}

void BuildSceneArchivePath(char *path, const char *sceneName) {
    if (*sceneName != 0) {
        OS_SNPrintf(path, 0x80, "/data/Scene/%s%s", sceneName, ".carc");
    }
}

#pragma thumb off
