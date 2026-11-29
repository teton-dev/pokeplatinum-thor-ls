# Nuzlocke mode (draft plan, 2026-11-13)

An enforced Nuzlocke mode, per save, in Platinum first and then HeartGold/SoulSilver. Fork-only for now (it touches
the Gen 5 bridge, which is). **Milestone 1 done** (2026-11-13): the state and the switch; no rule is enforced yet.

## The rules (as the owner set them)

**Per save.** A save turns the mode on behind a warning pop-up that spells out the rules, can move between the three
levels (Simple, Normal, Hard) and can turn it off. **Once off, it can never be turned on again on that save**: the
save remembers that it was a Nuzlocke and was dropped. A save with the mode on shows the alpha mark: on the in-game
save screen, and pixelated under the slot's info on the main menu's Continue box, whose border turns red.

**Every level.**
- **IVs are 15** for every Pokémon made while the mode is on: wild, starter, gifts, legendaries, enemy trainers'.
- **Crit guard** (a checkbox, optional, not with Hard): no critical hits, except from moves that always land one
  (Storm Throw and Frost Breath in BW2's engine; Platinum has none).
- **Level cap**: the next gym leader's strongest Pokémon. Pokémon gain no EXP past it until the next badge.
- **Fainted is dead**: a Pokémon that faints gets a flag that keeps its HP at 0 for good. No Revives, potions,
  healing moves, Pokémon Centers or NPC heals bring it back; it can never battle again.
- **No items in battle** (Poké Balls excepted, or nothing could be caught), and enemy trainers lose their items.
- **Nicknames are required**: a caught Pokémon goes straight to the naming screen, which won't take a blank name
  ("You must name your new Pokémon!").
- **Whiting out ends the run**: losing a battle for good turns the mode off on that save, for good.

**Normal** adds the catch rule, from the first time the player has Poké Balls: an area's first wild encounter decides
its species. If that Pokémon fled, was run from or fainted, only that species may be caught there, when it turns up
again. Once something is caught in an area, no ball can be thrown there again: in both engines the ball is knocked
back as a trainer does it, with "You've already used your catch for this area!". **Shinies can always be caught.**

**Hard** is Normal with the cap at the next gym leader's *weakest* Pokémon, and no crit guard. Since 2026-11-21 its catch
rule is also stricter: if the area's first Pokémon gets away, the area is **failed** and nothing can be caught there (Normal
still allows that species again).

## What is already there

- **The Nuzlocke helper** (`subprojects/port-common/src/nuzlocke.c`, *Settings > Gameplay > Nuzlocke*): upstream's,
  a global setting that keeps books and enforces nothing. Each area's (location name's) first encounter and whether
  it was caught, deaths by personality, dupes and shiny clauses, fainted Pokémon optionally sent to the PC; shown on
  the Gear. Its books live beside the slot (`save_slotN.nuzlocke`), go along with save sync, and hook the game in
  `src/encounter.c` (`Nuzlocke_OnBattleStart`/`OnBattleEnd`, run for both engines). The area tracking is most of the
  Normal catch rule's bookkeeping.
- **The hard level cap** (*Settings > Gameplay > Level cap*): `Gear_LevelCap()` (`src/port/gear_data.c`) is the next
  gym boss's ace level (the Champion's after 8 badges), read from the game's trainer data, applied in
  `BtlCmd_GetExp` (`BattleScript_PortCapExp`, `src/battle/battle_script.c`). Only in Platinum's engine: BW2's
  battles don't apply it yet. The boss table already has every Pokémon, so the weakest is a small addition.
- **Save slots** (`port-common` `save_slots.c`): four, switched on the main menu (`< SLOT n/4 >` in
  `src/main_menu/main_menu.c`), each with a summary (`SaveSlotInfo`) the menu and Settings show.
- **The Gen 5 bridge** (`src/port/gen5_battle.c`) already runs Platinum's naming screen after a BW2 catch, so the
  nickname rule is one change for both engines. BW2's engine is changed only through `gen5/patches/` and the
  `Gen5Battle` struct.
- **HGSS** (`~/pokeheartgold-thor-ls`) has no `port-common`, no helper and no level cap. "Mostly ports over" means the
  rules' state and logic go in game-neutral code, and each game supplies its hooks.

## How it fits

**Where the state lives.** In the save itself, not in a file beside it: it then goes with exports, imports and save
sync, and deleting a file can't undo "removed". A small port block (mode, crit guard, the "was a Nuzlocke" flag,
"has had Poké Balls", the area books) in space the DS game doesn't use, so the save still works on a DS or an
emulator (there it just plays as a normal game). Where exactly is to be found (the 512 KB image's unused tail, or
spare bytes of a save block); the existing helper's books move in too, or the mode keeps its own.

