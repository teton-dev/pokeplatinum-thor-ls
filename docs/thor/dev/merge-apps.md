# SinjohDS: one app for both games (scope)

**Status (2026-11-27): M2 works on the Thor and the Duo (two engines, two processes), and the picker lists every game
as a cartridge (most of M4, on the Duo: "Pickers for 1.0.0" below). M1 is done; M0 is waiting on the owner's play
check.** First
written 2026-11-25, revised 2026-11-26. Progress is under "Progress" below.

The owner wants **Eterna** (`app.eterna`) and **Goldenrod** (`app.goldenrod`) merged into one app called
**SinjohDS** (name decided 2026-11-26). It launches HeartGold/SoulSilver and their hacks, and Platinum with Renegade
and Following Renegade Platinum. The two sides share the Black 2/White 2 data, and Platinum may use HGSS's follower
sprites.

## Games it launches

| Engine | Game codes | Games |
|---|---|---|
| Platinum (`libplatinum.so`) | `CPUE` | Platinum, Renegade Platinum, Following Renegade Platinum |
| HGSS (`libheartgold.so`) | `IPKE`, `IPGE` | HeartGold, SoulSilver, Sacred Gold, Storm Silver |

Hacks run only as far as the port reimplements their code changes: an unknown hack gets "Add a game"'s warning and
may not work. Storm Silver is untested, and Following Renegade is ~70% (`following-renegade.md`). The merge changes
neither. HeartGold (JP) is not a game of its own here: only the Japanese Game Corner reads it.

**Platform:** assumed **Android** (Thor, Duo). The desktop builds stay two separate programs, used for testing.

## The hard constraint: one game per process (measured 2026-11-25)

The two decomps can't share a native library. `llvm-nm` on the shipped `libmain.so`s: Eterna exports 27,127 symbols,
Goldenrod 31,830, **14,637 in both**, including thousands of game functions. Each also links its own libntr with its
own globals. Renaming one game's symbols (as `gen5/tools/prefix_symbols.py` does for BW2) is out of proportion.

So SinjohDS ships **two native libraries** and **runs each game in its own process**: a launcher activity starts one
of two `SDLActivity` subclasses (`android:process=":platinum"` / `":heartgold"`), each loading only SDL2 and its
library. SDL's static Java state is per process. The JNI names (`org.pokeplatinum.port.*`) stay.

**What this means for sharing:** the games share **files**, never code or memory. Anything Platinum "gets from HGSS"
is read from HGSS's extracted ROM on disk, by Platinum's own code.

## Data layout

libntr `chdir`s into the app's `files/` (`sim_android.cpp`). Proposed:

```
files/
  shared/gen5/          the BW2 import (~269 MB), used by both engines
  shared/gen5-moon/     Moon Black 2's a/0/6/5 (the Fairy animations), if the player has it
  platinum/             Platinum's own ROM, saves, ini files, carts.ini, carts/<id>/
  heartgold/            the same for HGSS
```

