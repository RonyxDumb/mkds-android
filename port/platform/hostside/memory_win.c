// The DS address space on Windows (32-bit): the regions are reserved at the DS addresses as on Linux (memory.c),
// but Windows maps views of a file at 64 KiB boundaries only, and the VRAM banks move in 16 KiB steps. So the CPU's
// view of VRAM is ordinary memory, and a bank's bytes are moved when its VRAMCNT changes: copied out of the CPU's
// view into the bank block (g_vram_banks) when it leaves an address, and into the CPU's view when it arrives. The
// block is brought up to date from the CPU's view before the renderer reads it (port_vram_sync), and what the
// renderer writes into a bank (the display capture) is copied into the CPU's view (port_vram_bank_written).
#include "port.h"

#if defined(_WIN32) || defined(PORT_VRAM_COPY) // PORT_VRAM_COPY: the same on Linux, to test it
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <pthread.h>
#include <sys/mman.h>
typedef pthread_mutex_t CRITICAL_SECTION;
#define InitializeCriticalSection(l) pthread_mutex_init(l, NULL)
#define EnterCriticalSection pthread_mutex_lock
#define LeaveCriticalSection pthread_mutex_unlock
#define GetLastError() 0
#endif

uint8_t *g_vram_banks;
const uint32_t g_vram_bank_offset[VRAM_BANK_COUNT] = {0x00000, 0x20000, 0x40000, 0x60000, 0x80000,
                                                      0x90000, 0x94000, 0x98000, 0xa0000};
const uint32_t g_vram_bank_size[VRAM_BANK_COUNT] = {0x20000, 0x20000, 0x20000, 0x20000, 0x10000,
                                                    0x4000,  0x4000,  0x8000,  0x4000};
static const uint32_t s_lcdc_addr[VRAM_BANK_COUNT] = {0x06800000, 0x06820000, 0x06840000, 0x06860000, 0x06880000,
                                                      0x06890000, 0x06894000, 0x06898000, 0x068a0000};

#define VPAGE 0x4000u
#define VPAGE_COUNT (DS_VRAM_SIZE / VPAGE)
static int8_t s_page_bank[VPAGE_COUNT];     // bank shown at each page, -1 none, VRAM_BANK_COUNT the port's extra
static uint32_t s_page_offset[VPAGE_COUNT]; // offset of that page in the bank
static CRITICAL_SECTION s_lock;

static uint8_t *page_ptr(uint32_t page) { return (uint8_t *) (uintptr_t) (DS_VRAM_BASE + page * VPAGE); }
static uint8_t *bank_ptr(int bank, uint32_t off) {
    return g_vram_banks + (bank == VRAM_BANK_COUNT ? VRAM_PORT_EXTRA_OFFSET : g_vram_bank_offset[bank]) + off;
}

char g_port_mem_error[2048]; // why the reservation failed

#ifdef _WIN32
// Windows maps things of its own at low addresses before any of the program's code runs (seen at 0x01070000 -
// 0x02470000 on Windows Server). So the DS's addresses are part of the program's image: an uninitialised section,
// placed by the linker after the code and data, from below 0x01ff0000 (the image starts at 0x00400000) past
// 0x09000000. Windows reserves it with the program, zeroed and writable.
#define DS_WINDOW_SIZE 0x08c00000u
extern uint8_t g_ds_window[]; // windows/dsmem.c (the first object linked, so the section follows .data)
#endif

#ifdef _WIN32
// The module (DLL or program) whose image starts at a base, if any.
static void GetMappedFileNameW_ptr(void *base, wchar_t *name) {
    HMODULE m = NULL;
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCWSTR) base, &m) && m == (HMODULE) base)
        GetModuleFileNameW(m, name, MAX_PATH);
}
#endif

