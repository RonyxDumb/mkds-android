// The DS's addresses as part of the program's image (hostside/memory_win.c): zeroed data, the first the program's
// zeroed data holds (this object is linked first), so that it starts right after the code and data, below 0x01ff0000,
// and Windows reserves it with the program before anything else can take those addresses.
#include <stdint.h>
__attribute__((aligned(4096))) uint8_t g_ds_window[0x08c00000];
