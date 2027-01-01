// The port's cheats (Main/Kart/port_cheats.h), included at the end of Main/Kart/kart_participant_record.c.
#ifdef PLATFORM_PORT
#include "Main/Kart/port_cheats.h"

extern u8 g_port_settings[64];
extern _Bool port_wm7_active(void);

// Races on this device only: not online, not with other consoles, not the demo races or the award.
BOOL PortCheatsAllowed(void) {
    if (gRaceSetup == NULL || gRaceSetup->mMode == MODE_WIFI || port_wm7_active()) return FALSE;
    if (gRaceSetup->mRaceKind != RACE_KIND_NORMAL || IsRaceAwardOrStaffRoll() != 0) return FALSE;
    return TRUE;
}

static u32 PortCheatFlags(void) {
    return g_port_settings[PORT_CHEAT_BYTE] | (g_port_settings[PORT_CHEAT_BYTE + 1] << 8) |
           (g_port_settings[PORT_CHEAT_BYTE + 2] << 16);
}

BOOL PortCheat(u32 flag, const Kart *kart) {
    if (!(PortCheatFlags() & flag) || !PortCheatsAllowed()) return FALSE;
    return kart == NULL || kart->mIndex == gRaceSetup->mEntryIndex;
}

s32 PortCheatValue(s32 index) {
    if (index < PORT_CHEAT_SPEED || index > PORT_CHEAT_PUSH || !PortCheatsAllowed()) return 0;
    return g_port_settings[index];
}

static Kart *PortCheatPlayer(void) {
    if (!PortCheatsAllowed() || gRaceSetup->mEntryIndex >= gKartCount) return NULL;
    return GetKart(gRaceSetup->mEntryIndex);
}

// The Settings' race timer and speedometer (byte 45): the race clock and the player's speed for the app, which draws
// them under the lap counter (os.c g_port_race_time_ms / g_port_race_speed, copied into each frame).
#include "Main/Race/race_clock.h"
void PortRaceHudStep(void) {
    extern u32 g_port_race_time_ms, g_port_race_speed;
    u8 minute, second;
    u16 ms;
    Kart *kart;
    if (gRaceSetup->mEntryIndex >= gKartCount) {
        g_port_race_time_ms = 0;
        g_port_race_speed = 0;
        return;
    }
    kart = GetKart(gRaceSetup->mEntryIndex);
    GetRaceClockTime(&minute, &second, &ms);
    g_port_race_time_ms = 1 + minute * 60000u + second * 1000u + ms; // 0: none
    {
        s32 v = kart->mForwardSpeed < 0 ? -kart->mForwardSpeed : kart->mForwardSpeed;
        g_port_race_speed = (u32) ((s64) v * 135 / 0x10000); // world units per frame, about km/h
    }
}

// Player and CPU size (bytes 41, 42): each kart's scale, held while no game effect (lightning, a squash, the start's
// growing in) sets it.
static void PortCheatSizes(void) {
    static const s32 sizes[6] = {0x1000, 0x800, 0xc00, 0x1400, 0x1800, 0x2000};
    s32 player = PortCheatValue(PORT_CHEAT_PLAYER_SIZE), cpu = PortCheatValue(PORT_CHEAT_CPU_SIZE);
    BOOL bounce = PortCheat(PORT_CHEAT_KART_BOUNCE, NULL);
    static BOOL sBounced;
    s32 i;
    if (player == 0 && cpu == 0 && !bounce && !sBounced) return;
    for (i = 0; i < gKartCount; i++) {
        Kart *k = GetKart(i);
        s32 step = i == gRaceSetup->mEntryIndex ? player : cpu;
        s32 size;
        if ((step <= 0 || step > 5) && !bounce && !sBounced) continue;
        if (k->mEntryFlags & (KART_ENTRY_REMOVED | KART_ENTRY_SCALING_IN)) continue;
        if (k->mEffectFlags & (KART_EFFECT_THUNDER_SHRINK | KART_EFFECT_SCALE_TABLE)) continue;
        if (k->mScale.x == 0) continue;
        size = step > 0 && step <= 5 ? sizes[step] : 0x1000;
        {
            // Bouncing Yaris: stretched while going up, squashed while coming down and on landing.
            s32 stretch = 0;
            if (bounce) {
                stretch = k->mVerticalSpeed / 2;
                if (stretch > 0x500) stretch = 0x500;
                if (stretch < -0x500) stretch = -0x500;
            }
            k->mScale.x = MUL_FIXED12_NO_ROUND(size, 0x1000 - stretch / 2);
            k->mScale.y = MUL_FIXED12_NO_ROUND(k->mScaleYFactor, MUL_FIXED12_NO_ROUND(size, 0x1000 + stretch));
            k->mScale.z = MUL_FIXED12_NO_ROUND(size, 0x1000 - stretch / 2);
        }
    }
    sBounced = bounce;
}

