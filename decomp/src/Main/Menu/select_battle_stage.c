#include "Main/Menu/select_battle_stage.h"
#include "Main/System/port_unused.h"
#include "Main/Race/race_setup.h"
#include "Main/Menu/menu_screen_switch.h"
#include "Main/Menu/battle_stage_entry.h"
#include "01/Menu/select_battle_stage_screen.h"
#include "Main/Race/race_setup_block.h"
#include "touch_panel_sampling.h"

#pragma optimize_for_size on
#pragma thumb on
void UpdateSelectBattleStage(void) {
    s32 courseIds[6] = {COURSE_ID_MINI_STAGE1, COURSE_ID_MINI_STAGE2,   COURSE_ID_MINI_STAGE3,
                        COURSE_ID_MINI_STAGE4, COURSE_ID_MINI_BLOCK_64, COURSE_ID_MINI_DOKAN_GC};
    s32 result;

    result = AdvanceSelectBattleStage();
    switch (result) {
        case 0:
        case 1:
        case 2:
        case 3:
        case 4:
        case 5:
#ifdef PLATFORM_PORT
        {
            // CTGP Nitro's arenas (select_battle_stage_screen.c), raced as the game's stage of their kind.
            extern int gPortCtgpArenas;
            extern u32 PortCtgpResolve(u32 courseOrFile);
            GetRaceSetupCopy()->mCourseId =
                PortCtgpResolve(gPortCtgpArenas ? (u32) (0x72 + result) : (u32) courseIds[result]);
        }
#else
            GetRaceSetupCopy()->mCourseId = courseIds[result];
#ifdef PLATFORM_PORT
            // The Block City stage the menu never got (single player: the other consoles would load another one).
            if (PORT_UNUSED_MINI_BLOCK && courseIds[result] == COURSE_ID_MINI_BLOCK_64 &&
                gStartupWork->mConnectionKind == CONNECTION_KIND_NONE) {
                GetRaceSetupCopy()->mCourseId = COURSE_ID_MINI_BLOCK;
            }
#endif
#endif
            SwitchMenuScreen(SCREEN_NEXT_RACE_SETUP, SCREEN_NONE);
            break;
        case -3:
            SwitchMenuScreen(SCREEN_SELECT_RACE_RULE_BATTLE, SCREEN_NONE);
            break;
        case -2:
            SwitchMenuScreen(SCREEN_SELECT_GAME, SCREEN_NONE);
            BattleStageSetMenuEntryKind(0);
            BattleStageSetRaceSetupRequested(1);
            break;
        case -1:
            SwitchMenuScreen(0x1b, SCREEN_NONE);
            BattleStageSetMenuEntryKind(0);
            BattleStageSetRaceSetupRequested(1);
            break;
    }
}
#pragma thumb off
