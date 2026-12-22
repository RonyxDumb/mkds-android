# RG Rotate fork: UI requirements (720 × 720 square screen)

Target: **Anbernic RG Rotate**. 3.5" IPS, **720 × 720 (1:1)**, about 290 ppi. Unisoc **T618** (2× Cortex-A75 +
6× Cortex-A55), **Mali-G52 MP2**, 3 GB RAM, **Android 12**. The display flips out on a hinge to show a built-in
pad: D-pad, A/B/X/Y, START/SELECT, home, L1/R1/L2/R2 on the back, **no analog sticks**. Whether the panel is a
touch screen, and its refresh rate, still need checking on the device (launch coverage does not say).

Upstream (`RonyxDumb/mkds-android`) is built for phones held in landscape (16:9 and wider). Its "one screen"
modes assume the display is **wider** than the DS's 4:3. A 1:1 display breaks that assumption. Every
requirement below follows from it.

Status: **done** = implemented here and compiles, **not tested on hardware**. **todo** = for the agent with the
device. **verify** = the code is in place, but the right answer depends on how the device behaves.

| # | Requirement | Why | Status | Where |
|---|---|---|---|---|
| R1 | **Never give the game an aspect ratio below 4:3.** | `setWideAspect(w/h)` sent 1.0 to the guest, so the race cameras built a **1:1 frustum**, narrower than the DS's own view. gl3d then shrinks 4:3 polygons by 0.75 to fit that, so the **3D filled only the middle ¾ of the race view**. The one-screen menu canvas also came out narrower than its own layouts. | done | `ControlsView.layoutScreens`, `jni.c setWideAspect` (clamped in both) |
| R2 | **Keep the natural orientation.** | The manifest asks for `sensorLandscape`. On a display that is not wider than tall, Android's `DisplayRotation` picks 90° as "landscape", which can turn the picture a quarter turn relative to the pad. | verify | `MainActivity.onCreate`: `SCREEN_ORIENTATION_NOSENSOR` when the display is square |
| R3 | **Menus: both screens stacked (top over touch), DS-style, as large as possible. Default on square.** | Side by side on 720 × 720 is 360 × 270 per screen. Stacked is **480 × 360** per screen (1.78× the area). "Touch screen only" (720 × 540) and "One screen" (canvas letterboxed to 720 × 540) remain available. | done | `present.c present_draw_one` (`s_menu_mode == 3`); option "Menus → Stacked" in the app settings and in the game's Options → Settings |
| R4 | **Races: race view full width at the top (720 × 540), touch-screen picture (map, ranking, time) whole in the 720 × 180 band below. Default on square.** | The 4:3 race view can't fill 1:1. Upstream centres it with two black 90 px bars and lays the round map *over* the race. Stacking uses the bars and keeps the race uncovered. | done | `present.c race_rects`, `draw_one_race_hud(…, band)`; option "Races → Map below" / "RACE LAYOUT" |
| R5 | **Size race-HUD panels (map, pause, results) from the race view, not the display.** | Upstream sized them from display height (720 rows), but the race view is 540 rows, so the corner map came out about 600 px wide on a 720 px screen. | done | `present.c draw_one_race_hud(r = race rect)` |
| R6 | **Auto 3D resolution from the 4:3 view, not the display height.** | Auto picked scale 4 (1024 × 768) for 720 rows. The race view is 540 rows, so scale 3 (768 × 576) is enough: **44 % fewer pixels** on a weak GPU. | done | `android/render.c` |
| R7 | **The built-in pad counts as a gamepad. On-screen buttons hidden. A stray touch must not bring them back.** | Upstream only accepts **external** gamepads on Android 10+ (phones expose sensors as joysticks). The RG's pad is almost certainly internal, so the touch buttons would stay over the race. The heuristic, square display only: an internal device with gamepad/joystick source **and** A, B, X, Y, L1, R1, START. Can be switched off in settings. | verify | `Handheld.isBuiltInGamepad`, `MainActivity.isGamepad/updateGamepads`, `ControlsView.setBuiltInPad` |
| R8 | **App settings screen in one column on narrow displays** (720 px ≈ 360 dp): tabs on top, choices under their labels, labels shrink to fit. | The upstream sidebar (28 %) plus segmented controls of 64 dp per choice (Shy Guy: 512 dp) overflow at 360 dp. | done | `OptionsScreen` (`mCompact`, `segmented`, `Segmented.onDraw`) |
| R9 | **Screen buttons (START, SELECT, NET, MIC, gear) in the side margins, not top centre.** | Top centre is the top screen's title in stacked menus. Stacked menus leave 120 px margins on each side. | done (look) | `ControlsView.layoutScreens` |
| R10 | **Touch buttons, if shown, fit the band and its sides.** | With no pad detected, A/B/L/R/stick land mostly in the band's empty sides (240 × 180 each), but X sits slightly over the race view. | todo | `ControlsView.layoutScreens`: add a square-specific layout if it's ever needed |
| R11 | **Fill-the-square race mode (taller field of view): optional.** | Stacking leaves 2 × 240 × 180 black at the band's sides. A "fill" mode would extend the 3D vertically to 1:1 (camera frustum + gl3d target + 2D HUD 256 × 256). It's a larger change and has to be tested; see HANDOFF.md, "Fill mode". | todo | `kart_model_menu.c RefreshCameraProjection`, `gl3d.c gl3d_render`, `present.c` |
| R12 | **Language screen, NET (online) dialog, gamepad mapping dialog and mod dialogs readable at 360 dp.** | They are Android dialogs/views made for phones. The language screen (drawn for 16:9, sized by width/16, so its bars used only the top half of a square) now uses width/12 on square. The dialogs probably work but haven't been seen at this size. | partial | `LanguageScreen` (done), `OnlineUi`, `GamepadMapping` (todo) |
| R13 | **Pause / results panels in races.** | Stacked mode keeps them centred over the race view at 0.8 × DS scale (about 576 × 432). Check readability and that the pause list doesn't clash with the map band. | verify | `draw_one_race_hud` (the `!corner_panel` branch) |
| R14 | **One-screen canvas menus at 4:3.** | With R1, the canvas is about 480 × 360 letterboxed to 720 × 540. Check that nothing overlaps. Stacked is the default anyway. | verify | `port_canvas_impl.h`, `present.c draw_menus_unified` |
| R15 | **Home and back.** | The RG's home key is the system's. The game's settings open with **L + R + X** (or L + R + SELECT), or with a pad's MODE/guide key if the RG sends one. Check what the home and any menu key send (`KEYCODE_BUTTON_MODE`?). | verify | `MainActivity.dispatchKeyEvent` |
| R16 | **L2/R2.** | Upstream maps L2/R2 to L/R already. Check they arrive as keys (digital), not axes. | verify | `MainActivity.defaultButtonFor`, `dispatchGenericMotionEvent` |
| R17 | **Touch.** | If the panel isn't touch-enabled, every menu must be reachable with the pad. The game's menus are, but the port's own screens (settings, NET, mods) must be checked with the D-pad only. | verify | `OptionsScreen.onKey/navigate` |

Out of scope for UI (see HANDOFF.md, "Performance"): frame pacing, CPU and GPU cost on the T618.
