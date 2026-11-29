# Features

Everything the Thor build adds beyond the DS game, except the Gear, saves, link play, cheats and the save editor, which have their own pages.

## More than one game (Renegade Platinum)

![The game picker listing Pokemon Platinum, Renegade Platinum with its Complete and Classic versions, and a randomized copy of Renegade Platinum Classic](images/game-picker.png)

The app can hold several games side by side, each with its own extracted ROM and its
own saves (the settings are shared). Switch between them in *Settings > Games* (tap a
game twice); the app saves first when the game allows it and restarts into the other
game. When more than one game is installed, a picker also comes up when the app starts
(turn it off there or in *Settings > Games*).

**Adding Renegade Platinum** (Drayano's hack, including the Classic version): unzip the
download, put your Pokemon Platinum (USA) ROM in the same folder (or choose it
afterwards), then *Settings > Games > Add a game > Choose a folder* and pick the folder.
The app tries every patch in it on the ROM and on each other (xdelta's own checksums say
whether a patch was made for what it is applied to, `sim_vcdiff.c`) and shows what it
found:

* the patch that goes on the ROM: `RenegadePlatinum4997.xdelta`, or
  `RenegadePlatinum3541.xdelta` for early ROMs (the one that doesn't match is listed
  under *Not used*);
* the extras that go on top of it, as switches: `SpeedUpPatch`;
* extras that change the same thing as a choice: *ShinyRate: None / 1 4096 / 1 8192*;
* *Versions*: Complete and Classic (below).

**Following Renegade Platinum** (Following Platinum integrated into Renegade Platinum):
`FollowingRenegadePlatinum3541.xdelta` on the first Platinum (USA) ROM. The picker names it
"Following Renegade Platinum", by its follower code (a member of `data/weather_sys.narc`).

**Warnings.** *Add a game* checks the ROM against the clean Platinum (USA) dumps (No-Intro's,
by MD5) and the patches against the ones the app knows (Renegade Platinum 1.3.0's base
patches, Following Renegade's). Anything else is added all the same, with a warning: an
unknown ROM may be patched, trimmed or a bad dump, and an unknown hack may change the game's
code, which the app runs from its own source, so parts of it may not work. A game whose
changes the app doesn't recognise also says so on its card in *Settings > Games*.

*Patch and add* builds the game and extracts it as a new game ("Renegade Platinum").
Extras that change bytes in place are combined from their changes, so any of them can go
together. Folders with several ROMs, a ROM of another
game, archives that still need unzipping and unsupported patch formats (IPS/BPS/UPS) are
handled and explained on the same screen. On Android the folder's patches and Platinum ROMs
are copied in first and deleted again afterwards.

*Choose the files one by one* is still there: the ROM, then each patch in order. An
already patched `.nds` can be added that way (or from a folder) without patches.

**Complete or Classic, per save.** Renegade Platinum's Classic patch only changes the
Pokemon data (170 Pokemon: Classic has the official types and base stats, as in the newer
games with Fairy, and a few different abilities; trainers, wild Pokemon, moves and items
are the same). So it isn't an extra to switch on: the game comes with both versions (the
Classic data is kept next to the game's own, in `versions/`). Starting a new game asks
*Which version?*, Complete or Classic, and the save keeps it: loading a slot plays its
version, and *Settings > Saves* shows it on each slot (change it there only for a save
imported from the other version, since Pokemon you have keep the abilities and stats they
got). The Gear's settings tab shows the version of the save being played.

Already added "Renegade Platinum Classic" (or Complete) on its own? Choose the folder
again: the screen offers *Add them to Renegade Platinum Classic*, which gives that game
the other version and keeps its saves (they stay the version they are) and its extras.
It's then named "Renegade Platinum"; with save sync on, its saves go to that name's
folder from then on.

The hack's new data files (Pokemon, trainers, encounters, text, scripts...) load like
the original's. The few things it changes inside the game's code are read from the
patched ROM at startup (`src/port/rom_patches.c`): map headers, shop stock, Game Corner
prizes, TM moves, icon palettes, shiny odds (1 in 512, or what a ShinyRate patch sets),
every Pokemon obeying, the Fairy type and its type chart, the Fairy move colours and
Pokedex icon, and the Pokemon in Professor Rowan's introduction. The SpeedUp patch's
code changes (instant text and HP bars) are not carried over.

## Hidden Power shows its type

Hidden Power's type depends on the Pokemon's IVs; the DS games show it as Normal. Here the battle's move menu (with
its colour), the Summary's move list and the move to learn, the in-battle party's move list and the Move Reminder
show the type that Pokemon's Hidden Power really has: in Platinum and HGSS, in their own battles and screens and in
the Gen 5 ones. The bag's TM10 stays Normal (no Pokemon to go by).

## Randomizer

*Settings > Games > Add a game*: after choosing the ROM (and patches, Renegade Platinum
too), turn on **Randomize it**. A seed (type one with the keypad, or *New seed*) and
these options make the game; the same seed and options make the same game on any device:

* **Wild Pokemon**: each area's Pokemon become others, one for one within the area
  (grass, swarms, day/night, Poke Radar, dual-slot, surfing and fishing), so how often
  each shows up stays the same.
* **Trainers' Pokemon**: levels stay; trainers who chose moves get the new Pokemon's
  latest level-up moves.
* **Starters**: three Pokemon that evolve twice in place of Turtwig, Chimchar and Piplup
  (the starter choice names them); your rival and Dawn/Lucas take the other two the same
  way they would have.
* **Similar strength** (on): each Pokemon becomes one with about the same base stat
  total (within 10%, widened until there's a choice).
* **Keep a type** (off): each Pokemon becomes one sharing a type with it, so gym leaders
  keep their theme; the starters stay Grass, Fire and Water.
* **No legendaries** (on).

It changes the new game's own data files (`src/port/randomizer.c`), so the game, the
Gear's *Area* tab and its Pokedex lookup simply show the randomized Pokemon. Everything
comes from the game's files, so Renegade Platinum's changes (stats, types, learnsets) are
used. The game is named with its seed ("Pokemon Platinum (randomized 12345)") and
*Settings > Games > Save the randomizer's log* saves what became what (spoilers). Gifts
and legendary encounters set by events, the Great Marsh's daily Pokemon, Honey trees and
Trophy Garden aren't randomized.

## Following Pokemon

*Settings > Gameplay > Following Pokemon* (on by default): as in HeartGold and
SoulSilver, your first Pokemon that can battle walks behind you on the overworld, into
buildings and caves, and back out. It comes back where it was after a battle or a menu,
and after a warp it steps out behind you. It goes back into its ball on a bike, surfing,
while a partner (Cheryl, Riley...) walks with you, in the Distortion World, the Battle
Tower and while linked up. Talk to it and it turns to you and calls out.

Platinum has overworld sprites for some Pokemon (the starters and their evolutions,
Pikachu, Clefairy, Jigglypuff, Psyduck, Machop, Torchic, Shroomish, Skitty, Pachirisu,
Drifloon, Buneary, Happiny, Croagunk, the lake trio, Cresselia, Darkrai, Shaymin and
Rotom's forms); those walk as themselves. Every other species walks as its party icon.
The follower is never written to the save, so saves stay as the DS's.

## Screens

* **Dual-screen devices (AYN Thor):** top screen on the main panel, bottom screen on
  the lower panel. Touch the lower panel to use the touch screen. Touching it does not
  steal controller focus from the game.
* **Single screen:** the normal libntr layouts (vertical, side by side, large screen).
  Touch the bottom screen area directly.

Turn the second display off with *Settings > Display > Bottom screen on the second
display*. *Swap screens* swaps which screen goes on which panel.

* **Windows and Linux:** *Settings > Display > Bottom screen in its own window* puts the
  bottom screen (with the Gear) in a window of its own; drag it to another monitor and
  it opens there next time (the top window remembers its place too). The top window
  turns 4:3 then, since it shows one screen. *Top screen full screen* and *Bottom
  screen full screen* fill the monitor each window is on; **F11** or **Alt+Enter**
  switches the window you're in. If the top screen goes full screen with the bottom
  window on the same monitor and there's another monitor, the bottom window moves there.

**Widescreen (experimental, off by default):** *Settings > Display > Widescreen* fills
the Thor's 16:9 top panel instead of a 4:3 box on the overworld, with the bottom screen
on the second display (not swapped):

* **Overworld**: the field camera sees more of the map on the left and right,
  unstretched. Text boxes, menus and the location banner stay 4:3 in the middle. The
  next map blocks load in one frame, so running or cycling sideways doesn't show
  unloaded ground at the edges. The Poke Radar keeps its patches while they are anywhere
  on the wider screen.
* **Weather** fills the wide screen too: rain, snow, hail, sand and ash fall across the
  sides (the 4:3 screen's particles repeat there), and fog, sandstorms, clouds and the
  forests' light span the whole width. While the start menu is open, the falling
  particles show only in the middle (its icons would repeat at the left otherwise).
  Dark caves before Flash stay 4:3: the darkness is a circle drawn for the 4:3 screen.
* **Field moves**: the band that crosses the screen when a Pokemon uses Fly, Surf, Cut
  and the other moves spans the whole wide screen: its rings are mirrored at the sides
  and the wind and the Pokemon that cross it continue to the edges. A Gym Leader's
  "VS" banner before a battle does the same: it spans the whole width, with the leader
  and the name where they are. So does the band of the Elite Four's and the Champion's
  "VS" (their portraits stay in the 4:3 middle).
* **Bag, party, Town Map, Fly map and Journal** (including the page that opens when you load a
  save) fill the wide screen (the Journal's pages with entries also have their paper
  again; they showed text on black before): their backgrounds continue to the left and right edges,
  while their lists, text and the map stay in the 4:3 middle. The party screen's background lines and panels are mirrored across the sides. Other menus (Pokedex,
  Pokemon Summary...) still sit in a 4:3 box with black sides.

**Rain** falls from the top of the screen to the bottom and splashes, as on the DS (earlier
builds only showed a few drops near the bottom: each drop stopped on its second frame).
* **Gen 5 battles** (*Settings > Battles > Gen 5 battles*) fill the wide screen: the
  arena is 3D, so its camera sees more of it on the left and right, unstretched. The
  Pokemon, trainers, HP boxes and text stay where they are, in the 4:3 middle.
* **Platinum's own battles** fill the wide screen too: the backdrop is a 256-pixel picture,
  so it is mirrored at both sides, and the HP boxes get a rounded end cap on their outer
  side so that they look like windows floating over it. The Pokemon, bases and text box
  stay in the 4:3 middle.

Other menus and screens stay 4:3.

**3D as the DS draws it:** lit 3D models are shaded the way the DS lights them (towns
at night look brighter and bluer than in earlier builds), and the overworld has the
DS's dark outlines around 3D models and along the screen's edges. *Settings > Display >
DS outlines* turns the outlines off; *Smooth 3D edges* (anti-aliasing) also leaves them
out.

**Enhanced graphics (new, off by default):** *Settings > Display > Time-of-day light* tints
the outdoor world with the light of the hour (warm mornings and evenings, cool nights) and
darkens the corners a little, on top of the game's own lighting. Towns and routes only:
caves, buildings and battles stay as the game draws them. It costs one cheap pass over the
3D picture.

*Settings > Display > Sun shadows* gives the people and Pokemon outdoors a shadow away
from the sun (long in the morning and evening, short at noon, none at night) in place of
their round blob; trees, signs, mailboxes and houses cast shadows too, projected from their real shapes, in place of the ones their models have. *Water reflections* mirrors what stands along the far shore of lakes,
the sea and rivers in the water, with a small ripple. Both keep the art's pixels at any 3D
resolution (the shadows' edges get finer with it, a sprite's shadow keeping its sprite's shape) and are off by default; they work best with a higher *3D resolution* and
*Smooth 3D edges* off (water reflections don't draw with it on).
*Sun highlights* lets walls and roofs catch the sun (a soft glint and sheen in the sun's color,
warmer when it is low) and gives people and Pokemon a thin rim of sunlight on the sun's side; it
keeps the art's texture and outlines and is off by default too.
*Atmosphere* adds a haze over the far side of the screen, in the color of the sky at that
hour (peach at sunrise and sunset, pale blue by day, deep blue at night), and lets the sun's
light scatter in the air near the ground, so shafts of light stand between the shadows of houses
and trees; it is warmer and stronger when the sun is low. *Glow* makes lamps, lit windows and
other bright lights bloom, most at night. Both leave the art's pixels as drawn (the glow and the
light are added on top), work best with a higher *3D resolution* and *Smooth 3D edges* off, and
are off by default.

**Camera tilt:** *Settings > Display > Camera tilt* (Standard, Slightly lower, Lower) lowers the
overworld camera by 6 or 12 degrees, between Platinum's nearly top-down view and Black 2 and White
2's, so a little more of what lies ahead shows and a little less of what is behind. It is only
for the overworld (cut scenes, vistas and battles keep their own camera) and is off by default.

## GBA slot (Pal Park and dual-slot Pokemon)

On a DS Lite, Platinum looks in the GBA slot. *Settings > GBA slot* puts a game there
without one:

* Choose **Ruby, Sapphire, Emerald, FireRed or LeafGreen**, and **Choose a save**: a
  `.sav` from a GBA emulator (mGBA, VBA, RetroArch, ...; 128 KB). The page shows whose
  save it is, the play time and how many Pokemon are in the party and the PC. Importing
  sets the slot to the save's pair of games (Ruby/Sapphire and FireRed/LeafGreen look
  the same in a save: pick the right one of the two).
* **Dual-slot Pokemon**: with the National Pokedex, some grass gets Pokemon from the
  slot's game (the 4% slots), straight away. The Gear's Area tab lists them under *With
  Emerald in the GBA slot*. This works with no save too.
* **Pal Park**: once you have the National Pokedex the main menu offers *Migrate from
  Emerald* (and so on) to send six Pokemon from the save's PC boxes to Pal Park, as on a
  DS. The GBA game has to be in the same language as this one.
* Platinum works on its own copy of the save: the file you picked never changes.
  Migrating takes the Pokemon out of the copy, as from a cartridge; **Export the save**
  to carry on with it in an emulator.

## Texture packs

*Settings > Display > Texture packs* replaces the game's 3D textures (the overworld,
people, battle Pokemon and effects) with PNGs, the way Dolphin does, at any size: HD
textures, fixes, recolours.

* **Save the game's textures** writes each 3D texture as a PNG the first time it's
  drawn, into `textures/dump/CPUE/` in the app's folder (on Android that's
  `Android/data/app.eterna/files/`, reachable from a computer over USB). The
  name is the texture's size, hashes of its data and of the colours it uses, and its
  format: `tex_64x32_1a2b3c4d_5e6f7a8b_3.png`.
* Edit one (keep its name; any size works) and put it in `textures/load/CPUE/`, in any
  folders, or use **Add a pack** to copy a pack's folder in (its PNGs, with their
  folders). **Look again** picks up files added by hand.
