# Licenses

This repository mixes code from several sources under different terms.

| Part | Source | License | Text |
|---|---|---|---|
| The fork's own code: `src/port/`, `include/port/`, `android/`, `tools/android/`, `tools/scripts/bin2c.py`, `tools/scripts/copy_licenses.sh` | Silas Mayes | MIT | [LICENSE](LICENSE) |
| The decompiled game code and data (`src/`, `include/`, `asm/`, `res/`, ...) | [pret/pokeplatinum](https://github.com/pret/pokeplatinum) | None. The decompilation carries no license. | — |
| PC port changes to the decompilation | [cybervisi0n/pokeplatinum](https://github.com/cybervisi0n/pokeplatinum) | None stated | — |
| [port-common](https://github.com/SilasMayes/port-common) (meson subproject: save slots, autosave, cheats, the Gear UI...) | Silas Mayes | MIT | [licenses/port-common.txt](licenses/port-common.txt) |

SinjohDS also ships HeartGold and SoulSilver, built from
[teton-dev/pokeheartgold-thor-ls](https://github.com/teton-dev/pokeheartgold-thor-ls):

| Part | Source | License | Text |
|---|---|---|---|
| The decompiled game code and data | [pret/pokeheartgold](https://github.com/pret/pokeheartgold) | None. The decompilation carries no license. | — |
| The fully decompiled tree the port was forked from | [ctrl-cheeb-del/pokeheartgold](https://github.com/ctrl-cheeb-del/pokeheartgold) | None stated | — |
| The original handheld port | [SilasMayes/pokeheartgold](https://github.com/SilasMayes/pokeheartgold) | None stated | — |

It uses the same port-common and libraries as listed here for Platinum.

*Pokémon*, *Pokémon Platinum*, *Pokémon HeartGold* and *Pokémon SoulSilver* are trademarks and copyrights of
Nintendo, Game Freak and Creatures. This project is not affiliated with or endorsed by them, or by pret or
cybervisi0n.

## Gen 5 battles (GPLv3)

Builds with Gen 5 battles (every SinjohDS release, in both its Platinum and HeartGold/SoulSilver libraries) compile in
code from [fuddlesworth/pokebw2](https://github.com/fuddlesworth/pokebw2), the Black 2 / White 2 decompilation, which
is licensed under the **GNU General Public License, version 3**:
[licenses/pokebw2-GPL-3.0.txt](licenses/pokebw2-GPL-3.0.txt). It comes without any warranty. The port changes some of
pokebw2's files; the changes are the patches in `gen5/patches/`.

This fork's own Gen 5 code in `gen5/` (the patches, the shims and the code between each game and the engine) is also
under the GNU General Public License, version 3. The artwork in `gen5/art/` is not: see [Artwork](#artwork).

The source of a release:

- [teton-dev/pokeplatinum-thor-ls](https://github.com/teton-dev/pokeplatinum-thor-ls) (with `gen5/`) and
  [teton-dev/pokeheartgold-thor-ls](https://github.com/teton-dev/pokeheartgold-thor-ls), each tagged with the
  release's version (`v1.0.0`, ...);
- [fuddlesworth/pokebw2](https://github.com/fuddlesworth/pokebw2) at commit `2c3961614d`, unmodified;
- the subprojects those repositories pin in `subprojects/*.wrap`, with the patches applied there.

## Linked into the builds

These are compiled into the Android APK and the PC builds. Every release must carry their notices; the release
archives do this in a `licenses/` folder, built from the files listed here.

| Library | Used for | License | Text |
|---|---|---|---|
| [libntr](https://github.com/cybervisi0n/libntr) (via the [SilasMayes/libntr](https://github.com/SilasMayes/libntr) fork) | NitroSDK replacement: renderer, audio, input, files | MIT, © cybervisi0n | [licenses/libntr.txt](licenses/libntr.txt) |
| libntrsystem, libntrwifi, libntrdwc, libvct (cybervisi0n) | NitroSystem / WiFi / DWC / VCT replacements | see each repo | linked in `subprojects/*.wrap` |
| [SDL2](https://github.com/libsdl-org/SDL) 2.30 | window, input, audio, Android glue | zlib | [licenses/SDL2.txt](licenses/SDL2.txt) |
| [ENet](https://github.com/lsalzman/enet) 1.3.18 | link play over the network | MIT | [licenses/enet.txt](licenses/enet.txt) |
| [yyjson](https://github.com/ibireme/yyjson) 0.12.0 | JSON | MIT | [licenses/yyjson.txt](licenses/yyjson.txt) |
| [RapidJSON](https://github.com/Tencent/rapidjson) 1.1.0 | JSON | MIT (plus the notices in its file) | [licenses/rapidjson.txt](licenses/rapidjson.txt) |
| [Dear ImGui](https://github.com/ocornut/imgui) (bundled in libntr) | settings, Gear and debug UI | MIT | [licenses/dear-imgui.txt](licenses/dear-imgui.txt) |
| Other code bundled in libntr (`libraries/sim/src/`): blip_buf (LGPL-2.1), fireflower (BSD-3-Clause), ImGuiFileDialog, stb, glad | audio resampling, sound, file dialogs, images, GL loading | see each folder in libntr | in libntr |
| [XZ Embedded](https://github.com/tukaani-project/xz-embedded) (bundled in libntr, `libraries/sim/src/xz`) | LZMA-compressed xdelta patches | BSD Zero Clause | [licenses/xz-embedded.txt](licenses/xz-embedded.txt) |
| [Atkinson Hyperlegible](https://brailleinstitute.org/freefont) (embedded by port-common) | the Gear and settings font | SIL Open Font License 1.1 | [licenses/AtkinsonHyperlegible-OFL.txt](licenses/AtkinsonHyperlegible-OFL.txt) |

blip_buf is LGPL-2.1 and is linked statically. Its source, and the source of everything it is linked with, is in
this repository and its subprojects, so the build can be redone with a modified copy.

## Build tools only (not in releases)

- `tools/cw/` (CodeWarrior compiler binaries), metroskrew and `res/prebuilt/` come from pret/upstream and are
  used only to build the matching DS ROM. They are not part of any release.
- `tools/msgenc/` includes pugixml (MIT, `tools/msgenc/LICENSE.pugixml.md`).
- Tracy (BSD-3-Clause) is an optional profiler, off by default.

## Artwork

| Art | Artist | Terms | Text |
|---|---|---|---|
| The player's back sprites in Gen 5 battles, Dawn (`gen5/art/sheets/trainer_dawn_fullspritesheet.png`) and Lucas (`gen5/art/sheets/trainer_lucas_fullspritesheet.png`), and the textures converted from them (`gen5/art/*_back.png`) | Dawn by PokemonBrendan, Lucas by tebited15 | Commissioned by this fork's owner and included with the owner's permission; not under the repository's license | [licenses/player-back-sprites.txt](licenses/player-back-sprites.txt) |
| Ethan's back sprite in Gen 5 battles (`gen5/art/sheets/trainer_ethan_fullspritesheet.png`, `gen5/art/ethan_back.png`) | Custom art made for this fork | Not under the repository's license | [licenses/player-back-sprites.txt](licenses/player-back-sprites.txt) |
| Lyra's back sprite in Gen 5 battles (`gen5/art/sheets/trainer_lyra_fullspritesheet.png`, `gen5/art/lyra_back.png`) | ["Pokemon BW Lyra Backsprite"](https://www.deviantart.com/justabombyt/art/Pokemon-BW-Lyra-Backsprite-304803590) by JustabombYT, edited by MasterVictini | The artist asks to be credited; no license shown. Not under the repository's license | [licenses/player-back-sprites.txt](licenses/player-back-sprites.txt) |
| The DS cartridge in SinjohDS's game pickers (`android/app/src/sinjohds/assets/cart/cart.mesh`, converted by `tools/android/cart_mesh.py`) | ["Nintendo DS Cartridge"](https://skfb.ly/6T7QM) by [Pcwer](https://sketchfab.com/Pcwer) | [CC BY 4.0](http://creativecommons.org/licenses/by/4.0/): converted to the app's mesh format, recoloured dark grey, the game's icon drawn on its label, a square added on its back for text | [licenses/ds-cartridge-model.txt](licenses/ds-cartridge-model.txt) |

The art shows Nintendo, Game Freak and Creatures' characters (see above).
