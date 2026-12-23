#pragma once

#include "types.h"

u32 TitleSlideInReturnArgumentWrapper(u32 value);

void SetupAndDrawTitleTable(void);

void SetupTitleTable(void);

#ifdef PLATFORM_PORT
extern int gPortTitleUpdates;
void PortTitleUpdatesInit(void *heap);
void PortTitleUpdatesLoad(void *heap, s32 charOffset);
void PortTitleUpdatesPress(void);
#endif