// Reserves and commits [addr, addr + size), extended to the 64 KiB boundaries Windows works in.
static bool reserve(uint32_t addr, uint32_t size) {
    uint32_t start = addr & ~0xffffu, end = (addr + size + 0xffffu) & ~0xffffu;
#ifdef _WIN32
    uint32_t w = (uint32_t) (uintptr_t) g_ds_window;
    if (addr >= w && addr + size <= w + DS_WINDOW_SIZE) return true; // in the image (above)
    void *p = VirtualAlloc((void *) (uintptr_t) start, end - start, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
#else
    void *p = mmap((void *) (uintptr_t) start, end - start, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
#endif
    if (p != (void *) (uintptr_t) start) {
#ifdef _WIN32
        // What holds the place (the CI's --check shows it).
        MEMORY_BASIC_INFORMATION mi;
        size_t at = strlen(g_port_mem_error);
        for (uint32_t q = start; q < end && at < sizeof(g_port_mem_error) - 120; q += (uint32_t) mi.RegionSize) {
            if (!VirtualQuery((void *) (uintptr_t) q, &mi, sizeof(mi)) || !mi.RegionSize) break;
            if (mi.State != MEM_FREE) {
                wchar_t name[MAX_PATH] = L"";
                GetMappedFileNameW_ptr(mi.AllocationBase, name);
                at += (size_t) snprintf(g_port_mem_error + at, sizeof(g_port_mem_error) - at,
                                        "%08x+%x taken (base %p, state %lx, type %lx) %ls\n", q, (unsigned) mi.RegionSize,
                                        mi.AllocationBase, mi.State, mi.Type, name);
            }
        }
        if (p) VirtualFree(p, 0, MEM_RELEASE);
#endif
        port_log("memory: cannot reserve %08x+%x (error %lu)", start, end - start, (unsigned long) GetLastError());
        return false;
    }
    return true;
}

int port_shared_create(const char *name, size_t size) {
    (void) name, (void) size;
    return -1;
}

bool port_mem_init_fd(int vram_fd) {
    (void) vram_fd;
    return port_mem_init();
}

bool port_mem_init(void) {
    static int state; // 1 reserved, -1 failed: tried once
    if (state) return state > 0;
    state = -1;
    // ITCM (0x01ff8000) and main RAM are one reservation (64 KiB boundaries).
    bool ok = reserve(DS_ITCM_BASE, DS_MAIN_BASE + DS_MAIN_SIZE - DS_ITCM_BASE);
    ok &= reserve(DS_IO_BASE, DS_IO_SIZE);
    ok &= reserve(DS_IO2_BASE, 0x4000);
    ok &= reserve(DS_PLTT_BASE, 0x4000);
    ok &= reserve(DS_VRAM_BASE, DS_VRAM_SIZE);
    ok &= reserve(DS_OAM_BASE, 0x4000);
    ok &= reserve(DS_GBA_BASE, 0x4000);
    if (!ok) return false;
#ifdef _WIN32
    g_vram_banks = VirtualAlloc(NULL, VRAM_TOTAL_SIZE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
#else
    g_vram_banks = calloc(1, VRAM_TOTAL_SIZE);
#endif
    if (!g_vram_banks) return false;
    InitializeCriticalSection(&s_lock);
    memset(s_page_bank, -1, sizeof(s_page_bank));
    IO16(0x130) = 0x03ff; // KEYINPUT: nothing pressed
    for (int bank = 0; bank < VRAM_BANK_COUNT; bank++) port_vram_remap(bank);
    state = 1;
    return true;
}

// At load, before anything else takes the low addresses.
__attribute__((constructor)) static void reserve_early(void) { port_mem_init(); }

static uint32_t cpu_address(int bank, uint8_t cnt) {
    if (!(cnt & 0x80)) return 0;
    uint32_t mst = cnt & 7, ofs = (cnt >> 3) & 3;
    switch (bank) {
    case VRAM_A:
    case VRAM_B:
    case VRAM_C:
    case VRAM_D:
        if (bank >= VRAM_C && mst == 4) return bank == VRAM_C ? 0x06200000 : 0x06600000;
        switch (mst & 3) {
        case 0: return s_lcdc_addr[bank];
        case 1: return 0x06000000 + ofs * 0x20000;
        case 2: return bank <= VRAM_B ? 0x06400000 + (ofs & 1) * 0x20000 : 0;
        default: return 0;
        }
    case VRAM_E:
        switch (mst) {
        case 0: return s_lcdc_addr[bank];
        case 1: return 0x06000000;
        case 2: return 0x06400000;
        default: return 0;
        }
    case VRAM_F:
    case VRAM_G:
        switch (mst) {
        case 0: return s_lcdc_addr[bank];
        case 1: return 0x06000000 + (ofs & 1) * 0x4000 + (ofs >> 1) * 0x10000;
        case 2: return 0x06400000 + (ofs & 1) * 0x4000 + (ofs >> 1) * 0x10000;
        default: return 0;
        }
    case VRAM_H:
        switch (mst & 3) {
        case 0: return s_lcdc_addr[bank];
        case 1: return 0x06200000;
        default: return 0;
        }
    case VRAM_I:
        switch (mst & 3) {
        case 0: return s_lcdc_addr[bank];
        case 1: return 0x06208000;
        case 2: return 0x06600000;
        default: return 0;
        }
    }
    return 0;
}

// A page leaves the CPU's view: its bytes go back to their bank, and the page reads 0 (nothing mapped).
static void page_drop(uint32_t page) {
    if (s_page_bank[page] < 0) return;
    memcpy(bank_ptr(s_page_bank[page], s_page_offset[page]), page_ptr(page), VPAGE);
    memset(page_ptr(page), 0, VPAGE);
    s_page_bank[page] = -1;
}

static void page_show(uint32_t page, int bank, uint32_t off) {
    page_drop(page); // a bank mapped over another: the later one is seen
    s_page_bank[page] = (int8_t) bank;
    s_page_offset[page] = off;
    memcpy(page_ptr(page), bank_ptr(bank, off), VPAGE);
}

void port_vram_remap(int bank) {
    static const uint32_t cnt_offset[VRAM_BANK_COUNT] = {0x240, 0x241, 0x242, 0x243, 0x244, 0x245, 0x246, 0x248, 0x249};
    EnterCriticalSection(&s_lock);
    for (uint32_t page = 0; page < VPAGE_COUNT; page++) {
        if (s_page_bank[page] == bank || (bank == VRAM_I && s_page_bank[page] == VRAM_BANK_COUNT)) page_drop(page);
    }
    uint32_t base = cpu_address(bank, IO8(cnt_offset[bank]));
    if (base != 0) {
        for (uint32_t off = 0; off < g_vram_bank_size[bank]; off += VPAGE) {
            uint32_t page = (base - DS_VRAM_BASE + off) / VPAGE;
            if (page >= VPAGE_COUNT) break;
            page_show(page, bank, off);
        }
        uint32_t extra = (0x06604000 - DS_VRAM_BASE) / VPAGE; // the port's extra sprite characters (port.h)
        if (bank == VRAM_I && base == 0x06600000 && s_page_bank[extra] < 0) page_show(extra, VRAM_BANK_COUNT, 0);
    }
    LeaveCriticalSection(&s_lock);
}

// The bank block from the CPU's view, before the renderer's copy of it (frame.c).
void port_vram_sync(void) {
    EnterCriticalSection(&s_lock);
    for (uint32_t page = 0; page < VPAGE_COUNT; page++) {
        if (s_page_bank[page] >= 0) memcpy(bank_ptr(s_page_bank[page], s_page_offset[page]), page_ptr(page), VPAGE);
    }
    LeaveCriticalSection(&s_lock);
}

// The renderer wrote [off, off + size) of a bank (the display capture): into the CPU's view too, where it is shown.
void port_vram_bank_written(int bank, uint32_t off, uint32_t size) {
    EnterCriticalSection(&s_lock);
    for (uint32_t page = 0; page < VPAGE_COUNT; page++) {
        if (s_page_bank[page] != bank) continue;
        uint32_t po = s_page_offset[page];
        uint32_t a = off > po ? off : po, b = off + size < po + VPAGE ? off + size : po + VPAGE;
        if (a < b) memcpy(page_ptr(page) + (a - po), bank_ptr(bank, a), b - a);
    }
    LeaveCriticalSection(&s_lock);
}
#endif
