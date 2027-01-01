// Included once, at the end of src/Main/Kart/karts.c (PLATFORM_PORT).
// Mario 64 mode: with the setting on and the player's Super Mario 64 ROM chosen, the player's kart of a race on this
// console is Mario of SM64 (libsm64, on the host side: port/platform/hostside/sm64.c), who runs, jumps and swims freely
// on the course's collision. The kart's own steps are not run; its position and heading follow Mario, so that the
// camera, the laps and the items go on as usual; Mario is drawn in place of the kart. After the goal the kart drives
// again (the game's own finish run).
#ifdef PLATFORM_PORT

#include "port_sm64.h"
#include "ITCM/sphere_collision.h"
#include "ITCM/collision_slots.h"
#include "ITCM/kart_motion.h"
#include "Main/Race/race_setup_block.h"
#include "Main/Race/kart.h"
#include "Main/Kart/kart_participant_record.h"

int port_sm64_ready(void);
int port_sm64_start_course(const int *points, const short *normals, const void *prisms, unsigned count, float scale,
                           int x, int y, int z);
void port_sm64_stop(void);
void port_sm64_place(int x, int y, int z, int yaw);
void port_sm64_tick(const PortSm64Input *in, PortSm64Output *out);
unsigned port_sm64_buttons(void);
int port_race_driving(void);
void port_log(const char *fmt, ...);
extern CourseCollision gCourseCollision;

// SM64 units per course unit (a course unit is 0x1000 in the game's 20.12 positions): Mario (about 160 units tall)
// as tall as a driver in a kart.
#define PORT_SM64_SCALE 8.0f
#define PORT_SM64_PI 3.14159265f

s32 gPortSm64DrawKart = -1; // the kart drawn as Mario (DrawKarts), -1 none

static struct {
    int state;         // 0 off, 1 Mario, -1 failed for this race
    void *race;        // the race it was set up for
    int kart;          // the kart Mario drives
    unsigned frame;
    float cam_yaw;     // the camera's heading (radians, 0 towards +z), following Mario's
    float safe[3];     // where he last stood on the course (SM64 units), for a fall
    float safe_yaw;
    int safe_timer;
    PortSm64Output out;
} sPortSm64;

static float PortSm64Sin(float x) {
    while (x > PORT_SM64_PI) x -= 2 * PORT_SM64_PI;
    while (x < -PORT_SM64_PI) x += 2 * PORT_SM64_PI;
    // Bhaskara-style approximation refined once (error < 0.001).
    float y = 1.27323954f * x - 0.405284735f * x * (x < 0 ? -x : x);
    return 0.225f * (y * (y < 0 ? -y : y) - y) + y;
}

static float PortSm64Cos(float x) { return PortSm64Sin(x + PORT_SM64_PI / 2); }

static float PortSm64AngleDiff(float a, float b) {
    float d = a - b;
    while (d > PORT_SM64_PI) d -= 2 * PORT_SM64_PI;
    while (d < -PORT_SM64_PI) d += 2 * PORT_SM64_PI;
    return d;
}

