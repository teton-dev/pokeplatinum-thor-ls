# SinjohDS releases, updates, first-run setup and ROM hacks

Added 2026-11-27 at the owner's request. Code: `android/app/src/sinjohds/java/.../` (`AppUpdater`, `UpdatePage`,
`SetupPage`, `PickerPage`, `LauncherActivity`), `src/main/java/.../RomFolder` and `PlatinumActivity` (identical in both
repos), `libntr_setup.patch`, `gen5_rom.cpp` (both games), `slots_rom.cpp` (HGSS).

## Identity (owner's decisions)

- App ID `app.sinjohds`, kept for good. It is a new app beside `app.eterna` and the old `app.eterna.sinjohds` test
  builds: saves move by Saves > Export / Import. M5's in-place migration from `app.eterna` is dropped by this.
- Signed with a private key in `S:\goldenrod-eterna\keys\` (outside every repo; back it up). `SINJOHDS_SIGNING` names its
  properties file; without it Gradle leaves a SinjohDS release unsigned rather than using the public `stable.keystore`.
- Releases are published in `github.com/teton-dev/SinjohDS` (to be created by the owner).

## Making a release

1. Set `versionName` ("major.minor.patch") in the `sinjohds` flavour of `android/app/build.gradle`. The version code
   follows from it; `SINJOHDS_BUILD=N` for a rebuild of the same version.
2. `C:/msys64/usr/bin/bash.exe -lc "bash /s/goldenrod-eterna/scripts/sinjohds-apk.sh"` gives
   `android/app/build/outputs/apk/sinjohds/release/app-sinjohds-release.apk`.
3. Write `whatsnew.txt`: what a player would notice, at most 8 short lines, no headings. The update prompt shows it
   (cut at 8 lines / 600 characters; without it, the start of the release notes).
4. GPLv3 (pokebw2): the APK must be built from committed trees; push both game repos and tag each `v<versionName>`
   (`THIRD_PARTY_LICENSES.md` points there for the source). A change of the pokebw2 commit is recorded there too.
5. Publish (the owner, or with their say-so): a GitHub release tagged `v<versionName>`, not a draft or pre-release,
   with the APK (any name ending `.apk`) and `whatsnew.txt` as assets. A line `SHA-256: <hex>` in the notes is checked
   against the download.

## The updater

Checks `releases/latest` when the picker opens, at most every 6 hours (Setup > "Check GitHub for updates", on by
default; "Check for updates now" there). A newer tag shows the prompt: Update now, Later, Skip this version. The
download must have the app's package name, a higher version code and the same signer, then goes to Android's
installer, which asks the player (the first time also "allow this app to install apps"). With "Auto-start last game"
the check runs for the next start, which then shows the picker. Installing closes a running game without saving; the
prompt says so.

## First-run setup

With no game in the app the picker opens Setup (later: its "Setup" button). The player grants their ROMs folder
(lasting read and write), the app finds the clean dumps in it (Platinum and HG/SS by MD5, BW2 by SHA-1, Japanese
HG/SS by game code, one folder level down) and each can also be picked by hand. Platinum, HeartGold or SoulSilver
is required (with both HeartGold and SoulSilver, setup adds HeartGold; the other comes through "+ Add a game",
which offers Platinum, HeartGold and SoulSilver, each with its own base ROM).
"Done" copies them to `platinum/setup.nds`, `heartgold/setup.nds`, `shared/setup-bw2.nds`, `heartgold/setup-jp.nds`;
each engine takes its own at its next start. BW2 and the Japanese ROM import in the background once the game is up
(BW2's files are now shared by both engines; an earlier per-engine import stays where it is. Its self-check runs
when Settings > Battles is next open, or the files count as ready from the next start: Gen 5 battles aren't offered
until then.) BW2 is imported by
whichever engine starts first; the Japanese one by HeartGold's.

## ROM hacks (.xdelta)

libntr's "Add a game" already applied xdelta (VCDIFF) and xdelta 1.1 patches, but not xdelta3's secondary
compression. `libntr_vcdiff_lzma.patch` adds its LZMA (xdelta3's default) with XZ Embedded (0BSD, vendored in
`libraries/sim/src/xz`; the owner's OK, 2026-11-27). DJW and FGK compression are still refused. Checked on the desktop
with a harness around `sim_vcdiff.c`, byte-compared: Renegade Platinum 4997; LZMA and uncompressed patches made by
xdelta 3.1.0 for Renegade Platinum and Sacred Gold (levels 1 and 9); Cascade White 0.1.82 (LZMA) against `xdelta.exe`;
truncated and bit-flipped patches are refused. Now, from the picker's "+ Add a game",
the base ROM from Setup is handed to the engine, which opens on "Add a patch"; after the game is built, the patched
ROM is also saved into the ROMs folder, named after its patches. Nothing there is overwritten (Android gives a taken
name a number). A failed save doesn't fail the add. Without the folder (or on desktop and the one-game apps) nothing
is saved.

## Verified and not (2026-11-27)

Verified: the signed APK (`apks/sinjohds-1.0.0.apk`: `app.sinjohds`, code 1000000, signer CN=SinjohDS); both desktop
builds; `gen5_rom` (real Black 2 import and self-check) in both games; the add screen opening from `AddOnStart` with a
base ROM in `imports/base` (desktop shot); all patches replaying from clean checkouts; the xdelta harness above.

Not verified, nothing has run on a device: first-run Setup (folder grant, scan, copies, `setup.nds`, the background
BW2/Japanese imports), "+ Add a game" end to end, saving a patched ROM to the folder, the picker's pages by pad, and
the whole updater (no release exists yet).
