# Pokémon names in normal case (both games)

Status 2026-11-27: **works on the desktop in vanilla Platinum and vanilla HGSS; uncommitted.** *Settings > Gameplay >
Text and speed > Pokemon names in normal case*, key `PokemonNamesNormalCase` in `sim_config_prj.ini`'s `[General]`
(both games), **off by default**; greyed out with "This game is a ROM hack: it keeps its own text." for a hack
(`TextCase_Available`). Tests turn it on with `-ConfigPrj 'PokemonNamesNormalCase=true'`.

## What it does

Shows the vanilla games' all-caps names as later games write them, everywhere the game's own text has them:
"PIKACHU" -> "Pikachu", "MR. MIME" -> "Mr. Mime", "MIME JR." -> "Mime Jr.", "HO-OH" -> "Ho-Oh",
"PORYGON-Z" -> "Porygon-Z", "FARFETCH'D" -> "Farfetch'd", "NIDORAN♀", "EGG" -> "Egg", and the POKé words
(POKéMON, POKéDEX, POKéRUS, POKéGEAR, POKéATHLON, POKéWALKER, POKéPARK, POKé).

Survey of the text (decomp text in `res/text` / `files/msgdata/msg`): in both English games, moves, items, abilities,
natures, trainer classes and places are already in normal case. Only species names (in their bank and written into
dialogue and Pokédex entries) and the POKé words are in caps, besides UI labels (OK, PC, HP, CANCEL, BAG, SAVE,
"POKé BALLS"...), which stay as they are. HGSS also has a caps copy of move names (msg 751) for a UI screen; out of
scope like the other labels.

## How