// The kart Mario drives in this race, or -1.
static s32 PortSm64Kart(void) {
    gPortSm64DrawKart = -1;
    if (gRace == NULL || gRaceSetup == NULL || gKarts == NULL) return -1;
    if (sPortSm64.race != (void *) gRace) {
        sPortSm64.race = (void *) gRace;
        sPortSm64.state = 0;
        if (gRaceSetup->mRaceKind != RACE_KIND_NORMAL || gRaceSetup->mMode == MODE_WIFI || !port_sm64_ready()) {
            sPortSm64.state = -1;
        }
    }
    if (sPortSm64.state < 0) return -1;
    if (sPortSm64.state == 0) {
        Kart *kart = &gKarts[gRaceSetup->mEntryIndex];
        CourseCollision *c = &gCourseCollision;
        unsigned count = (unsigned) (((u8 *) c->mTree - (u8 *) c->mTriangles) / sizeof(CourseTriangle)) - 1;
        float s = PORT_SM64_SCALE / 4096.0f;
        if (!port_sm64_start_course((const int *) c->mPoints, (const short *) c->mNormals, c->mTriangles, count,
                                    PORT_SM64_SCALE, (int) (kart->mPos.x * s), (int) (kart->mPos.y * s) + 100,
                                    (int) (kart->mPos.z * s))) {
            sPortSm64.state = -1;
            return -1;
        }
        sPortSm64.state = 1;
        sPortSm64.kart = gRaceSetup->mEntryIndex;
        sPortSm64.frame = 0;
        sPortSm64.cam_yaw = (float) kart->mHeadingAngle * (2 * PORT_SM64_PI / 65536.0f);
        sPortSm64.safe[0] = kart->mPos.x * s;
        sPortSm64.safe[1] = kart->mPos.y * s + 100;
        sPortSm64.safe[2] = kart->mPos.z * s;
        sPortSm64.safe_yaw = sPortSm64.cam_yaw;
        sPortSm64.safe_timer = 0;
        port_sm64_place((int) sPortSm64.safe[0], (int) sPortSm64.safe[1], (int) sPortSm64.safe[2],
                        (int) (sPortSm64.cam_yaw * (32768.0f / PORT_SM64_PI)));
        sPortSm64.out.tri_count = 0;
        port_log("sm64: Mario drives kart %d (radius %d, heading %d)", sPortSm64.kart, kart->mRadius >> 12,
                 kart->mHeadingAngle);
    }
    if (IsKartEnded(sPortSm64.kart)) return -1; // the game's finish run
    gPortSm64DrawKart = sPortSm64.kart;
    return sPortSm64.kart;
}

// One step of the game (60 per second; SM64 runs at 30): Mario's step every second one, the kart placed on him.
static void PortSm64Step(Kart *kart) {
    PortSm64Output *o = &sPortSm64.out;
    if ((sPortSm64.frame++ & 1) == 0) {
        unsigned keys = port_race_driving() ? port_sm64_buttons() : 0;
        PortSm64Input in;
        float sx = (keys & 0x10 ? 1.0f : 0) - (keys & 0x20 ? 1.0f : 0); // right, left
        float sy = (keys & 0x80 ? 1.0f : 0) - (keys & 0x40 ? 1.0f : 0); // down (towards the camera), up
        if (sx != 0 && sy != 0) {
            sx *= 0.7071f;
            sy *= 0.7071f;
        }
        in.cam_look_x = PortSm64Sin(sPortSm64.cam_yaw);
        in.cam_look_z = PortSm64Cos(sPortSm64.cam_yaw);
        in.stick_x = sx;
        in.stick_y = sy;
        in.a = (keys & 0x001) != 0;              // A: jump
        in.b = (keys & 0x002) != 0;              // B: punch, kick
        in.z = (keys & (0x100 | 0x800)) != 0;    // R or Y: crouch (Z)
        in.pad = 0;
        port_sm64_tick(&in, o);
        // A fall off the course: back where he last stood.
        int grounded = (o->action & 0x800) == 0; // not ACT_FLAG_AIR
        if (o->floor_kind < 0 || (o->floor_kind == 1 && o->pos[1] - o->floor_y < 400.0f)) {
            port_sm64_place((int) sPortSm64.safe[0], (int) sPortSm64.safe[1] + 50, (int) sPortSm64.safe[2],
                            (int) (sPortSm64.safe_yaw * (32768.0f / PORT_SM64_PI)));
            sPortSm64.cam_yaw = sPortSm64.safe_yaw;
            port_log("sm64: fall (floor %d), back to %d %d %d", o->floor_kind, (int) sPortSm64.safe[0], (int) sPortSm64.safe[1],
                     (int) sPortSm64.safe[2]);
        } else if (grounded && o->floor_kind == 0 && ++sPortSm64.safe_timer >= 15) {
            sPortSm64.safe_timer = 0;
            sPortSm64.safe[0] = o->pos[0];
            sPortSm64.safe[1] = o->pos[1];
            sPortSm64.safe[2] = o->pos[2];
            sPortSm64.safe_yaw = o->face_angle;
        }
        // The camera turns towards where he faces while he moves.
        float k = o->forward_vel > 4.0f ? 0.06f : o->forward_vel < -4.0f ? 0.0f : 0.02f;
        sPortSm64.cam_yaw += PortSm64AngleDiff(o->face_angle, sPortSm64.cam_yaw) * k;
        sPortSm64.cam_yaw = PortSm64AngleDiff(sPortSm64.cam_yaw, 0);
    }
    // Position (half a step ahead on the frames between Mario's steps), velocity and heading.
    float ahead = (sPortSm64.frame & 1) ? 0.0f : 0.5f;
    float s = 4096.0f / PORT_SM64_SCALE;
    kart->mPrevPos = kart->mPos;
    kart->mPos.x = (s32) ((o->pos[0] + o->vel[0] * ahead) * s);
    kart->mPos.y = (s32) ((o->pos[1] + o->vel[1] * ahead) * s);
    kart->mPos.z = (s32) ((o->pos[2] + o->vel[2] * ahead) * s);
    VEC_Subtract(&kart->mPos, &kart->mPrevPos, &kart->mVelocity);
    kart->mHeadingAngle = (u16) (s32) (sPortSm64.cam_yaw * (32768.0f / PORT_SM64_PI));
    QuaternionFromAxisAngle(&gKartStartPlacementHeadingAxis, kart->mHeadingAngle, &kart->mHeadingQuaternion);
    kart->mCombinedQuaternion = kart->mHeadingQuaternion;
    Matrix4x3FromQuaternion(&kart->mRotationMatrix, &kart->mCombinedQuaternion);
    kart->mForward = kart->mRotationRow2;
    kart->mTurnedForward = kart->mForward;
    kart->mRotationRow3 = kart->mPos;
    kart->mDrawBaseMatrix = kart->mRotationMatrix;
    kart->mDrawMatrixPos = kart->mPos;
    kart->mDrawBaseRow3.x = kart->mPos.x >> 4;
    kart->mDrawBaseRow3.y = kart->mPos.y >> 4;
    kart->mDrawBaseRow3.z = kart->mPos.z >> 4;
    kart->mDrawMatrix = &kart->mDrawBaseMatrix;
    kart->mCollisionCenter = kart->mPos;
    kart->mCollisionCenter.y += kart->mRadius + 0x400;
}

