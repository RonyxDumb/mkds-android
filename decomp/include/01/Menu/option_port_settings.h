#pragma once

#include "types.h"
#include "Main/Graphics/layout_rect_table.h"

// The port's settings on the game's Settings page (src/01/Menu/option_port_settings.c).
LayoutEntryTable *PortOptionSettingsLabelLayout(LayoutEntryTable *labels);
s32 PortOptionSettingsInitLabels(s32 remainingObjBytes);
void PortOptionSettingsUpdate(void);
BOOL PortOptionSettingsInput(void);
void PortOptionSettingsCommit(void);
void PortOptionSettingsRevert(void);
void PortOptionSettingsClosed(void);