Needs a small libntr change (the engine's subfolder as the base directory, and a "shared" path beside it), the same
in both games.

### Shared BW2 data

- Today `gen5_rom.cpp` uses `SIM_SettingsPath("gen5")`, so per-engine subfolders would **split** it. It moves to
  `shared/gen5/`, found through the new shared path.
- Either engine may import or remove it. The launcher only starts one game process at a time, which is what keeps
  two imports (both use `gen5.tmp/`) or a removal under a running game from happening: the launcher must end the
  other game's process before starting one.
- `gen5_data.c` builds `gen5_data/` in each cart's folder from BW2 plus that game's data. That stays per cart
  (hacks differ). Only its Moon Black 2 input (`gen5_data/moon/a_0_6_5` today, one copy per cart) moves to `shared/`.

### Follower sprites from HGSS

**Checked 2026-11-26** (texture headers only, read-only):

| Source | Follower members | Texture |
|---|---|---|
| HGSS `a/0/8/1` (863 members) | from 297 up | `tsure_poke.N`, 8 frames, 32x32 (64x64 for big ones), format 3, 2 palettes |
| Following Renegade `data/mmodel/mmodel.narc` (1325) | appended after Platinum's | same names, sizes, format and palette count (members sampled) |
| Platinum's own (470) | none of this kind | e.g. 16 frames, 1 palette |

So HGSS's sprites are in the layout `src/port/following_hack.c`'s renderer already draws. **Plan:** one follower
renderer (the hack's), fed from a second archive when the hack isn't installed, replacing `follower.c`'s built-in
list for the species it covers. No third follower implementation, and no converter expected. Not yet proven: that
the frame order matches (compare pixels, not just headers) and that the renderer works without the hack's tables.

Still needed:
- **Species to member mapping.** HGSS's code (`src/follow_mon.c`: `sModelIndexLUT`, `sFormMaxLUT`, `sFemaleFlagLUT`;
  member = 297 + offset + form or female) can't be called across processes. Platinum gets a table **generated** from
  that file at build time, so HGSS's source stays the owner. Per-species offsets, sizes and bobbing need the same.
- **Which HGSS copy.** The base HeartGold or SoulSilver cart, never a hack (a hack may change the archive).
- **Untrusted input.** Bounds-check the archive and the texture before use, as `gen5_rom_fs.h` does for BW2's.
- **Fallback.** With no HGSS game added (or a bad archive), today's follower (built-ins and party icons) stays.
- **Scope of following.** `follower.c` and the hack differ in behaviour (scripts, hops, ball effect). First step is
  only the pictures in vanilla and Renegade Platinum.
- **Species past 493**: none in either engine, nothing to do.

## Launcher

*(The plan as first written. What was built is under "Pickers for 1.0.0": the list of both engines' games and the
last game played are done, "Add a game" from the launcher is not.)*

- A native Android activity (like the settings): one list of games from both engines, "Add a game", last played.
- Each engine already keeps its carts in `carts.ini` (`Current=`, `AskAtLaunch`, `SkipPickerOnce`; 8 carts at most).
  The files stay the **owner** of the cart lists; the launcher reads both, and starts a game by writing `Current=`
  and `SkipPickerOnce=1` before starting that engine's activity. The in-game picker is then off in SinjohDS.
- "Add a game" today refuses another engine's game code (`card_game_code`). The launcher reads the ROM's code first
  and hands the file to the right engine. Open design point: adding (extraction, xdelta patching, randomizer) is
  libntr C++ inside a game process, so the launcher starts that engine in an "add this file" mode (preferred) rather
  than reimplementing it in Java. Not yet traced how to enter that mode.
- Check the 8-cart limit: Platinum 3, HGSS 4, with versions held inside a cart.

## Package ID and existing saves

**Changed 2026-11-27 (releases.md): SinjohDS ships as its own app, `app.sinjohds`, with a private key.** Earlier,
**decided by the owner (2026-11-26): SinjohDS ships as an update of `app.eterna`**, with the SinjohDS label and icon.

- Eterna's saves stay in place and are moved into `files/platinum/` on first run.
- Version codes continue Eterna's (`91000NN` locally, `9100000 + run` in Actions) and must stay above them.
- Signed with the same `stable.keystore` as both apps.
- Goldenrod stays installed beside it until its saves are moved. Android 11+ doesn't let one app read another's
  `Android/data`: adb copy for the owner's devices now; an export zip from a last Goldenrod update, imported
  through the file picker, if the app is released to others.
- Every move copies, verifies, then leaves the originals in place.

## Building

- Each game builds its library as today; one Gradle project takes both as `jniLibs` plus SDL2 once. Recommended
  home: Eterna's `android/` (a `combined` flavour taking `HEARTGOLD_LIB=<path>`), so Goldenrod keeps tracking its
  upstream. APK ~37 MB (two ~15 MB libraries), up from ~21 MB each.
- Actions: check out both repos and pokebw2, build both, package. About twice today's ~10 min.
- The Windows build PC (`S:\Engage-Port` toolchain) can produce local APKs.

## Where the two sides stand

- Java: since M1 (2026-11-26) the files of `android/app/src/main/java/org/pokeplatinum/port/` (seven since the 1.0.0 pickers) are **identical** in both repos (Eterna's, with Goldenrod's
  comma-separated game codes). Per-engine values come from the activity's `<meta-data>`; Goldenrod's manifest sets
  only the multicast lock name. Keep them identical: edit Eterna's, copy to Goldenrod.
- libntr: same pin (578c6a8). The patch lists were unified on 2026-11-25 (Goldenrod has Eterna's plus
  `libntr_wide_edge_bg0`), **uncommitted**; only a one-room smoke test on Windows then. Outdoors, widescreen, a
  Gen 5 battle and the Android build of Goldenrod with them are unchecked, as is why `libntr_3d_premultiplied` and
  `wide_subtop_bgs` had been Eterna-only. Goldenrod's activity has `unstickDisplays` since M1; its libntr
  has had `libntr_enhanced_duo.patch` (with `nativeLog`) since 2026-11-27 (before, HGSS ran without the Duo fixes).
- `libntrdwc_android.patch` differs (Goldenrod has an extra `nonport.c` hunk; 2026-11-26). Each library links its
  own, so it doesn't block the merge.
- port-common: same pin; Goldenrod adds `port-common_gear_option.patch`.
- Shared game code is copy-forked (root `PLAN.md` B-1), and `gen5` is a symlink in git but a junction on Windows (B-6).

## Order and size (sizes are estimates in working sessions)

| # | Milestone | Needs | Size |
|---|---|---|---|
| M0 | Commit the uncommitted work in both repos (PLAN.md D-1); check Goldenrod with the unified patches (outdoors, widescreen, Gen 5 battle, APK) | owner's OK to commit | 1 (all but the device check done) |
| M1 | One `PlatinumActivity`/`SecondaryScreen` with the engine as a parameter; libntr base and shared directories | M0 | 1 (in code, see Progress) |
| M2 | Combined APK: two activities in their own processes, a minimal two-button launcher, Gradle flavour. **First thing to try on the Thor and Duo**, as the riskiest part | M1 | 1-2 (works on the Thor; Duo untried) |
| M3 | Shared BW2 and Moon data in `shared/` | M1 | 0.5-1 |
| M4 | Full launcher: carts of both engines, "Add a game" routed by game code, last played | M2 | 2 |
| M5 | Save migration (first-run move, Goldenrod copy-in), version codes, label and icon | M1 | 1 |
| M6 | HGSS follower pictures in Platinum (works without the merge on desktop; in the app needs M1's paths) | pixel check first | 2-3 |
| M7 | Actions workflow; device pass over every game, both screens, switching, link play | all | 1-2 |

Moving the shared source files into one place (B-1) is not required to ship the merge, but `gen5_rom.cpp` should
move before M3, which edits it in both copies. Total: about 10-13 sessions.

## Progress

### M0 (2026-11-26)

- Both repos' earlier work committed (root `PLAN.md`, D-1). Goldenrod checked on Windows with the unified patches:
  New Bark Town plain and widescreen, HGSS and Gen 5 battles, the BW2 import (`PLAN.md` change log).
- Goldenrod's APK now builds on this PC: its `tools/android/build_apk.sh` got the Platinum fork's Windows NDK handling
  (S:/ paths, the `windows-x86_64` host, clang called with the target, tools by `.exe`). `-fsigned-char` was not
  needed: HGSS's own `meson.build` adds it. Local wrapper: `S:\goldenrod-eterna\scripts\goldenrod-apk.sh` (dev flavour).
- Installed 2026-11-26 on the Thor `1ac171c` as `app.goldenrod.dev` **26112601** (`thor-dev/apk/goldenrod-dev-26112601.apk`,
  M1's Java and libntr included). It started on a sleeping device: the process came up and `SecondaryScreen` logged.
  SDL paused before the game's native code ran, so nothing past the Java was seen.
- Dry run 2026-11-26 (Thor awake, log only, no screen captures): the HGSS files extracted on the PC were pushed into
  the dev app's empty data folder, since it had no game. The log shows `Data directory: .../app.goldenrod.dev/files`,
  so the activity-supplied path works and the one-game layout is unchanged. Also logged: the bottom screen on
  display 4, the game thread on the big cores with performance hints, and 3D scenes switching. Screenshots
  (`thor-dev/test-shots/m1-thor/`, with the owner's OK) show HeartGold's opening intro drawn on **both** screens. It
  ran several minutes without a crash or ANR. **adb input does not reach the game**: `input keyevent` and
  `input gamepad keyevent` BUTTON_A both log SDL "Unknown keycode 96", so the dry run never got past the intro. Not
  seen: the title, gameplay, a cart switch (`restartApp`), widescreen, a battle.
- **Left:** the owner plays a little on it (title, New Bark Town, a battle, both screens). M0 is not passed until then.

### M1 (2026-11-26; on the Thor in Goldenrod dev and SinjohDS)

- **Java**: `PlatinumActivity` reads per-engine values from its manifest entry's `<meta-data>`
  (`org.pokeplatinum.port.engine.*`): `library` (default `main`), `dataFolder` (default none), `linkLock` (default
  `pokeplatinum-link`). SinjohDS declares two activities (a subclass for the second, since a class can be declared
  only once), each with its own `android:process` and values. `restartApp` (switching carts) restarts its own
  activity, not the package's launch entry, which in SinjohDS would be the launcher.
- **Directories**: the activity owns them. `dataDirectory()` is the files directory, or `files/<dataFolder>`;
  `sharedDirectory()` is the files directory, or `files/shared`. libntr asks for both at start
  (`dataDirectoryPath`, `sharedDirectoryPath`, through JNI in `SIM_Android_Init`) and `chdir`s into the first, so
  `sim_carts`'s base directory (the cwd) follows. `SIM_SharedPath(name)` gives a shared file's path (the same as
  `SIM_SettingsPath` without a shared folder, and on every non-Android build). Nothing calls it yet: `gen5_rom.cpp`
  moves to it in M3, after B-1.
- `libntr_data_dirs.patch`, last in both wraps. The whole stack applied to a fresh export of the pin gives each
  repo's checkout exactly.
- The one-game apps don't set `dataFolder`, so their layout is unchanged.

### M2 (2026-11-26): the combined APK, working on the Thor `1ac171c`; the Duo not tried

- **Gradle flavours** in Eterna's `android/app/build.gradle`: `eterna` (the app as before) and `sinjohds`. Each
  flavour's game libraries are in `src/<flavour>/jniLibs` (generated), and SDL2 stays in `src/main`. So the Eterna
  APK is now `outputs/apk/eterna/release/app-eterna-release.apk`, and CI's paths were changed to match.
- **`src/sinjohds/`**: a manifest merged over `src/main`'s (the launcher; `PlatinumActivity` in `:platinum`, no longer
  the launcher entry; `HeartGoldActivity` in `:heartgold`; their `<meta-data>`), `LauncherActivity` (two buttons,
  the controller's focus on the first), `HeartGoldActivity` (empty subclass), and the label "SinjohDS". The icon
  is still Eterna's (open question 1).
- **One game at a time**: starting an engine from the launcher ends the other engine's process
  (`Process.killProcess`, allowed within one app). **Unsafe if that game is writing its save**: M4/M7 must ask it to
  quit first.
- **`tools/android/build_apk.sh`**: `HEARTGOLD_LIB=<HGSS fork's build_android/meson/main.so>` builds the sinjohds
  flavour (`libplatinum.so` + `libheartgold.so`), and otherwise eterna (`libmain.so`).
- **Temporary package `app.eterna.sinjohds`**, installed beside Eterna, until M5 moves Eterna's saves into
  `files/platinum`. Then the flavour drops the suffix.
- **Built on this PC** (2026-11-26): eterna 21.2 MB; sinjohds 36.8 MB. The merged manifest has one launcher entry.
  The HGSS library was Goldenrod's dev build from the same day, M1 included.
- **On the Thor `1ac171c`**: `thor-dev/apk/sinjohds-m2-1.apk`, version code 1. Each `files/<engine>` was filled by
  pushing the PC's extracted ROMs, because "Add a game" in a game process was not tried. The launcher draws (shot in
  `thor-dev/test-shots/m2-thor/`). Platinum starts in `:platinum` from `libplatinum.so` in `files/platinum`, with the
  intro drawn. HGSS starts in `:heartgold` from `libheartgold.so` in `files/heartgold`, with the title on both
  screens. A held touch on the bottom screen (`input -d 4 swipe x y x y 300`) got past "Touch to start". Each
  switch, both ways, ended the other's process. The bottom screen went to display 4 in both.
- **On the Duo** (`fbb48b54`, 2026-11-27): `thor-dev/apk/sinjohds-m2-2.apk`, version 2, including the HGSS enhanced
  graphics game side (shared core in `port-common`, other session). Files pushed as on the Thor. The launcher draws.
  HGSS runs in `:heartgold` with the intro on both screens; Platinum runs in `:platinum` (`app-log.txt` shows
  `files/platinum`) with its intro on both screens; the switch ended the other process. Shots in
  `thor-dev/test-shots/m2-duo/`. The lower screen shows a white band ~48 px tall under the game in both engines. Its
  cause is unknown, and it's unclear whether the one-game apps show it too. The enhanced graphics were not seen:
  that needs the overworld, which adb can't reach quickly.
- **Screens (owner, 2026-11-27): the game owns both while open; the picker's list is on the lower screen (tap, or
  D-pad and A; B closes it); closing a game gives both back to the home screen (Cocoon).** The game already took the
  lower screen on resume and released it on pause (`SecondaryScreen`). The picker shows the title on top and the list
  in a `Presentation` on the lower screen (not focusable, so the keys stay with the picker). It drops that list in
  `onPause`, moves itself to the main display if opened on the lower panel (`singleTask`), and finishes once a game
  starts, so a closed game returns to Cocoon rather than to the picker. `SecondaryScreen.lowerDisplay` and
  `hideSystemBars` are shared with the picker.
- **Casting (2026-11-28, untested on a device):** `lowerDisplay` takes the lowest-id usable display, not the first of
  `DISPLAY_CATEGORY_PRESENTATION`, which lists a cast or HDMI display before the built-in panel. On a two-screen
  handheld the TV is left to mirror the top screen.
- **Duo lower screen fixed**: the window left out the hidden system bar's space, so the game got 1280x912 of the
  1280x960 panel (side bars, a white band). `hideSystemBars` now lays the window out under the bars and cutouts
  (`setDecorFitsSystemWindows(false)`, cutout mode ALWAYS, black background). This affects Eterna and Goldenrod too,
  once rebuilt.
- **On the Duo, SinjohDS 4** (`thor-dev/apk/sinjohds-m2-4.apk`, shots `thor-dev/test-shots/m2-duo/s*`): home → open →
  title on top, list on the lower screen, full panel; D-pad down moved the highlight; A started HGSS (`:heartgold`,
  the picker gone); the lower screen at 1280x960. Home during the game, and closing it (`am force-stop`), each gave
  the top back to Cocoon and the lower screen to its previous app.
  **Not tried:** opening SinjohDS from Cocoon's own list, or from the lower panel; a tap on the list (only D-pad + A);
  quitting from the game's own menu; the Thor with build 4.
- **Top screen full too (owner, 2026-11-27)**: `SecondaryScreen.fillDisplay(Window)` (was `hideSystemBars`) lays any
  window out under the system bars and cutouts and hides them. The game's top window (`keepImmersive`, now at
  create and on every focus gain; SDL had 1920x970 of 1920x1080 on the Thor), the picker and the lower screen all use
  it. Build 5 crashed in the picker (`getInsetsController` before the window had a decor view); `fillDisplay` now
  makes the decor first.
- **Romhacks (owner, 2026-11-27): after Platinum or HGSS, ask which game when there are several.** The engine already
  does: `SIM_Carts_Choose` shows its "Choose a game" picker at launch when it has more than one game and *Ask every
  time* is on (the default), and SinjohDS's launcher doesn't skip it. It is native views, on the lower screen.
  **Fixed: D-pad and A did nothing in it** (nor in the settings on the lower screen). That window never takes key focus
  and its panel stays in touch mode, so nothing was focused. `NativeSettings` now takes focus there with
  `requestFocusFromTouch` and moves it itself (`focusSearch`, as the stick already did) when its window lacks key
  focus.
- **On the Duo, SinjohDS 7** (`thor-dev/apk/sinjohds-m2-7.apk`; shots `v6-*`, `v7-*`): top screen full in the picker and
  the game. With a second HGSS game (a test copy, `heartgold/carts/cart2`, "Test romhack (copy of HeartGold)", left in
  place), choosing HGSS brought up "Choose a game" on the lower screen. A tap booted the copy (`Current=cart2`). The
  D-pad moved the focus outline and A booted the base game (`Current=`). The base game is called "Pokemon" because the
  pushed desktop extraction's `cart.name` says so.
- **Incident 2026-11-27**: with build 5 crashed, an A press meant for the picker went to Cocoon, whose update prompt
  took it, and Cocoon updated itself to 3.12. Since then every injected key is sent only after checking the top
  activity.
- To build: after a source file leaves a library, delete that thin archive in `build_android/meson` (seen with
  `gen5/libgen5_battle.a` and `libhgss_game.a`); llvm-ar updates thin archives in place and fails on the missing
  member. Check that `HEARTGOLD_LIB` is fresh: a failed HGSS build leaves the old `main.so` in place.
- **Not tried**: gameplay, saving, a battle; "Add a game" and the ROM import inside SinjohDS; switching
  carts (`restartApp`) inside an engine; link play; the BW2 import (M3); the settings accent (one colour, Eterna's,
  for both engines).

### Pickers for 1.0.0 (2026-11-27): every game as a cartridge

SinjohDS's picker (`LauncherActivity`) became the full game picker M4 asked for, and both pickers (it, and each
engine's "Choose a game" in `NativeSettings`) got their release polish. Java, one asset and one Gradle line; no
native code changed. "Add a game" is still the engine's (Settings > Games in a game): M4's routing by game code is
not done.

**The picker (owner's design, 2026-11-27)**
- **Every game of both engines**, read from the engines' own folders (`GameCart.list`, in `SIM_Carts_List`'s order).
  First the official games the player has, in the order Platinum, HeartGold, SoulSilver. Choosing one that has ROM
  hacks brings the hacks' carts in beside it as a second choice (B goes back). A game is official or a hack by its
  name file, and a hack belongs to the official game of its game code (`CPU?`, `IPK?`, `IPG?`); a hack without its
  official game, and an engine without any game, are listed with the official games.
- **Show all games** (a switch under the list): one row, Platinum, its hacks, HeartGold, its hacks,
  SoulSilver, its hacks.
- **Last played**: the picker points at the game played last when it opens, opening its official game's hacks if it
  is a hack. That game is the engine the picker started last (its own preference) and that engine's own `Current` in
  `carts.ini`, so a switch made inside a game (Settings > Games) counts.
- **Auto-start last game** (the other switch): the picker starts that game without showing itself. The
  settings' sidebar has **Cartridges** above its pages in an app with a picker (`PlatinumActivity.hasCartridges`:
  the app's launch entry isn't the game), which opens the picker with `EXTRA_CARTRIDGES` so that it shows. The game
  stays behind it: choosing it again brings it back as it was (same process), B returns to it, and choosing another
  game ends it (the unsafe-while-saving TODO still stands).
