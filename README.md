# Mario Kart DS for Android

A native Android port of *Mario Kart DS*, built from the [mkds](https://github.com/RonyxDumb/mkds) decompilation.

This is **not an emulator**: the game's C code is compiled for ARM and runs directly on your phone, with the Nintendo
DS hardware replaced by a native platform layer (OpenGL ES 3 graphics, native sound driver, Android input and audio).

**No game content is included.** You need your own dump of the game.

## Features
- Native performance on 32-bit and 64-bit ARM phones
- High-resolution 3D rendering
- One widescreen screen: the two DS screens are made into one picture that fills the display (see below)
- 120 fps (and higher) on high refresh rate displays, through frame interpolation
- Touch controls designed for phones, with a floating stick
- Gamepad support (USB and Bluetooth); on-screen controls hide automatically
- Local multiplayer over Wi-Fi between phones running the app (Multi-Card Play)
- Online multiplayer: the same Multi-Card Play over the internet, through a small relay server you can host yourself
- Game language follows the phone's language (English, French, German, Italian, Spanish)
- Two extra cups with the eight courses the game left unused (see below)

## Requirements
- Android 8.0 or newer, ARM (arm64-v8a or armeabi-v7a)
- OpenGL ES 3.0
- A ROM of **Mario Kart DS (Europe)**, game code `AMCP`
  (SHA-1 `ce97d9b43f0d3ca0d48b781983e8a16f6393378f`)

## Installation
1. Download the APK from the [Releases](../../releases) page and install it.
2. On first launch, select your ROM file. It is copied into the app's private storage; the original is not modified.
3. Play. Saves are kept in the app's storage and survive updates (from 0.29 every build is signed with the same key:
   an update installs over the app; earlier builds had a different key each, and an uninstall deletes the save).
   **Options → Settings → Export save** keeps a copy anywhere you like; **Import save** loads one (also a save of the
   European game from a DS or an emulator).

## Controls
| Touch | Action |
| --- | --- |
| Stick (lower left) | Fixed stick: touch it or anywhere on the left half; the settings can make it floating (it appears where your thumb lands) |
| **A** (large) / **R** (above it) | Accelerate / drift — one thumb between them holds both |
| **B** | Brake / reverse |
| **L** | Use item |
| **X**, **Y** | As on the DS |
| **SELECT**, **START** | As on the DS |
| **MIC** (with voice chat) | Microphone on / off |
| **NET** (outside races) | Network settings: local or online play |
| The menus' choices (right part of the picture) | Stylus input |

The Android back gesture pauses the game during a race and does nothing elsewhere.

With a gamepad connected, the on-screen controls are hidden. If the gamepad
disconnects during a race, the game pauses and the touch controls come back. L2/R2 also work as L/R.

## Mods
**Options → Settings → Mods → Add a mod…** takes an **.xdelta** patch made for Mario Kart DS (Europe), the usual way ROM hacks are
shared, or a ROM already patched; the app applies the patch to your ROM itself. Choose the mod in the list (or None)
and the game restarts with it. Each mod keeps its own save file.

The game's code here is the port's (the decompilation compiled for the phone), not the ROM's, so a mod brings its
files: every file of the game that the mod changes (graphics, models, courses that take the place of the original
ones, music, texts) is used. Courses, cups and menus that a mod adds with its own code are not: with CTGP Nitro, for
example, its title, menus and artwork and its versions of the original courses are there, its new courses are not. When
a mod changes the game's code, its sound archive is left out too (its sounds go with its code).

## Extra cups (unused courses)
The game's data still holds eight courses that were never put in a cup: Mario Circuit from the GameCube game, early
versions of Wario Stadium and of other courses, and a few test courses. The port makes them playable as two extra cups.
On the cup screen of **Grand Prix** and **VS**, touch **RETRO GRAND PRIX** (or press R): the Retro row turns into the
extra row, with a red shell (GCN Mario Circuit, beta Wario Stadium, beta pinball course, beta Nokonoko beach) and a cyan
banana (beta Donkey course, test course 1, dokan test course, test circle); touch the label again to go back.

