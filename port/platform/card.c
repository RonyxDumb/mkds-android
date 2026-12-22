// Game card: ROM reads come from the ROM image in memory, the backup chip (256 KiB flash for this game) is a file.
#include "port.h"

#include <stdlib.h>
#include <string.h>

#include "hostapi.h"

#include "types.h"
#include "card_enable_and_lock.h"
#include "card_removal_handling.h"
#include "card_rom_backup_access.h"
#include "reset_interrupts_halt.h"

void port_os_poll(void);

static const uint8_t *g_rom;
static uint32_t g_rom_size;

// ------------------------------------------------------------------------------------------------ ROM
void CARD_Init(void) {
    g_rom = hapi_rom(&g_rom_size);
    // The firmware leaves the ROM header in main memory for the game.
    memcpy((void *) 0x027ffe00, g_rom, 0x160);
    memcpy(&SYSTEM_WORK->mRomHeader, g_rom, sizeof(SYSTEM_WORK->mRomHeader));
    memcpy(HW_CARD_ROM_HEADER, g_rom, 0x160);
}

u32 CARD_IsEnabled(void) { return 1; }
void CARD_CheckEnabled(void) {}
void CARD_Enable(u32 enable) { (void) enable; }
void CARD_LockRom(u16 lockId) { (void) lockId; }
void CARD_UnlockRom(u16 lockId) { (void) lockId; }
int CARD_WaitRomAsync(void) { return 1; }
u32 CARD_IsPulledOut(void) { return 0; }
void CARD_SetPulledOutCallback(CARDPulledOutCallback callback) { (void) callback; }
void CARD_InitPulledOutCallback(void) {}
void CARD_TerminateForPulledOut(void) {}

// Asynchronous completions: the callback runs later, at an interrupt point, as the card thread does on the DS. On
// the DS, CARD_WaitBackupAsync returns only once the callback has run (and any request it starts in turn has
// finished): the game's save code reads the result its callbacks leave (error code, decrypted data) right after the
// wait, and starts the next request then. A wait that returned before the callback left that request without its
// lock (TryLockBackup took a new lock ID each time and the earlier one was never given back): after a few dozen
// saves no lock ID was left and every later write was skipped (progress lost, issues #11 and #19).
typedef struct DeferredCall {
    CARDCallback fn;
    void *arg;
    bool backup;
} DeferredCall;

#define CARD_QUEUE 16
static DeferredCall s_queue[CARD_QUEUE];
static int s_queue_head, s_queue_count, s_backup_pending;
static bool s_drain_scheduled;

static void drain(void) {
    while (s_queue_count) {
        DeferredCall call = s_queue[s_queue_head];
        s_queue_head = (s_queue_head + 1) % CARD_QUEUE;
        s_queue_count--;
        if (call.backup) s_backup_pending--;
        call.fn(call.arg); // may queue the next request of a chain
    }
}

static void run_callbacks(void *p) {
    (void) p;
    s_drain_scheduled = false;
    drain();
}

static void complete(CARDCallback callback, void *arg, u32 isAsync, bool backup) {
    if (!callback) {
        return;
    }
    if (isAsync) {
        if (s_queue_count == CARD_QUEUE) drain();
        s_queue[(s_queue_head + s_queue_count) % CARD_QUEUE] = (DeferredCall) {callback, arg, backup};
        s_queue_count++;
        if (backup) s_backup_pending++;
        if (!s_drain_scheduled) {
            s_drain_scheduled = true;
            port_os_defer(run_callbacks, NULL);
        }
    } else {
        callback(arg);
    }
}

void CARDi_ReadRom(u32 dma, u32 src, u32 dst, u32 len, CARDCallback callback, void *callbackArg, u32 isAsync) {
    (void) dma;
    if ((uint64_t) src + len > g_rom_size) {
        port_log("card: ROM read %08x+%x past the end", src, len);
        len = src < g_rom_size ? g_rom_size - src : 0;
    }
    memcpy((void *) (uintptr_t) dst, g_rom + src, len);
    complete(callback, callbackArg, isAsync, false);
    port_os_poll(); // file loading is where the DS takes its VBlank interrupts
}

// ------------------------------------------------------------------------------------------------ backup
#define SAVE_SIZE 0x40000u
static uint8_t s_save[SAVE_SIZE];
static bool s_save_loaded, s_save_dirty;
static u32 s_result;

static void save_load(void) {
    if (s_save_loaded) return;
    memset(s_save, 0xff, SAVE_SIZE); // erased flash
    hapi_save_read(s_save, SAVE_SIZE);
    s_save_loaded = true;
}

void port_save_flush(void) {
    if (!s_save_dirty) return;
    // Cleared first: a write the game makes while the file is being written marks it again for the next flush.
    s_save_dirty = false;
    if (!hapi_save_write(s_save, SAVE_SIZE)) s_save_dirty = true;
}

