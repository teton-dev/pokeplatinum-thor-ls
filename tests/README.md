# Scripted tests (teton-dev fork)

The desktop build plays a script of keys and touches and checks that the game gets where it should: through the
new game's introduction, around Twinleaf Town, to a battle. They run in Docker
(`tools/docker/desktop.sh`, [docs/thor/dev/desktop-docker.md](../docs/thor/dev/desktop-docker.md)) or natively on Windows
(`tools/windows/test.ps1`, [docs/thor/dev/desktop-windows.md](../docs/thor/dev/desktop-windows.md)), as fast as the game
goes (libntr's test mode), in a data folder of their own, and need the Platinum ROM extracted once
(`desktop.sh start`).

```sh
tools/docker/desktop.sh test tests/scripts/new_game.txt --keep before-starter
tools/docker/desktop.sh test tests/scripts/first_battle.txt --from before-starter
```

| Script | From | Checks | Time |
|---|---|---|---|
| `new_game.txt` | nothing | a new game (a boy named Claude, the rival Barry) to Prof. Rowan's briefcase on Route 201, saved there | ~20 s |
| `first_battle.txt` | `before-starter` | Turtwig from the briefcase, then Barry's battle, until it asks what to do | ~10 s |
| `gen5_rom.txt` | nothing | imports the Black 2 or White 2 ROM as the settings do, and BW2's code reads it (Gen 5 builds) | ~10 s |
| `turtwig.txt` | `before-starter` | Turtwig and Barry's battle, then home: keep it as the fixture `turtwig` | ~1 min |
| `gen5_battle.txt` | `turtwig` | a wild battle in BW2's engine, as the debug entry starts it: Tackle, run away, back on the overworld (Gen 5 builds) | ~1 min |
| `gen5_win.txt` | `turtwig` | a wild battle in BW2's engine that Turtwig wins (a level 1 Pichu); its experience in the log goes up (Gen 5 builds) | ~1 min |
| `gen5_hall_win.txt` | `full100` | a won Battle Hall battle in BW2's engine (a Wonder Guard Spiritomb made by the `ability`/`teach` commands wins by mashing A); the room menu has no RECORD entry | ~4 min |
| `gen5_castle_win.txt` | `full100` | the same for the Battle Castle | ~6 min |
| `gen5_arcade_win.txt` | `full100` | the same for the Battle Arcade (`TEST_LIMIT=1800`) | ~12 min |
| `gen5_wild.txt` | `turtwig` | with *Gen 5 battles* on, a wild Bidoof met as in tall grass (the test command `wild`) runs in BW2's engine; run away (Gen 5 builds) | ~1 min |
| `lake_grass.txt` | `turtwig` | to the tall grass at Lake Verity, through Cyrus's scene: keep it as the fixture `verity-grass` | ~2 min |
| `gen5_grass.txt` | `verity-grass` | with *Gen 5 battles* on, back and forth in the tall grass until a wild Pokémon appears, in BW2's engine; run away (Gen 5 builds) | ~1 min |
| `gen5_catch.txt` | `turtwig` | with *Gen 5 battles* on, a Bidoof caught into the party and, with the party full, a Starly into the PC (Master Balls); keep it as the fixture `gen5-caught` | ~2 min |
| `gen5_caught.txt` | `gen5-caught` | logs what that save has: the party, the PC, the bag and the Pokédex (the check is the log's lines) | ~30 s |
| `gen5_trainer.txt` | `turtwig` | with *Gen 5 battles* on, Youngster Tristan (trainer 1, the test command `trainer`) in BW2's engine with Platinum's AI: won, the prize money in the log (Gen 5 builds) | ~1 min |
| `gen5_roark.txt` | `turtwig` | with *Gen 5 battles* on, Gym Leader Roark's real script (from in front of him in Oreburgh Gym) in BW2's engine: the battle, Turtwig's loss, the blackout (Gen 5 builds) | ~1 min |
| `gen5_gym.txt` | `full100` (the owner's finished game, never committed) | Roark and the Route 201 rival (trainers 246 and 851) in BW2's engine with a level 100 party, to the end (Gen 5 builds) | ~2 min |
| `gen5_first_battle.txt` | `before-starter` | Barry's first battle (`FIRST_BATTLE`) in BW2's engine, to the end and the script after it (Gen 5 builds) | ~1 min |
| `fly_snowpoint.txt`, `fly_jubilife.txt` | `full100` | Fly with Arceus (the `fly` command: the HM cut-in, then the landing) to Snowpoint City and Jubilife City | ~1 min |
| `pc.txt` | `turtwig` | a Pokémon Center's PC (Sandgem Town): the box screen shows, then back to the overworld (the check is the shot) | ~30 s |
| `party_rename.txt` | `turtwig` | RENAME in the party menu: the entry between ITEM and CANCEL, the naming screen with the current name, then the party menu with the new one (the shots, the log's `nickname 1`) | ~20 s |
| `name_case.txt` | `turtwig` | *Pokemon names in normal case* (run with and without `TEST_CONFIG_PRJ='PokemonNamesNormalCase=true'`): start menu, Pokédex and entry, party, summary, a wild battle; the log's `name saved ... shown ...` (saved names always the cart's capitals) ([docs/thor/dev/name-case.md](../docs/thor/dev/name-case.md)) | ~30 s |
| `name_case_rename_default.txt` | `turtwig` | RENAME keeping the naming screen's starting name: still no nickname, saved in capitals, with the option on or off | ~20 s |
| `name_case_settings.txt` | `turtwig` | the option in the native settings' recorder (`SIM_NATIVE_SETTINGS=1`, events `toggle @Pokemon names in normal case 1\|list\|close`): the Gameplay page and the page list in the log, then the party shown in normal case | ~20 s |
| `training_rules.txt` | `turtwig` | the training rules in Platinum's engine ([docs/thor/dev/training-rules.md](../docs/thor/dev/training-rules.md)): Adaptive IVs and No EVs rewrite the party, Less Grinding doubles the EXP, the Standard (14) and Hard (12) caps hold, Off gains; the `[test] party` and `[test] training` lines (test command `training`) | ~40 s |
| `hidden_power.txt`, `hidden_power_gen5.txt` | `turtwig` | Hidden Power shows each Pokemon's own type (Turtwig Fire, Bidoof Electric, an Unown Ice; test command `spread`): Platinum's screens (Summary, move to learn, Move Reminder, battle move menu before and after a switch, battle party) and, in the second, Gen 5 battles and screens (BW2's Summary, move menu, battle party list; Gen 5 builds) (the check is the shots) | ~1 min each |
| `gen5_exp_share.txt` | `turtwig` | the whole party's Exp. Share in BW2's engine (run with `-ConfigPrj ExpShareAll=true`): a benched Bidoof gains half, a fainted Starly and an egg none; the checks are the "Gen 5: party N after the battle" lines (Gen 5 builds) | ~1 min |
| `training_rules_gen5.txt` | `turtwig` | the same in BW2's engine: an EV gained with No EVs off, none with it on, twice the EXP, the cap 14 (Gen 5 builds) | ~1 min |
| `training_rules_trainer.txt` | `turtwig` | Adaptive IVs on a trainer's party (the log's `Training rules: trainer class`): Roark 20; edit to 851, 264, 267 or 1 for the rival, Lucian, Cynthia, a route trainer | ~10 s |
| `training_rules_save.txt` | `turtwig` | No EVs and Fixed IVs in the save's record, refused while Nuzlocke mode Normal is on, allowed with Simple | ~10 s |
| `training_rules_settings.txt` | `turtwig` | the options through the native recorder (`SIM_NATIVE_SETTINGS=1`, events `choice @Fixed IVs 4\|pair @Change them 1\|toggle @No EVs 1\|pair @Change them 1\|toggle @Less Grinding 1\|close`) | ~20 s |
| `gen5_loss.txt` | `turtwig` | a wild battle in BW2's engine that Turtwig loses (a level 100 Charizard): the blackout, back home (Gen 5 builds) | ~1 min |
| `new_game_girl.txt` | nothing | `new_game.txt` with a girl: keep it as `before-starter-girl`, then `turtwig.txt --from before-starter-girl --keep turtwig-girl` | ~20 s |
| `gen5_galactic_arena.txt` | `turtwig` | with *Gen 5 battles* on, a Galactic Grunt (trainer 296) in BW2's engine in the Team Galactic arena: the Champion room with purple and blue streaks and sparkle stars (the check is the shot) (Gen 5 builds) | ~1 min |
| `gen5_player_back.txt` | `turtwig` or `turtwig-girl` | a wild and a trainer battle in BW2's engine: the player's back sprite is the fork's own art of Lucas or Dawn through the throw (the check is the shots) (Gen 5 builds) | ~1 min |
| `gen5_widescreen.txt` | `turtwig` | with widescreen on (`TEST_CONFIG`, below): the overworld, then a wild and a trainer battle in BW2's engine fill the 16:9 window, the sprites and text in the 4:3 middle (the check is the shots) (Gen 5 builds) | ~2 min |
| `gen5_widescreen_catch.txt` | `turtwig` | with widescreen on: the ball lying on the ground after a catch in BW2's engine is whole (the check is the shots `ball-landed`, `ball-lying`) | ~1 min |
| `widescreen_weather.txt` | `turtwig` | with widescreen on: rain, a blizzard (and its start menu), a sandstorm, fog, ash and Snowpoint City, each across the whole 16:9 window (the check is the shots) | ~30 s |
| `widescreen_screens.txt` | `turtwig` | with widescreen on: Surf's cut-in band and the wall Town Map across the whole 16:9 window (the check is the shots) | ~30 s |
| `widescreen_bag.txt`, `widescreen_journal.txt`, `widescreen_flymap.txt`, `widescreen_party.txt` | `turtwig` | with widescreen on: that screen opened by the test command `app` fills the 16:9 window, its contents in the 4:3 middle (the check is the shot) | ~20 s each |
| `widescreen_journal_load.txt` | a save with journal entries | the Journal page that opens on loading it, with its paper and text (the check is the shots; the fixture is your own save) | ~30 s |
| `widescreen_gen4_battle.txt` | `turtwig` | with widescreen on, Gen 5 battles off: a wild and a trainer battle in Platinum's engine, the backdrop across the 16:9 window and the HP boxes' end caps (the check is the shots) | ~1 min |
| `widescreen_e4.txt` | `turtwig` | with widescreen on: the Elite Four's "VS" encounter effect (Aaron's), frame by frame with `stillshot`: the band across the 16:9 window, the portraits in the middle (the check is the shots; `leader 12` for Cynthia) | ~2 min |
| `enhanced_grade.txt` | `turtwig` | Enhanced graphics' time-of-day light on Route 201: run with `POKEPLATINUM_ENHANCED_HOUR=H` (a fixed hour) and `TEST_CONFIG='EnhancedGrading=true'`, once per hour and once without (the check is the shots) | ~20 s |
| `enhanced_water.txt` | `turtwig` | Enhanced graphics' water reflections in Canalave City's canal under the bridge, with `TEST_CONFIG='EnhancedWater=true'`; add `EnhancedShadows=true`, `POKEPLATINUM_ENHANCED_HOUR=H` for the sun's shadows (the check is the shot; `SIM_WATER_DEBUG=1` shows the mask) | ~20 s |
| `enhanced_posts.txt` | `turtwig` | the posts by Canalave's canal with `EnhancedShadows=true` at `POKEPLATINUM_ENHANCED_HOUR=16`: their shadows are thin streaks (the check is the shot; camera tilt: run `enhanced_grade.txt` with `TEST_CONFIG_PRJ='CameraTilt=1'`) | ~20 s |
| `enhanced_atmosphere.txt` | `turtwig` | Canalave City with every enhanced-graphics setting on (`EnhancedAtmosphere=true EnhancedBloom=true` ...) at `POKEPLATINUM_ENHANCED_HOUR`; for a 4x shot run with `SCREEN=1280x1600` and `TEST_CONFIG` `InternalResolutionScale=4 WindowWidth=1024 WindowHeight=1536` (the check is the shot; `SIM_ATMOSPHERE_DEBUG=1` shows the shaft values) | ~30 s |
| `enhanced_walk_shadows.txt`, `enhanced_walk_shadows_ns.txt` | `turtwig` | the sun shadows while the camera moves: the player walks east (and south) across Canalave City's plaza with a `stillshot` every 4 frames; with `SIM_SUNSHADOW_DEBUG=1` the shots are the mask, and `SIM_SUNSHADOW_LOG=1` logs the map's axes, span and grid phase each frame (they must not change while walking) (the check is the shots and the log) | ~30 s |
| `widescreen_leader.txt` | `turtwig` | with widescreen on: Roark's "VS" encounter effect across the 16:9 window (the check is the shots) | ~20 s |
| `fast_forward_enhanced.txt` | `turtwig` | fast-forward leaves the enhanced graphics out and brings them back (`libntr_fast_forward.patch`): shots before, at the switch, during (a map reached during it), at and after the switch back, and the same map reached without it to compare; run with every `Enhanced*=true`, `-Hour 13` and `-Hour 21` (the check is the shots and the log's "Enhanced graphics: ..." lines) | ~20 s |
| `camera_tilt.txt`, `camera_tilt_settings.txt` | `turtwig` | Camera tilt: the town with `-ConfigPrj 'CameraTilt=0'` and `'CameraTilt=2'` (the second lower); the option on Settings > Display through the native recorder (`SIM_NATIVE_SETTINGS=1`, events `choice @Camera tilt 2\|close`: `CameraTilt=2` saved) | ~20 s |
| `fast_forward_frameskip.txt` | `turtwig` | fast-forward's frame skipping outside test mode: with `LIBNTR_TEST_MODE=0 LIBNTR_PERF_LOG=1 LIBNTR_FF_SHOW_COST_MS=20` (each frame shown 20 ms slower, as on a slow device) the perf lines show about 20 shown a second and 240 vblanks (4x); without the cost about 60 shown (the check is the log) | ~10 s |
| `widescreen_opening.txt` | nothing | with widescreen on: the copyright, the opening movie and the title screen, a `stillshot` every 150 frames (the check is the shots; [widescreen.md](../docs/thor/dev/widescreen.md)) | ~1 min |
| `widescreen_title.txt` | `turtwig` | with widescreen on: the title screen, the main menu (CONTINUE) and the overworld it loads (the check is the shots) | ~1 min |
| `widescreen_new_game.txt` | nothing | with widescreen on: `new_game.txt`'s steps through Prof. Rowan's introduction to the bedroom, with shots (the check is the shots) | ~30 s |
| `widescreen_menus.txt` | `turtwig` | with widescreen on: the start menu (at the wide screen's right edge), the Pokédex, party, Summary, Bag, Trainer Card, the save window (at the left edge) and the options (the check is the shots) | ~1 min |
| `widescreen_windows.txt` | `turtwig` | with widescreen on: the save window and its Yes/No, and the Pokémon Center PC's menu, at the wide screen's edges (the check is the shots) | ~1 min |
| `widescreen_evolution.txt` | `turtwig` | with widescreen on, Gen 5 battles off: a Wurmple beats a Chansey and evolves after Platinum's own battle; the evolution scene fills the wide screen (the check is the shots) | ~2 min |
| `nuzlocke_on.txt` | `turtwig` | Nuzlocke mode turned on: Hard refuses crit guard, Normal takes it, saved; keep it as `nuz-normal` (the check is the `nuzlocke:` lines) | ~20 s |
| `nuzlocke_drop.txt` | `nuz-normal` | Nuzlocke mode as loaded, then turned off without saving: off and dropped, and Simple refused; keep it as `nuz-dropped` | ~20 s |
| `nuzlocke_state.txt` | any | logs the save's Nuzlocke mode; from `nuz-dropped`, "Off, dropped" although the game is the Normal one | ~20 s |
| `nuzlocke_rules.txt` | `nuz-normal` | the rules in Platinum's engine: IVs of 15 for Pokémon given with the mode on, a fainted Pokémon dead, no EXP at the level cap, a Pokémon Center leaving the dead at 0 HP (the check is the `party` lines) | ~2 min |
| `nuzlocke_whiteout.txt` | `nuz-normal` | Turtwig faints to a level 100 Charizard and the player whites out: the save is "Off, dropped" and refuses Normal | ~1 min |
| `nuzlocke_catch.txt` | `nuz-normal` | the catch rule in Platinum's engine: a run-from Starly leaves the area to Starlys, a Bidoof refused ("You've already used your catch for this area!"), a Starly caught and named (a blank name refused), then refused; a static Bidoof caught with Normal, refused with Hard (the check is the `nuzlocke:` lines and the shots) | ~4 min |
| `nuzlocke_gen5.txt` | `nuz-normal` | Nuzlocke mode in BW2's engine: the area marked, a Master Ball knocked back with the message (the shots), no EXP at the level cap, the cap and crit guard in the log (Gen 5 builds) | ~3 min |
| `nuzlocke_marks_dex.txt` | `caught` | gives the Pokédex (`dex`) and turns Hard on, saved: keep it as `nuz-dex` | ~20 s |
| `nuzlocke_marks.txt` | `nuz-normal`, `nuz-dex`, or `turtwig` / `nuz-dropped` for none | the alpha mark: the main menu's CONTINUE with a red frame and a NUZLOCKE line, the save screen's window with the line, then a save (the check is the shots) | ~30 s |
| `nuzlocke_starter_name.txt` | `nuz-normal` | Sandgem Lab's nickname offer for the starter: No asks again, Yes names it ("nickname 1" in the `party` line) | ~1 min |
| `nuzlocke_shiny.txt` | `nuz-normal` | a run-from Starly leaves the area to Starlys; a shiny Bidoof (`wild ... shiny`) is caught all the same and the area still reads "missed 396" | ~1 min |
| `nuzlocke_items.txt` | `nuz-normal` | Rare Candy refused at the cap, a dead Pokémon refusing Potion and Revive (`use`), Hard's cap of 12, Roark's Potions taken, and the battle bag's HP/PP pocket empty in both engines (the log and the shots; Gen 5 builds) | ~2 min |
| `nuzlocke_crit.txt` | `nuz-normal` | 24 Razor Leafs at a level 100 Metapod with the crit guard: the log's "a critical hit guarded" lines (chance: none in 24 turns is about 4%) | ~2 min |
| `nuzlocke_crit_gen5.txt` | `nuz-normal` | the same in BW2's engine: the log's "Gen 5: a critical hit guarded" lines (Gen 5 builds) | ~2 min |
| `nuzlocke_gear_hard.txt` | `nuz-normal` | the Gear's catch status (`Nuzlocke_AreaStatus`): available, then limited to Starly after a run-from, then failed with Hard (the `[test] gear catch status` lines) | ~1 min |
| `nuzlocke_gear_view.txt` | `nuz-normal` | Jubilife City with a run-from Starly (Normal): the run ends by waiting, so the Gear's Area and Map tabs can be looked at in the lower window (see the script's header for the container commands) | ~1 min + waiting |
| `nuzlocke_gray.txt` | `nuz-normal` | a dead Bidoof in gray, the others in color: the POKéMON list in Platinum's and BW2's battles, the party menu, Bidoof's summary (its picture, the moves page's icon), the PC (party panel, picture, box) (the shots; Gen 5 builds) | ~3 min |
| `nuzlocke_toast.txt` | `nuz-normal` | the catch status toast beside the area name, each status in turn and none with Simple (the shots, the log's `Nuzlocke toast:` lines; `TEST_CONFIG_PRJ='[Cheats] AlwaysCatch=true'`) | ~1 min |
| `nuzlocke_set.txt`, `nuzlocke_set_gen5.txt` | `nuz-normal` | forced SET: Roark's second Pokemon comes out with no offer to switch although the option is Shift (the shots) | ~1 min each |
| `master_ball.txt` | `nuz-normal` | a Master Ball in the game's own engine catches (it used to read before the ball table: a divide by zero) | ~1 min |
| `nuzlocke_set_options.txt` | `nuz-normal` | the Options screen's Battle Style row gray on SET, and the save's SHIFT back once the mode is dropped (the shots) | ~30 s |
| `toast_menu.txt` | `nuz-normal` | the area name and catch status toasts, sliding and held while X's menu is open; run with widescreen on and off (the check is the shots) | ~30 s |
| `gen5_weather.txt` | `turtwig` | the weather in BW2's engine: Rain Dance's ability bar ("Rain: 4 turns remaining", blue, from the player's side) at each turn's end, and the rain staying on the arena through the command selection and after Tackle; run away frees it (the check is the shots; `learn` 241, 258, 201 for sun, hail, sand; Gen 5 builds) | ~2 min |
| `gen5_weather_doubles.txt` | `turtwig` | the same in a double battle (Cheryl's, as written; the other two battles in the script's comment): the bar and the rain with Empoleon beside Turtwig (the check is the shots; Gen 5 builds) | ~3 min |
| `gen5_keep_moves.txt` | `turtwig` | Turtwig's Tackle in BW2's engine, then its moves after the battle: still Tackle and Withdraw, Tackle a PP down (the `party` lines; Gen 5 builds) | ~1 min |
| `following_ball.txt` | `turtwig` of Following Renegade Platinum | the follower's ball effects run (with `DATA=~/thor-dev/desktop-following`; [notes](../docs/thor/dev/following-renegade.md)) | ~30 s |
| `fairy_move.txt` | `rn-turtwig` (Renegade Platinum) | a Fairy move (Moonblast) is named and animated in a Gen 5 battle; screenshots every 20 frames (with `DATA=~/thor-dev/desktop-renegade`) | ~40 s |

Renegade Platinum's Gen 5 battles: run `gen5_battle.txt` with `DATA=~/thor-dev/desktop-renegade` (or `desktop-following`) from fixtures made there ([notes](../docs/thor/dev/gen5-battles.md#renegade-platinum-2026-11-11-milestone-8-first-part)).

`first_battle.txt` is the check for the Gen 5 battles: with them on, the same battle runs in Black 2 and White 2's
engine, and the test passes once that asks for a command (BW2's battle raises the same `command` event as Platinum's).
`gen5_battle.txt` plays a whole battle in BW2's engine; BW2 reads the keys and touches the game read, the script's
among them.

## Running

`desktop.sh test SCRIPT [--from FIXTURE] [--keep FIXTURE]`:

- A run's data folder is `~/thor-dev/test-run`: the extracted ROM linked from `~/thor-dev/desktop` (not its Gen 5
  files: `gen5_rom.txt` imports its own), no saves, and
  the default settings, with the 3D at the DS's own size (the default, ten times larger, is far too slow in software).
- `TEST_ID=name` gives the run a container and a data folder (`test-run-name`) of its own, so that runs from
  two worktrees can go side by side; without it they stop each other.
- `TEST_CONFIG='Key=value ...'` adds libntr settings to the run's `sim_config.ini`. Widescreen:
  `TEST_CONFIG='SecondaryScreen=true Widescreen=true WindowWidth=768 WindowHeight=432'` (the bottom screen in its own
  window, the top one 16:9; the shots are of the top window).
- `--from FIXTURE` starts it from `~/thor-dev/fixtures/FIXTURE/save.bin`; `--keep FIXTURE` keeps the save it ends
  with there, when it passes. Fixtures are saves: never commit them.
- It prints the script's progress (`[test] ...`): each time the player is free, the map and tile
  (`free on map 342 at (114, 854)`), and the screenshots. They and the whole log are in
  `~/thor-dev/test-shots/SCRIPT/`; a failure takes `failure.png`.
- It exits 0 when the script passes and 1 when it fails: a wait that times out, a walk that is blocked, or a run
  longer than `TEST_LIMIT` seconds (600).
- When the game crashes, quits by itself, or is still running at the limit, the run prints where, as functions and
  lines (`crash.txt`): the backtrace of a crash or of the exit, or three samples a second apart of where the game
  thread is (`src/port/test_crash.cpp`; gdb can't run under Rosetta).

## Writing scripts

One command a line; `#` starts a comment. The game reads the script (`src/port/test_script.c`) from
`POKEPLATINUM_TEST_SCRIPT` and plays it frame by frame, so a script does the same every time.

| Command | Does |
|---|---|
| `press KEYS [frames]` | holds the keys (2 frames), then lets go for 2. Keys: `A B X Y L R START SELECT UP DOWN LEFT RIGHT`, joined with `+` |
| `hold KEYS frames` | holds them |
| `wait frames` | waits |
| `touch X Y [frames]` | touches the touch screen at (X, Y), in its 256×192 pixels (3 frames) |
| `walk DIR [tiles]` | walks the tiles once the player is free; ends early when the map changes (doors, stairs). A through any scene it starts on the way |
| `until EVENT [timeout N]` | waits for an event |
| `mash KEYS [touch X Y] until EVENT [timeout N]` | presses (and touches) 2 frames out of 8 until the event |
| `mash KEYS [touch X Y] for N` | the same for N frames |
| `pace DIR DIR until EVENT [timeout N]` | walks one way and back, about two tiles each, while the player is free: tall grass until `battle` |
| `save` | saves the game, as the menu does, once the player is free |
| `gen5-import` | imports the Black 2 or White 2 ROM in `POKEPLATINUM_GEN5_ROM` (the harness passes `GEN5_ROM`, or `~/thor-dev/PKMNB2.nds`) and waits; fails if it is refused or the self-check fails |
| `gen5-battles on\|off` | *Settings > Gameplay > Gen 5 battles* |
| `nuzlocke simple\|normal\|hard\|off`, `nuzlocke crit on\|off`, `nuzlocke state` | once the player is free, as *Settings > Gameplay > Nuzlocke mode* does (its warning taken as accepted), or logs the save's mode (with "has had balls", the current area's catch state and the level cap) |
| `battle-style set\|shift` | the save's Battle Style option (Set: no free switch when the opponent sends in another Pokémon) |
| `wild SPECIES LEVEL [shiny]` | once the player is free, a wild SPECIES at LEVEL met as in tall grass (the field's own wild encounter, which the setting sends to the Gen 5 engine); `shiny` makes it shiny |
| `static SPECIES LEVEL` | the same as a legendary's script starts it (a scripted encounter: static for Nuzlocke mode) |
| `item ITEM COUNT` | puts items into the bag (the item's number: 1 is the Master Ball, 4 the Poké Ball) |
| `give SPECIES LEVEL` | a new Pokémon into the party |
| `jump MAP X Z` | once the player is free, to map header MAP at (X, Z), as *Settings*' map jump does (420: Sandgem Town's Pokémon Center) |
| `fly MAP X Z [SLOT]` | once the player is free, Fly as the town map's choice starts it: the HM cut-in with party member SLOT (default the first), then the landing, at map header MAP's fly destination at tile (X, Z) (165 379 234: Snowpoint City) |
| `script ID` | once the player is free, runs the field script ID (2018: a Pokémon Center's PC, as facing it does) |
| `app NAME` | once the player is free, opens `bag`, `journal`, `townmap`, `flymap` or `party` over the overworld; nothing returns to the field from it, so the script ends in it |
| `leader N` | once the player is free, plays Gym Leader encounter effect N (0: Roark, 1: Gardenia... 7: Volkner, 8: Aaron... 11: Lucian, 12: Cynthia) over the overworld |
| `trainer ID` | once the player is free, a battle against Platinum's trainer ID, as its encounter starts it |
| `egg SPECIES` | an egg of SPECIES into the party (as the script command that gives one makes it) |
| `trainers A B [PARTNER]` | once the player is free, a double battle against trainers A and B (as when both see the player), beside the partner trainer PARTNER if given (Cheryl 608, Riley 609, Marley 610, Buck 611, Mira 612) |
| `lead SLOT` | the party member in SLOT (0 to 5) to the front |
| `faint SLOT` | the party member in SLOT to 0 HP, as a battle writes it |
| `dex` | gives the Pokédex, as Prof. Rowan does |
| `objpal` | logs which OBJ palette slots hold colors on each screen (`x`) and which are empty (`.`): to find free ones |
| `use ITEM SLOT` | an item (a medicine, Rare Candy) on the party member in SLOT, as the party menu checks and applies it; logs the result |
| `spread SLOT BITS` | the party member in SLOT has IVs of 30, or 31 where BITS has the stat's bit (HP, Attack, Defense, Speed, Sp. Atk, Sp. Def): Hidden Power's type (37 Fire, 47 Electric) |
| `learn MOVE` | the lead's first move becomes MOVE (its number: 127 Waterfall, 352 Water Pulse, 53 Flamethrower), with full PP |
| `party` | logs the party (with IVs, EXP, the Nuzlocke dead flag and the moves with their PP), the Pokémon in the PC, the Master and Poké Balls in the bag and, for the party, the Pokédex |
| `shot NAME` | a screenshot, `NAME.png` (the game runs on while it is taken: about 45 frames) |
| `stillshot NAME` | the same with the game stopped on the frame just drawn, for the frames of a short effect one after another (`wait` between the shots) |
| `log TEXT` | prints the text |
| `fastforward on\|off` | fast-forward switched on or off, as its button does (`SIM_SetFastForward`); the enhanced graphics are left out while it runs |
| `exit [code]` | ends the run: 0 passes |

Events:

| Event | When |
|---|---|
| `free` | the player is free on the overworld (no scene, menu, warp or battle) for 20 frames |
| `map N` | free on map N (the `MAP_HEADER_*` numbers in `build_linux/generated/map_headers.h`) |
| `menu` | a menu or list opened: choices, yes/no |
| `naming` | a naming screen opened |
| `battle` | a battle started |
| `command` | a battle asks the player what to do |

An event counts once, from where the last `until` or `mash ... until` ended. `mash A until free` presses A only while
the player isn't free (A on a free frame would talk to whoever is in front). Timeouts are 3000 frames by default,
and as long again in real time: scenes that wait for music or a sound wait in real time, while test mode runs
frames as fast as it can.

Tips from writing the two scripts:

- `free on map ... at (x, z)` lines and the event files (`res/field/events/events_MAP.json`: warps, triggers,
  people) give the tiles. Stairs take a push towards their side once on them.
- Signs show while the player faces them and keep the player from being free: walk past them, not into them.
- Mashing A types on naming screens and picks the first choice in menus: wait for `naming` or `menu`, then act.