- **Starting a game**: the picker writes the engine's `carts.ini` in libntr's own format (`Current=<cart>`,
  `SkipPickerOnce=1`, `AskAtLaunch` kept), after ending that engine's process unless it already runs that game. So
  inside SinjohDS the engine's own "Choose a game" no longer appears at launch.
- **Keys**: the D-pad (any direction) moves along the games and the two options, A chooses, B goes back or closes;
  taps do the same. One screen: the list alone.

**The look**
- **Version**: the `sinjohds` flavour sets `versionName '1.0.0'` (`android/app/build.gradle`), the one place it is
  written. The pickers read it back from the package (`PickerLabels.brand`), with the app's label for the name.
- **Corner labels** (`PickerLabels`), each on one line: the app's name with the smaller version number beside it in
  the list's bottom-left corner; the pointed-at game's version in the bottom-right one.
  - Official game: its version from the ROM header's game code, with a small "Version" beside it. The name file is
    not trusted for this: the Duo's HeartGold is named just "Pokemon".
  - Hack: its own name (`cart.name`), with a small "<base> Version hack" beside it.
- **The games' font** (`GameFont`): read when the picker opens from the extracted ROM, never shipped. Platinum:
  `graphic/pl_font.narc`; HGSS: `a/0/1/6`; the first member of either (the system font; the same format in both
  games, see the class comment). Drawn at whole multiples with hard pixel edges. No extracted game, a font that fails
  its bounds checks, or a character the class doesn't map: a system font instead.