- **Core, shared** (`port-common_text_case.patch`: `src/text_case.c`, `include/port/text_case.h`, four
  `PortGame_TextCase_*` adapter hooks in `port_game.h`, a host unit test `tests/text_case_test.c`). It reads the cart's species name bank once (raw), builds the
  shown forms (a capital at the start and after a space or hyphen), and transforms decoded messages: whole-word
  matches only (the longest; a space in a name also matches a line break), control codes (0xFFFE + args) and
  compressed strings skipped. A message with no small letters that has another caps word, or only POKé words, is a
  menu label and stays ("POKé BALLS", "DEPOSIT\nPOKéMON", the start menu's POKéDEX/POKéMON beside BAG/SAVE).
  Nothing of the game's text is in the repo (only the trademark POKé words).
- **Message loaders** (Platinum `src/message.c`, HGSS `src/msgdata.c`, `SDK_PORT` only): the four String reads call
  `TextCase_Apply` after decoding. The u16-array reads stay raw because the game saves what they return.
- **Saves never change.** An un-nicknamed Pokémon's saved name is the cart's caps species name:
  - the nickname String getter shows it transformed when `hasNickname` is 0 (old saves too);
  - every nickname setter (and `MON_DATA_SPECIES_NAME`, how new Pokémon get their name from the String bank) turns
    the shown form back into the cart's spelling (`TextCase_StoreNickname`), so the save and the "has a nickname"
    comparison are the vanilla game's. A player who types exactly "Pikachu" for a Pikachu gets an un-nicknamed
    Pikachu, as typing "PIKACHU" does in the vanilla game. Eggs: their saved name is the bank's egg entry ("EGG"),
    whatever their species, so the egg entry (`PortGame_TextCase_EggSpecies`) is matched too;
  - the battle's own copy of the name (Platinum `battle_lib.c`, HGSS `battle_util.c`) is shown transformed;
  - Hall of Fame records (both) and Platinum's TV records, which copy the shown name into the save, store it back in
    caps.
- **Vanilla only**: `PortGame_TextCase_CartIsVanilla` — Platinum: not Renegade/Following/modified
  (`rom_patches.c`, `following_hack.c`) and game code CPUE; HGSS: `RomHacks_DescribeRom` is plain
  HeartGold/SoulSilver (not Sacred Gold/Storm Silver) and IPKE/IPGE. The core also requires most species names to be
  in caps. The log says once: "Pokemon names in normal case: active (unmodified US game)" or "unavailable: " and
  why ("not the unmodified US game", "the cart's species names aren't in capitals"). The cart's folder is the working
  directory (libntr's `EnterCart`), and the check runs at the first message, after `RomPatches_Apply`.
- Port code that builds a line from a raw name: Platinum's randomizer starter line (`choose_starter_app.c`) applies
  the transform itself.

## Verified (2026-11-27, Windows desktop builds `build_win64_tc`)

- Core unit test (`tests/text_case_test.c` in port-common, host gcc, stub adapter; command in its header): 28 checks
  (multi-word names, line breaks, apostrophes, possessives, SLOWPOKETAIL and MEWS untouched, labels, control codes,
  nickname round trip, eggs, a nickname, off, hack) — 0 failures, also built from a fresh port-common with the five
  patches applied.
- `tests/scripts/name_case.txt` in both repos, option off and on:
  - Platinum from `turtwig`: start menu (labels in caps), Pokédex list and entry ("On a very healthy Turtwig"),
    party, Summary, "A wild Bidoof appeared!". Log: `name saved TURTWIG shown Turtwig`, `MR??MIME`/`Mr??Mime`,
    `FARFETCH?D`/`Farfetch?d`; off: shown = saved.
  - HGSS from `hg/new-game`: "Go! Mr. Mime!", the battle's HP boxes and party screen (Mr. Mime, Farfetch'd, Ho-Oh,
    Rattata); log saved caps, shown normal case, `has nickname 0` both ways.
  - With the option on, the cart check itself refuses ("unavailable: not the unmodified US game") Renegade Platinum
    (`rn-turtwig`), Sacred Gold (`hg/new-game`; both ship their own normal-case names) and a "modified" Platinum (the
    vanilla data with one arm9 byte changed: the shiny odds; names in caps stay `TURTWIG`/`MR??MIME`).
- Typed and default names (Platinum `party_rename.txt` and `name_case_rename_default.txt` from `turtwig`, off and on):
  typing "AA" saves "AA" with `nickname 1`; keeping the naming screen's start ("Turtwig" when on) saves `TURTWIG` with
  `nickname 0`, as off.
- A catch in BW2's engine without a nickname (HGSS `name_case_catch.txt` from `hg/new-game`, off and on): saved
  `PIDGEY`, `has nickname 0`; shown Pidgey when on.
- The starter choice (Platinum `first_battle.txt` from `before-starter`, on): "Tiny Leaf Pokémon Turtwig! Will you take
  this Pokémon?", then "What will Turtwig do?" against Chimchar.
- Storage audit (where the shown name could reach a save): every String species-name read that is stored goes through
  the nickname setters (Platinum `MessageUtil_SpeciesName`: day care eggs; HGSS `GetSpeciesName`: `get_egg.c`), and the
  nickname-String copies are the Hall of Fame (both) and Platinum's TV records, which store caps.
- `port-common_text_case.patch` applies without fuzz on a fresh port-common after the four existing patches, giving
  the same files in both repos.

- The setting (both games, `name_case_settings.txt` with `SIM_NATIVE_SETTINGS=1` and
  `SIM_NATIVE_SETTINGS_EVENTS='toggle @Pokemon names in normal case 1|list|close'`): the native recorder's Gameplay
  page has it, the event turns it on and the party then shows normal case; on Renegade Platinum it is `"en":false`
  with the hack text. `name_case.txt` with `-ConfigPrj 'PokemonNamesNormalCase=true'` in both games: as with the
  option on.

## Owner's decisions (2026-11-27)

- **Gen 5 battles and screens stay as they are**: BW2's own text ("Pikachu", "Pokémon") whether the option is on or
  off. With it on, both games' text and BW2's match; with it off, Platinum/HGSS show caps and Gen 5 screens BW2's case.
- **Default off.**
- **Menu labels written in caps stay in caps** (the start menu's POKéDEX/POKéMON, "POKé BALLS"), matching the labels
  beside them (BAG, SAVE).

## Known limits
- Raw u16 reads used for display only still show caps where they are displayed directly: e.g. a TV line in Platinum
  (`MessageLoader_GetSpeciesName` callers), HGSS's VS Recorder and Pokewalker screens (`GetSpeciesNameIntoArray`),
  the Frontier's rental/opponent names, the Name Rater's naming screen. Not seen in the tests.
- Foreign-language Pokédex names (HGSS keeps FR/DE/IT/ES species names for the Pokédex's other languages) stay as on
  the cart: only the English names are matched.
- Not tested in the game: an egg (the unit test covers the egg rule), evolution, trading, the Hall of Fame, Android.
