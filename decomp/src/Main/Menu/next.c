#include "Main/Menu/next.h"
#include "Main/System/port_unused.h"
#include "Main/Race/mission_table_value.h"
#include "Main/Menu/second_menu_scene.h"
#include "Main/Race/random_pick.h"
#include "Main/Race/entry_character_kart.h"
#include "Main/Graphics/oam.h"
#include "Main/Menu/single_play_select_screen3.h"
#include "Main/Race/race_setup.h"
#include "Main/Menu/select_kart_ghost_work.h"
#include "Main/System/interpolation_value.h"
#include "Main/System/heap_call.h"
#include "font_glyph_layout.h"
#include "Main/Graphics/cell_file_set.h"
#include "Main/Graphics/font_and_player_character.h"
#include "Main/Graphics/layout_entry_angle.h"
#include "Main/Graphics/locate_bmg_sections.h"
#include "Main/Menu/multi_select_member_group.h"
#include "Main/Race/race_setup_block.h"
#include "touch_panel_sampling.h"
#include "Main/Save/buddy_record_time.h"
#include "cell_transfer_state.h"
#include "00/Menu/wi_fi_vs_setting.h"
#include "Main/Race/race_setup_input.h"
#include "Main/Menu/menu.h"
#include "Main/Menu/multi_simple.h"
#include "Main/Menu/menu_connection_kind.h"
#include "Main/Menu/menu_shared_clear.h"

#ifdef PLATFORM_PORT
// Randomizer (Settings, byte 46 bit 4; issue #109): in Grand Prix and VS races of this console alone, every racer's
// character and kart, the player's too, are drawn at random when the race is set up.
void InitCharacterKartPicks(CharacterKartPicks *picks);
static void PortRandomizeEntries(void) {
    extern int port_setting(int id);
    CharacterKartPicks *picks = gMenuScene->mCharacterKartPicks;
    RaceSetupCopy *copy = GetRaceSetupCopy();
    u32 character, kart;
    u8 entryIndex;
    if (!(port_setting(46) & 0x10) || gStartupWork->mConnectionKind != CONNECTION_KIND_NONE) return;
    if (copy->mMode != MODE_GRAND_PRIX && copy->mMode != MODE_VS) return;
    InitCharacterKartPicks(picks);
    PickRandomCharactersAndKarts(picks);
    for (entryIndex = 0; entryIndex < 8; entryIndex++) {
        if (entryIndex != 0 && copy->mMode != MODE_GRAND_PRIX && copy->mEntries[entryIndex].mCharacterIndex < 0) continue;
        GetEntryCharacterAndKart(picks, entryIndex, &character, &kart);
        copy->mEntries[entryIndex].mCharacterIndex = character;
        copy->mEntries[entryIndex].mKartIndex = kart;
    }
}
#endif