- **The carts** (`CartStage`, a `GLSurfaceView`, OpenGL ES 3): on the top screen while a picker's list is on the lower
  one, the shown games in a row. The pointed-at one turns and bobs in the middle, in the light that shines up out of
  a slot at the bottom centre; the others are beside it, smaller and dim, and the row slides when another is pointed
  at. **Starting a game seats its cart** (owner, 2026-11-27: on choosing a game, not on opening the app): it turns to
  the front and is pushed into the slot with a soft click, about 0.6 s, and then the game starts
  (`CartStage.seat`; the picker starts the game anyway after 1.2 s if the stage never reports).
  - Status bar (the picker's top screen, `LauncherActivity.statusBar`): the pointed-at game's name, the device's time
    and its battery, in the games' font.
  - Light: a Fresnel rim, a soft shadow to the cart's lower right (a ring of lighter copies around a dark one, "min"
    blend), the slot's beam as one additive shape (the slot's width where it leaves it, a little wider at its end)
    with slow streaks, a warm light from below on the chosen cart, and 26 points of dust rising in the beam. One mesh of
    948 triangles per cart.
  - Label: the game's DS icon from `banner.bin` (`GameCart.icon`). **The icon is 32x32**, not 64x64: it is enlarged in
    whole pixels.
  - Back: the app's name in the oval where the maker's logo is on a real cart (no Nintendo logo), the part number
    (`NTR-005 PAT. PEND.`, or `NTR-031. PAT. PEND.` for the infrared carts, whose game codes start with I), and the
    game's code as stamped on a real one, from the owner's photos: the game code, then `N0J12` (Platinum), `N0J41`
    (HeartGold) or `N0J08` (SoulSilver). That tail is the factory's mark, in no ROM, and its digits are not
    understood (it is not the header's revision: the Duo's Platinum ROM is revision 1, the photographed cart
    says `N0`). A hack carries its base game's; an unknown game its game code alone.
  - In an engine's process (its own "Choose a game" on the lower screen) it is a view over the game's surface, added
    when that picker opens and removed when it closes: nothing of it runs during the game.
  - The click is synthesised in `CartStage` (noise and a few decaying tones, 90 ms, `AudioTrack`): no sound file.