They are as the developers left them: some have no textures (the test courses), no minimap picture or few objects, and
the computer players do not always find their way. The extra cups keep no records and win no trophies.

## Unused Developer Stuff
**Settings → Unused Developer Stuff** turns on, one by one, things the game's code or data still holds and never uses
(all off by default; unfinished, so something may look wrong):
- **Boost blur**: the trail of the display capture while boosting, complete in the code but never turned on.
- **Moving paintings** in Luigi's Mansion: their animation and sounds, which nothing starts.
- **Trees without collision** in Desert Hills, an object that no course has.
- **Unused Block City stage** (`mini_block_course`) in the place of the N64 Block Fort in single player battles.
- **Unlisted mission**: the missions of `mission.mr` that no level lists. The one chosen here starts in the place of
  any mission of Mission Mode; it keeps no record. Their maps are not on the card, only their settings (course, class,
  character, goal): they run on the course's own map, and most cannot be won.
- **Test scene**: the developers' scene (the fonts' characters and the emblem editor's question), in the place of
  Records on the title screen. X: next page, left / right: next table, A: back to the title.
- **Japanese keyboard**, with the voiced, half-voiced and small kana maps the game loads without using them.
- **Unused menu music** (sequence 5) in the records, and **Music only**, a sound mode no scene sets.

## Faster classes

The class menu has a second page (L / R, or touch **< 1/2 >** under the buttons) with **200cc**, **300cc** and **500cc**:
150cc karts sped up by 1.25×, 1.5× and 2×, with sharper steering, each with its own recoloured mushrooms and label.
Grand Prix and VS on your own only; these races keep no Grand Prix records or trophies.

## One screen
The game fills the display, without empty bars:
- **Races** (and their pause): the race view fills the display; the touch screen's map shows round in the lower right
  corner, with the ranking and the time over it. After the goal, the results and their menu (Next course, Replay,
  Quit) take that place, and can be touched.
- **Grand Prix intros and the award ceremony**, which the DS shows with two cameras across both screens: one camera,
  one view.
- **Menus**: by default both DS screens side by side, whole, as large as the display allows. Settings → Menus
  offers the touch screen alone, or **One screen**: one wide canvas as wide as the display, like a handheld with a
  single screen. Each menu says in the
  decomp's source (`decomp/include/Main/Graphics/port_canvas_impl.h`) where its elements go: the title in the middle
  at the top, the top screen's picture, models and lists on the left, the touch screen's buttons, grids and panels on
  the right, the back button in the bottom left corner. The renderer draws both screens whole with those places over
  the top screen's background, so nothing is cut, and a narrower display (16:9) gets a taller canvas, so everything
  fits there too. Touches go where the buttons are drawn. The single player menus, options, records, multiplayer and
  results use it; the boot screen and the title keep their own layout. The backgrounds are the
  game's own pictures enlarged to fill the display in their proportions, nothing blurred or stretched.

## Settings
All the settings are in the game's own menu: **Options → Settings**. After the game's Sound and Locate Friend come
pages of two settings each, drawn like the game's own, with a description on the top screen in the game's language.
Turn the pages with the **‹ 2/20 ›** label (or L / R, or by moving down past the last row); change a value with the
arrows (or left / right); **OK** saves, back cancels.
- **Controls**: steering with the stick, a D-pad, or **Tilt** (the phone as a wheel: in races only a wheel, L and R are
  shown and A is held), auto-accelerate (A held in races, B still brakes), the stick fixed or floating, the drift
  button above A or large and apart, button size and opacity, vibration, buttons in menus (for mods whose menus use
  them), touch controls with a gamepad, **Button layout** (drag the buttons where you want them, pinch to resize),
  **Gamepad** (choose the gamepad's button for each DS button), X looking back in races, the D-pad centre as A (TV
  remotes).
- **Display**: the language (the game restarts in it), frame rate (60 fps, or the display's maximum with interpolated
  frames), 3D resolution, textures (original, smooth or HD), menus with both screens or the touch screen alone, the
  race map's size and corner, the ranking beside it, how far objects are drawn, an FPS counter.
