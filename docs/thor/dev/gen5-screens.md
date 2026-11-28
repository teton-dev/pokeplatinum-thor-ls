# Gen 5 screens: the Summary, the PC and the party (plan)

Working notes for replacing Platinum's Pokémon Summary, PC (box) and party screens with Black 2 and White 2's own,
the way the Gen 5 battles replace Platinum's battles (`gen5-battles.md`: read it first for the `gen5/` layer, the
renamed `bw2_` symbols, the ROM import and widescreen). Fork-only for the same reason (pokebw2 is GPLv3).

The owner's decisions (2026-11-10): **only the Summary is replaced by BW2's, with widescreen**; the PC is not replaced
(Platinum's own PC box gets widescreen by extending its edges, `WideApplication` below). BW2's party list was built then
(commits `293e6a1d8` to `79cdd4c7d` before the 2026-11-27 history rewrite; `2c8e680c0` to `b0bb4eb72` after it) and
dropped (`8e1c8cc2d`) because items BW2 doesn't have couldn't be handled in its bag.

**2026-11-27, for SinjohDS 1.0.0, the owner reversed that for the party:** with *Settings > Battles > Gen 5 screens* on,
the party screen is BW2's in **both** Platinum and HGSS, widescreen included; its item interface goes through each
game's own Gen 4 bag; TMs are infinite (BW2 never uses one up), with *Infinite TM uses* greyed out and on, and a
warning when the setting is turned on; and everything game-neutral is shared (`gen5/game/`, below). See "The party in
both games (2026-11-27)" at the end; the 2026-11-10 party notes below are history.

## Where BW2's screens are (pokebw2, `src/ovNNN`)

| Screen | Overlay | Files | Lines | Entry |
| --- | --- | --- | --- | --- |
| Summary | 207 | `p_status.c` (the proc), `p_sta_sys.c`, `p_sta_info.c`, `p_sta_skill.c`, `p_sta_ribbon.c`, `p_sta_sub.c`, `p_sta_oam.c`, `ribbon.c` | 5,400 | `PSTATUS_PROC_FUNCTIONS` with a `PStatusParam` (`include/app/p_status.h`) |
| PC box | 255 | `box2.c` (proc), `box2_main.c`, `box2_seq.c`, `box2_ui.c`, `box2_bmp.c`, `box2_bgwfrm.c`, `box2_obj.c`, `box_search.c`, `box_search_graphic.c` | 21,100 | `BOX2_PROC_FUNCTIONS` with a `Box2Param` (`include/app/box2.h`) |
| Party | 165 | `pokelist.c` (proc), `plist_sys.c`, `plist_plate.c`, `plist_menu.c`, `plist_message.c`, `plist_item.c`, `plist_battle.c`, `plist_demo.c`, `status_rcv.c` | 6,700 | `EventPokeList_Create` (`ov020/event_poke_status.c`) runs it with a `PokeListParam` |

All three are ordinary `GFL_PROC`s on the same GFL, the same Pokémon library (`pml/poke_party.h`) and the same
printing and sprite systems the battle already uses, so they run the way the battle does (`Gen5_BattleFrame`).

## What they need beyond what `gen5/` builds

- **Summary: almost nothing.** Compiled against the port's headers, the eight files leave five unresolved symbols:
  `GameData_Create`, `GameData_Free`, `GameData_IsShortcutRegistered`, `GameData_SetKeyItemRegistration` (the port's
  `game_data.c`: one `GameData`, no shortcut menu) and `pokerus.c` (a small system file). Everything else (MCSS for the
  3D-in-2D Pokémon, the HP gauge, `app_menu_common`, `pokegra`, message data, fonts) is built for the battle already.
- **PC box:** the box's own UI framework (`app/ui/*`: `frame_list`, `touchbar`, `ui_scene`, `print_msg`), `name_entry`
  (its box rename), the Bag app (giving items), `app_taskmenu`, `bmp_oam`, the box save (`system/box_savedata.c`, built
  already) and the Dream World save. Not measured yet: do it as the Summary's was (compile the overlay with the
  `gen5/` flags and list the undefined symbols; `Docker` run in the notes of this branch).