- **Model**: "Nintendo DS Cartridge" by Pcwer, CC BY 4.0 (`licenses/ds-cartridge-model.txt`, `THIRD_PARTY_LICENSES.md`,
  and so in the APK's `assets/licenses`). `tools/android/cart_mesh.py` converts the downloaded `.glb` (kept outside
  the repo, `S:\goldenrod-eterna\art\ds-cart`) to `android/app/src/sinjohds/assets/cart/cart.mesh` (55 KB), adding the
  square on the back that carries the text. Only SinjohDS has the asset: Eterna and Goldenrod alone show the labels
  and no cart (`CartStage.create` returns null).
  `python tools/android/cart_mesh.py <glb> android/app/src/sinjohds/assets/cart/cart.mesh --up=-z --front=+y
  --label material_0 --tint "Material.002=0.27,0.27,0.30" --tint "Material.001=0.20,0.20,0.23"`
- **Matching an engine picker's card to its game**: libntr sends the cards with their titles only. A card is matched
  by its title (`cart.name`), then by its place in `GameCart.list`. That screen is told from libntr's other screens by
  its title, "Choose a game" (`sim_carts.cpp`, `DrawPicker`): rename it there and `NativeSettings.PICKER_SCREEN` must
  follow.

**Checked on the Duo** (builds 8 to 18, `thor-dev/apk/sinjohds-1.0.0-18.apk`, shots `thor-dev/test-shots/picker-1.0.0/`)
- `versionName=1.0.0`; "SinjohDS 1.0.0" and the game's version in the game's font; Platinum's, HeartGold's and
  SoulSilver's icons on the labels and their codes on the backs; the slot-in, the row sliding, the beam, dust, rim and
  shadow.