- **Game**: Shy Guy's colour in races (he is a 13th character on the character screen, on this phone alone), Shy Guy
  as a computer player (with every character unlocked), your emblem from a gallery picture, the game, music and sound effects volume, unlock
  everything (gold trophies with three stars: every cup, class, character and kart; the game restarts for it), the app
  icon (the original one or a player's fan art), export and import of the save file, **Mods**, sharing the game's log,
  the version and the releases page.

L + R + X on a gamepad still opens the app's own settings screen (also reached from **Mods**), and so does the optional
on-screen gear (**Settings button**).

Locking the screen during an offline race works like closing a DS: the race waits in its pause menu when you return.

The app's icon is an adaptive icon with a monochrome layer: with themed icons on (Android 13+), it takes the colours of
the wallpaper (Material You).

## Two displays
On devices with a second display (dual-screen handhelds), the top screen fills the first display and the touch
screen is shown, and touched, on the second one, as on a DS. Its switch is in the app's settings screen (**Options → Settings → Mods**, Graphics).

## Local multiplayer
1. Connect both phones to the same Wi-Fi network (a hotspot from one of them works too).
2. On the first phone: **Multiplayer → Multi-Card Play → Create Group**.
3. On the second phone: **Multiplayer → Multi-Card Play**, then select the group.
4. On the first phone, touch **Cut Off** and choose the race settings.

Races share every frame's input in lockstep, as on the DS: a stable Wi-Fi connection gives the smoothest play.
DS Download Play is not supported (every player needs the app and the game).

## Online multiplayer
Online play is Multi-Card Play with the phones in different places: up to eight players, every mode of the
multiplayer menu, each with the app and the game. It is not Nintendo Wi-Fi Connection (no friend codes, no
matchmaking with strangers): players meet in a room they agree on.

1. Someone runs the relay server on a machine with a public IPv4 address and an open UDP port (23536 by default).
   It needs only Python 3:
   ```shell
   python3 tools/relay_server.py
   ```
2. Every player touches **NET**, ticks **Play online**, and enters the server's address and the same room code.
   **Test** tells whether the server answers and who is in the room.
3. Then as in local play: one player creates the group in **Multiplayer → Multi-Card Play**, the others select it.

Next to **NET**, the game shows how many players are online in your room right now (everyone who has the game open
with the same server and room code, you included) and their names, or "no server" when the relay does not answer.
Enter your own name in the network settings (**Your name**). It is the name on this list, and its first ten
characters are your name in multiplayer and in races, in place of the nickname of your save file (which is kept:
clear the field to use it again). The game's font has the Latin letters; other characters show as "?".

**NET** turns green while online play is set up; untick the box to play on the local Wi-Fi again. A change applies
the next time the multiplayer menu is entered.

**Voice chat**: tick **Voice chat** in the same settings and allow the microphone. Everyone in the room who has it
on hears each other, in the menus and in races; the **Game volume** slider there turns the game down so that the
voices stand out; **MIC** (green: on, red: off) mutes your microphone. Only speech is
sent, through the relay server. Headphones are best: with the loudspeaker the others may hear the game and
themselves.

The server only introduces the phones and passes their packets on. Phones that can reach each other directly (most
home routers allow it) leave it out after the first second, so the delay is that of the players' own connections.

Every player plays the same frames from the same inputs, as on the DS, so races stay exact. The DS waits for every
player's input before each frame, which only works when the players are a millisecond apart; online, the host keeps
the race at full speed and the other players' inputs take effect a little later instead (by about the time a packet
needs to go to the host and back, so their steering feels delayed on slow connections). A late packet shows as a
single skipped frame. The host plays without delay: the player with the best connection should create the group.
Every player needs the same version of the app.

