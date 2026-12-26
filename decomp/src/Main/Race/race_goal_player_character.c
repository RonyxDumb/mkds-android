#include "Main/Race/race_goal_player_character.h"
#include "Main/Graphics/chars_block.h"
#include "Main/Race/race_ncer_tables.h"
#include "Main/Menu/message_screen.h"

void CopyPlayerCharacterToRaceGoalMO(void *palette, void *chars) {
    (GetMessageScreenCharBuffer());
    CopyPlayerCharacterPaletteAndChars(palette, 0xc, chars, 0x1b, 8);
}

#include "Main/Race/port_beta_hud.h"
#include "Main/Race/race_ncer_entry_getters.h"
void FillRaceSOPaletteAndChars(void *palette, void *chars) {
#ifdef PLATFORM_PORT
    if (PortBetaLook()) {
        // BETA LOOK: the player's name in yellow (the colors 12 and 13 of the names' palette).
        u32 row = GetRaceSNcerEntry(0x65)->mPOamAttrArray[0].mAttr2 >> 12;
        ((u16 *) palette)[row * 16 + 12] = 0x13ff; // yellow
        ((u16 *) palette)[row * 16 + 13] = 0x0010; // its dark edge
    }
#endif
    RenderKartEntryNames();
    CopyRaceTransferSOAndMapSO(palette, chars);
#ifdef PLATFORM_PORT
    if (PortBetaLook()) PortBetaWriteGlyphs(chars);
#endif
}