- The games: Platinum, HeartGold and its test hack for real; SoulSilver and "Renegade Platinum" as display-only test
  carts (a header, a banner and a name, pushed for the screenshots and removed again). Platinum's and HeartGold's
  hacks opening as a second choice and B going back; show-all in the stated order; HeartGold started (its
  `carts.ini` untouched apart from the skip, the game drawing); the picker reopened over it pointing at HeartGold;
  choosing it again kept its process; B returned to it; auto-start on took a plain launch straight to the game, and
  `EXTRA_CARTRIDGES` still showed the picker.
- Build 16: the status bar (name, time, battery), the light from the slot, and the two switches side by side.
- Builds 17 and 18: no slot-in on opening; A on Platinum seated its cart (frames `v17-seat1..2`: floating, then in the
  slot facing front) and Platinum then started. The click was not found in the audio log for these runs.
- **The settings' "Cartridges"** (build 15; Android's Back key opens a game's settings, which adb can send): it is
  above the pages, takes the D-pad's focus, and A opens the picker over the running game; B there returns to the game
  (same process, settings closed).
- The click: `dumpsys audio` logged the app's `AudioTrack` made at slot-ins of builds 8 and 14 and one released after
  build 13's (not at every one looked at; the log is short). **Nobody has heard it**, and the Duo's media volume was
  at 1.
