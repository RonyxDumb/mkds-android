#pragma once

#include "frame.h"

void gl3d_init(void);
// Texture filtering: 0 the DS's (nearest), 1 smooth, 2 HD (Scale2x twice, then smooth). Any thread; applies at the
// next frame.
void gl3d_set_texture_filter(int mode);
// Renders the polygon list at (256 * wide * scale) x (192 * tall * scale): `wide` > 1 for a list the game projected
// wider than 4:3, `tall` > 1 (RG Rotate fork) for one it projected taller (a square race view; 1 otherwise). With `prev`, polygons found in both lists are drawn at fraction `t` from prev to frame (interpolated
// frames). Returns the colour texture (RGBA, alpha 0..1 as the DS 3D alpha).
uint32_t gl3d_render(const Gx3dFrame *frame, const Gx3dFrame *prev, float t, const FrameSnapshot *snap, int scale,
                     float wide, float tall);
// Which render target the next gl3d_render uses (0 or 1: one per screen).
void gl3d_use_target(int slot);