**The dead flag** goes on the Pokémon, so it survives the PC, the Day Care and trades between slots: a spare field of
the Pokémon data (`BoxPokemon` has `unused2` at 0x1A, in a block both games keep; to check against HGSS's struct).
Every healing path then checks it: `Party_HealAllMembers` (Centers, NPCs, the Pokémon League), item use (Revive, Max
Revive, Revival Herb, Sacred Ash, potions), PC withdrawal and Day Care return (which recalculate HP), level-up stat
recalculation, and the Gen 5 bridge's results.

**One hook per rule, both engines.**

| Rule | Platinum's engine | BW2's engine (bridge / `gen5/patches`) |
| --- | --- | --- |
| IVs 15 | where `Pokemon_InitWith` sets IVs (covers all) | arrives already set from Platinum's parties; check BW2-built trainer parties (`gen5/src/trainers.c`) |
| Level cap (high/low) | `BattleScript_PortCapExp` | new: a cap in `Gen5Battle`, applied in BW2's EXP step (patch) |
| Crit guard | the crit roll in `battle_lib.c` | the crit roll in `btl_calc.c`/`btl_server_flow.c` (patch), always-crit moves spared |
| No items in battle | the battle bag: only the Poké Ball pocket | the bag the bridge hands over: balls only |
| Trainers' items | cleared when the trainer is loaded | the same data, cleared before conversion |
| Catch lock | the ball-use command: the trainer "blocked the ball" path, new message | BW2's trainer-blocks-ball path, behind a flag (patch) |
| Nickname | the in-battle "nickname?" prompt is skipped to the naming screen | the bridge's naming screen |
| Whiteout | Platinum's blackout task | the bridge's lost result reaches the same task |
| Dead flag | set on fainting (end of battle, from the party) | the same, from the results |

**The marks.** The alpha mark is a 16x16 pixel version of the owner's alpha icon (the PNG in `~/thor-dev/art`, a
drawing by jormxdos, which isn't committed itself). The save screen's info window (start menu > Save) gets the icon;
the main menu's Continue box draws it under the slot's info and swaps its frame palette to red. The menu reads the
mode from the records in the loaded slot's save image (milestone 5), so `SaveSlotInfo` (port-common's) is unchanged.

## Milestones (proposed)

1. ~~**The state and the switch**~~ (done, below): the save block, the dead flag, turning the mode on, changing the level, turning it
   off (and never on again), the warning pop-up, the crit guard checkbox (refused with Hard).
2. ~~**The rules in Platinum's engine**~~ (done, below; checked in milestone 6): IVs, caps, the dead flag everywhere HP is restored, no items, trainers' items,
   forced nicknames, whiteout ends it.