- Builds 8 to 12 also showed the engine's own "Choose a game" with one cart on top and the labels (before the row).

**Not checked**
- "Last played" after a switch made inside a game (the picker reading the engine's `Current`): only the plain case,
  where the picker itself started the game, was seen.
- The engine's own picker with the row of carts (SinjohDS no longer shows it at launch; the one-game apps have no
  cart model): only compiled since the row was added.
- Starting a hack or SoulSilver from the picker (the test carts were display-only), so `Current=<cart>` was never
  written for real; ending a running game to start another of the same engine.
- The Thor; one-screen devices; Eterna or Goldenrod alone on a device (both compile: `compileEternaReleaseJavaWithJavac`
  and Goldenrod's `compileReleaseJavaWithJavac`, in private copies); a first run with no game extracted.
- **These builds are build 7's native libraries with new Java** (`S:\goldenrod-eterna\scripts\sinjohds-java-apk.sh`
  repackages an APK's libraries in a private copy of `android/`), because other sessions had the game sources in
  flux. A release build must come from `build_apk.sh` as usual.

## Risks

- The Duo's second-screen hosting and the pacing watchdog are per activity and untried across two processes.
- Android may keep a game process alive in the background after switching; ending it must be explicit, after its
  save is flushed.
- Link play's LAN discovery from either engine.
- Fork-only (GPL, pokebw2): SinjohDS can't go upstream as it is.

## Candidates, not in scope

Moving Pokemon between Platinum and HGSS saves (the save editor's trade box is a possible base); one settings page
for options both engines have; shared texture packs; HGSS's follower behaviour (not just pictures) in Platinum.

## Open questions for the owner

1. An icon for SinjohDS?
2. ~~Start straight into the last game, or always show the launcher?~~ Answered 2026-11-27: the launcher by default,
   with an option to start the last game right away and "Cartridges" in the settings to come back.