- **Party:** `status_rcv.c` (an item's effect on a Pokémon) and the item and field-move logic reach into BW2's field:
  `PlayerActionPossibilities`, zones, Join Avenue, the musical, hidden events, the trainer card and shortcut saves.
  These need stand-ins like `gen5/src/field.c`'s. Not measured.

## What comes from the BW2 ROM

All already extracted by the import (`gen5/a/...`): the Summary reads three archives (`ARCID_P_STATUS`, `ARCID_FONT`,
`ARCID_SYSTEM_MESSAGE`: its graphics, the font and the message tables); the PC adds `ARCID_BOX2`, `ARCID_POKEICON`,
`ARCID_ITEMGRA` and `ARCID_POKEDEX_DATA`; the party `ARCID_PLIST` and the icons. Pokémon names, moves, items and the
rest are in the data the battle loads. Nothing new to extract; nothing is committed.

## How Platinum's data goes in and out

The battle bridge's `Gen5Pokemon` (`gen5/api/gen5.h`) is what both games keep; `gen5/src/runtime.c` makes BW2's
`PartyPkm` from it and `src/port/gen5_battle.c` fills it from a Platinum `Pokemon` (`Gen5_PokemonToGen5`, made
non-static for this). The Summary reuses both, unchanged.

- **Summary (done, below):** a view. What leaves it is only which Pokémon was last shown and, for the move-forgetting
  mode, the slot chosen. Markings (changed on the Summary's marking page) are not copied back yet.
- **PC:** the hard one. BW2's box app edits BW2's box save (24 trays of 30), moves Pokémon between box and party,
  releases, renames boxes, sets wallpapers, gives and takes held items, changes markings. Converting Platinum's 18
  boxes into BW2's save and back through `Gen5Pokemon` would lose what it doesn't carry (ribbons, contest stats,
  Platinum's met data, Pokérus, forms...). Plan: keep Platinum's `BoxPokemon` data as the master. Convert each Pokémon
  into BW2's format tagged with its place, run BW2's app, then replay the *differences* (a Pokémon's new place, a
  release, a swapped item, a changed marking or nickname) onto Platinum's data by tag, instead of converting back.
  Wallpapers and tray names map to BW2's tables. Eggs and the party/box moves need the same tag handling.
- **Party:** BW2's party list is also the item-use screen and the field-move menu (Fly, Cut, Surf, Sweet Scent...),
  where Platinum's party menu (`src/applications/party_menu`, `callbacks.c`, `context_menu.c`) drives its own field-move
  context (`FieldMoveContext`), item effects (`PartyMenu` modes), evolutions and form changes. Replacing it whole means
  re-implementing those callbacks against BW2's screen; replacing only the *picture* (BW2's plates and layout, driven
  by Platinum's logic) means patching `plist_*` drawing, which is a different (larger) kind of change. Decide after the
  PC, when the PC has shown how much of BW2's logic can be kept.

## How the screens are entered in Platinum

- **Summary:** every caller goes through `gPokemonSummaryScreenApp` (`src/applications/pokemon_summary_screen/main.c`):
  the party menu (`FieldSystem_OpenSummaryScreen`, `FieldSystem_StartChildProcess`), the PC, the evolution (to pick a
  move to forget), move reminders and tutors, the Battle Frontier, trades, the GTS, the Poffin case. One template, so
  one hook: `main.c`'s template is built from `PortSummary_Init/Main/Exit` (under `GEN5_BATTLES`), which run BW2's
  screen when `Gen5Summary_Begin` accepts the request and Platinum's own otherwise. The args are `PokemonSummary`
  (`dataType` mon, party or box mon; `mode`; `monIndex`, `monMax`; `move`).
- **PC:** `FieldSystem_OpenPokemonStorage` (`src/unk_0203D1B8.c`) runs `BoxAppMan_*` with a `PokemonStorageSession`
  (from the PC terminal script, `ScrCmd`). One entry: the hook goes there.
- **Party:** many entries (`FieldSystem_OpenPartyMenu*`, the start menu's POKéMON, items, scripts) through
  `gPokemonPartyAppTemplate` with a `PartyMenu` (`mode`, `type`, results in `selectedMonSlot`,
  `menuSelectionResult`, `learnedMove`...). Modes would be taken over one at a time, the plain field menu first.

## Touch and input

The Gen 5 code reads the keys and touch the port gives it (`Gen5_SetInput`, as in the battle: `key.c` and
`touchpanel.c` patched to read them). BW2's screens are touch-first with a button fallback (`GCTX_HIDIsUsingTouch`);
the Thor's buttons and its touch work through the same path as in the battle. Nothing to add for the Summary.

## Widescreen

None done yet. The plan is as for Platinum's party screen: the scene wide while the screen runs, the 2D layers'
edge columns continued (`SIM_SetWidescreenBgEdgeExtend`) or mirrored (`SIM_SetWidescreenBgEdgeMirror`) across the sides,
the OBJ edge wrap for sprites that touch the edges. BW2's Summary draws the Pokémon as an MCSS sprite (3D) over its
2D layers, which the battle's widened projection (`Gen5_Widen`) already handles. The Summary is the Gen 5 screen with
the most 2D BG detail (the page background); look at it on the Thor first.

## Risks

- **The PC's data round trip** (above): the biggest. Losing a Pokémon's data on a save is the worst outcome in the
  project; the replay-the-differences design and a test that saves, runs the box and compares every box Pokémon byte
  for byte before and after are the guard.
- **Size of the PC** (21,000 lines, UI framework): more 64-bit and DS-specific surprises than the 5,000-line Summary.
- **The party's tie to the field:** BW2's party list assumes its field; stand-ins are a growing list.
- **Two games' screens in one**: Platinum's field task state (`FieldSystem_StartChildProcess`, the party menu's cursor,
  `monIndex` handoff) must see the same results as from its own screens; found case by case.
- **Text:** BW2's messages are its own English text: names of moves, items and abilities are Gen 5's (a few differ
  from Platinum's). Platinum's nicknames and OT names go through the ASCII conversion the battle uses (Japanese
  characters, ♂ and ♀ left out for now).

## Milestones

1. **Summary** (in progress): BW2's Summary opened from Platinum's party menu, the PC and the evolution's move choice.
2. **PC.**
3. **Party.**
4. **Widescreen for the three** (the Summary's first).

## Summary: where it stands (2026-11-10)

Done on the desktop (`tests/scripts/gen5_summary.txt`, `gen5_party.txt`, widescreen ones below):

- **Summary:** BW2's overlay 207 (eight files and `pokerus.c`; `gen5/src/game_data.c` has its four `GameData` calls) runs
  from `Gen5_SummaryBegin`/`Gen5_SummaryEnd` (`gen5/src/runtime.c`) through the hook in `gPokemonSummaryScreenApp`
  (`src/applications/pokemon_summary_screen/main.c`, `src/port/gen5_summary.c`), for a Pokemon or party to look at and
  for the move-forgetting choice. Poffin, the contest condition mode and box Pokemon stay Platinum's. The Pokemon's
  picture was noise at first: libntr read the texture bank D slot from bank A (`libntr_tex_bank_d.patch`, which every
  BW2 screen that sets `GX_VRAM_TEX_0_D` needed).
- **Party:** BW2's overlay 165 (the nine `plist_*`/`status_rcv` files, `pokelist.c` without DS Protect, plus
  `app_taskmenu`, `app_keycursor`, `app_printsys_common`, `time_icon`) runs through `Gen5_PartyBegin`/`Gen5_PartyEnd`
  (`src/port/gen5_party.c`, the hook in `gPokemonPartyAppTemplate`) for the **start menu's party (field mode) and
  "choose a Pokemon" (select without a prompt)**, in the Gen 4 `PartyMenu` handed to Platinum as always. As BW2's own
  field does (`EventPokeList_Callback`), `Gen5_BattleFrame` runs the summary when the list asks for one and the list
  again after it, so the whole chain is in the library. Checked: the list, a Pokemon's menu (SUMMARY, SWITCH, ITEM,
  QUIT), and its summary. The party's new order after switching is mapped back by PID and OT ID and applied to
  Platinum's party with `Party_SwapSlots`. The stand-ins the list reads are zero blocks (mailbox, shortcut, trainer
  card, Kyurem fusion) and an empty bag; `gen5/src/field.c` answers the field, network and musical calls.
  **Field moves (2026-11-10):** the list's FIELD MOVES entry lists the Pokemon's own field moves, as in BW2. Whether one
  can be used comes from **Platinum's own check** (`FieldMove_GetTaskOrError(FIELD_MOVE_ERROR, ...)` with the start menu's
  `FieldMoveContext`; its answers 0 to 4 are numbered as BW2's `POKELIST_HM_CHECK_*`), through `Gen5HMCheck`
  (`gen5/api/gen5.h`) and `CheckAllowHMEvent` (`gen5/src/field.c`), so BW2's messages show for each refusal ("This can't
  be used until a new Badge is obtained" was seen for Cut with no badge: `gen5_party_moves.txt`). Rock Smash, Defog and
  Rock Climb, which BW2's list doesn't know, are added by a patch of `plist_sys.c` (results 24 to 26). When one is
  allowed the list ends with it, and `Gen5Party_Exit` hands Platinum's start menu `PARTY_MENU_EXIT_CODE_CUT + move` and
  the slot, which then runs the move as for Platinum's own list. Not seen run to the end: the test command has no start
  menu behind it, and Dive (BW2 only) is always refused. **Field moves without HMs** (`hm_free`, on by default) work in the list: the port
  works out, as Platinum's own list does (`HmFree_SubstituteSlot`, the context's usable moves, the HM in the bag),
  which moves nobody knows that each Pokemon does for the party (`Gen5Party.hmFree`), and BW2's field-move menu takes
  them after the Pokemon's own (`plist_menu.c` and `plist_sys.c` patches, `Gen5_FieldMenuMove`): Fly shows in the
  Pokemon's menu with only HM02 in the bag (`gen5_party_hmfree.txt`). At most four entries, as BW2's menu has four.
  **Items (2026-11-10):** the player's bag (the five pockets the battle takes) goes into BW2's bag stand-in, so the list's
  ITEM menu works on it: GIVE, TAKE and MOVE ITEM between Pokemon. The list gives, takes and swaps as BW2 does, with
  BW2's messages; afterwards `Gen5Party_Exit` writes back what changed: each Pokemon's held item (by PID, so a
  switched party is right) and the bag's counts by difference (`Bag_TryAddItem`/`Bag_TryRemoveItem`). GIVE ends the list
  with `PARTY_MENU_EXIT_CODE_GIVE_ITEM`, and Platinum's start menu opens the bag (`BAG_EXIT_CODE_GIVE_FROM_MON_MENU`
  then reopens the party as `PARTY_MENU_MODE_GIVE_ITEM_DONE`, which the Gen 5 list takes as `POKELIST_MODE_GIVE_FROM_BAG`: it
  gives the item at once and goes on as the field list). The bag's "give" (`PARTY_MENU_MODE_GIVE_ITEM`: pick the Pokemon)
  is the Gen 5 list too. Tests: `gen5_party_items.txt` (Potion given: held item 17, bag 3 to 2), `gen5_party_take.txt`
  (taken: held item 0, bag 2 to 3; the test commands `hold ITEM`, `app party-give`). Mail is not done: a mail item
  given or held, and the mail menu, use Platinum's list (reading held mail ends the Gen 5 list with the read-mail
  code, which was not tried). Items BW2 doesn't have aren't in its bag and can't be given there.
  **Not yet:** using items on a Pokemon from the bag (`PARTY_MENU_MODE_USE_ITEM`, TMs, evolution items), daycare,
  trade, contests, Frontier.