// Each race frame, for the player's kart.
void PortCheatsStep(void) {
    Kart *kart;
    if (PortCheatsAllowed()) PortCheatSizes();
    kart = PortCheatPlayer();
    if (kart == NULL || IsKartEnded(kart->mIndex) != 0) return;
    if (!(kart->mMotionFlags & KART_MOTION_START_DONE)) return; // not before the start
    BOOL normal = kart->mState == KART_STATE_NORMAL &&
                  !(kart->mDriveFlags & (KART_DRIVE_SINKING | KART_DRIVE_RESPAWN_WAIT | KART_DRIVE_RESPAWNING));
    // Permanent star: a new one as soon as none runs (and none ends: kart_reset.c holds its frames).
    if (PortCheat(PORT_CHEAT_STAR, kart) && normal && !(kart->mEffectFlags & KART_EFFECT_STAR_OR_KILLER) &&
        !(kart->mEntryFlags & KART_ENTRY_TERESA)) {
        StartKartStar(kart);
    }
    // Turbo button (Settings → Controls & HUD, byte 47 bits 0-1): a mushroom boost while it is held.
    {
        extern int g_port_turbo;
        if (g_port_turbo && (g_port_settings[47] & 3) && normal && !(kart->mDriveFlags & KART_DRIVE_BOOST)) {
            StartKartKinokoBoost(kart);
        }
    }
    // Always turbo: a mushroom boost again when the boost ends.
    if (PortCheat(PORT_CHEAT_ALWAYS_TURBO, kart) && normal && !(kart->mDriveFlags & KART_DRIVE_BOOST) &&
        (kart->mMotionFlags & KART_MOTION_ON_GROUND)) {
        StartKartKinokoBoost(kart);
    }
    // Quick respawn: the wait after a fall is cut short (its events still run, in order).
    if (PortCheat(PORT_CHEAT_FAST_RESPAWN, kart) && (kart->mDriveFlags & KART_DRIVE_RESPAWN_WAIT)) {
        if (kart->mRespawnFrames > KART_RESPAWN_FADE_OUT_FRAME + 2 &&
            kart->mRespawnFrames < KART_RESPAWN_FOLLOW_KART_FRAME - 1) {
            kart->mRespawnFrames = KART_RESPAWN_FOLLOW_KART_FRAME - 1;
        } else if (kart->mRespawnFrames > KART_RESPAWN_FOLLOW_KART_FRAME &&
                   kart->mRespawnFrames < KART_RESPAWN_END_FRAME) {
            kart->mRespawnFrames = KART_RESPAWN_END_FRAME;
        }
    }
}

// Top speed and no terrain slowdown: the goal of the speed limit (also raises the acceleration, which follows the
// limit).
void PortCheatSpeedLimit(Kart *kart, s32 *goal) {
    if (!PortCheatsAllowed()) return;
    if (kart->mIndex != gRaceSetup->mEntryIndex) {
        PortCheatCpuSpeedLimit(kart, goal);
        return;
    }
    if (PortCheat(PORT_CHEAT_OFFROAD, kart) && kart->mSpeedLimitFactor < TO_FIXED12(1)) {
        s32 base = kart->mPhysicalParam->mBaseSpeedLimit;
        if (*goal < base) *goal = base;
        kart->mSpeedLimitFactor = TO_FIXED12(1);
    }
    s32 step = PortCheatValue(PORT_CHEAT_SPEED);
    if (step > 0 && step <= 12) *goal = (s32) (((s64) *goal * (100 + step * 25)) / 100);
    if (step >= 13 && step <= 15) *goal = (s32) (((s64) *goal * (75 - (step - 13) * 25)) / 100); // 75%, 50%, 25%
}

// CPU speed (issue #116): slower CPU racers, or frozen ones (the AI's goal, point_link_cursor.c / kart_ai_battle.c).
void PortCheatCpuSpeedLimit(Kart *kart, s32 *goal) {
    static const s32 percent[5] = {100, 75, 50, 25, 0};
    s32 cpu = PortCheatValue(PORT_CHEAT_CPU_SPEED);
    if (cpu > 0 && cpu <= 4 && (kart->mEntryFlags & KART_ENTRY_CPU)) *goal = (s32) (((s64) *goal * percent[cpu]) / 100);
}

BOOL PortCheatFun(u32 bit) {
    return (g_port_settings[PORT_CHEAT_FUN] & bit) && PortCheatsAllowed();
}

// Slippery karts: the direction the karts move in follows where they point four times slower.
s32 PortCheatEase(s32 easeFactor) {
    return PortCheatFun(PORT_FUN_SLIPPERY) ? easeFactor / 4 : easeFactor;
}