* Menus, text and other 2D graphics aren't textures, so they stay as they are.

## 60 FPS

The DS game runs its logic at 30 frames a second. With *60 FPS* on (the default), the
logic runs at 60 while you are walking around the overworld, which makes walking,
biking and scrolling smooth; the speed fixes keep walking, running, biking, turning,
ledge jumps, sprite animations, water/flower animations and map props at their real
speed. Battles, menus, text, events and everything else switch back to the original
30 so they run at their normal speed. Music always keeps its tempo.

*60 FPS in battles and menus too* (*Settings > Gameplay*, or `60FpsEverywhere=true`)
runs the whole game at 60, which makes everything off the
overworld twice as fast. On the overworld everything keeps the DS speed at 60: walking
and biking, animations, map props, weather (rain, snow, sand, fog), footprints and bike
tracks, the surf blob's bob, reflections, the "!" emotes, door-mat arrows, shadows
changing with the time of day, wandering NPCs' pauses, and the Distortion World's
clouds.

## Speed

* **Instant text** and **instant HP/EXP bars** (*Settings > Gameplay*, both on by
  default): what Renegade Platinum's SpeedUp patch does, for any game. Messages appear
  at once up to where they wait for a button; battle bars jump to their new value.
* **Fast-forward**: hold **R2** (or tap **>>** in the Gear's header to switch it on and
  off). *Settings > Controls* sets the speed (2x to 8x, or Max: as fast as the device
  goes; 4x by default), whether the button works while held or switches it on and off,
  and which button it is. `>> 4x` shows in the top-right corner while it's on. Music
  keeps its normal tempo.