## Nintendo WFC (Wiimmfi)
**Nintendo WFC** in the main menu works again, through [Wiimmfi](https://wiimmfi.de), the community server that
took over Nintendo Wi-Fi Connection: worldwide and regional races, friends and friend codes, as on the DS. The phone
needs an internet connection; nothing has to be set up: the app plays the access point and the router the DS would
connect to, and the game's Nintendo WFC settings get a connection to it the first time.
- The first connection asks to save the Nintendo WFC configuration (Yes): the game then registers this phone with
  Wiimmfi and gets its friend code.
- Names of Nintendo's servers are asked of Wiimmfi's DNS server (167.235.229.36), as on a DS set up for Wiimmfi; when it
  cannot be reached, the phone's own DNS looks them up under wiimmfi.de.
- The game's network messages (lines starting with `wfc:`) can be sent with **Options → Settings → Game log**, for
  reporting problems.

## Meta Quest (VR)
A second app, built from the same sources, shows the game on a large screen in VR through OpenXR (Quest 2, Pro, 3
and 3S). It installs next to the phone app, with its own save file.

- The app opens in VR: the top screen straight ahead in widescreen, the touch screen to its right, and under it a
  line that tells who is online and whether your microphone is on.
- Point a controller at that line and pull its trigger for the settings panel: choose the ROM (the panel opens by
  itself the first time) and set up the network (online play, voice chat, your name, the game's volume: the same
  settings as on a phone).
- Controllers: left stick steers; **A** accelerate, **B** brake; right trigger or grip **R** (drift), left trigger or
  grip **L** (item); **X**, **Y** as on the DS; the menu button is START, a click of the right stick SELECT. Point a
  controller at the touch screen and pull its trigger to touch it. A click of the left stick turns the microphone on
  and off.

Build it with `./gradlew assembleQuestRelease` (the phone app: `assemblePhoneRelease`).

## Building
Clone the repository (the decompilation is included in `decomp/`):
```shell
git clone https://github.com/RonyxDumb/mkds-android
```

Requirements:
- Android SDK (platform 35), NDK `28.2.13676358`, CMake `3.22.1`, JDK 17
- For the arm64 build: `gcc-aarch64-linux-gnu` (GCC 13; newer versions fail on `-mabi=ilp32`), Python 3, Ninja

```shell
./gradlew assembleRelease
```
The APKs are written to `app/build/outputs/apk/phone/release/` and `app/build/outputs/apk/quest/release/`. The GitHub Actions workflow
(`.github/workflows/android.yml`) builds it on every push.

### Linux test build
A headless build runs the game on a PC and writes both screens as PNG images, for debugging:
```shell
CC=clang CFLAGS=-m32 cmake -S port -B build/host -G Ninja
ninja -C build/host
build/host/mkds rom.nds --frames 1800 --dump-every 100 --out frames --press 330:A:4
```

## How it works
| Path | Contents |
| --- | --- |
| `decomp/` | The decompilation, with the changes the port needs made directly in its sources (the original [mkds](https://github.com/RonyxDumb/mkds) is not modified) |
| `tools/portify.py` | Collects the sources the port compiles and checks them (register writes) |
| `port/platform/` | DS platform layer: memory map, OS, 2D and 3D graphics, sound driver, wireless, file system from the ROM |
| `tools/relay_server.py` | The relay server for online play |
| `port/guest/` | 64-bit ARM: the game runs as a 32-bit-pointer image in its own process |
| `app/` | Android application (`src/quest`: the Meta Quest panel and VR activity; `port/platform/android/xr.c`: OpenXR) |

- **CPU**: the game assumes 32-bit pointers. On 32-bit ARM it runs as is; on 64-bit ARM it is compiled with GCC's
  ILP32 AArch64 target and runs in a separate process, where the DS address space is free.
- **Graphics**: the DS geometry engine is reimplemented in C; its polygon lists are drawn with OpenGL ES 3 at high
  resolution. The 2D engines are rendered in software, wider than the DS screen for widescreen.
- **Sound**: the DS sound driver (the ARM7 side) is reimplemented natively and mixes into Android's audio output.
- **Wireless**: the game's own wireless library runs unchanged; its ARM7 side is reimplemented over UDP on the local
  network. Online, the same datagrams go through the relay server or, once the phones have found each other,
  directly between them (`port/platform/hostside/online.h`).

## Legal
This project contains no Nintendo code or assets. *Mario Kart DS* and Nintendo DS are trademarks of Nintendo.
This is an unofficial fan project, not affiliated with or endorsed by Nintendo. Only use it with a game you own.
