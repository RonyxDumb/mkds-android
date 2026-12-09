#include "Main/Menu/picks_holder.h"
#include "Main/Race/race_setup.h"
#include "Main/Kart/karts.h"
#include "Main/Race/race_setup_block.h"
#include "Main/Menu/menu_screen_switch.h"
#include "Main/Menu/single_play_select_screen3.h"
#include "Main/Race/race_hud_keyboard_map_object_work.h"

#pragma thumb on

s32 GetFramesSinceMenuScreenSwitch(void) {
    return gMenuScene->mFramesSinceScreenSwitch;
}

u32 GetMenuScreenSwitched(void) {
    return (gMenuScene->mScreenSwitched);
}

u32 GetPreviousMenuScreenNumber(void) {
    return (gMenuScene->mPreviousScreenNumber);
}

u32 GetMenuScreenNumber(void) {
    return (gMenuScene->mScreenNumber);
}

u32 GetNextMenuScreenNumber(void) {
    return (gMenuScene->mNextScreenNumber);
}

#pragma thumb off

#pragma optimize_for_size on
#pragma thumb on
void SwitchMenuScreen(s32 screenNumber, s32 nextScreenNumber) {
#ifdef PLATFORM_PORT
    {
        // Shy Guy (issue #41) has one kart, which the kart screen does not list: his kart is set when he is chosen,
        // and the kart screen is passed over, forwards to the screen after it, backwards to the character screen.
        static const s32 screens[3][3] = {
            {SCREEN_SELECT_KART_GRAND_PRIX, SCREEN_SELECT_CHARACTER_GRAND_PRIX, SCREEN_SELECT_CUP_GRID_GRAND_PRIX},
            {SCREEN_SELECT_KART_TIME_ATTACK, SCREEN_SELECT_CHARACTER_TIME_ATTACK, SCREEN_SELECT_CUP_GRID_TIME_ATTACK},
            {SCREEN_SELECT_KART_VS, SCREEN_SELECT_CHARACTER_VS, SCREEN_SELECT_RACE_RULE_VS},
        };
        for (s32 i = 0; i < 3; i++) {
            if (screenNumber != screens[i][0]) continue;
            if (gMenuScene->mScreenNumber == screens[i][1]) {
                if (GetRaceSetupCopy()->mEntries[0].mCharacterIndex == CHARACTER_HEYHO) {
                    // What the kart screen does when it opens (the picks learn every entry's character) and when
                    // its choice is confirmed (the computer players' karts are drawn): without it, in VS, they kept
                    // no kart and their drivers were placed from no kart's offsets.
                    ClearNonParticipantKartIndices();
                    GetRaceSetupCopy()->mEntries[0].mKartIndex = KART_INDEX_HEYHO;
                    GetRaceSetupCopy()->mEntries[0].mKartStored = 1;
                    FillRandomKartIndices();
                    screenNumber = screens[i][2];
                }
            } else if (GetRaceSetupCopy()->mEntries[0].mCharacterIndex == CHARACTER_HEYHO) {
                screenNumber = screens[i][1];
            }
            break;
        }
    }
#endif
    gMenuScene->mFramesSinceScreenSwitch = 0;
    gMenuScene->mScreenSwitched = 1;
    gMenuScene->mPreviousScreenNumber = gMenuScene->mScreenNumber;
    gMenuScene->mScreenNumber = screenNumber;
    gMenuScene->mNextScreenNumber = nextScreenNumber;
}
#pragma thumb off