* **Battle speed** (*Settings > Controls*: Off, 1.5x, 2x, 3x or 4x; off by default): battles, Platinum's and the Gen 5
  engine's alike, run at this speed all the time, whether fast-forward is on or not. It replaces the fast-forward speed
  while a battle is on (so R2 doesn't go faster in one), and `>> 2x` shows in the corner. Link battles are left alone.
* Battles, menus and other scenes that run at 30 frames a second only draw the frames
  they show (half the drawing). *Settings > Gameplay > Draw every DS frame* draws the
  in-between ones too, should anything flicker.

## Nuzlocke helper

Off by default (*Settings > Gameplay > Nuzlocke*). It keeps the run's books and shows
them on the Gear; it doesn't stop you doing anything:

* Each area's first wild encounter is the one that counts. The battle tab says so
  ("This one counts!"), or what the area's encounter was if it's used up, and the
  Area tab shows the current area's. With the *dupes clause* (on), species you have
  already caught don't count; with the *shiny clause* (on), shinies never count and
  can always be caught.
* Pokemon that faint are dead: dimmed with a cross in Party, and listed with where they
  fell in the Trainer tab, with the run's count of areas caught and missed. *Send
  fainted Pokemon to the PC* (off) takes them out of the party after each battle, as
  long as someone is left.
* The books are kept beside the save slot (`save_slotN.nuzlocke`); *Start a new run*
  clears them.

## Game clock

The game reads the device's clock, as a DS reads its own. *Settings > Gameplay > Clock*
runs it up to 23 hours ahead or behind and up to 6 days ahead, e.g. for night-time
encounters and evolutions, or a weekday's event, without touching the device's clock.
The page shows the day and time the game sees. It is a plain offset: the clock keeps
running and the game does not see it as changed.

## Field moves without HMs

Both games (HeartGold, SoulSilver and their hacks have Whirlpool where Platinum has Defog).
On by default (*Settings > Gameplay > Field moves without HMs*). Once an HM is in your
bag, and you have the badge the game asks for, its move works without teaching it to
anyone: walk up to a tree, rock, boulder, rocky wall, water or waterfall and press A as
usual. A Pokemon in your party that could learn the move does it (the first one that
isn't an Egg if none could), with the usual message and cut-in. Fly (and the others,
where they can be used) shows in that Pokemon's menu in the party screen. Owning the HM
is what keeps the story in order: places the game blocks until you have a move are
opened by the same HM as before.

*Settings > Gameplay > Field moves without badges* (off by default) also drops the badge
each field move needs, with or without HMs: a cheat, since it can take you past the
story's order. Story events that check for a badge still do.