void CARD_LockBackup(u16 lockId) { (void) lockId; }
void CARD_UnlockBackup(u16 lockId) { (void) lockId; }
u32 CARD_GetResultCode(void) { return s_result; }
int CARD_IdentifyBackup(s32 type) {
    save_load();
    port_log("card: backup type %04x", (unsigned) type);
    s_result = BACKUP_RESULT_OK;
    return 1;
}
int CARD_WaitBackupAsync(void) {
    drain();
    return s_result == BACKUP_RESULT_OK;
}
int CARD_TryWaitBackupAsync(void) { return s_backup_pending == 0; }

// Request types of the backup stream commands.
enum {
    CARD_REQ_READ_BACKUP = 6,
    CARD_REQ_WRITE_BACKUP = 7,
    CARD_REQ_PROGRAM_BACKUP = 8,
    CARD_REQ_VERIFY_BACKUP = 9,
    CARD_REQ_ERASE_PAGE_BACKUP = 10,
    CARD_REQ_ERASE_SECTOR_BACKUP = 11,
};

int CARDi_RequestStreamCommand(u32 src, u32 dst, u32 len, CARDCallback callback, void *callbackArg, u32 isAsync,
                               u32 reqType, u32 reqRetry, u32 reqMode) {
    (void) reqRetry, (void) reqMode;
    s_result = BACKUP_RESULT_OK;
    switch (reqType) {
    case CARD_REQ_READ_BACKUP:
        if ((uint64_t) src + len > SAVE_SIZE) {
            s_result = BACKUP_RESULT_BAD_ARGUMENT;
            break;
        }
        memcpy((void *) (uintptr_t) dst, s_save + src, len);
        break;
    case CARD_REQ_WRITE_BACKUP:
    case CARD_REQ_PROGRAM_BACKUP:
        if ((uint64_t) dst + len > SAVE_SIZE) {
            s_result = BACKUP_RESULT_BAD_ARGUMENT;
            break;
        }
        memcpy(s_save + dst, (const void *) (uintptr_t) src, len);
        s_save_dirty = true;
        break;
    case CARD_REQ_VERIFY_BACKUP:
        if ((uint64_t) dst + len > SAVE_SIZE || memcmp(s_save + dst, (const void *) (uintptr_t) src, len) != 0) {
            s_result = BACKUP_RESULT_FAILED;
        }
        break;
    case CARD_REQ_ERASE_PAGE_BACKUP:
    case CARD_REQ_ERASE_SECTOR_BACKUP:
        if ((uint64_t) dst + len <= SAVE_SIZE) {
            memset(s_save + dst, 0xff, len);
            s_save_dirty = true;
        }
        break;
    default:
        port_log("card: backup request %u not supported", reqType);
        s_result = BACKUP_RESULT_NOT_SUPPORTED;
        break;
    }
    complete(callback, callbackArg, isAsync, true);
    return s_result == BACKUP_RESULT_OK;
}

// ------------------------------------------------------------------------------------------------ mods' new files
// A mod's files that the original has not (CTGP Nitro's courses, ...): Mods.java appends them to the ROM with a table
// {u32 offset, u32 size, u8 length, path} and, at the very end, {"XFS1", table offset, count}. FS_OpenFile falls back
// on them for paths the ROM's own file system has not (decomp file_archive_access.c).
static int extra_eq(const char *a, const uint8_t *b, int n) {
    for (int i = 0; i < n; i++) {
        int x = (unsigned char) a[i], y = b[i];
        if (!x) return 0;
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return 0;
    }
    return a[n] == 0;
}

int port_extra_file(const char *path, u32 *top, u32 *bottom) {
    if (!g_rom || g_rom_size < 12) return 0;
    const uint8_t *tail = g_rom + g_rom_size - 12;
    if (memcmp(tail, "XFS1", 4) != 0) return 0;
    uint32_t at, count;
    memcpy(&at, tail + 4, 4);
    memcpy(&count, tail + 8, 4);
    while (*path == '/') path++;
    const uint8_t *p = g_rom + at, *end = tail;
    for (uint32_t i = 0; i < count && p + 9 <= end; i++) {
        uint32_t off, size;
        memcpy(&off, p, 4);
        memcpy(&size, p + 4, 4);
        int n = p[8];
        if (p + 9 + n > end) break;
        if (extra_eq(path, p + 9, n) && (uint64_t) off + size <= g_rom_size) {
            *top = off;
            *bottom = off + size;
            return 1;
        }
        p += 9 + n;
    }
    return 0;
}

// CTGP Nitro 1.1.0 (Europe) as the active mod: its build file, a new file of the mod, names its release.
int port_ctgp_nitro(void) {
    static int known = -1;
    if (known < 0) {
        static const char build[] = "commit ee789393d8113c57069f4c70a7676e1f6bf1694c";
        u32 top, bottom;
        known = port_extra_file("buildinfo.txt", &top, &bottom) && bottom - top >= sizeof(build) - 1 &&
                memcmp(g_rom + top, build, sizeof(build) - 1) == 0;
        if (known) port_log("mod: CTGP Nitro 1.1.0: its cups and arenas are on the cup and stage screens (R)");
    }
    return known;
}
