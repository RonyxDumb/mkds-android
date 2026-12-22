# RG Rotate fork: hand-off

For the agent with the **Anbernic RG Rotate** in hand. Your goals: finish the UI for its 720 × 720 screen and make
the game run well on its T618 / Mali-G52 MP2. Read `UI_REQUIREMENTS.md` first (R1–R17, with status).

## Where things are
- Repo: `~/mods/mkds-android`, branch **`rg-rotate`**. Remote **`upstream`** = `github.com/RonyxDumb/mkds-android`
  (`main`). There's no personal GitHub fork yet; `origin` is unset. When the owner creates one, run
  `git remote add origin <their fork>` and push `rg-rotate`. Upstream's GitHub Actions workflow then builds APKs
  on every push.
- Build environment (no Android SDK on the workstation): `~/mods/build-env/`. It's a Docker image `mkds-build`
  (JDK 17, SDK 35, NDK 28.2.13676358, CMake 3.22.1, GCC 13 aarch64 for the ILP32 guest) that matches upstream's CI.
  ```sh
  bash ~/mods/build-env/build.sh ~/mods/mkds-android assemblePhoneRelease   # → app/build/outputs/apk/phone/release/
  ```
  The first build downloads Gradle dependencies into `~/mods/build-env/gradle-cache`. Later builds are incremental.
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
| `app/.../OptionsScreen.java` | New prefs `race_layout` (default 1 on square) and `builtin_gamepad` (default on). `menu_screens` defaults to 3 (stacked) on square. One-column compact layout. Segmented labels shrink to fit. New rows: Menus "Stacked", Races "Map over race / Map below", Gamepad "Built-in controls are a gamepad" |
| `app/.../GameSettings.java` | Setting byte **29** = race layout. `menu_screens` allows 3 |
| `app/.../Native.java`, `port/platform/android/jni.c` | `setRaceLayout(int)`. `setWideAspect` clamps to ≥ 4:3 |
| `port/platform/gl/present.c/.h` | Menu mode 3 (stacked). Race layout 1 (`race_rects`, band). Race HUD sized from the race view |
| `port/platform/android/render.c` | Auto 3D scale from `min(h, w·¾)` |
| `app/.../LanguageScreen.java` | Square: layout unit width/12 (was /16), so the language bars fill the screen |
| `port/host/render.c` | `MKDS_RACE_LAYOUT=0/1` for the headless test build (as `MKDS_MENUS`) |
| `decomp/include/01/Menu/option_port_settings_impl.h` | In-game Settings: MENUS gets a 4th choice (STACKED, 5 languages). New row RACE LAYOUT (byte 29) |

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
5. **Races** (R4/R5/R13): race view 720 × 540 at the top, the whole touch screen at 240 × 180 centred in the band.
   Check the course map on Y, the pause menu (START), the results after the goal, Battle mode (no map at first:
   `last_lit`), and the missions. Try the "Map over race" option too: the race centred, the round map in a corner
   of the race view (now sized from 540 rows).
6. **Settings screen** (R8): Options → Settings → Mods → app settings (or L + R + X). Tabs at the top, nothing
   clipped. Check the Shy Guy colour row (8 choices) and Menus (4 choices).
7. **3D resolution** (R6): with FPS on, auto should be scale 3. Compare 2× vs 3× for look and frame rate.

The headless host build (README, "Linux test build") can make PNGs of a layout without the device, given a ROM:
`MKDS_MENUS=3` and `MKDS_RACE_LAYOUT=1` with `--wide`. Note: that build's `present_set_wide(g_host_aspect)` takes
the aspect directly; for a square check use the same clamp as jni.c.

## Remaining UI work
- **R10**: a square-specific touch-button layout (only if the touch buttons are ever needed with the pad).
- **R11, Fill mode (optional)**: a race view that fills 720 × 720 by showing more above and below. Pieces:
  1. Camera: in `RefreshCameraProjection` (`decomp/src/Main/Kart/kart_model_menu.c`), when the display is
     narrower than 4:3, keep `mFrustumLeft` at the 4:3 value and scale `mFrustumTop/Bottom` by `(4/3)/aspect`.
     That means a separate "tall" value: `g_port_aspect` must stay ≥ 4:3 for everything else.
  2. gl3d: `gl3d_render(…, wide)` renders `256·scale·wide × 192·scale`. It needs a height factor too (and
     `push_polygon`'s `xs` narrowing must not apply).
  3. 2D: the race HUD (top screen) is 256 × 192; it would sit at the top or centre of a 256 × 256 picture.
     `present.c` already supports taller 2D uploads (`s_upload_h`, `GPU2D_MAX_H`) for the menu canvas.
  4. Where the map goes then: overlay (as upstream) or nowhere.
  Check the effect on the item roulette and the top-screen sprites first. Stacked is the safe default.
- **R12**: look at the dialogs at 360 dp and fix anything clipped.
- The band's sides (2 × 240 × 180) are empty in stacked races. They could hold a larger ranking, the time, or the
  touch buttons. Low priority.

## Performance (T618 / Mali-G52 MP2, Android 12)
What the port does each frame (see README, "How it works"):
- **CPU, game**: on arm64 the game runs as an ILP32 image in a **separate process** (`port/guest`, `hostside/`),
  with frame snapshots in shared memory. The T618 has 2 big A75 cores: check that the game thread and the render
  thread get them (`top -H`, `simpleperf`). Thread affinity or priority are candidates to try.
- **CPU, 2D**: the DS 2D engines are drawn **in software** every frame (`gpu2d.c`), and one-screen modes draw extra
  passes (`present.c one_update*`). With `g_present_prof = 1` (set it in `jni.c` or with an env var hook),
  `prof: present_update …` is logged every 300 frames. The stacked menu mode (3) skips all of `one_update_menus`'s
  keying (it returns early unless mode 2), so it should cost less than "One screen".
- **GPU**: 3D at scale 3 (768 × 576) after R6. Candidates: scale 2 as the default on this SoC, texture filter
  "original" (no HD upscale), and the draw-distance option at "As on DS".
- **Frame pacing**: "Display max" interpolates above 60 Hz. The RG Rotate panel is probably 60 Hz, so check
  `swap_interval` in `render.c` and that no interpolation runs (`t = 1`).
- Measure with the built-in FPS counter (Settings → Display → Show FPS: shown / game frames), plus
  `adb shell dumpsys gfxinfo com.mkds.port` and `simpleperf record -p <pid>` for both processes. Look for frame
  drops in 8-player races (Grand Prix 150cc, Figure-8 Circuit and Waluigi Pinball are heavy), item-heavy moments,
  and the Grand Prix intros (dual-screen 3D, `draw_alt`, two 3D renders per frame).
- Thermals: a 2000 mAh handheld with no fan. Test 20+ minutes of play.

## Upstream merges
The fork's changes are small and marked. `git fetch upstream && git merge upstream/main`. Conflicts are most likely
in `present.c` (`present_draw_one`, `draw_one_race_hud`), `OptionsScreen.buildGraphics` and the settings table
in `option_port_settings_impl.h`. Upstream might take a new setting byte 29: if it does, move `S_RACE_LAYOUT` /
`GameSettings.RACE_LAYOUT` to another free byte.
