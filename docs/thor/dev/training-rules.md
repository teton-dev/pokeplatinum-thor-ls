# Training rules (both games)

Built 2026-11-27 at the owner's request; uncommitted; desktop-verified in both games and both battle engines. Four
options:

| Option | Where | Kept in | Values |
|---|---|---|---|
| Less Grinding | Gameplay > Helpers | settings file (`LessGrinding`) | on: twice the battle EXP |
| Level cap | Challenges > Level cap | settings file (`LevelCap` 0/1/2) | Off; Standard: the next gym leader's strongest Pokemon's level; Hard: his weakest's |
| No EVs | Gameplay > EVs and IVs (this save) | the save's port record | the player gains no EVs (battles or vitamins); enemy Pokemon have none |
| Fixed IVs | the same | the save's port record | Disabled, 0, 15, 31, Adaptive |

Adaptive IVs: gym leaders' Pokemon 20 (Kanto's too), the Elite Four's 25, the Champion's 31 (Red counts as one); the
player's, wild Pokemon (they become the player's) and the rival's capped at 15; other trainers keep their own. The
owner chose (2026-11-27): per save for No EVs and Fixed IVs, freely changed except while Nuzlocke mode Normal or Hard
is on; route trainers keep theirs; turning an option on rewrites the Pokemon the player has after a warning that their
old IVs and EVs are lost for good.

## Where it lives

- **The decisions and words**: port-common `include/port/training_rules.h` (header only), added by
  `subprojects/packagefiles/port-common_training_rules.patch` in both repos (with its host test
  `tests/training_rules_test.c`: `cc -std=c99 -Wall -Wextra -I tests/stub -I include tests/training_rules_test.c`).
- **Per-save state**: the Nuzlocke record (`nuzlocke_mode.c`, the same file in both games) holds `noEVs` and `ivMode` in
  two of what were its reserved bytes: no format or version change, older records read as off. They are apart from
  the run: a dropped save can still change them, and `TrainingRules_Request` is refused while the level is Normal or
  Hard (the core checks it, not only the page). Turning an option on rewrites the party and the 18 PC boxes on the game
  thread (`NuzlockeModeGame_ApplyTrainingRules`) and writes the record at once.
- **Each game's adapter**: Platinum `src/port/training_rules_platinum.c` (`include/port/training_rules_game.h`), HGSS
  `lib/port/training_rules_heartgold.c` (`include/port_sdk/port_training_rules_game.h`): the level cap
  (`TrainingRules_LevelCap`: the setting's and Nuzlocke mode's, the lower; the single place both engines take it
  from), EXP scaling and capping, IVs where a Pokemon is made, trainer parties by trainer class, vitamins.
- **Hooks**: where every Pokemon is made (Platinum `pokemon.c` beside Nuzlocke's IVs of 15, HGSS `CreateBoxMon`), and
  the roamers' fixed-IV creation; after a trainer's party is built (`TrainerData_BuildParty`, `CreateNPCTrainerParty`:
  the creation hook is held off while it builds so route trainers keep theirs; the Gear's boss preview builds the
  same way); each engine's EXP step (Platinum `BtlCmd_GetExp`, HGSS's GetExp task, which had no level cap before) and
  EV step (`BattleScript_CalcEffortValues`); the items (`Pokemon_CheckItemEffects`/`ApplyItemEffects`,
  `CanUseItemOnPokemon`/`UseItemOnPokemon`); each battle's start (`encounter.c`: the player's party copy fits the
  rules, for Pokemon from trades, eggs or the save editor; not in link or Frontier battles).
- **BW2's engine**: `Gen5Battle.expMultiplier` and `noEVs` (gen5/api/gen5.h); `btl_server_flow_sub.c.patch` scales the
  EXP before the cap (`Gen5_PortScaleExp`) and skips `AddEVs` (`Gen5_PortNoEVs`). Trainers' and the player's IVs come
  from the Gen 4 parties the bridge converts.
- **Save editor** (both games): IV and EV fields, "All IVs 31", "Clear the EVs" and Give's "Perfect IVs" are greyed out
  with a note while an option is on, and `SaveEd_SetIV`/`SetEV` refuse.
- **Settings**: Platinum's `HardLevelCap=true` (the old toggle) reads as Standard; `LevelCap` is written instead.

With Nuzlocke mode Simple, a chosen Fixed IVs mode wins over Nuzlocke's IVs of 15 (Disabled leaves the 15s). With
Normal or Hard, Nuzlocke's 15 wins (the owner's choice, 2026-11-27): `TrainingRules_IVMode` reports Disabled while
they are on, and the save keeps its choice for when the run ends or drops to Simple. No EVs still applies, and the
save editor stays locked while an option is chosen.

## Tests (desktop, 2026-11-27, all pass)

Platinum (`tests/scripts`): `training_rules.txt` (native engine: Adaptive + No EVs rewrite, EXP 24 then 48 with Less
Grinding, Standard cap 14 and Hard 12 hold, Off gains), `training_rules_gen5.txt` (BW2: an EV gained with the option
off, none with it on, EXP 19 then 38, cap 14), `training_rules_trainer.txt` (Roark 20, rival and a route trainer their
own, Lucian 25, Cynthia 31, EVs 0), `training_rules_save.txt` (the record in both save halves, the Normal lock and its 15s, Simple
unlocked), `training_rules_settings.txt` (the native recorder: choice, the warning, "Change them", Less Grinding);
`HardLevelCap=true` migrates to Standard. Goldenrod: `training_rules.txt` (both engines: EXP 16/32 native, 8/16 BW2,
caps 13 and 9, no EVs), the same trainer check (Falkner and Brock 20, Will 25, Lance and Red 31), HP Up refused.
Regressions passed: Platinum `nuzlocke_rules`, `nuzlocke_state`, `nuzlocke_gen5`; Goldenrod `nuzlocke_rules`,
`settings_challenges`, `gen5_nuzlocke_refused` (with `gen5-import` first in a fresh test folder).

## Not done / known

- Not checked on a device (Android draws the same recorded pages). The ImGui pages were not looked at in a shot.
- The Gear's Trainer tab still shows the next boss's strongest level as the cap with Hard (`gear_ui.cpp` reads
  `Gear_LevelCap()`); Nuzlocke Hard had the same gap.
- Day Care Pokemon are not rewritten when an option turns on (they are the next time they battle).
- Link and Frontier battles skip the battle-start rewrite of the player's party. Pokemon the Frontier makes itself
  (rentals, its trainers) still pass the creation hook, so Fixed IVs may reach them: not checked.
- The PC rewrite marks the boxes for saving as the save editor does (Platinum `SaveData_SetFullSaveRequired`, HGSS
  `PCStorage_SetBoxModified`). Platinum was checked across a save and reload (`gen5-caught`); HGSS was not (no
  fixture with PC Pokemon).
- Platinum's stat recalculation can push a hurt Pokemon's HP to 0 or below when its max HP drops, so the adapter clamps
  it to 1..new max (HGSS's recalculation already clamps). Not tested with a hurt Pokemon.
- The save editor's lock reads the game thread's state, so a change made on Gameplay shows in the editor once the
  settings close.
- The level cap setting doesn't refuse Rare Candies (Nuzlocke mode's cap does).
- Each game still draws its own copy of the two pages' code (their settings structs differ); the words are shared.