- **Widescreen** (`tests/scripts/widescreen_gen5_summary.txt`, `widescreen_gen5_party.txt`, `widescreen_pc.txt`): BW2's
  screens draw their top screen with the **sub** engine, which libntr's wide scene didn't support (it needed the main
  engine on top). `libntr_wide_subtop.patch` lets a wide scene have the sub engine on top (2D only; the 3D stays 4:3 on
  the bottom screen), with the edge extension, mirror and OBJ options. `WideApplication` (`src/port/widescreen.c`)
  lists the Summary (both versions) and the PC, and keeps their 3D sprites in the 4:3 middle (`scale3D`: the PC's big
  Pokemon was shifted left of its panel). The BW2 party's grid backdrop is mirrored across the sides (seamless); the
  Summary's frame is extended, which reads well on the desktop. **Platinum's PC** (`BoxAppMan_Init`) is wide the same
  way: its layers' edges continue, its panels and Pokemon stay in the middle.
- **The trainer memo** (2026-11-13, from the Thor: no date or place): the met and egg dates, places and the fateful
  flag go with each Pokémon (`Gen5Pokemon`), with the places' names in Platinum's text, as its own Summary names them
  (`PlaceToGen5`, `gen5_battle.c`: maps, the special places, events). BW2 names a place from its own Unova lists, so
  `p_sta_info.c`'s patch asks the port first (`Gen5_PortPlaceName`, `runtime.c`). "11/8/2026, Route 201, Met at Lv. 5"
  for the turtwig fixture's starter (`gen5_summary_memo.txt`). The OT showed on the desktop.