3. ~~**The catch rule**~~ (Normal and Hard) in Platinum's engine (done, below), with the message and the ball knocked back.
4. ~~**The same in BW2's engine**~~ through the bridge and patches (cap, crit guard, items, catch lock) (done, below).
5. ~~**The marks**~~ on the save screen and the main menu (done, below).
6. ~~**Scripted tests**~~ (`tests/scripts`): a Nuzlocke fixture; a faint then a Center visit (still 0 HP); a whiteout
   (mode off, can't be turned on); a second encounter on a used route (ball refused); the same with a shiny; the
   level cap in both engines (done, below, with the starter's nickname).
7. **HGSS** (2026-11-18: done in Goldenrod but for the gray icons beyond the party menu, see hgss.md, "Nuzlocke mode, the rest of Eterna's features"): the shared part moved out (as `gen5/` will be), HGSS's hooks (its first Poké Balls come from Elm's aide;
   Kanto's gyms after Johto's eight, then Red).

## Milestone 1: the state and the switch (done, 2026-11-13)

- **The core** is `src/port/nuzlocke_mode.c` (`include/port/nuzlocke_mode.h`), game-neutral; what it needs from a
  game is `include/port/nuzlocke_mode_game.h`, Platinum's in `src/port/nuzlocke_platinum.c`. `NuzlockeMode_Update`
  runs once a frame in the main loop (`src/main.c`), on the game thread.
- **The record** (64 bytes, CRC-32, version 1, room left in its sector for the books later) is keyed by the save's
  trainer ID (`TrainerInfo_ID`, 32 bits), in flash sectors 60-63 of the primary half and 124-127 of the backup half,
  one record per sector: four saves' worth, the oldest reused. Platinum's own data stops at sector 43 of each half
  (the body is 0-31, the extra saves 32-43); erasing the save clears the records with the rest. The newer valid copy
  wins. A record for another trainer ID is ignored: a new game started over a Nuzlocke save starts off. On the port,
  the flash is the slot's file (`SIM_Backup_Write` writes and flushes at once), so a change is on disk before the
  game saves, and reloading an older game doesn't undo "dropped". Port save files are often shorter than 512 KB;
  the backup record makes them 0x7D040 bytes, which export pads as before. A DS or an emulator ignores the records.
- **Writes wait** while the game is saving (`gSystem.inhibitReset`), since a save spans frames.
- **The settings pause the game thread** while they are open: the GUI applies a change to what it shows at once
  (the same rules: Off drops for good, Hard clears crit guard, a dropped save stays as it is) and hands the whole
  wanted state to the game thread, which writes it when it runs again.
- **The dead flag** is bit 0 of `BoxPokemon` block B's `unused2` (`MON_DATA_UNUSED_114`, a u16), free in both games
  (HGSS uses only `unused1`'s bits, for Shiny Leaves): `NuzlockeMode_IsDead`, `NuzlockeMode_BoxIsDead`,
  `NuzlockeMode_SetDead`. Nothing sets it yet (milestone 2).
- **Settings > Gameplay > Nuzlocke mode**: with no game running, a note; off, a choice of level that opens the
  warning (every rule of that level, Simple's first) with *Turn it on* and *Cancel*; on, the level, *Crit guard*
  (greyed out with Hard) and *Turn Nuzlocke mode off* (tap twice); dropped, "This save was a Nuzlocke run and left
  it: it can't be one again." Upstream's helper stayed under it as *Nuzlocke helper* until milestone 3 retired it.
- **Tests**: the test command `nuzlocke simple|normal|hard|off`, `nuzlocke crit on|off`, `nuzlocke state`.
  `nuzlocke_on.txt` (from `turtwig`, keeps `nuz-normal`), `nuzlocke_drop.txt` (keeps `nuz-dropped`: turned off
  without saving), `nuzlocke_state.txt` (from `nuz-dropped`: still "Off, dropped" with the older game loaded) pass;
  a record edited to another trainer ID reads as Off. The settings page was checked on the desktop over VNC.
- **Not done**: save sync uploads a slot when it is saved, so a run turned off without saving reaches other devices
  only with the next save. The main menu doesn't know a slot's mode yet (milestone 5 reads the record there).

## Milestone 2: the rules in Platinum's engine (mostly done, 2026-11-13)

Each hook is behind `SDK_PORT` and does nothing with the mode off. The per-game rule functions are in
`src/port/nuzlocke_platinum.c` (declared in `nuzlocke_mode.h`).
- **IVs 15**: `sub_02073E18` (under `Pokemon_InitWith`, so wild, gift, starter, trainers' and egg Pokémon) sets all six
  after drawing the random ones, so the RNG advances as before; `Pokemon_InitAndCalcStats` does the same for roamers
  made before the mode was on. NPC trades keep their fixed IVs, and Day Care eggs inherit their parents' IVs.
- **Level cap**: `NuzlockeMode_LevelCap()` is `Gear_LevelCap()` (the next boss's ace), or `Gear_LevelCapLow()` (new in
  `gear_data.c`: the weakest of the boss's party) with Hard. `BattleScript_PortCapExp` takes the lower of it and the
  *Level cap* setting's. Rare Candies are refused at the cap (below).
- **The dead flag**: `Pokemon_SetValue(MON_DATA_HP)` is where it all goes through. HP set to 0 on a real Pokémon
  (stats, not an egg) sets the flag: the battle's party updates (`BtlIOCmd_UpdatePartyMon`) and the Gen 5 bridge's
  results both write HP that way. A dead Pokémon's HP stays 0 whatever is written (`Party_HealAllMembers` for Centers,
  NPCs and the League; PC withdrawal and the Day Care, whose stat recalculation sets full HP), and
  `Pokemon_IncreaseValue(MON_DATA_HP)` does nothing to it. Items: `Pokemon_CheckItemEffects` and
  `Pokemon_ApplyItemEffects` refuse every item on a dead Pokémon ("It won't have any effect"). Platinum has no move
  that revives. Turning the mode on doesn't make already-fainted Pokémon dead.
- **No items in battle**: the battle bag (`BattleBag_Init`) keeps only the Poké Balls pocket, and its "last used
  item" shortcut only a ball.
- **Trainers' items**: `Trainer_Encounter` clears the trainers' bag items in the `FieldBattleDTO`, which the Gen 5
  bridge converts too; their Pokémon keep held items.
- **Crit guard**: `BattleSystem_CalcCriticalMulti` returns no critical hit (after its roll, so the RNG is unchanged),
  for both sides.
- **Nicknames**: after a catch in Platinum's engine, no "Give a nickname?" question: straight to the naming screen.
  The naming screen (`NAMING_SCREEN_TYPE_POKEMON`, with the mode on) refuses a blank or all-spaces name with a buzz and
  "You must name your new Pokémon!" in its prompt box; the Gen 5 bridge's naming screen after a BW2 catch is the same
  screen. Gifts that offer a name in their field scripts (the starter in Sandgem Lab, revived fossils, Eevee, Porygon)
  ask again on No: milestone 6.
- **Whiteout**: `FieldTask_BlackOutFromBattle` calls `NuzlockeMode_Drop()` first, so the party is then healed as in a
  normal game (dead flags stay on the Pokémon but no longer count).
- **Tests** (pass on the desktop): the test command `party` also logs IVs, EXP and the dead flag; `faint SLOT` sets a
  party member's HP to 0 as a battle does. `nuzlocke_rules.txt` (from `nuz-normal`): Pokémon given with the mode on
  have IVs of 15; Turtwig at 0 HP is dead; a level 14 Bidoof (at Roark's cap) beats a wild one and gains no EXP; a
  Pokémon Center's nurse heals Bidoof and leaves Turtwig at 0 HP. `nuzlocke_whiteout.txt`: Turtwig faints to a wild
  Charizard in Platinum's engine (dead), the player whites out, the save is "Off, dropped" and refuses Normal. A
  switch after a faint was too timing-dependent to script (battle messages wait in real time).
- **Checked in milestone 6**: the battle bag showing only balls, trainers' items, the crit guard, Rare Candy at the
  cap, the Hard (low) cap. (The forced naming screen and its refusal were seen in milestone 3's `nuzlocke_catch.txt`.)

## Milestone 3: the catch rule (done in Platinum's engine, 2026-11-13)

- **The books** are in the save's record, now version 2 (1028 bytes, still one per sector): up to 160 areas, each a
  location name (the map's label, as the old helper used) with its first encounter's species and result (in battle,
  caught, missed). Version 1 records (milestone 1 saves) read as version 2 with no areas; the header is read first,
  since a port save file can end right after a version 1 record.
- **When it starts**: the record's "has had Poke Balls" is set the first time the bag's Poke Balls pocket has
  anything, with Normal or Hard on (checked twice a second and at each wild battle). Encounters before that don't
  count.
- **Encounters** (`FieldTask_RunBattle`, `src/encounter.c`, so both engines): a wild battle (not trainers, links,
  the Frontier, the Pal Park or the catching tutorial) in a new area writes the area at once (in battle), so that
  stopping the game during it doesn't give it back; the end of the battle makes it caught or missed. A shiny never
  uses an area. Static encounters are the scripts' `Encounter_NewVsSpeciesAtLevel` and its fateful variant
  (legendaries, Snorlax-like Pokemon), marked with `NuzlockeMode_MarkStatic`: exempt with Normal, counted with Hard.
  Honey trees and roamers are wild encounters. Only the first wild Pokemon counts (a double wild battle beside a
  partner is judged by the first).
- **The throw** (`BattleScript_CatchMonTask`): a ball at a Pokemon the area doesn't allow (caught already, or not
  the species that was missed) takes the trainer path: the knock-back sound and animation, then "You've already used
  your catch for this area!" (`BattleMessage_PortPrintAscii`, new in `battle_system.c`) instead of "The trainer
  blocked the Ball!" and "Don't be a thief!". The ball is used up, as against a trainer. Shinies and exempt statics
  can always be caught.
- **The old helper is retired**: its settings are gone and `PortGame_Config_GetNuzlocke` reports it off, so its
  hooks and the Gear's display of its books do nothing. The Gear doesn't show the mode's books yet: its UI is
  port-common's (upstream), which this fork doesn't change; that waits for a port-common change.
- **BW2's engine** keeps the books (the hooks are around both engines); milestone 4 refuses the ball there too.
- **Tests** (pass on the desktop): `nuzlocke_catch.txt` from `nuz-normal`, in the fixture's area (location 1): Poke
  Balls start the rule; a Starly run from leaves the area "missed 396"; a Bidoof there is refused (the shot shows the
  message, and the Master Ball doesn't catch it); a second Starly is caught, the naming screen comes up without the
  question and refuses a blank name; the area is then "caught 396" and a third Starly is refused; a static Bidoof
  (the new test command `static SPECIES LEVEL`) is caught with Normal and refused with Hard. `nuzlocke state` logs
  "has had balls" and the current area's state. `nuzlocke_rules.txt` and `gen5_catch.txt` still pass.
- **Not checked**: a double wild battle beside a partner, the Safari Zone (Great Marsh: its balls are the Safari Balls,
  the same throw). A shiny: milestone 6.

## Milestone 4: the rules in BW2's engine (done, 2026-11-13)

What the bridge (`src/port/gen5_battle.c`, `PortNuzlockeToGen5`) hands BW2's engine in `Gen5Battle` (`gen5/api/gen5.h`),
which `gen5/src/runtime.c` keeps for the patches (declared in `gen5/include/gen5/port.h`):
- **Level cap**: `levelCap`, the lower of Nuzlocke mode's cap and the *Hard level cap* setting's (which BW2's battles
  now apply too). `AddExpAndEVs` (`btl_server_flow_sub.c`'s patch) cuts each Pokémon's EXP at the cap's
  (`Gen5_PortCapExp`, from `PML_UtilGetPkmLvExp`).
- **Crit guard**: `critGuard`. `ServerEvent_CheckCritical` (`btl_server_flow.c`'s patch) throws away a rolled
  critical hit (after the roll, so BW2's random numbers go as before); moves that always land one (Storm Throw,
  Frost Breath: `PML_MoveIsAlwaysCrit`) still do.
- **Catch rule**: `wildCatchRefused` / `wild2CatchRefused`, from `NuzlockeMode_CatchAllowed` (the books were already
  kept around both engines, milestone 3). A ball at a refused wild Pokémon (matched by its personality) queues
  `SC_BALL_THROW_TRAINER`, BW2's knock-back, in a wild battle (`btl_server_flow_sub.c`'s patch); `btl_client.c`
  (newly patched: taken out of the unpatched list) shows `catchRefusedText` for it in a wild battle instead of the
  trainer's line, through `BtlvCore_PortStartMsgCatchRefused` (`btlv_core.c`'s patch).
- **Items**: with the mode on, the bridge passes only the Poké Balls pocket (the other pockets stay in the bag as
  they are). Trainers' items were already cleared in the `FieldBattleDTO` (milestone 2), which the bridge converts.
- **Already shared**: IVs (the parties are Platinum's), the dead flag (the bridge writes HP back through
  `Pokemon_SetValue`), the naming screen (the bridge's is Platinum's), whiteouts (the bridge's loss reaches
  `FieldTask_BlackOutFromBattle`).
- **Tests** (pass on the desktop): `nuzlocke_gen5.txt` from `nuz-normal` with Gen 5 battles on: a Starly run from
  marks the area; a Master Ball at a Bidoof is knocked back (the shots show "You've already used your catch / for
  this area!" in BW2's text box); a level 14 Bidoof at Roark's cap wins and keeps 2744 EXP; the log's "Gen 5: level
  cap 14, crit guard" shows what the battle got. `gen5_catch`, `gen5_trainer`, `gen5_loss` and `nuzlocke_catch` still
  pass.
- **Not checked**: the crit guard's effect (only that the battle has it), a double wild battle's second Pokémon. The
  balls-only bag on screen: milestone 6.

## Milestone 5: the marks (done, 2026-11-13)

- **The mark**: `src/port/nuzlocke_mark.c`, a 16x16 pixel version of the owner's alpha icon (traced down from the PNG,
  then tidied by hand to be symmetric), drawn into a window with the font palette: red (color 3), the eyes in the
  window's background (15). `NuzlockeMark_PrintLine` prints a line of it: the mark, "NUZLOCKE" and the level's name.
- **The save screen** (`src/overlay005/save_info_window.c`): with the mode on, the info window gets that line under
  the others and is a tile wider for it. With a Pokédex the bigger window doesn't fit under the yes/no menu's tiles
  (`BASE_TILE_YES_NO_MENU`, 0x21F), so its tiles start lower, in the start menu's (closed by then).
- **The main menu** (`src/main_menu/main_menu.c`): `NuzlockeMode_LevelOfSave` reads the loaded slot's records for its
  trainer ID (a dropped run reads as Off). CONTINUE gets the line (on the fourth line without a Pokédex; a sixth one,
  the window a line taller, with it) and red frames: palettes 5 and 6 are red copies of the unfocused (2) and focused
  (3) frame palettes (a color's strongest channel goes to red, the others to its weakest; greys stay grey), and the
  focused frame's color cycle runs in red too.
- **Tests** (pass on the desktop): `nuzlocke_marks.txt` shots the main menu and the save screen, then saves.
  From `nuz-normal` (Normal, no Pokédex) and `nuz-dex` (Hard with a Pokédex: `nuzlocke_marks_dex.txt` from
  `caught`, with the new test command `dex`) the marks are there, with red frames; from `turtwig` and `nuz-dropped`
  the screens are as before.
- **Not checked**: the red unfocused frame on screen (DOWN doesn't move the main menu's focus in test runs, nor does
  B close `full100`'s journal on loading; the menu ignores the D-pad on frames where it redraws its options). The
  Thor. The fixture `thor-rowan` crashes on its first frame, with or without this milestone's changes.

## Milestone 6: scripted tests (done, 2026-11-14)

- **Gift nicknames** (`src/scrcmd.c`): with the mode on, No to a gift's nickname offer asks again (a buzz, then the
  same yes/no). The scripts come from the player's ROM, so the offers are told apart in C by the message the yes/no
  follows (`ScrCmd_Message` keeps the last one's bank and number): the starter (Sandgem Lab), revived fossils (Mining
  Museum), Eevee (Hearthome City) and Porygon (Veilstone City). Renegade Platinum may number its texts differently.
- **Test commands**: `wild SPECIES LEVEL shiny` (the wild Pokémon made again with a shiny personality for the player),
  `use ITEM SLOT` (an item on a party member, through `Pokemon_CheckItemEffects` and `Pokemon_ApplyItemEffects` as
  the party menu uses them), `dex` (milestone 5), and `nuzlocke state` logs the level cap. The log also has
  "Nuzlocke mode: trainer N's K items taken" and "Nuzlocke mode: a critical hit guarded".
- **Tests** (pass on the desktop, from `nuz-normal`):
  - `nuzlocke_starter_name.txt`: into Sandgem Lab, the professor's offer: No asks again, Yes names the starter
    ("nickname 1"). From `turtwig` (the mode off) No is taken and the scene goes on.
  - `nuzlocke_shiny.txt`: a run-from Starly leaves the area to Starlys; a shiny Bidoof is caught there all the same
    (named, IVs 15) and the area still reads "missed 396".
  - `nuzlocke_items.txt`: Rare Candy does nothing at the cap (14) and raises a level 13 Bidoof to it; a dead
    Pokémon takes no Potion or Revive; Hard's cap is 12 (Roark's weakest); Roark's two Potions are taken; the
    battle bag's HP/PP pocket is empty with Potions in the bag, in both engines (the shots).
  - `nuzlocke_crit.txt`: 24 Razor Leafs at a level 100 Metapod; the run had 5 critical hits rolled and guarded.
    It is chance: none in 24 turns has odds of about 4%.
  - Still passing: `nuzlocke_catch`, `nuzlocke_rules`, `nuzlocke_whiteout`, `nuzlocke_gen5`, `nuzlocke_marks`,
    `first_battle`.
- **The crit guard in BW2's engine**: its patch now asks `Gen5_PortCritGuard` only for a critical hit rolled, which
  logs "Gen 5: a critical hit guarded". `nuzlocke_crit_gen5.txt` (Gen 5 battles on): 4 guarded in 24 turns. Writing
  it turned up the Gen 5 bridge losing every move with a vanilla ROM (since 2026-11-11; `gen5-battles.md`, "Moves
  lost in Gen 5 battles"), fixed with it: before, BW2's battles were all Struggle, so the guard had no hits to see.
- **Not checked**: a double wild battle beside a partner and the Safari Zone; the Rare Candy refusal through the bag's own screens
  (the test calls the functions they use); the fossil, Eevee and Porygon offers in play (the same code as the
  starter's, matched by their messages).
- **Note**: tests share `build_linux` with any other session working in this checkout; a rebuild during a run kills
  it (exit code 135, SIGBUS), which looks like a crash in the game.

## Dead Pokémon in gray (2026-11-14)

The owner: dead Pokémon are grayed out on Platinum's screens and BW2's. A Pokémon is drawn gray while it is dead and
the save is a Nuzlocke run (`NuzlockeGray_IsDead`, `src/port/nuzlocke_gray.c`; a dropped run's flags don't count).
Pokémon icons share three palettes per screen, so each screen gets gray copies (`NuzlockeGray_Colors`: luminance, a
little darker and flatter) in slots it doesn't use:
- **Party menu** (`party_menu/sprites.c`): gray copies of its icon palettes in three slots the palette manager has free
  (`PlttTransfer_PortReserveFreeSlots`, new), made at the first dead icon.
- **PC boxes** (`pc_boxes/ov19_021DA270.c`): one free slot (5) only, so a ramp of 15 grays there, and a dead
  Pokémon's icon tiles remapped to it by brightness as they're loaded (its three loaders; a `portDead` flag in the
  icon's struct, from its padding). The big picture (`ov19_021DA92C.c`) is a `PokemonSprite`.
- **`PokemonSprite`** (`pokemon_sprite.c`): `PokemonSprite_PortSetGray` makes its palette gray as it's loaded (the
  unfaded copy too, so fades go from gray): the summary's picture (`3d_anim.c`) and the PC's.
- **Summary**'s icon (moves page, `sprites.c`): gray copies of its icon palettes from the palette manager.
- **Platinum's battles**' POKéMON list (`battle_party_sprites.c`): the icon palettes loaded a second time as a sprite
  resource and made gray in the battle's palette buffers (which it copies to the screen); the list's palette
  resources go from 6 to 7.
- **BW2's battles**' POKéMON list: `Gen5Pokemon.dead` from the bridge; `b_plist_obj.c`'s new patch makes gray copies
  of the icon palettes at sub OBJ slots 10 to 12 (free there: `objpal` shows 0 to 9 used) before the list's fade
  buffer copies the palettes, and gives a dead Pokémon's icon those (`Gen5_PortIsDead`, `Gen5_PortGrayIconPalettes`).
- **Test**: `nuzlocke_gray.txt` (from `nuz-normal`, a dead Bidoof): the shots of each screen above show it gray and
  the others in color. The new test command `objpal` logs which OBJ palette slots hold colors (to find free ones).
- **Not done**: other screens with Pokémon icons (the Daycare, trades, the Pokétch, Hall of Fame, the PC's held
  Pokémon under the hand was not looked at apart from the box), the battle's party balls (a fainted Pokémon's is
  already its own), BW2's summary pages from its list.

## The Gear's tracker shows the mode (2026-11-16)

The Gear (port-common's `gear_ui.cpp`, upstream's) drew the retired helper's books, so with Nuzlocke mode on it showed
nothing. Now it shows the mode's:
- **The record is version 3** (2568 bytes, still one per 4 KB sector): a **death log** of up to 64 Pokémon
  (personality, species, level, nickname, the area it fainted in), written when the dead flag is set
  (`NuzlockeMode_OnHPSet`, so both engines). Version 1 and 2 records read as version 3 with no deaths, and dead
  Pokémon already in the party are logged with the area unknown (the Gear shows "?"), twice a second while the mode is
  on. An older build reads a version 3 record as no record (the save shows as Off there).
- **port-common is patched** (`subprojects/packagefiles/port-common_nuzlocke_mode.patch`, in the wrap's `diff_files`):
  its Nuzlocke API (`Nuzlocke_Enabled`, `_Get`, `_Area`, `_IsDead`, `_CurrentEncounter`, and a new `_CatchRule`) asks
  weak `PortGame_NuzlockeMode*` hooks first; `src/port/nuzlocke_gear.c` answers them from the mode while it is on.
  The helper's battle hooks still go by its own (retired) setting, so they stay off. `DrawNuzlockeArea` shows the
  area line only when the catch rule applies (Normal or Hard, once the save has had Poké Balls).
- **What the Gear shows**: on the Area tab, "this area's first encounter is still to come" or what it was; in a wild
  battle, "This one counts!", the area's used encounter, or the shiny line; on the Trainer tab, the areas caught and
  missed and the graveyard (icons in gray, nickname, species, level, area). A static encounter with Normal has no line.
- **Test**: `nuzlocke_gear.txt` (from `nuz-normal`) logs what the Gear's API returns (`nuzlocke state` prints `gear`
  lines): a faint logged with its area and dead, a run-from Starly as the area's missed encounter. The other Nuzlocke
  tests pass with version 3 records. HGSS has no Gear, so its copy of the mode keeps version 2.

## The Gear's catch status on the Area and Map tabs (2026-11-21)

The Area tab says what the area's catch is, and the Map tab says it for any part of the map the player taps.
- **One function decides, game side**: `NuzlockeMode_AreaStatus(location, &species)` (`nuzlocke_mode.c`, both games), from the
  books and the level `NuzlockeMode_CatchAllowed` uses, so the display can't drift from what the ball does. It returns
  `NONE` (Off, Simple, or no Poké Balls yet: the Gear shows nothing, as decided with the owner), `AVAILABLE` (nothing met yet,
  or the first encounter is going on), `LIMITED` (Normal, it got away: only that species may be caught), `FAILED` (Hard, it
  got away) and `CAUGHT`. port-common has `Nuzlocke_AreaStatus` (the `NUZLOCKE_CATCH_*` values) asking a weak
  `PortGame_NuzlockeModeAreaStatus` that `nuzlocke_gear.c` answers.
- **Colours** (port-common's `gear_ui.cpp`, `DrawCatchStatus`): green "Catch available", yellow "Limited to *Species*", red
  "Catch failed", blue "Catch complete". The caught Pokémon's picture is in colour, a missed one's is grayed out.
- **Pictures**: the Gen 5 sprite (BW2's `a/0/0/4`, `src/port/gen5_sprite.c`: the LZ11 NCGR made one 96x96 image as pokebw2's
  `PokeGra_CellCharsToImage` does, 16 colours from the NCLR, shiny palette at +19; cropped to its pixels for drawing) when Gen 5
  battles are on and a BW2 ROM is imported (`PortGame_GearGen5Sprites`), else the game's own front sprite.
- **Map tab**: `GearMap` got `blockLabels` (each 32x32-tile block's location name ID) and `warpLabels` (where a warp leads),
  filled by `gear_map.c` (and Goldenrod's new `lib/port/gear_map_hgss.c`). A tap that isn't on an item picks the block's
  location (a warp tile: its destination's); the card under the map shows that area's status (the player's own to begin with)
  and the area's blocks are outlined in the status colour. Locations are shared by maps with the same name (Route 30's two
  maps, say), so they highlight together.
- **Goldenrod's map** is new (it was an empty stub): terrain from the land data's attributes, a flood from the player, the
  warps and the people for where one can walk, neighbouring maps dimmed. Items (balls, hidden items) aren't read yet.
- **Tests**: `nuzlocke_gear_hard.txt` (the status lines: available, limited, then failed with Hard; the Gear's other tests
  still pass), `nuzlocke_gear_view.txt` in both games (the run ends by waiting, so that the Gear's window can be looked at over
  the container's display; the header says how).
- **Not done**: tapping a place that isn't on the current map (the Gear's map is the current map and its neighbours, not a
  world map); a place's status when the area has several maps with different names inside it (a cave's floors); Goldenrod's map
  items; the Gen 5 sprite of a form (the species' is used).

## Forced SET, and the catch status toast (2026-11-27)

The owner: the mode always plays SET (grayed out on the settings page), and entering an area shows its catch status at
the top right in a toast that slides with the area name's.

**SET.** Every level. Both engines read it as SET while the mode is on (`BattleSystem_GetBattleStyle`, and
`sBattle.setStyle` for BW2's, in both games); the save's own Battle Style option is not touched, so it comes back when
the mode is dropped. The "settings page" is the game's own Options screen (the port's Settings have no battle style):
the Battle Style row is gray, shows SET and takes no key or touch (`applications/options_menu.c`, HGSS
`options_app.c`). The rules text (Simple's) says it too.

**Toast.** Normal and Hard, once the save has had Poké Balls (Simple has no catch rule, so no toast).

"Catch" is black; the word after it carries the status, in muted colours that read on white. The box and its gray
border are the same for all (the owner, 2026-11-27: no coloured borders).

| Catch rule (`Nuzlocke_AreaStatus`) | Toast | Word's colour |
|---|---|---|
| nothing met | Catch Available | green |
| missed, Normal (only that species) | Catch Available + its icon | yellow |
| caught | Catch Completed + its icon | gray |
| missed, Hard | Catch Missed + its icon in gray | red |

- The renderer is shared: port-common `src/nuzlocke_toast.c` (`port-common_nuzlocke_toast.patch`, the same file in
  both repos). Each game copies it into its pop-up's window (`overlay005/map_name_popup.c`, HGSS
  `field/draw_map_name.c`).
- The pop-up's window is 32 tiles wide and the name's art uses 17, so the toast takes the other 15 (120 px): no new
  VRAM, and it slides with the name. Beside an icon the words are on two lines; one line would not fit.
- Its tiles use BG palette 9, the signpost's graphic's: that is loaded each time a signpost opens, and the pop-up is
  removed before one does.
- The icon is `GearSprites_Icon` (form 0: the books keep the species only), reduced to the palette's 9 free colors.
- It stays in the 4:3 middle with widescreen, as the name's pop-up does.
- Test: `nuzlocke_toast.txt` in each game.
- Tests: `nuzlocke_toast.txt`, `nuzlocke_set.txt`, `nuzlocke_set_gen5.txt`, `nuzlocke_set_options.txt` in each game
  (the check is the shots). Platinum's toast test needs `TEST_CONFIG_PRJ='[Cheats] AlwaysCatch=true'`.
- Found by these tests: HGSS counted a run-from or fled Pokemon as caught (`src/encounter.c` tested the caught
  outcome's bit, which 5 and 6 share): fixed. Areas already marked that way in a save stay marked.
- Also fixed (both games): a Master Ball in the game's own engine read before the table of ball modifiers; where
  that byte was 0 (Eterna's desktop build) the catch math divided by zero (`master_ball.txt`).
- HGSS's own engine: a catch still reads as caught (`nuzlocke_catch_own.txt`).
- Not checked: Android and the devices; a double battle; HGSS in widescreen; the matching DS ROM builds (the
  Options screens' changes rely on `BattleStyleLocked()` being `FALSE` there, outside `SDK_PORT` blocks).

## Decisions

With the owner (2026-11-13):
- **The switch is in *Settings > Gameplay***, for the loaded save, at any point of a run (turning on, changing level,
  turning off). The warning pop-up shows there.
- **The mode replaces upstream's Nuzlocke helper**: it takes over the books and the Gear's display; the global
  toggle and its clauses go.
- **Static encounters** (legendaries, Snorlax-style Pokémon on the map): in **Hard** they are an area's encounter like
  any other (used up if first, refused if the area is used); in Normal they are exempt and can always be caught.
- **Trainers lose their bag items only** (Full Restores and the like); their Pokémon keep held items.

Taken as defaults, to change if the owner says otherwise:
- Poké Balls are the only items usable in battle.
- Rare Candies (and other level-raising items) don't work past the cap, like EXP.
- Gift Pokémon that offer a nickname (the starter among them) must be named too, not only caught ones. The owner
  (2026-11-14): No to the offer just asks again.

## Toasts in X's menu, and at the wide screen's edges (2026-11-28)

Owner's request, both games.

- **Widescreen:** the area name goes to the left edge, the catch status to the right edge (the sliding pop-up too).
- **X's menu:** both are held, still, while the menu is open, and again on returning to it from the Bag, party and so
  on. They go when the menu closes or another screen takes over. Indoor maps show them too (the name's area). With
  Nuzlocke mode off, only the name shows.
- **Save:** Platinum hides them (its save window takes the top left); HGSS keeps them (its save is on the bottom
  screen and the bar stays).
- **Platinum's placement:** its menu covers the top right, so the status goes beside the menu on the name's row where it
  fits (16:9), and under the name where it doesn't (4:3). In the Safari Zone and Pal Park both sit under the ball count.
- **HGSS:** the menu is a bar along the bottom, so the held toasts sit where the pop-up does.

How:

- Platinum: `MapNamePopUp_PortPin` / `PortUnpin` (`map_name_popup.c`), from `StartMenu_InitMenu` and `StartMenu_Close`.
  The held windows use the pop-up graphic's tile range (the sliding pop-up's own window shares tiles with the menu's).
  `widescreen.c` `AddAreaToasts` places them and leaves them out of the floating-window finder.
- HGSS: `FieldDrawMapName_PortPin` / `PortUnpin` (`draw_map_name.c`), from the menu bar's draw and removal
  (`start_menu.c`).
- Shared: `Widescreen_AddAreaToasts` (`port-common_toast_edges.patch`); `SIM_WideShift.dy`
  (`libntr_wide_shift_dy.patch`), which lets the status move up beside the menu.
- A frame uses at most 4 moved rectangles (`SIM_WIDE_SHIFTS_MAX`): Platinum's menu in the Safari Zone uses all 4
  (menu, ball count, name, status), and any further one would be dropped silently.

Tested on the desktop (win64), widescreen on and off, `toast_menu.txt` in each game. Also shot once with scratch
scripts: Platinum's limited and missed (icon) toasts in the menu, a Pokemon Center in each game, and the Safari layout
with the Safari flag forced by a temporary build line (not a real Safari Game); X pressed during a border crossing's
pop-up (both games); a Platinum signpost before and after the menu (the status toast borrows its palette). Both wraps'
patch stacks were applied to fresh exports of their pins and matched the built trees. Not checked: Android and the devices,
Pal Park, the Union Room and Colosseum menus, HGSS's Safari Zone and Bug Contest, window sizes other than 16:9 and 4:3.