// Push level.
s32 PortCheatPush(s32 pushScale) {
    static const s32 percent[5] = {100, 0, 50, 150, 200};
    s32 level = PortCheatValue(PORT_CHEAT_PUSH);
    return level > 0 && level <= 4 ? pushScale * percent[level] / 100 : pushScale;
}

// Everyone celebrates: the racers play their win animation (looping) instead of driving, all race long; they go back
// to driving when it is turned off.
void PortCheatCelebrate(Kart *kart) {
    static u8 sDancing[8];
    ModelAnimation *animation = kart->mKartModelsEntry->mCharacterAnimation;
    s32 slot = kart->mIndex & 7;
    if (kart->mEntryFlags & (KART_ENTRY_RESULT_WON | KART_ENTRY_RESULT_LOST)) return; // the race's own end
    if (PortCheatFun(PORT_FUN_CELEBRATE)) {
        if (animation->mCurrentIndex == 0 && !kart->mKartModelsEntry->mAnimationState.mNextAnimationPending) {
            SetModelAnimationEntryLoopMode(animation, 2, 1);
            StartModelAnimationBlend(animation, 2);
            sDancing[slot] = 1;
        }
    } else if (sDancing[slot]) {
        sDancing[slot] = 0;
        if (animation->mCurrentIndex == 2) StartModelAnimationBlend(animation, 0);
    }
}

// Easy mini-turbo: any drift gives the mini-turbo when it ends.
void PortCheatMiniTurbo(Kart *kart) {
    if (PortCheat(PORT_CHEAT_MINI_TURBO, kart) && kart->mDriftCharge >= KART_DRIFT_CHARGE_STARTED &&
        (kart->mMotionFlags & KART_MOTION_DRIFTING)) {
        kart->mDriftCharge = KART_DRIFT_CHARGE_MINI_TURBO_READY;
    }
}

// Items, each kart's each frame (after the game's own step).
void PortCheatsItems(KartItems *kartItems) {
    static s32 sLastHeld = ITEM_INFO_NONE;
    if (!PortCheatsAllowed() || kartItems->mKartIndex != gRaceSetup->mEntryIndex) return;
    Kart *kart = kartItems->mKart;
    HeldItem *held = &kartItems->mHeldItem;
    BOOL empty = held->mItemInfoIndex == ITEM_INFO_NONE && kartItems->mSlotState == KART_ITEMS_SLOT_IDLE &&
                 kartItems->mActiveItem == ITEM_INFO_NONE;
    // Infinite mushrooms: the last mushroom used comes back.
    if (PortCheat(PORT_CHEAT_MUSHROOMS, kart) && empty &&
        (sLastHeld == ITEM_INFO_KINOKO || sLastHeld == ITEM_INFO_KINOKO_THREE || sLastHeld == ITEM_INFO_KINOKO_P)) {
        SetHeldItem(held, sLastHeld);
        empty = FALSE;
    }
    // Refill: the chosen item whenever the slot is empty.
    s32 refill = PortCheatValue(PORT_CHEAT_REFILL);
    if (empty && refill > 0 && refill <= ITEM_INFO_TERESA + 1 && (kart->mMotionFlags & KART_MOTION_START_DONE)) {
        SetHeldItem(held, refill - 1);
    }
    // Rapid fire: holding the item button uses the item again and again.
    if (PortCheat(PORT_CHEAT_RAPID_FIRE, kart) && (kartItems->mFlags & KART_ITEMS_KEY_DOWN)) {
        kartItems->mFlags |= KART_ITEMS_START_USE;
    }
    sLastHeld = held->mItemInfoIndex;
}

// The roulette's result: the item box override (the player's) or the CPU item box; no items for the CPU rivals.
s32 PortCheatItemResult(KartItems *kartItems, s32 result) {
    if (!PortCheatsAllowed()) return result;
    // Random items (Settings, byte 46 bit 5; issue #109): any item of the race's, whatever the place.
    if ((g_port_settings[46] & 0x20) && result != ITEM_INFO_NONE) {
        RandomState64 *random = &gRaceProgress->mLocalRandom;
        s32 items[ITEM_INFO_TERESA + 1], count = 0, i;
        for (i = 0; i <= ITEM_INFO_TERESA; i++) {
            if (gItemInfos[i].mEnabled) items[count++] = i;
        }
        if (count > 0) {
            random->mValue = random->mMultiplier * random->mValue + random->mIncrement;
            result = items[(u32) (((random->mValue >> 32) * (u64) count) >> 32)];
        }
    }
    s32 player = kartItems->mKartIndex == gRaceSetup->mEntryIndex;
    s32 choice = PortCheatValue(player ? PORT_CHEAT_ITEM : PORT_CHEAT_CPU_ITEM);
    if (choice > 0 && choice <= ITEM_INFO_TERESA + 1) return choice - 1;
    return result;
}
#endif