// Mario's mesh in place of the kart: from the camera matrix (slot 0x1e, as DrawKart), at his position.
static void PortSm64Draw(Kart *kart) {
    const PortSm64Output *o = &sPortSm64.out;
    u32 p[3];
    s32 i;
    if (o->tri_count == 0) return;
    p[0] = 0x1e;
    NNS_G3dGeBufferOP_N(0x14, p, 1); // MTX_RESTORE
    p[0] = (u32) (kart->mPos.x >> 4);
    p[1] = (u32) (kart->mPos.y >> 4);
    p[2] = (u32) (kart->mPos.z >> 4);
    NNS_G3dGeBufferOP_N(0x1c, p, 3); // MTX_TRANS
    // Vertices are SM64 units x 8 (VTX_16, 4.12); the scale makes them course units / 16 (the matrix's units).
    p[0] = p[1] = p[2] = (u32) (s32) (131072.0f / PORT_SM64_SCALE);
    NNS_G3dGeBufferOP_N(0x1b, p, 3); // MTX_SCALE
    p[0] = (1u << 4) | (3u << 6) | (1u << 15) | (31u << 16) | (8u << 24); // decal, both faces, fog, opaque, id 8
    NNS_G3dGeBufferOP_N(0x29, p, 1); // POLYGON_ATTR
    p[0] = PORT_SM64_TEXIMAGE;
    NNS_G3dGeBufferOP_N(0x2a, p, 1); // TEXIMAGE_PARAM
    p[0] = 0;
    NNS_G3dGeBufferOP_N(0x2b, p, 1); // PLTT_BASE
    NNS_G3dGeBufferOP_N(0x40, p, 1); // BEGIN_VTXS: triangles
    for (i = 0; i < o->tri_count * 3; i++) {
        const PortSm64Vertex *v = &o->v[i];
        p[0] = v->r | (v->g << 5) | (v->b << 10);
        NNS_G3dGeBufferOP_N(0x20, p, 1); // COLOR
        p[0] = (u16) v->s | ((u32) (u16) v->t << 16);
        NNS_G3dGeBufferOP_N(0x22, p, 1); // TEXCOORD
        p[0] = (u16) v->x | ((u32) (u16) v->y << 16);
        p[1] = (u16) v->z;
        NNS_G3dGeBufferOP_N(0x23, p, 2); // VTX_16
    }
    NNS_G3dGeBufferOP_N(0x41, p, 0); // END_VTXS
}

#endif
