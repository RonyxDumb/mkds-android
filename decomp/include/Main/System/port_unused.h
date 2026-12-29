#pragma once
// The port's "Unused Developer Stuff" (the app's settings): what the game's code or data still holds and never uses,
// each behind a switch of its own, all off by default. With every switch off the game runs as before.
//   byte 47: 0x08 screen blur while boosting, 0x10 moving paintings, 0x20 music only, 0x40 the Test scene (in the
//            place of Records on the title screen), 0x80 mini_block_course (in the place of the N64 Block Fort)
//   byte 45: 0x08 sequence 5 in the records, 0x10 Desert Hills' trees without collision, 0x20 the Japanese keyboard
//   byte 29: a mission of mission.mr that no level lists (0 off, 1.. their order in the file)
#ifdef PLATFORM_PORT
#include "types.h"

extern u8 g_port_settings[48];

#define PORT_UNUSED_BLUR (g_port_settings[47] & 0x08)
#define PORT_UNUSED_PAINTINGS (g_port_settings[47] & 0x10)
#define PORT_UNUSED_MUSIC_ONLY (g_port_settings[47] & 0x20)
#define PORT_UNUSED_TEST_SCENE (g_port_settings[47] & 0x40)
#define PORT_UNUSED_MINI_BLOCK (g_port_settings[47] & 0x80)
#define PORT_UNUSED_SONG (g_port_settings[45] & 0x08)
#define PORT_UNUSED_TREES (g_port_settings[45] & 0x10)
#define PORT_UNUSED_KEYBOARD (g_port_settings[45] & 0x20)
#define PORT_UNUSED_MISSION (g_port_settings[29])

// How much of the frame before stays in the picture, in sixteenths (0: no blur): the weight the DS's display capture
// would blend with. The renderer does the blending (port/platform/gl/post.c).
extern u8 g_port_blur;
// The race is one of the unlisted missions: it has no place in the save file, no record is kept.
extern u8 g_port_unlisted_mission;
void port_log(const char *fmt, ...);
#endif