#ifdef PLATFORM_PORT
// Unlisted missions (port_unused.h): mission.mr holds more rows than the table of the levels lists. The n-th row that
// is whole and that no cell of the table names (a cell is the row's number, from 1), or -1. None has its map on the card
// (mrNN_tool.nkm): they run on the course's own, without their coins or gates. The two on the boss stages, whose boss
// is in the missing map, are left out (mr24 stopped the game), and so is mr46, with a class that does not exist.
#define PORT_MISSION_FILE_ROWS 0x80
static BOOL PortMissionRowOk(const MissionFileRow *row) {
    s32 i;
    if (row->mCourseId == 0 || row->mCourseId >= COURSE_ID_MR_STAGE1 || row->mEngineIndex > ENGINE_CLASS_FAST ||
        row->mCharacterIndex0 > 12 || row->mKartIndex0 > 36) {
        return FALSE;
    }
    // The name of its course map: a short word of letters, digits and _.
    for (i = 0; i < 0xc && row->mMissionRunStem[i] != 0; i++) {
        u8 c = row->mMissionRunStem[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')) return FALSE;
    }
    return i >= 2 && i < 0xc;
}

static s32 PortUnlistedMissionRow(s32 number) {
    MissionTable *table = FindFileInLoadedArchives("/missionTable.mtbl");
    MissionFileRow *rows = GetRaceSetupCopy()->mMissionFileRows;
    s32 row, cell, cellCount, found = -1;
    if (table == NULL || rows == NULL) return -1;
    cellCount = GetMissionTableRowCount(table) * GetMissionTableColumnCount(table);
    for (row = 0; row < PORT_MISSION_FILE_ROWS && number > 0; row++) {
        for (cell = 0; cell < cellCount && table->mValues[cell] != row + 1; cell++) {}
        if (cell < cellCount || !PortMissionRowOk(&rows[row])) continue;
        found = row; // past the last one: the last one
        number--;
    }
    return found;
}
#endif

#pragma thumb on
void SetNextGrandPrixEntries(void) {
    u8 entryIndex;
    s32 firstPick;
    s32 secondPick;
    u32 characterIndex;
    u32 kartIndex;

    firstPick = NextRandomBelowByConnectionKind(7) + 1;
    secondPick = NextRandomBelowByConnectionKind(6) + 1;
    if (firstPick <= secondPick) {
        secondPick++;
    }
    SetGivenCharacterAndKart(gMenuScene->mCharacterKartPicks, 0, GetRaceSetupCopy()->mEntries[0].mCharacterIndex,
                             GetRaceSetupCopy()->mEntries[0].mKartIndex);
    PickRandomCharactersAndKarts(gMenuScene->mCharacterKartPicks);
    SetNextRaceEntry(0, GetRaceSetupCopy()->mEntries[0].mCharacterIndex, GetRaceSetupCopy()->mEntries[0].mKartIndex, 0,
                     -1, 3);
    for (entryIndex = 1; entryIndex < 8; entryIndex++) {
        GetEntryCharacterAndKart(gMenuScene->mCharacterKartPicks, entryIndex, &characterIndex, &kartIndex);
        SetNextRaceEntry(entryIndex, characterIndex, kartIndex, 1, -1,
                         entryIndex == firstPick    ? 0
                         : entryIndex == secondPick ? 1
                                                    : 3);
    }
}
#pragma thumb off

#pragma thumb on

void SetNextTimeAttackEntries(void) {
    u8 entryIndex;
    RaceSetupCopy *setupCopy;
    RaceSetupCopy *setupCopyForKart;
    setupCopy = GetRaceSetupCopy();
    setupCopyForKart = GetRaceSetupCopy();
    SetNextRaceEntry(0, setupCopy->mEntries[0].mCharacterIndex, setupCopyForKart->mEntries[0].mKartIndex, 0, 0xffffffff,
                     3);
    entryIndex = 1;
    do {
        SetNextRaceEntryNone(entryIndex);
        entryIndex = entryIndex + 1;
    } while (entryIndex < 8);
}

#pragma thumb off

void SetNextRaceEntryNone(u32 entryIndex) {
    SetNextRaceEntry(entryIndex, 0xffffffff, 0xffffffff, 4, 0xffffffff, 3);
}

#pragma optimize_for_size on
#pragma thumb on
void SetNextRaceEntriesFromRaceSetupCopy(void) {
    u8 entryIndex;
    s32 teamIndex;

    for (entryIndex = 0; entryIndex < 8; entryIndex++) {
        if (GetRaceSetupCopy()->mCpuDifficulty == 0 && GetRaceSetupCopy()->mEntries[entryIndex].mPlayerKind == 1) {
            SetNextRaceEntryNone(entryIndex);
        } else {
            teamIndex = GetRaceSetupCopy()->mUseTeams != 0 ? GetRaceSetupCopy()->mEntries[entryIndex].mTeamIndex : -1;
            SetNextRaceEntry(entryIndex, GetRaceSetupCopy()->mEntries[entryIndex].mCharacterIndex,
                             GetRaceSetupCopy()->mEntries[entryIndex].mKartIndex,
                             GetRaceSetupCopy()->mEntries[entryIndex].mPlayerKind, teamIndex,
                             GetRaceSetupCopy()->mEntries[entryIndex].mListedCpuSlot);
        }
    }
}
#pragma thumb off

void SetNextCpuDifficulty(u32 cpuDifficulty) {
    gRaceSetup->mNextHeader.mCpuDifficulty = cpuDifficulty;
}

void SetNextMode(u32 mode) {
    gRaceSetup->mNextHeader.mMode = mode;
}

void SetNextCupIndex(u32 cupIndex) {
    gRaceSetup->mNextHeader.mCupIndex = cupIndex;
}

void SetNextCourseId(u32 courseId) {
    gRaceSetup->mNextHeader.mCourseId = courseId;
}

void SetNextEngineIndex(u32 engineIndex) {
    gRaceSetup->mNextHeader.mEngineIndex = engineIndex;
}

void SetNextMirrorMode(u32 mirrorMode) {
    gRaceSetup->mNextHeader.mMirrorMode = (u8) mirrorMode;
}

void SetNextGhostRecordIndex(u32 ghostRecordIndex) {
    gRaceSetup->mNextHeader.mGhostRecordIndex = ghostRecordIndex;
}

void SetNextBattleKind(u32 battleKind) {
    gRaceSetup->mNextHeader.mBattleKind = battleKind;
}

void SetNextUseTeams(u32 useTeams) {
    gRaceSetup->mNextHeader.mUseTeams = useTeams;
}

void SetCourseCount(u32 courseCount) {
    gRaceSetup->mCourseCount = courseCount;
}

void SetNextRuleKind(u32 ruleKind) {
    gRaceSetup->mNextHeader.mRuleKind = ruleKind;
}

void SetNextCourseListMode(u32 courseListMode) {
    gRaceSetup->mNextHeader.mCourseListMode = courseListMode;
}

void SetResultArchiveDl(u32 resultArchiveDl) {
    gMenuShared->mResultArchiveDl = resultArchiveDl;
}

u32 GetRaceSetupRequested(void) {
    return (gMenuShared->mRaceSetupRequested);
}

#pragma thumb on
#pragma optimize_for_size on
// Copies the menu picks from the race setup copy into the next setup (entry kind 2: only the cup and course), then
// prepares the CPU numbers and course list when a race setup was requested.
void SetNextRaceSetupFromCopy(void) {
    u16 rowIndex;
    u8 tableRowColumn[2];

    if (GetMenuEntryKind() != 2) {
        if (GetRaceSetupCopy()->mMode == MODE_GRAND_PRIX) {
            switch (GetRaceSetupCopy()->mEngineIndex) {
                case ENGINE_CLASS_SLOW:
                    GetRaceSetupCopy()->mCpuDifficulty = CPU_DIFFICULTY_EASY;
                    break;
                case ENGINE_CLASS_MEDIUM:
                    GetRaceSetupCopy()->mCpuDifficulty = CPU_DIFFICULTY_NORMAL;
                    break;
                case ENGINE_CLASS_FAST:
                    GetRaceSetupCopy()->mCpuDifficulty = CPU_DIFFICULTY_HARD;
                    break;
            }
        }
        SetNextCpuDifficulty(GetRaceSetupCopy()->mCpuDifficulty);
        if (GetRaceSetupCopy()->mMode != MODE_BATTLE && GetRaceSetupCopy()->mMode != MODE_VS) {
            GetRaceSetupCopy()->mUseTeams = 0;
        }
#ifdef PLATFORM_PORT
        PortRandomizeEntries();
#endif
        switch (GetRaceSetupCopy()->mMode) {
            case MODE_GRAND_PRIX:
                SetNextGrandPrixEntries();
                break;
            case MODE_TIME_ATTACK:
                SetNextTimeAttackEntries();
                break;
            case MODE_BATTLE:
            case MODE_VS:
            case MODE_MISSION_RUN:
                SetNextRaceEntriesFromRaceSetupCopy();
                break;
        }
        SetNextMode(GetRaceSetupCopy()->mMode);
        SetNextCupIndex(GetRaceSetupCopy()->mCupIndex);
        if (GetRaceSetupCopy()->mMode == MODE_GRAND_PRIX) {
            GetRaceSetupCopy()->mCourseId = GetCupCourseId(GetRaceSetupCopy()->mCupIndex, 0);
        }
        SetNextCourseId(GetRaceSetupCopy()->mCourseId);
        if (GetRaceSetupCopy()->mMode == MODE_TIME_ATTACK) {
            GetRaceSetupCopy()->mEngineIndex = ENGINE_CLASS_FAST;
        } else if (GetRaceSetupCopy()->mMode == MODE_BATTLE) {
            GetRaceSetupCopy()->mEngineIndex = ENGINE_CLASS_SLOW;
        } else if (GetRaceSetupCopy()->mMode == MODE_VS) {
            if (MenuGetConnectionKind() != CONNECTION_KIND_NONE && GetMultiSimple() != 0) {
                GetRaceSetupCopy()->mEngineIndex = ENGINE_CLASS_MEDIUM;
            }
        }
        SetNextEngineIndex(GetRaceSetupCopy()->mEngineIndex);
        SetNextMirrorMode(GetRaceSetupCopy()->mMirrorMode);
        SetNextGhostRecordIndex(GetRaceSetupCopy()->mGhostRecordIndex);
        SetNextBattleKind(GetRaceSetupCopy()->mBattleKind);
        SetNextUseTeams(GetRaceSetupCopy()->mUseTeams);
        SetCourseCount(GetRaceSetupCopy()->mCourseCount);
        SetNextRuleKind(GetRaceSetupCopy()->mRuleKind);
        SetNextCourseListMode(GetRaceSetupCopy()->mCourseListMode);
        if (GetRaceSetupCopy()->mMode == MODE_MISSION_RUN && MenuMB_IsMultiBootChildWrapper() == 0) {
            rowIndex = GetRaceSetupCopy()->mMissionFileRowIndex;
#ifdef PLATFORM_PORT
            {
                extern int g_port_mission; // tests: MKDS_MISSION, a mission row instead of the chosen one
                if (g_port_mission > 0) rowIndex = g_port_mission - 1;
            }
#endif
#ifdef PLATFORM_PORT
            g_port_unlisted_mission = 0;
            if (PORT_UNUSED_MISSION != 0) {
                s32 unlistedRow = PortUnlistedMissionRow(PORT_UNUSED_MISSION);
                port_log("unlisted mission %d: row %d", (int) PORT_UNUSED_MISSION, (int) unlistedRow);
                if (unlistedRow >= 0) {
                    rowIndex = unlistedRow;
                    g_port_unlisted_mission = 1;
                    // It has no level: level 1's place.
                    tableRowColumn[0] = 1;
                    tableRowColumn[1] = 1;
                }
            }
            if (g_port_unlisted_mission == 0)
#endif
            FindMissionTableCell(GetRaceSetupCopy()->mMissionFileRows[rowIndex].mMissionTableValue, &tableRowColumn[0],
                                 &tableRowColumn[1]);
            SetNextRaceFromMissionRow(&GetRaceSetupCopy()->mMissionFileRows[rowIndex], tableRowColumn[0],
                                      tableRowColumn[1]);
        }
    } else {
        SetNextCupIndex(GetRaceSetupCopy()->mCupIndex);
        SetNextCourseId(GetRaceSetupCopy()->mCourseId);
    }
    if (GetRaceSetupCopy()->mMode == MODE_GRAND_PRIX) {
        SetResultArchiveDl(0);
    } else {
        SetResultArchiveDl(1);
    }
    if (GetRaceSetupRequested() != 0) {
        AssignCpuNumbersAndSetupFirstCourse();
        SetRaceSetupRequested(0);
    }
}
#pragma thumb off
