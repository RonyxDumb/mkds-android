#pragma once
// The port's cheats (Settings → Kart / Items / Characters), as in the Nintendo Switch port MKDS_RE_NX: for the
// player's kart, in races on this device only (not online or wireless). Their settings are bytes 33.. of
// g_port_settings (see 01/Menu/option_port_settings_impl.h); the code is in Main/Kart/port_cheats_impl.h.
#ifdef PLATFORM_PORT
#include "types.h"

enum {
    // byte 33
    PORT_CHEAT_STAR = 1 << 0,          // permanent star
    PORT_CHEAT_OFFROAD = 1 << 1,       // no terrain slowdown
    PORT_CHEAT_MINI_TURBO = 1 << 2,    // easy mini-turbo
    PORT_CHEAT_NO_SPIN = 1 << 3,       // no spin-outs
    PORT_CHEAT_NO_SHRINK = 1 << 4,     // no lightning shrink
    PORT_CHEAT_NO_INK = 1 << 5,        // no Blooper ink
    PORT_CHEAT_MOON_JUMP = 1 << 6,     // a much higher hop
    PORT_CHEAT_FAST_RESPAWN = 1 << 7,  // quick respawn
    // byte 34
    PORT_CHEAT_PERFECT_START = 1 << 8,  // strongest rocket start
    PORT_CHEAT_GHOST_TRAFFIC = 1 << 9,  // drive through cars, buses and trucks
    PORT_CHEAT_GHOST_RACERS = 1 << 10,  // drive through the other racers
    PORT_CHEAT_ALWAYS_TURBO = 1 << 11,  // boost again when a boost ends
    PORT_CHEAT_MUSHROOMS = 1 << 12,     // infinite mushrooms
    PORT_CHEAT_FAST_ROULETTE = 1 << 13, // instant roulette
    PORT_CHEAT_RAPID_FIRE = 1 << 14,    // hold the item button
    PORT_CHEAT_NO_CPU_ITEMS = 1 << 15,  // CPU rivals get no items
    // byte 35
    PORT_CHEAT_LONG_BOO = 1 << 16,        // the Boo lasts twice as long
    PORT_CHEAT_LONG_BULLET_BILL = 1 << 17, // Bullet Bill lasts up to twice as long
    PORT_CHEAT_BLUE_SHELL_SHIELD = 1 << 18,
    PORT_CHEAT_KART_BOUNCE = 1 << 19,     // karts squash and stretch as they bounce
    PORT_CHEAT_COMPLETE = 1 << 20,        // everything unlocked in the menus (the save is kept)
    PORT_CHEAT_FAST_BLUE_SHELL = 1 << 21, // the player's blue shells chase faster
    PORT_CHEAT_MEGA_BOMBS = 1 << 22,      // twice the blast radius of the player's Bob-ombs
    PORT_CHEAT_SHORT_FUSE = 1 << 23,      // the player's Bob-ombs go off shortly after they land
};

// Values (bytes 36..): top speed 100% + 25% per step (0..12), VS lap count (0: the game's, 1..5), item box override,
// refill item and CPU item box (0 off, else item + 1, ItemInfoIndex), player and CPU size (0 100%, 1 50%, 2 75%,
// 3 125%, 4 150%, 5 200%).
enum {
    PORT_CHEAT_BYTE = 33,
    PORT_CHEAT_SPEED = 36,
    PORT_CHEAT_LAPS = 37,
    PORT_CHEAT_ITEM = 38,
    PORT_CHEAT_REFILL = 39,
    PORT_CHEAT_CPU_ITEM = 40,
    PORT_CHEAT_PLAYER_SIZE = 41,
    PORT_CHEAT_CPU_SIZE = 42,
    // Issue #116 (bytes 48..): CPU speed (0 as the game, 1 75%, 2 50%, 3 25%, 4 frozen at the start line), the fun
    // bits below, and how hard karts push each other (0 as the game, 1 none, 2 50%, 3 150%, 4 200%).
    PORT_CHEAT_CPU_SPEED = 48,
    PORT_CHEAT_FUN = 49,
    PORT_CHEAT_PUSH = 50,
};
// Byte 49: every racer celebrates all race long (only the animation), every kart slides as on ice.
enum { PORT_FUN_CELEBRATE = 1 << 0, PORT_FUN_SLIPPERY = 1 << 1 };
void PortCheatCpuSpeedLimit(struct Kart *kart, s32 *goal); // the CPUs' speed limit goal
BOOL PortCheatFun(u32 bit);                         // a byte 49 bit, in races where cheats apply
s32 PortCheatEase(s32 easeFactor);                  // ITCM/kart_velocity.c: how fast the karts' motion follows them
s32 PortCheatPush(s32 pushScale);                   // kart_drift.c ApplyKartPush
void PortCheatCelebrate(struct Kart *kart);         // character_animation.c, each animated racer each frame

struct Kart;
struct KartItems;
// The cheat is on and allowed for this kart (the player's; NULL: any race where cheats apply).
BOOL PortCheat(u32 flag, const struct Kart *kart);
// A value cheat (bytes above), 0 when cheats do not apply.
s32 PortCheatValue(s32 index);
BOOL PortCheatsAllowed(void);
void PortCheatsStep(void);                         // race.c, after UpdateKarts
void PortCheatsItems(struct KartItems *kartItems); // ITCM/kart_items_update.c, each kart's items each frame
s32 PortCheatItemResult(struct KartItems *kartItems, s32 result); // the roulette's result
void PortCheatSpeedLimit(struct Kart *kart, s32 *goal);           // ITCM/kart_motion.c UpdateKartSpeedLimitGoal
void PortCheatMiniTurbo(struct Kart *kart);                       // kart_drift.c, before a drift ends
#endif
