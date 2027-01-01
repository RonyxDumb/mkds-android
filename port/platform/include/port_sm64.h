// Mario 64 mode: Mario of Super Mario 64 (libsm64, run on the host side with the player's own SM64 ROM) in place of
// the player's kart. Shared by the game (decomp Main/Kart/port_sm64_impl.h), the platform layer (sm64.c), the host
// side (hostside/sm64.c) and the renderers: plain fixed-size types only (the guest image has 32-bit pointers).
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// Mario's texture atlas (libsm64: 11 textures of 64 x 64, RGBA), drawn from a 1024 x 64 texture.
#define PORT_SM64_TEX_W 704
#define PORT_SM64_TEX_H 64
#define PORT_SM64_MAX_TRIS 1024

// The TEXIMAGE_PARAM of Mario's polygons: direct colour, 1024 x 64, at an address no DS texture can have (its end
// would be past the 512 KiB of texture VRAM). The renderers draw it with the atlas of the frame snapshot.
#define PORT_SM64_TEXIMAGE ((7u << 26) | (3u << 23) | (7u << 20) | 0xffffu)

// One collision triangle in SM64 units (libsm64 SM64Surface).
typedef struct PortSm64Surface {
    short type;
    short force;
    unsigned short terrain;
    short pad;
    int v[3][3];
} PortSm64Surface;

typedef struct PortSm64Input {
    float cam_look_x, cam_look_z; // where the camera looks (from the camera towards Mario)
    float stick_x, stick_y;       // -1..1, stick_y > 0 towards the camera
    unsigned char a, b, z, pad;
} PortSm64Input;

// One vertex of Mario's mesh: the position relative to Mario's in SM64 units x 8, the texture coordinates in texels
// x 16 (on the 1024 x 64 texture) and the colour (0..31, lit).
typedef struct PortSm64Vertex {
    short x, y, z;
    short s, t;
    unsigned char r, g, b, pad;
} PortSm64Vertex;

typedef struct PortSm64Output {
    float pos[3];
    float vel[3];
    float face_angle; // radians, 0 towards +z
    float forward_vel;
    unsigned int action;
    short health;
    unsigned short tri_count;
    unsigned int particle_flags;
    int floor_kind; // 0 ground, 1 a fall boundary of the course below Mario (close), -1 no floor
    float floor_y;
    PortSm64Vertex v[PORT_SM64_MAX_TRIS * 3];
} PortSm64Output;

// PortSm64Surface.force of the course's fall boundaries (a plain floor for Mario, which the game side watches).
#define PORT_SM64_FORCE_FALL 0x7f7f

#ifdef __cplusplus
}
#endif
