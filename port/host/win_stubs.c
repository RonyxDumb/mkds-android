// Windows test program without OpenGL: what host/main.c reaches through weak references in the Linux build (COFF
// has no weak undefined symbols).
#if defined(_WIN32) && !defined(HOST_GL) && !defined(PORT_PC)
#include <stdbool.h>
int g_present_prof;
int g_port_tex_trace;
void gl3d_set_texture_filter(int mode) { (void) mode; }
bool present_one_touch_at(float x, float y, int *part, int *out_x, int *out_y) {
    (void) x, (void) y, (void) part, (void) out_x, (void) out_y;
    return false;
}
#endif