- **The frame flickered in widescreen** (2026-11-13, from the Thor): the grid backdrop (the top screen's BG3, the sub
  engine) scrolls a pixel right and down every 4 frames, and its sides were its edge columns, which changed with each
  step. It is drawn across the sides from its tilemap now (`wideBgs`, `src/port/widescreen.c`), which repeats seamlessly;
  libntr did that for the main engine only (`libntr_wide_subtop_bgs.patch`: the sub engine on top too).
  `widescreen_summary_flicker.txt` shoots it one frame at a time.
- Not done: markings written back from the Summary, Platinum's ribbons and contest data in BW2's Summary, the Thor.

## Platinum's party menu in widescreen (2026-11-11)

Chosen with the owner: the panels stay in the 4:3 middle and the background's stripes (BG3) continue **evenly** to both
sides, with nothing from the panel layers copied there (mirroring BG2 repeated the panels, the occupied slot's blue one
included, and moved with the cursor). BG3's own edge columns differ (the left is a dark frame), so libntr's
`SIM_SetWidescreenBgStripe` (`libntr_wide_stripe.patch`) repeats one pixel column of the layer, for each row, on both
sides: here column 255 (the stripes' own). `WideApplication` sets it for the party menu (`src/port/widescreen.c`).
`tests/scripts/widescreen_party_menu.txt` shoots the start menu's party and the cursor on other slots: the sides are the
same in each.

## The party in both games (2026-11-27)

**Shared game side, `gen5/game/`** (compiled into each game with the game's flags, not into the `bw2_` library;
`gen5_game_c`, `gen5_game_cpp`, `gen5_game_includes` in `gen5/meson.build`):

- `gen5_game.h`: the contract each game implements (settings, player, party, held item, HP, bag add/remove, VBlank,
  input, the display swap back). Platinum: `src/port/gen5_party.c`; HGSS: `lib/port/gen5_party.c`. Each also maps its
  own party menu arguments (Platinum `PartyMenu` modes FIELD, SELECT_NO_PROMPT, GIVE_ITEM, GIVE_ITEM_DONE; HGSS
  `PartyMenuArgs` contexts 0, 3, 9, 10) to a request, its field moves to BW2's numbering (`enum Gen5FieldMove`), and the
  outcome to its exit codes. The hooks are the party menu templates (`gPokemonPartyAppTemplate`,
  `gOverlayTemplate_PartyMenu`), as the Summary's.
- `gen5_party.c`: the bridge. It refuses (the game's own menu runs) when the setting is off or there's no ROM, when a
  party Pokémon holds mail or mail is being given (the message lives in the Pokémon; BW2's TAKE would drop it). It
  applies what the list changed by the Pokémon's original slots: held items through the game's bag (every item a Pokémon
  no longer holds goes in first, then every item it now holds comes out; a change the bag can't take is undone), HP
  (Milk Drink, Softboiled), then the new order as swaps.
- `gen5_screens.c`: `Gen5Screens_On()` (setting and ROM: the one rule), `Gen5Screens_InfiniteTMs()` (Infinite TM uses
  or Gen 5 screens; both games' `InfiniteTM_Applies` ask it, keeping their own TM range), and `Gen5Screens_PartyWide()`
  (the layers both games' `widescreen.c` hand libntr while the list runs: the scrolling grid BG3 drawn from its tilemap,
  BG0-2 edges continued, 3D kept in the middle).
- `gen5_screens_ui.cpp`: the two settings parts both games' pages draw: the *Gen 5 screens* toggle, which shows a
  panel ("TMs become infinite") with Turn it on / Cancel before turning on, and *Infinite TM uses*, shown on and disabled
  while the screens imply it (the player's own `InfiniteTMs` is untouched and returns when they're off).

**Gen 5 library side:** `gen5/api/gen5.h` (`Gen5Party`, `Gen5_PartyBegin/End`, out fields `heldAfter`, `hpAfter`,
`order` always a permutation), `gen5/src/runtime.c` (the list and its Summary chained as BW2's field does; the
list's bag holds only the item being given; Pokémon matched back by PID and OT ID, each used once), the ov165 patches
(DS Protect; HM-free's lent moves; Rock Smash, Defog, Rock Climb, Whirlpool, Headbutt as results 24 to 28; the form
change's particle work doubled for 64 bits, as the battle's) and `gen5/src/field.c`'s stand-ins. `gfl/net.c` is patched
too: its `allocConfigDSSoftwareFeature` aligned through a `u32`, which cut 64-bit addresses (the form change crashed).

**Items:** the list's GIVE ends it with `GEN5_PARTY_GIVE_ITEM_REQUEST`; the game's start menu opens its own bag as for
its own menu, then reopens the party with the item (`GEN5_PARTY_GIVE_FROM_BAG`), and BW2's list gives it with its own
messages and switch prompt. The bag's own GIVE opens the list to pick the Pokémon (`GEN5_PARTY_GIVE_ITEM`). TAKE and
MOVE are BW2's, the result put into the game's bag. HGSS's own items (the Fast Ball, 492) are known to BW2 by name and
taken into HGSS's bag. The adapters' held-item setter also does what each game's own give and take do after it:
Arceus's plate type and Giratina's form (in Platinum, not in the Distortion World).

**HGSS's Summary memo:** HGSS's `Gen5_PokemonToGen5` now gives met/egg dates and places (HGSS's location banks), so
the Summary opened from the list shows "New Bark Town" and the date, not "????".

**Tests** (Windows, `tools\windows\test.ps1` with a private `THOR_DEV`; the list from the real start menu unless noted).
The scripts only pass or fail on reaching their end: the results below are the log's values and the shots.
Platinum's need the BW2 import in their data folder (`thor-dev\desktop\gen5` is empty on this PC; a private data
folder linked HGSS's `desktop-hg\gen5` read-only). Both games, the same results:

| Test | Before | After |
| --- | --- | --- |
| `gen5_party_give_bag` (ITEM > GIVE > the game's bag > back) | held 0, 3 Potions | held 17, 2 Potions |
| `gen5_party_take_bag` | held 17, 2 Potions | held 0, 3 Potions |
| `gen5_party_swap_bag` (Antidote given to a Potion holder, YES) | held 17, 1 Potion (HGSS: 2 Antidotes) | held 18, 2 Potions (HGSS: 1 Antidote) |
| `gen5_party_bag_cancel` (B in the bag) | held 0, 3 Potions | the same, back in BW2's list |
| `gen5_party_bag_give` (BAG > Potion > GIVE: pick the Pokémon, mode 2) | held 0, 3 Potions | held 17, 2 Potions |
| `gen5_party_switch_give` (two Pokémon: SWITCH, then GIVE to the new first) | A, B, nothing held, 3 Potions | B holding 17, A, 2 Potions |
| `gen5_party_move_item` (two Pokémon: MOVE) | A holds 17, 1 Potion | B holds 17, 1 Potion |
| `gen5_party_griseous_orb` (Giratina, `TestModeSpeed=1`) | form 0 | form 1 holding 112, then form 0 after TAKE |
| `gen5_party_sweet_scent` | | list ends with result 19, the game runs Sweet Scent on the field |
| `gen5_party_mail` | Grass Mail held | the game's own party menu, logged |
| `widescreen_gen5_party` | | the grid seamless across the wide top screen; the Summary inside with its panels in the middle |
| `gen5_screens_settings` (native recorder) | | the warning panel and Turn it on / Cancel; then *Infinite TM uses* `on:true, en:false`, `InfiniteTMs=false` kept |

Platinum only: `gen5_screens_tm` (TM09 taught with `InfiniteTMs=false`: still 1; the same run with the setting off:
0), `gen5_screens_battle_party` (Platinum's battle keeps its POKEMON list, BW2's battle its own list, the field party is
BW2's after both), `gen5_party_moves` and `gen5_party_hmfree` (Cut and a lent Fly refused by Platinum's badge check, in
BW2's message), `gen5_party_select` (picked: index 1) and `gen5_party_select_cancel` (index 7; `app party` has no
script behind it, so the field isn't restored after, with Platinum's own menu too). HGSS only:
`gen5_party_take_hgss_item` (Fast Ball taken into the bag), `gen5_party_headbutt` (HGSS's check answers "can't be used
here"); HGSS's test script gained `item`, `hold ITEM`, `party`. Regressions run: Platinum `gen5_summary`,
`gen5_summary_memo`, `gen5_battle`; HGSS `gen5_catch`.

Test speed: BW2's form change waits for its sound, which plays in real time; at the tests' unlimited frame speed it
never ends inside a script's waits, so that test runs at `TestModeSpeed=1`.

**In battle:** the party in a battle is the battle's own screen, not the field party menu: in Gen 5 battles it is BW2's
battle list (overlay 287) as before, and in Platinum's or HGSS's own battles it stays theirs (unchanged by the setting).

**Not done / not verified:**
- The Thor and the Duo; an APK.
- The ImGui page was not shot (the native recorder's JSON was checked; both draw the same `SIM::UI` calls).
- HGSS's "choose a Pokémon" (context 3): mapped, not run (HGSS's tests have no command opening it).
- Kept on the game's own menu: using items on a Pokémon from the bag, TMs, evolution stones, Day Care, contests, the
  Frontier, trades, and any party holding mail.
- Port features BW2's list doesn't have: RENAME (Platinum's party menu entry) and Nuzlocke mode's gray icons for dead
  Pokémon (BW2's battle list has them, `b_plist_obj.c`'s patch; the field list doesn't).
- HGSS's standalone Summary: done since (below, "The Summary in both games").
- The native toggle shows "on" for one frame before the warning panel replaces it.

## The Summary in both games (2026-11-27)

With *Settings > Battles > Gen 5 screens* on, HGSS's own Summary entries open BW2's Summary too, as Platinum's do;
with it off (or no ROM) each game's own runs. The game-neutral part is shared like the party's:

- `gen5/game/gen5_summary.{h,c}`: the bridge. A `Gen5SummaryRequest` (the Pokémon already converted, up to six; the
  first shown; whether a move is being chosen to forget, and which) starts BW2's screen if `Gen5Screens_On()`; it owns
  the player (`Gen5Game_Player`), the VBlank, input and frame loop, `Gen5_SummaryEnd` and `Gen5Game_RestoreDisplay`
  (the screens back the right way round: `GfGfx_SwapDisplay` in HGSS, `GXLayers_SwapDisplay` in Platinum). The
  `Gen5SummaryOutcome` gives the result, the Pokémon shown last and `forgetSlot` (0 to 3 only for a FORGET result:
  BW2 leaves `slot` 0 when backed out, which would read as "forget the first move").
- **HMs:** BW2's screen refuses to forget BW2's HMs (`PML_MoveIsHM`: Cut, Fly, Surf, Strength, Waterfall, Dive). A
  move-forgetting request for a Pokémon knowing one of the game's HMs that BW2 doesn't count (HGSS's Whirlpool, Rock
  Smash, Rock Climb; Platinum's Rock Smash, Defog, Rock Climb) goes to the game's own Summary, which refuses it. New:
  `Gen5_MoveIsHM` (`gen5/api/gen5.h`, `runtime.c`) and `Gen5Game_IsHM` in the contract (each game's `gen5_party.c`:
  `Item_IsHMMove`, `MoveIsHM`). BW2 still refuses to forget Dive, which the Gen 4 games allow (harmless: cancel).
- Widescreen: `Gen5Screens_PartyWide` now also answers while the bridge's Summary runs (the same layers as the list's
  Summary), so HGSS needs no change to its `widescreen.c`. In Platinum's `widescreen.c` that branch comes first, so
  the `Gen5SummaryShown()` case inside `WideApplication`'s branch is no longer reached: remove it when that file is
  next touched (left alone here because another session was editing it).
- **Platinum** `src/port/gen5_summary.c` is now an adapter of the bridge. What it accepts is unchanged (mode NORMAL
  or SELECT_MOVE, a Pokémon or the party; box Pokémon and the Poffin/contest cases stay Platinum's). Two changes: a
  backed-out move choice now returns `selectedMoveSlot` `LEARNED_MOVES_MAX` (4) with `SUMMARY_RETURN_CANCEL`, as
  Platinum's own screen does (before, BW2's leftover 0 with CANCEL), and the HM fallback above is new.
- **HGSS** `lib/port/gen5_summary.c` (`include/port_sdk/port_gen5_summary.h`), hooked at the top of
  `PokemonSummary_Init/Main/Exit` (`src/pokemon_summary.c`; the template itself is in the s2c data file). It accepts
  modes NORMAL, NO_MOVE_SWAP and FORGET_MOVE (the contest condition modes stay HGSS's). For the party, `partySlot` is
  bounded by the party's own count, not `partyCount` (the tutor passes 1 with the Pokémon's real slot). Outside the
  move choice the party (`monDataType` 1, more than one) is shown whole and the Pokémon shown last comes back in `partySlot`; otherwise the one Pokémon at
  `partySlot` (a box's through `CopyBoxPokemonToPokemon`, the evolving one, the relearner's, a party one learning a
  move: the move choice always gets just the Pokémon the caller means) with `partySlot` untouched. A list of Pokémon that isn't the party (`monDataType` 0 with more than one: the
  Frontier's, the Colosseum's) stays HGSS's. HGSS has no return mode: `selectedMoveSlot` is the slot, or 4
  (`POKEMON_SUMMARY_MOVE_SLOT_NEW`) for none; `exitedWithB` is set unless a move was chosen; `monModified` is cleared.
  `Gen5_SetGame(gGameVersion)` as for the list. In forget mode it reports `TEST_EVENT_MENU` (as HGSS's menus do) so
  scripts can stop mashing there.
- HGSS test command `app summary SLOT | forget SLOT MOVE | pc MODE` (`lib/port/test_script.c`): opens the app as the
  field does and logs what the Summary handed back and the Pokémon's moves.

**Verified** (Windows desktop, headless, private `THOR_DEV` `thor-dev-g5p`, `-ConfigPrj 'Gen5Screens=true'`; values
from the logs, screen order from the shots):

| Test (HGSS) | Result |
| --- | --- |
| `gen5_summary_forget` (the tutor's path: Flamethrower for a four-move Cyndaquil, then for a second party Pokémon) | BW2's screen; Leer chosen: `selectedMoveSlot 1`, `exitedWithB 0`; again with B: `4`, `1`; the field the right way round after both. The second Pokémon (`partySlot 1`, `partyCount 1`): BW2's screen shows Totodile; Leer chosen: `partySlot 1`, `selectedMoveSlot 1`. Setting off: HGSS's own Summary (no Gen 5 lines), the field the same |
| `gen5_summary_evolution` (Caterpie evolves after a BW2 battle; Metapod would learn Harden) | BW2's screen from HGSS's evolution scene; String Shot chosen (slot 1); Metapod has Tackle/Harden/Leer/Ember; the scene and the field the right way round |
| `gen5_summary_pc` (withdraw mode, a box Pokémon's SUMMARY) | BW2's screen with the box Pokémon (memo, OT, exp. right); the PC the right way round after B. Setting off: HGSS's own. Widescreen (768x432): the grid across the sides |
| `gen5_summary_hm` (Rock Smash known, forget mode) | HGSS's own Summary, logged; `selectedMoveSlot 4` |

Regressions: HGSS `widescreen_gen5_party`, `gen5_party_take_bag`, `gen5_catch`; Platinum (adapter migrated)
`gen5_summary`, `gen5_summary_memo`, `gen5_tm_forget` (the bag after the lesson the right way round) and
`widescreen_gen5_summary` (768x432: the grid across the sides, now through `Gen5Screens_PartyWide`), each run without
its `gen5-import` line (the data folder has the import).

**Not verified:** the Thor/Duo and an APK. (HGSS's Move Relearner, listed here before, crashed for a reason of its
own, now fixed and tested: "The Move Relearner crash", below.) TMs from HGSS's bag (party menu,
the same one-Pokémon forget arguments); the PC's party side (whole party, `partySlot` back) and the start menu's
Summary from HGSS's own party menu; the evolution's Summary in widescreen (HGSS's `widescreen.c` checks the Gen 5
battle before `Gen5Screens_PartyWide`); `gen5_summary_evolution` with the setting off (the script stops on BW2's
screen's event, so it only fits the setting on).

## The Move Relearner crash (2026-11-27)

HGSS's Move Relearner (Blackthorn) and its move tutors (Draco Meteor, the starters' moves) crashed as they opened,
**with Gen 5 screens off too**: not the Summary bridge, which it predates (the code has been in the tree since
2026-10-11, "Tidy ... move relearner").

- **The crash (HGSS only):** `MoveRelearner_UpdateListTypeIcons` (`src/application/move_relearner/move_relearner_app.c`)
  walked the list's type-icon sprites with `shifted += 4`, a byte pointer moved by one DS pointer per row (the
  original code's strength reduction). On a 64-bit build pointers are 8 bytes, so from the second row it read halves
  of two pointers and `ManagedSprite_SetPositionXY` crashed in `MoveRelearner_Init` (gdb: `managedSprite=
  0x6f304a2000007ff6`). The test harness saw it as exit code 5. Fixed: indexed by row.
- **A use-after-free (both games, the original games' own):** the script command freed the move list right after
  starting the app, which reads it from its `Init` on. Fixed in the canonical places: the args own the list. HGSS: `MoveRelearner_LaunchForMon`
  (`src/launch_application.c`, used by `scrcmd_move_relearner.c`), `MoveRelearner_Delete` frees it. Platinum:
  `FieldSystem_OpenMoveReminderMenuForMon` (`src/unk_0203D1B8.c`, used by `scrcmd_party_mon_moves.c`),
  `MoveReminderData_Free` frees it. Each game's three scripts that open it all call the result command that frees
  the args. Not seen to break anything in Platinum before the fix (no crash reproduced there); fixed as a latent bug.
- Platinum's Move Reminder (`src/applications/move_reminder.c`) has no such pointer walk.
- All of it is behind `SDK_PORT`, the original code kept in `#else` (the DS build unchanged, as the repositories'
  rules ask for decompiled sources).

Test commands open them as the script commands do, through the same functions: HGSS `app relearn SLOT`,
`app tutor SLOT MOVE` (`lib/port/test_script.c`); Platinum `app reminder SLOT`, `app tutor SLOT MOVE`
(`src/port/test_script.c`, a field task with the script's fades). Both log what the app handed back and the moves.

**Verified** (Windows desktop, headless, `thor-dev-g5p`):

| Test | Result |
| --- | --- |
| HGSS `move_relearner` (setting off; level 20 Cyndaquil) | Before the fix: exit 5 as the app opened (reproduced, located with gdb). After: the list (Tackle, Leer), B quits (`cancelled 1`, moves unchanged), the field back; the same for the Flamethrower tutor; a level 60 Cyndaquil's longer list scrolled down six rows and back, the type icons following (shot) |
| HGSS `move_relearner_teach` (off) / `gen5_relearner_teach` (on) | Tackle replaces SmokeScreen through HGSS's Summary / BW2's: moves `33 52 98 172`, `cancelled 0` |
| Platinum `move_reminder` (off; level 20 Chimchar) | The list (Scratch, Leer), B quits (`keepOldMove 1`), the field back; the same for the tutor; a level 60 Chimchar's list scrolled and back |
| Platinum `move_reminder_teach` (off) / `gen5_reminder_teach` (on) | Scratch replaces Ember through Platinum's Summary / BW2's: moves `10 269 154 172`, `keepOldMove 0` |

The party acceptance tests were run again after the settings pages were reorganised (both games: give and take
through the bag, widescreen party and Summary, the native settings JSON with the warning panel, *Infinite TM uses*
`on:true en:false` and the player's own `InfiniteTMs=false` kept; Platinum `gen5_screens_tm`): all pass. Widescreen
here is the top window (16:9); the bottom stays 4:3 in its own window, as for every screen.

The harness's PASS only means the script ran to its end: the check is the logged moves and result (a first Gen 5 run
ended with PASS but `cancelled 1`, the input one step off). The Gen 5 rows show "Gen 5: the summary screen" lines.

**Not verified:** the real NPC scripts (the test commands call the same launch functions, not the scripts), the Thor
and an APK, and HGSS's TM count with Gen 5 screens on (only Platinum has a TM test; the rule is shared).

**Test data hazard (seen 2026-11-27):** the shared HGSS data folder's BW2 import (`thor-dev\desktop-hg\gen5`) was
found empty at 09:33, by no run of this work. A `gen5-import` run whose run folder links `gen5` to a data folder
replaces that link with a real folder (seen here), so an import run against a data folder with an import already in
it can empty it through the link; likely, not proven. These tests now use a private copy
(`thor-dev-g5p\desktop-hg-own`); the shared folder was left as found.
