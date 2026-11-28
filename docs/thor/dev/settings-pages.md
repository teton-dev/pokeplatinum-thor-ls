# Settings pages (both games)

Reorganised 2026-11-27 with the owner's OK; uncommitted. The pages, their order and the words of the options both
games have are in port-common's `include/port/settings_text.h` (in `port-common_text_case.patch`), so Eterna
(`src/port/gui_settings.cpp`) and Goldenrod (`lib/port/settings_pages.cpp`) can't drift. Each game still draws its
own pages (their settings structs differ: `SIM_Config_prj_type`, `GameSettings`); options only one game has keep
their words in that game's file. libntr's own pages (Display, Sound, Controls, Link play, Advanced) are unchanged.
Every config key and default is unchanged; the only new key is `PokemonNamesNormalCase` (default off).

Added later the same day (training-rules.md): Gameplay > Helpers gets *Less Grinding* (`LessGrinding`), Gameplay ends with
*EVs and IVs (this save)* (No EVs, Fixed IVs: kept in the save's record), and Challenges' *Hard level cap* toggle
became *Level cap* Off/Standard/Hard (`LevelCap`; Platinum's old `HardLevelCap=true` reads as Standard; HGSS had none).
Their words are in port-common's `port/training_rules.h`.

| Order | Page | Changed |
|---|---|---|
| 10 | Games | summary game-neutral ("add a ROM hack") |
| 20 | Saves | summary "Save slots, ..." |
| 30 | Gameplay | regrouped: **Text and speed** (Instant text, Instant HP and EXP bars, Pokemon names in normal case — both), **Helpers** (Field moves without HMs, Use another Repel?, Exp. Share, Infinite TM uses — both; Story calls only — HGSS), then Following Pokemon (Platinum), Clock (both), Game Corner and the Japanese ROM (HGSS). Before: Platinum had Instant text last; HGSS had "Items" and "Pokegear" sections |
| 32 | Battles | summary |
| 34 | Challenges | — |
| 36 | Gear | moved up from 65 (a game feature, not a device one) |
| 40-68 | libntr's Display (+ the game's Frame rate, Camera, Drawing), Sound, Controls, Link play | frame-rate words shared |
| 70 | GBA slot (Platinum) | — |
| 80 | Cheats (Platinum) | now before Save editor |
| 82 | Save editor | after Cheats |
| 90 | Advanced | — |

Wording rules (in `settings_text.h`): labels say what the player gets, sentence case, no full stop; help is one
short line and doesn't explain basic menu controls; "Pokemon", "Pokedex", "Pokegear" without the accent;
experimental features end their help with "Experimental."

## Shorter text and the "i" pop-up (2026-11-27, owner's request; uncommitted)

- `SIM::UI::NextInfo(text)` before a Toggle, Choice, Stepper or Button puts an "i" button to the right of that row;
  it opens the longer explanation (ImGui: a modal; Android: an overlay in `NativeSettings`, from the recorded
  item's `info`). Use it only when the help can't be one line. Labels are widget IDs: shorten help, not labels.
- Patches: `libntr_concise_text.patch` (also libntr's own pages' words, an "Enhanced graphics" and a "Screens"
  section on Display, `SIM::Settings::HasLauncher`, carts.ini's `AddOnStart`) and
  `port-common_concise_text.patch` (shared option words, the Gear's hints).
- Android's settings header: "Settings" beside the app's name; the running game's icon and name at the top right
  (the state's `game`). The desktop menu has neither.
- "Add a game": in SinjohDS it is a green button at the bottom of the cartridge picker (it asks which engine,
  then starts it with `AddOnStart=1`) and the Games page leaves it out. Desktop and the single-game apps have no
  such picker and keep it in Settings > Games. Starting an engine this way ends its running process without a
  save, as switching games in the picker does (the M4/M7 TODO in `LauncherActivity.endProcess`).
- Verified (2026-11-27, desktop): both games build and link (`build_win64_ui`); every page dumped through the native
  recorder in both (14 Platinum, 12 HGSS) with the new text and `info` entries; shots of Platinum's ImGui Gameplay
  and Display pages, and of the "i" pop-up (opened by a temporary line, not by a tap); all patches replay from clean
  checkouts and match the working trees; the app's Java compiles with `javac`.
- Not verified: no APK; nothing on a device; opening/closing the pop-up by tap or pad (ImGui or Android); the
  picker's "+ Add a game", `AddOnStart` and `HasLauncher` on Android; the header's icon; the Gear's new hints and
  the save editor's sub-pages on screen.

Verified on the desktop (2026-11-27): the native recorder's page list and Gameplay page in both games
(`name_case_settings.txt`), the ImGui Gameplay page (a shot), the existing `native_settings.txt` (Platinum: Instant
text toggles) and `settings_challenges.txt` (HGSS: Nuzlocke Normal turned on through the events) pass. Not checked on
a device (Android views draw from the same recording).
