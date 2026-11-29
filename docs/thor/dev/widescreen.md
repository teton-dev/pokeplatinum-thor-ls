# Widescreen: the screens that fill 16:9, both games (2026-11-27, SinjohDS 1.0.0 release prep)

Widescreen (*Settings > Display > Widescreen*, the top screen on a display of its own) draws a wide scene when the game
asks for one every frame; any screen that doesn't ask stays 4:3, pillarboxed. This file records which screens of
Platinum (Eterna) and HeartGold/SoulSilver (Goldenrod) fill a 16:9 screen, how, and which stay 4:3 on purpose.

## How a screen goes wide

libntr composites the wide frame; the game says each frame what its 2D layers do at the sides (`simulator/sim.h`):

| Means | Call | For |
| --- | --- | --- |
| Camera widened | the game's projection × `SIM_WidescreenRatio()` (`Widescreen_AspectRatio`) | real 3D scenes: the field, BW2's battles, HGSS's intro town flyover |
| 3D narrowed | `scale3D` | 3D placed as 2D for 4:3 (battle Pokémon, PC/Summary sprites): keeps its shape in the middle |
| Tilemap-wide BG | `wideBgLayers` | backdrops that scroll and repeat (weather, Platinum's battle backdrop, opening scenes) |
| Edge extension | `SIM_SetWidescreenBgEdgeExtend` (+ mirror, stripe) | static backdrops: the edge columns continue |
| OBJ wrap / edge | `SIM_SetWidescreenObjWrap` / `ObjEdgeExtend` | weather sprites; BW2's bars |
| Stamps | `SIM_SetWidescreenStamps` | Platinum's HP-box end caps, HGSS's Pokégear bezel |
| **Region shift** (new) | `SIM_SetWidescreenShifts` (`libntr_wide_shift.patch`) | rectangles of chosen BG layers / OBJ priorities moved sideways over the sides: floating windows to the edges, HP boxes, BW2's gauges, the area name and catch status toasts (`dy`: `libntr_wide_shift_dy.patch`, [nuzlocke.md](nuzlocke.md)) |

The backdrop colour fills the sides of a wide scene by itself (Platinum's main menu needs nothing more).

### Code

- **Shared** (`port-common_widescreen.patch`, port-common `src/widescreen_layers.c`): `WideLayers` (one struct for
  every option above) and `Widescreen_ApplyLayers` (the one place both games make the SIM calls; it replaced the copy
  of that tail in each `widescreen.c`); `Widescreen_SideWidth`; `Widescreen_AddShift`;
  `Widescreen_AddFloatingWindows` (the field's floating windows, below); `Widescreen_AddGen5GaugeShifts` (BW2's HP
  gauges, below).
- **Per game** (the screen tables): Platinum `src/port/widescreen.c`, HGSS `lib/port/widescreen.c`. Screens over the
  field are found by the field's child process (`WideApplication`); screens of the main loop (opening, title, main
  menu, professor) by `Main_PortRunningApp()` (each `src/main.c`, port-only) and its step (`procState`; Platinum's
  opening also `GameOpening_PortPastLogo`, HGSS's intro movie its `sceneNumber`).
- **libntr** `libntr_wide_window_edge.patch` (a full-width window covers the picture's last column in a wide frame)
  and `libntr_wide_shift.patch`, at the end of both wraps (verified against a fresh export of the pin plus each
  repository's own stack: the two stacks differ).

### Floating windows (owner's request, 2026-11-27)

`Widescreen_AddFloatingWindows` reads the field's window layer (BG3) tilemap each frame and finds blocks of tiles
touching each other (a window with its frame) that are at most 16 tiles wide: those that hug the 4:3 picture's left
edge go to the wide screen's left edge, those that hug the right edge to its right edge (one rectangle per side). The
message box (as wide as the screen) and HGSS's X-menu bar stay. Platinum's start menu moves with its icon and cursor
sprites (all OBJ priorities in its rectangle, only while it's open). It reads tiles, not the game's `Window` structs,
so no stale pointer can be left behind. A window touching the message box (one block wider than 16 tiles) stays.

### BW2's HP gauges (owner's request)

`Widescreen_AddGen5GaugeShifts`: the foes' gauges (upper left, OBJ priority 1) 16 DS pixels further left, the
player's (lower right) 16 further right, in singles and doubles; the party-ball and ability bars (priority 0) stay.
`GEN5_GAUGE_SPREAD` sets the distance. The two rectangles move **every** OBJ of priority 1 in them, BW2's sprite
effects and the ball on the ground included, so they stop short of the middle (x < 116 and x >= 139): a caught
Pokemon's ball rocks within x 119 to 138 (shadow included) and was cut in two while they met at x 128 (fixed 2026-11-28). A sprite effect
that crosses one of those edges would still be cut; giving the gauges an OBJ priority of their own was not tried.
Test: `gen5_widescreen_catch.txt`.

## Inventory (16:9 window, 768x432, the win64 build)

Status: **filled** (fixed here), **wide** (already was), **4:3 by choice**, **not checked**.

### Platinum (Eterna)

| Screen | Before | Now | Recipe | Test (shot) |
| --- | --- | --- | --- | --- |
| Copyright, Game Freak logo (opening step 1) | pillarboxed | filled | BG3 edge (its red vignette continues) | `widescreen_opening.txt` open-01..03 |
| Pokémon logo and its bubbles | pillarboxed | **4:3 by choice** | on black; its 3D bubbles leave pieces at the sides of a wide scene | open-04..10 |
| City run, Poké Ball band | pillarboxed | filled | BG1-3 tilemap-wide (`GameOpening_PortPastLogo`) | open-11, 12 |
| Starters' clash (green band) | pillarboxed | partly | drawn wide, but the band's left part and the sprites stop at the 4:3 edge | open-13, 14 |
| Title screen | pillarboxed | filled | BG1 edge (the white frame and red trim) | `widescreen_title.txt` title |
| Main menu (CONTINUE...) | pillarboxed | filled | the backdrop colour | main-menu |
| Prof. Rowan's introduction (gender, name confirm, rival) | pillarboxed | filled | BG3 edge (text box, menus, sprites in the middle) | `widescreen_new_game.txt` rowan-* |
| Field, bedroom, Twinleaf | wide | wide | camera | bedroom, overworld |
| Start menu | wide (menu at the 4:3 edge) | **at the right edge** | region shift (BG3 + its sprites) | `widescreen_menus.txt` startmenu |
| Save window | wide (window at the 4:3 edge) | **at the left edge** | region shift (BG3) | save; `widescreen_windows.txt` save-1/2 |
| PC menu (other windows at a 4:3 edge) | wide | at the left edge | the same rule | `widescreen_windows.txt` pc-2 |
| Save's Yes/No | wide | **stays at the 4:3 edge** (it touches the message box, so the rule leaves it) | | save-2 |
| Pokédex (list, entry) | pillarboxed | filled | BG3 edge | dex, dex-entry |
| Party, Summary, Bag, PC, Town Map, Journal, naming over the field | wide | wide | (existing `WideApplication`) | `widescreen_party`, `_bag`, `_pc`... |
| Naming screen at a new game | black around its text box | (black) | nothing to show at the sides | `widescreen_new_game.txt` name |
| Area-name sign (Jubilife) | wide | wide | stays where it is while it slides in and out (no jump) | a 30-shot burst after a map jump (scratch script, not kept) |
| Trainer Card | pillarboxed | filled | BG1 stripe of its paper's left column (its right edge is dark) | trainer-card |
| Options | pillarboxed | filled | BG2 edge (the gray of its title bar) | options |
| Gen 4 battle | wide | wide | (existing: backdrop, caps, spread) | `widescreen_gen4_battle.txt` |
| Evolution after Platinum's own battle | pillarboxed | filled | the evolution scene's recipe (BG3 stripe near its left edge), now for every evolution scene: `Evolution_PortShown` (`evolution.c`) replaced the Gen 5-only flag. Evolutions by item or trade use the same scene but **were not shot** | `widescreen_evolution.txt` evo-04..08 |
| Evolution after a Gen 5 battle | wide | wide | the same | `widescreen_gen5_evolution.txt` |
| Gen 5 battle, singles and doubles | wide | wide, gauges further out | shared gauge shift | `gen5_widescreen.txt`, `gen5_doubles.txt` |
| Hall of Fame (Platinum's engine) | pillarboxed | **4:3 by choice** | framed on black. Its red band (BG3) could continue, but its spotlights and confetti are 3D for its own 4:3 camera and stop at the 4:3 edge; widening that camera (tried) put the spotlights over the party and changed the band: per-scene work in `cutscenes/hall_of_fame.c` | `hall_of_fame.txt` hof-1..3 |

### HeartGold/SoulSilver (Goldenrod)

| Screen | Before | Now | Recipe | Test (shot) |
| --- | --- | --- | --- | --- |
| Intro scene 1: the sky | pillarboxed | filled | BG1-3 tilemap-wide | `widescreen_opening.txt` open-01..04 |
| Intro scene 2: grass, the player under the tree | pillarboxed | filled | BG1-3 tilemap-wide | open-05, 06, 36 |
| Intro scene 3: towns from above (3D) | pillarboxed | filled | its camera widened (`IntroMovieCamera`): more of the town at the sides | open-07, 37, 38 |
| Intro scene 3's dark frames, scene 5 | black | 4:3 (black) | nothing to show | open-08..12 |
| Intro scene 4: the starter's attack | pillarboxed | filled | BG2 edge (its gray band) | open-13 |
| Title screen | pillarboxed | filled | BG3 edge (the burst of light) | open-15..30, `widescreen_title.txt` |
| Main menu | black top screen | (black) | the menu is on the lower screen | main-menu |
| Info topics, Prof. Oak's introduction | pillarboxed | filled | BG3 edge | `widescreen_new_game.txt` topics, oak-* |
| X menu bar, Pokégear | wide | wide | (existing) | `widescreen_xmenu.txt` |
| Bag | pillarboxed | filled | BG2+BG3 edge (floor, sky) | `widescreen_menus.txt` screen-1 |
| Options | pillarboxed | filled | BG0 edge (its gradient; HGSS's stack has `libntr_wide_edge_bg0`) | screen-2 |
| Trainer Card | pillarboxed | filled | BG2+BG3 edge (band, pattern) | screen-3 |
| Pokédex (lid, entry) | pillarboxed | filled | BG0+BG3 edge | screen-0 |
| Gen 4 battle (wild, trainer) | pillarboxed | filled | backdrop BG3 tilemap-wide, `scale3D`, HP boxes and ball gauges (OBJ priority 0) shifted to the screen's edges | `widescreen_battle.txt`, `widescreen_trainer.txt` (Falkner) |
| Wild battle transition | 4:3 | 4:3 | nothing of its tiles moves (12 shots in the bedroom, 20 outdoors on Route 30) | `widescreen_transition_burst.txt` |
| Battle fade-in, text band | 4:3 band under a wide scene | filled | BG1 edge: the dark band under the message box (all black while the battle fades in) crosses the sides; it stopped at the 4:3 edge | outdoor burst t09..t16, `widescreen_trainer.txt` |
| Gen 5 battle | wide | wide, gauges further out | shared gauge shift | `gen5_wild.txt` with widescreen |
| Floating windows | wide | small windows touching a 4:3 edge move to the wide screen's edges (shared rule) | **not shot**: the one window reached (the bedroom PC's message) is a message box, which stays, as it should | scratch script, not kept |
| Mailbox (the bedroom PC) | pillarboxed | **not done** | its green frame and orange page; found late, not in the task's list | |
| Party list (its own, Gen 5 screens off) | pillarboxed | filled | BG1 edge (the teal panel's backdrop) | `widescreen_party.txt` party, party-menu |
| Summary | pillarboxed | filled | BG3 edge (each page's colour on the left, the gray on the right) | summary, summary-2 |
| PC boxes | pillarboxed | filled | BG1 edge (beige, the blue frame) | pc (`app pc 0`) |
| Hall of Fame: recording the party | pillarboxed | filled | BG3 edge (white, the dark checks) | `widescreen_hall_of_fame.txt` hof-1 |
| Hall of Fame: congratulations | pillarboxed | filled | BG2 edge-mirrored (the symmetrical dots), BG1 edge (the gray bars); its spotlights (3D) already reach the sides | hof-3..5, congratulations |
| Credits | pillarboxed | **4:3 by choice** | its scrolling film strips of Poké Balls frame the picture at the 4:3 edges: edge extension would smear them, a mirror would double them; the sides are black | credits-1, 2 |
| Pokéwalker (main menu's CONNECT TO POKéWALKER) | | **not checked** | title, START, DOWN, DOWN, A on the main menu (the entry chosen wasn't seen: the menu is on the lower screen) ends in six GF_ASSERTs, with widescreen off too; not investigated | (script dropped) |
| Evolution (after its own battle and after a Gen 5 battle) | the battle's backdrop recipe: other tiles at the sides | filled | runs inside the battle's process: `EvolutionScene_PortShown` (`evolution_scene.c`) is checked first, BG3 stripe near its left edge as in Platinum, no HP-box or gauge shifts. By item (start menu) or trade: same scene, **not shot** | `widescreen_evolution.txt`; with `gen5 on` (scratch run) |

## Deliberate 4:3 and remaining

- Platinum's opening logo with its bubbles (3D; on black, so the pillarbox is invisible).
- Platinum's opening starters' clash: the green band's left part (behind a window) and the sprites placed for 256
  pixels. Needs per-scene work in `ov77`; low priority (a few seconds of the opening).
- HGSS's own Gen 4 battle: its HP boxes now hug the screen's edges (as on the DS); no end-cap art needed.
- Platinum's Hall of Fame: 4:3 on black (its 3D spotlights are for its own 4:3 camera; see the table).
- HGSS's credits: framed by their film strips at the 4:3 edges (see the table).
- Fixed: both evolution scenes showed a black line at the picture's right edge. The scene draws BG3 through window 0
  set to x 0..255, the DS's widest; its right edge is exclusive, so the last column showed the backdrop (black), at
  the DS screen's edge on hardware but next to the filled sides here. `libntr_wide_window_edge.patch` counts that
  column as inside such a window whenever the frame is wide.
- Not checked yet: HGSS's floating windows (no small window reached by a script), the area sign in HGSS (the scratch
  walk didn't leave New Bark), evolutions by item or trade, the Pokéwalker (asserts on the desktop with widescreen off
  too), the Mailbox (pillarboxed).
- The evolution recipe (BG3 stripe near the left edge, 3D kept in the middle) is a row in each game's screen table:
  the hooks that detect the scene are game code (`evolution.c`, `evolution_scene.c`), and the recipe is three
  settings of the shared `WideLayers`. On Android: nothing of this was run on a device.

## Tests

Desktop, headless, `TEST_CONFIG='SecondaryScreen=true Widescreen=true WindowWidth=768 WindowHeight=432'`; the
scripts of this pass are listed in each `tests/README.md` (Platinum: `widescreen_opening`, `_title`, `_new_game`,
`_menus`, `_windows`, `_evolution`; HGSS: the same first four and `_battle`, `_trainer`, `_transition_burst`,
`_party`, `_hall_of_fame`, `_evolution`). The check is the shots. The 2026-11-27 run's shots: `S:\goldenrod-eterna\thor-dev-ws*\test-shots\` (not committed).

Final regression (2026-11-27, the final `build_win64_ws` builds of both games; shots looked at, a sample of every
script and all of the new screens):

- Platinum (`turtwig` unless noted): `widescreen_bag`, `_e4`, `_evolution`, `_flymap`, `_gen4_battle`, `_gen4_double`,
  `_gen4_intro`, `_gen5_catch`, `_gen5_evolution`, `_gen5_party`, `_gen5_summary`, `_journal`, `_leader`, `_menus`,
  `_party`, `_party_menu`, `_pc`, `_screens`, `_summary_flicker`, `_title`, `_weather`, `_windows`, `gen5_widescreen`,
  `gen5_doubles`, `hall_of_fame`, `widescreen_opening` and `_new_game` (from nothing): all passed.
- HGSS (`hg/new-game` unless noted): `widescreen_battle`, `_trainer`, `_transition_burst`, `_party`,
  `_hall_of_fame`, `_title`, `_dark_cave`, `_newbark`, `_wild_transition`, `_xmenu`, `gen5_wild`, `_menus`
  (`hg/nuz-normal`), `_gen5_party` (`Gen5Screens=true`), `_opening` and `_new_game` (from nothing): all passed; after
  the evolution change `widescreen_evolution`, `_battle` and `_trainer` again: passed.
- `widescreen_cutins` (HGSS, `-Limit 1800`): its 72 shots (Falkner, Silver, Will, Lance) fine, then **FAIL**: "the
  ROM's file a/0/1/1 is missing from the data folder (Too many open files)". The 2026-11-26 build from before this
  pass (`build_win64/main.exe`) fails the same way at the same point, so the cause predates this pass: file handles run
  out after many battles in one run (not investigated; a follow-up).
- Scratch bursts (not kept): HGSS's area sign in New Bark (none showed in the burst), Platinum's Jubilife sign (stays
  put while it slides), HGSS's wild transition outdoors (nothing moves).

To find a new screen's backdrop layer: edge-extend each BG layer in turn and look at the shots (this was done with a
temporary override in `Widescreen_Update`, removed).
