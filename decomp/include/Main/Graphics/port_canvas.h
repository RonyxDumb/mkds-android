#pragma once

#include "types.h"

// The port's one-screen menus: each menu screen is drawn on one canvas as wide as the display. The menu says where
// each of its elements goes, anchored to the canvas' left edge, its middle or its right edge, instead of the
// renderer cutting the two DS screens into pieces. Elements are the cells a layout table draws (their place on the
// DS screen before the menu's own slides, so that a sliding element keeps its anchor) and the background layers.
// The renderer draws each DS screen whole across the canvas with these offsets (gpu2d), so nothing is ever cut.

enum { PORT_CANVAS_TOP, PORT_CANVAS_TOUCH };
enum { PORT_CANVAS_LEFT, PORT_CANVAS_MIDDLE, PORT_CANVAS_RIGHT };
// Added to an anchor: dy counts from the canvas' bottom (the DS screen's bottom at the canvas' bottom), not from the
// top of the content (which is centred in the canvas' height).
#define PORT_CANVAS_BOTTOM 0x10

// The elements of a screen whose centre lies in x0..x1, y0..y1 (DS pixels): moved to the anchor, then by dx, dy.
typedef struct PortCanvasPlace {
    s8 mScreen;
    s8 mAnchor;
    s16 mX0, mY0, mX1, mY1;
    s16 mDx, mDy;
} PortCanvasPlace;

// A background layer: hidden (mShown 0), or moved like the elements.
typedef struct PortCanvasLayer {
    s8 mScreen;
    s8 mBg;
    s8 mShown;
    s8 mAnchor;
    s16 mDx, mDy;
} PortCanvasLayer;

typedef struct PortCanvasSpec {
    u16 mHeight;   // DS pixels shown from the display's top to its bottom (192: the DS screen's height; more: smaller)
    u16 mMinWidth; // narrower displays: taller, so that the canvas is at least this wide (the content centred in it)
    u8 mPlaceCount;
    u8 mLayerCount;
    const PortCanvasPlace *mPlaces;
    const PortCanvasLayer *mLayers;
} PortCanvasSpec;

#ifdef PLATFORM_PORT
// DrawLayoutEntry: the OAMs first..first+count-1 of an OAM list belong to an element centred at x, y.
void PortCanvasNoteOams(const void *list, u32 first, u32 count, s32 x, s32 y);
// GX_LoadOAM / GXS_LoadOAM: an OAM list goes to an engine.
void PortCanvasLoadOam(BOOL sub, const void *src, u32 offset, u32 size);
#endif
