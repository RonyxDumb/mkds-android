#pragma once

#include "frame.h"

void gl3d_init(void);
// Texture filtering: 0 the DS's (nearest), 1 smooth, 2 HD (Scale2x twice, then smooth). Any thread; applies at the
// next frame.
void gl3d_set_texture_filter(int mode);
// Renders the polygon list at (256 * wide * scale) x (192 * scale): `wide` > 1 for a list the game projected wider
// than 4:3. With `prev`, polygons found in both lists are drawn at fraction `t` from prev to frame (interpolated
// frames). Returns the colour texture (RGBA, alpha 0..1 as the DS 3D alpha).
uint32_t gl3d_render(const Gx3dFrame *frame, const Gx3dFrame *prev, float t, const FrameSnapshot *snap, int scale,
                     float wide);
// High quality (post.c): 0 off, 1 high, 2 ultra. Any thread; applies at the next frame.
void gl3d_set_post_level(int level);
void gl3d_set_lighting(int zone_style, int sky_glow);
int gl3d_post_level(void);
// The high-quality pass over a rendered race view: screen-space ray-traced sun shadows, ambient occlusion, bloom
// and anti-aliasing. Returns the texture with the result (one per slot).
uint32_t gl3d_post(uint32_t color, uint32_t depth, int w, int h, const Gx3dFrame *f, int slot);
// The game's unused blur of boosts: a view mixed with the one shown before (`keep` sixteenths of it stay per game
// frame; `when` in game frames, so that it lasts as long at any display rate). With 0, returns the view as it is.
uint32_t gl3d_motion_blur(uint32_t color, int w, int h, int slot, int keep, double when);
// Which render target the next gl3d_render uses (0 or 1: one per screen).
void gl3d_use_target(int slot);
