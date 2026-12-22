# RG Rotate fork: hand-off

For the agent with the **Anbernic RG Rotate** in hand. Your goals: finish the UI for its 720 × 720 screen and make
the game run well on its T618 / Mali-G52 MP2. Read `UI_REQUIREMENTS.md` first (R1–R19, with status).

## Where things are
- Repo: `~/repos/ports-monorepo/mkds/mkds-android` on the workstation with the device, branch **`rg-rotate`**. Remote
  **`upstream`** = `github.com/RonyxDumb/mkds-android` (`main`). There's no personal GitHub fork yet; `origin` is unset.
  When the owner creates one, run `git remote add origin <their fork>` and push `rg-rotate`. Upstream's GitHub Actions
  workflow then builds APKs on every push.
- One folder up, `mkds/README.md` lists the build and test tools: `build-env/build-local.sh` (the build without Docker:
  the same image's files under bubblewrap, JDK 17, SDK 35, NDK 28.2.13676358, CMake 3.22.1, GCC 13 aarch64),
  `deploy.sh` (build, install, start), `pad.py` (a virtual gamepad on the device), `race.sh`, `watch.sh`, and
  `autopilot-test.patch` (the game's AI drives; never commit it).
- The APK keeps upstream's `applicationId` (`com.mkds.port`) and its signing key (`app/keystore`). It **installs
  over** an upstream install and keeps the save. If you want both installed side by side, add
  `applicationIdSuffix '.rg'` to the `phone` flavor (the save won't follow).
- No ROM is in the repo. The game needs the owner's own dump of the European game (`AMCP`); the app asks for it
  on first launch.

## What this branch changes (all marked `RG Rotate fork` in comments)
| File | Change |
|---|---|
| `app/.../Handheld.java` (new) | `isSquare()` (display within 8 % of 1:1), `compactSettings()` (< 560 dp wide), `isBuiltInGamepad()`, `logInputDevices()` (logcat tag `mkds`, lines `rg: …`) |
| `app/.../MainActivity.java` | Square display → `SCREEN_ORIENTATION_NOSENSOR`. Built-in pad accepted as a gamepad and passed to `ControlsView`. `Native.setRaceLayout()` called from `applyGraphics()`. Input devices logged at start |
| `app/.../ControlsView.java` | Aspect sent to the game ≥ 4:3. Square: screen buttons down the sides. Built-in pad: touching the race view doesn't bring back the touch buttons |
| `app/.../OptionsScreen.java` | New prefs `race_layout` (default 2 = Fill on square; switching to or from Fill restarts the game) and `builtin_gamepad` (default on). `menu_screens` defaults to 3 (stacked) on square. One-column compact layout. Segmented labels shrink to fit. New rows: Menus "Stacked", Races "Map over race / Map below / Fill", Gamepad "Built-in controls are a gamepad" |
| `app/.../GameSettings.java` | Setting byte **29** = race layout. `menu_screens` allows 3 |
| `app/.../Native.java`, `port/platform/android/jni.c` | `setRaceLayout(int)`. `setWideAspect` clamps to ≥ 4:3 |
| `port/platform/gl/present.c/.h` | Menu mode 3 (stacked). Race layout 1 (`race_rects`, band). Race layout 2 (fill: `tall_rows`, 256-row top picture, 1:1 fit). Race HUD sized from the view's 4:3 height |
| `port/platform/gl/gl3d.c/.h` | `gl3d_render(…, wide, tall)`: a target `192·scale·tall` high. Full-screen polygons projected wider than the target are squashed vertically (`ys`), partial viewports go to the 4:3 band in the middle |
| `port/platform/gpu2d.c/.h` | `gpu2d_set_tall(rows)`: engine A's race picture (split mode) gets `rows` more rows above and below. No BG layers there, only 3D and the sprites that `plan_hud_shift_y` moves to the top or bottom edge |
| `decomp/src/Main/Kart/kart_model_menu.c` | `RefreshCameraProjection`: with `port_race_fill()`, frustum top/bottom × 4/3 (cameras with no frustum shift only) |
| `decomp/src/Main/Kart/kart_name_tags.c`, `decomp/src/Main/Item/item_gesso.c` | Fill: name-tag Y × 4/3, Blooper ink offset and size × 4/3 in Y (as upstream does in X for widescreen) |
| `port/compat/port_prefix.h`, `port/platform/os.c` | `port_race_fill()`: one screen and setting byte 29 = 2 |
| `port/platform/android/render.c` | Auto 3D scale from `min(h, w·¾)` |
| `app/.../LanguageScreen.java` | Square: layout unit width/12 (was /16), so the language bars fill the screen |
| `port/platform/gl/present.c` `draw_square_map`, `gpu2d.h` `GPU2D_KEEP_OBJ_TEXT/_ICONS`, `frame.h` `hud_text_oams`, `decomp/src/Main/Race/race_hud_draw.c` | Fill: the time under the lap counter, the map under it (R18). The game notes how many touch-screen sprites are text; the rest are the map's icons, clipped to the circle. The count is published with the sprites (at `GXS_LoadOAM`), not when they are drawn: one frame off, a piece of the hidden ranking showed as a green or blue box over the race each time an item icon blinked in it (whole map, Y), or a map icon was missing |
| `race_hud_draw.c` `PortMapSwitchHides`, `os.c port_map_hides`, `frame.h` `map_hidden` | Y's third step: no map (R20). The game's page stays the whole map's; only the renderer leaves it out. Published with the sprites, as `hud_text_oams` |
| `port/platform/android/render.c` `pace_game` | Square 60 Hz displays: the game's VBlank locked to the display (see Performance) |
| `port/platform/android/render.c` `prof_wanted` | `setprop debug.mkds.prof 1`: frame times in logcat each second |
| `port/host/render.c` | `MKDS_RACE_LAYOUT=0/1/2` for the headless test build (as `MKDS_MENUS`) |
| `decomp/include/01/Menu/option_port_settings_impl.h` | In-game Settings: MENUS gets a 4th choice (STACKED, 5 languages). New row RACE LAYOUT (byte 29): MAP OVER RACE / MAP BELOW / FILL |
| `app/.../Mods.java` | `setActive` saves with `commit()`: the app exits right after "Use it now", and `apply()` lost the choice |
| `decomp/src/Main/Race/race_hud_sub_screen_bomb_koura_w_cells.c`, `decomp/src/Main/MapObjects/water.c` | Two CTGP courses crashed: see "CTGP Nitro" |
| `decomp/src/01/Menu/select_battle_stage_screen.c` | CTGP arena names were drawn over the mode's title (Balloon Battle) or not shown (Shine Runners): see "CTGP Nitro" |

Everything keys off the **display shape**, not the device model, so phones behave as upstream. The checks:
`Handheld.isSquare`, `race_rects` (it only stacks when the band would be at least ⅛ of the height), and the 4:3
clamp (a no-op on phones, which are always wider).

## First session on the device: checklist
Install with `adb install -r app/build/outputs/apk/phone/release/app-phone-release.apk`, then
`adb logcat -s mkds` (the game's own log also goes to `log.txt`; **Options → Settings → Game log** shares it).

1. **Input devices** (R7): read the `rg: input …` lines. Find the built-in pad. Is it `external=false`? Is
   `builtInPad=true`? If not, see what it lacks (sources, keys) and adjust `Handheld.isBuiltInGamepad`. You could
   also match its vendor/product IDs. Check that the touch buttons are hidden in races.
2. **Orientation** (R2): the picture must be upright with the pad below it, with the display flipped open. Also
   check what happens if the system rotates with the hinge, if it does. If `NOSENSOR` is wrong, try
   `SCREEN_ORIENTATION_LOCKED` or `USER`, or drop the call and set the manifest to `unspecified` for this fork.
   Check `adb shell dumpsys display | grep -i rotation` and `getDisplay().getRotation()`.
3. **Touch** (R17): is there a touch panel? If not, walk every port screen with the D-pad only: settings
   (L1/R1 tabs, A, B), NET, mods, the gamepad mapping, and the language screen (if "ask at start" is on).
4. **Menus** (R3): the default must be stacked: two 480 × 360 screens, 120 px black margins. Touches on the lower
   screen must land where they're drawn (`s_one_touch` = the lower rect). Check the menus with 3D on the top screen
   (character and kart models) and the Grand Prix intros (`s_alt`, dual-screen 3D: they go through `draw_alt`).
5. **Races, Fill** (R11, the default): the race fills 720 × 720. See "Fill mode" below for what to look at. If it
   is broken in a way that can't be fixed quickly, make "Map below" the square default again
   (`OptionsScreen.raceLayout`) and say so in the docs.
6. **Races, Map below** (R4/R5/R13): race view 720 × 540 at the top, the whole touch screen at 240 × 180 centred in
   the band. Check the course map on Y, the pause menu (START), the results after the goal, Battle mode (no map at
   first: `last_lit`), and the missions. Try "Map over race" too: the race centred, the round map in a corner of the
   race view (sized from 540 rows).
7. **Settings screen** (R8): Options → Settings → Mods → app settings (or L + R + X). Tabs at the top, nothing
   clipped. Check the Shy Guy colour row (8 choices) and Menus (4 choices).
8. **3D resolution** (R6): with FPS on, auto should be scale 3. Compare 2× vs 3× for look and frame rate.

The headless host build (README, "Linux test build") can make PNGs of a layout without the device, given a ROM:
`MKDS_MENUS=3` and `MKDS_RACE_LAYOUT=1` with `--wide`. For Fill the game itself must see the setting too:
`MKDS_SETTINGS=29:2` (and a one-screen layout). Note: that build's `present_set_wide(g_host_aspect)` takes
the aspect directly; for a square check use the same clamp as jni.c.

**Fill, drawn by the real renderer on the PC**: configure with `-DHOST_GL=ON` (needs 32-bit Mesa: `libEGL`, `libGLESv2`)
and run with `EGL_PLATFORM=surfaceless MKDS_ONE=1 MKDS_SETTINGS=29:2 MKDS_RACE_LAYOUT=2 MKDS_MENUS=3 --wide 1.0`: the
upper half of each PNG is the square. With `--dump-every 1` a one-frame flicker can be found by script, and two builds
compared picture by picture. (About 1 to 2.5 MB a picture: mind the disk.)

## Remaining UI work
- **R10**: a square-specific touch-button layout (only if the touch buttons are ever needed with the pad).
- **R11, Fill mode: works on the device (2026-12-22).** How it works:
  1. **Camera** (`RefreshCameraProjection`): `port_race_fill()` (one screen and setting byte 29 = 2) scales the
     frustum's top/bottom by 4/3, after the left/right are taken from the DS's own. The culling frustum uses the
     same values. The pairs of cameras of the Grand Prix intros and the award ceremony (`CAMERA_FRUSTUM_SHIFT_UP` and
     `_DOWN`, one view over both DS screens) show that view's whole height, and 3/2 of the width, so it is 1:1 too.
     The chase camera recomputes only when its FOV changes, so the setting is read at the start (the app restarts
     the game when Fill is switched on or off).
  2. **gl3d**: `tall = 256/192`. The target is `256·s × 256·s`. Whole-screen polygons projected for 4:3 (the name
     tags' and the ink's screen space) are squashed into the middle, so they keep
     their shape.
  3. **2D**: `gpu2d_set_tall(32)` around `gpu2d_render_split` in `present_update_impl`. Engine A's picture is
     256 × 256 (DS rows at 32–223). `plan_hud_shift_y` groups sprites that touch in a row **or** in a column (so the
     results list stays together). A group by the top edge goes up 32, one by the bottom edge goes down 32, and the
     middle stays. Sprites only show the DS rows they showed (the game parks hidden ones at y ≥ 192).
  4. **present**: `s_shown.tall_rows`. `present_draw_one` fits the 1:1 picture to the display, then
     `draw_one_race_hud` draws the round map over it in a corner, with `k` from the view's 4:3 height. The decision
     uses the **snapshot's** byte 29 (the game's own setting, what its camera used), not the app's live
     `s_race_layout`.

  5. **Dual-screen 3D** (`s_alt`, `draw_alt`): `Held.tall_rows`, the same tall picture for each screen's own frames.
  6. **Results**: the list goes between the lap times (`g_gpu2d_tall_right`, where the top right sprites end) and the
     driver's portrait, 0.6 to 0.8 of a DS screen in size. In its usual place it hid the times from the third lap on.

  What to check on the device (seen working so far: the 3D, the HUD, the countdown, goal, results, pause menu, ink, the
  intros and the ceremony, Balloon Battle, CPU name tags; not yet: name tags in multiplayer, missions, Shine Runners, the
  other corners and sizes):
  - The 3D fills the square, nothing stretched (round wheels, round coins). No black bands. If there are bands at
    the top/bottom with a squashed 4:3 picture, the camera didn't get the setting (`port_race_fill`).
  - HUD: the item box in the top-left corner of the square, the rank in the bottom-right, the lap banners and
    "FINAL LAP" in the middle. Look for a group that got split or moved the wrong way: tune the thresholds in
    `plan_hud_shift_y` (24/120, 168/72, 96, 56/136).
  - The countdown, Lakitu, the goal, and the results list after the goal (it should not be split). The pause menu.
  - Multiplayer/CPU name tags over the karts (Y × 4/3). Tags in the top or bottom 32 rows lost their
    name and picture to the 4:3 clip planes; `gx3d.c emit_polygon` and `gl3d.c interp_visible` now allow for the
    taller view (checked in the PC build only).
  - Blooper ink covering the whole square. The Grand Prix intros and the award ceremony (`draw_alt`): full square.
  - Missions and Battle mode. The map corner and size options (S/M/L, the four corners).
  - Cost: 768 × 768 3D at scale 3 (vs 768 × 576), plus 64 more 2D rows (CPU, `gpu2d`). Compare FPS with Map below.
- **R12**: the language screen is the only one not looked at yet.
- **R14, R15, R16**: one-screen canvas menus; what the physical home/menu keys and L2/R2 send.
- "Map below" only: the band's sides (2 × 240 × 180) are empty. They could hold a larger ranking, the time, or the
  touch buttons. Low priority.

## Performance (T618 / Mali-G52 MP2, Android 12)
**Measured on the device, 2026-12-22** (Fill, 3D scale 3, original textures, 8 karts): 60 fps shown, no late frames,
present_update 5-10 ms (the CPU clocks down when it can), about 1.4 CPU cores in all. No tuning was needed for speed.

**Frame pacing was the real problem, fixed:** the game runs on its own 59.83 Hz clock and the panel at 60 Hz, so
their frames slid against each other, and up to 5 game frames a second were never shown (another was shown twice).
`pace_game` steers the game's clock (`guest_set_vblank_rate`, within 1 %) so that each frame is ready 5 ms before it is
drawn: 60 of 60 shown. The game runs 0.3 % fast. Off online (`net`), where the players' clocks steer each other.

`adb shell setprop debug.mkds.prof 1`, then `adb logcat -s mkds | grep prof:` →
`shown 60, game 60 of 60 (frames taken, of those the game made), late 0 (> 25 ms), longest 18.1 ms; update, draw, swap`.
`draw` includes the wait for the display, so it is not the GPU's time.

What the port does each frame (see README, "How it works"):
- **CPU, game**: on arm64 the game runs as an ILP32 image in a **separate process** (`port/guest`, `hostside/`),
  with frame snapshots in shared memory. The T618 has 2 big A75 cores: check that the game thread and the render
  thread get them (`top -H`, `simpleperf`). Thread affinity or priority are candidates to try.
- **CPU, 2D**: the DS 2D engines are drawn **in software** every frame (`gpu2d.c`), and one-screen modes draw extra
  passes (`present.c one_update*`). With `g_present_prof = 1` (set by `debug.mkds.prof`, above),
  `prof: present_update …` is logged every 300 frames. The stacked menu mode (3) skips all of `one_update_menus`'s
  keying (it returns early unless mode 2), so it should cost less than "One screen".
- **GPU**: 3D at scale 3 after R6: 768 × 768 in Fill races, 768 × 576 otherwise. Candidates: scale 2 as the default on this SoC, texture filter
  "original" (no HD upscale), and the draw-distance option at "As on DS".
- **Frame pacing**: "Display max" interpolates above 60 Hz. The RG Rotate's panel is 60 Hz only, so
  no interpolation runs (`t = 1`).
- Measure with the built-in FPS counter (Settings → Display → Show FPS: shown / game frames), plus
  `adb shell dumpsys gfxinfo com.mkds.port` and `simpleperf record -p <pid>` for both processes. Look for frame
  drops in 8-player races (Grand Prix 150cc, Figure-8 Circuit and Waluigi Pinball are heavy), item-heavy moments,
  and the Grand Prix intros (dual-screen 3D, `draw_alt`, two 3D renders per frame).
- Thermals: a 2000 mAh handheld with no fan. Test 20+ minutes of play.

## CTGP Nitro (1.1.0, Europe)
Upstream (`0780c56`, merged here) plays the mod's 18 cups (72 courses) and 6 battle arenas: press **R** on the cup
screen (Grand Prix, VS) or on the battle stage screen. Each course is raced under an original "proxy" course ID
(`port_ctgp.h`), whose code it gets. The mod is recognised by its `buildinfo.txt`. It has its own save.

Checked 2026-12-22:
- **All 72 courses, headless** (50cc, the AI driving, 8000 frames each). Two crashed because the proxy's code wants an
  object that the mod's course doesn't have: `0x3c` (cup 15, SNES Choco Island 1: no bridge object) and `0x5d` (cup 11,
  course 2: no wave sound object). Both fixed under `PLATFORM_PORT`.
- `0x55` (cup 14, course 4) at 50cc: the AI karts keep falling into the lava at one jump. At 100cc and 150cc they
  finish.
- **All 6 arenas, headless**, in Balloon Battle and Shine Runners. The arena's name in the title is fixed.
- **VS, headless**: a course from each of the three pages, results, then an original course.
- **The original game's 37 courses that can be raced, headless**: no crash after the merge.
- **On the RG Rotate** (Fill): two whole cups with the winners' drive, incl. `0x3c`; a Balloon Battle on Goomba Ruins
  (time, both maps, name tags, pause); 60 fps. Adding the mod with "Use it now", and switching to the original
  game and back.

Upstream's limits, still there: the mod's own music, skins and course scripts are not used; the pictures on the cup and
stage screens are other courses'; its cups keep no records or trophies, and Time Trials has only the original
courses (records are stored per original course). Upstream's `README.md` still says that the new courses are missing.

How to test many courses quickly: the headless build (README, "Linux test build") with the merged ROM that the app makes
(`Mods.merge`) and `MKDS_ONE=1 MKDS_UNLOCK=1 MKDS_COURSE=<id>`. The test copy also had to pass `g_port_course` through
`PortCtgpResolve` in `result_archive_path.c`, and needed a few stubs in `port/host/stubs.c`; neither is in this repo.

## Upstream merges
**Merged up to `0780c56` (2026-12-22).**
The fork's changes are small and marked. `git fetch upstream && git merge upstream/main`. Conflicts are most likely
in `present.c` (`present_draw_one`, `draw_one_race_hud`), `OptionsScreen.buildGraphics` and the settings table
in `option_port_settings_impl.h`. Upstream might take a new setting byte 29: if it does, move `S_RACE_LAYOUT` /
`GameSettings.RACE_LAYOUT` to another free byte.
