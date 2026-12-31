![Certified vibecoded slop: a man grilling Superstar Saga cartridges, keyboard under his arm](docs/banner.webp)

# Beanport

**A native port of *Mario & Luigi: Superstar Saga*** (Game Boy Advance, 2003): no emulator, and room on the screen
for both brothers.

> [!IMPORTANT]
> **This is a work in progress.** Bots have finished the game, but the first human playthrough is only about 25% in and
> still turns up a moderate number of things to fix, which get fixed as it goes. Nothing in it has been game-breaking
> so far. If you'd rather have it polished, come back later. If you play now, [tell us what you find](#say-something)
> and grab new versions as they come.

![Six widescreen scenes: the Dragohoho fight, Little Fungitown, a cave with a waterfall, Beanbean Town, a beach and an oasis](docs/screenshots.webp)

*All in widescreen, at 427x240. The original shows 240x160 of it.*

**Supported platforms**

- **PC:** Windows, 64-bit.
- **Wii**

How well each one is tested is under [Tested so far](#tested-so-far). More are [planned](#planned).

There is **no game in here**: apart from the pictures on this page, no ROM, graphics, music or text. You bring your
own copy, and the port reads everything from it.

## Playing

You need the European ROM, `Mario & Luigi - Superstar Saga (Europe) (En,Fr,De,Es,It)`, SHA-1
`fa2314c2fbe0db1ab17175f8be7cceb0ab084efc`. No other version works, however nicely you ask.

The downloads are under [Releases](../../releases), or [build it yourself](#building).

**On PC,** put the ROM next to `mlss.exe` and `SDL3.dll`, and start `mlss.exe`.

| Game Boy | Keyboard | Gamepad |
|---|---|---|
| D-pad | arrow keys | D-pad or left stick |
| A, B | X, Z | right, bottom face button |
| L, R | A, S | shoulders or triggers |
| Start, Select | Enter, Backspace | Start, Back |
| *hold to skip a cutscene* | Tab | left face button |

F11 is full screen, and `mlss.ini` can change the buttons. Your save lies next to the ROM as a `.sav`. If there is
only a `.srm` from an emulator, the game carries on from that and leaves the file alone.

**On the Wii,** make a folder `apps/mlss` on the SD card with the ROM as `mlss.gba` and the program as `boot.dol`, and
start it from the Homebrew Channel. The save is `mlss.sav` in the same folder; one from the PC works there too, and the
other way round.

| Game Boy | Remote, sideways | Remote and Nunchuk | Classic, GameCube |
|---|---|---|---|
| D-pad | D-pad | D-pad or stick | D-pad or stick |
| A, B | 2, 1 | A, B | A, B |
| L, R | B, A | C, Z | L, R |
| Start, Select | +, - | +, - | +, - or Start, Z |
| *hold to skip a cutscene* | A and B | 1 | X |

HOME, or Y on a GameCube controller, pauses the game and opens a small menu: go on, back to the title screen, or exit
to the Homebrew Channel. The console's reset button exits at once. With the line `timer = on` in
`mlss.ini`, the Wii shows how long its frames take: the average and the slowest of the last second in milliseconds
(16.7 is the limit), then all pictures left out so far. When you leave, `timer.txt` has every second of it.

If something looks wrong, or the game ever crashes or hangs, see [Stability](#stability).

## What's new

Nearly everything here is a setting in the game's own options menu (L and R turn the pages) or in `mlss.ini`, which
appears next to the program. It can be set back to how it was in 2003. The Wii has most of it; what it lacks is
marked "PC only".

### Picture

- **Widescreen** ("View"): the game shows more of the world instead of stretching it, in sizes from the original
  240x160, the default, up to 560x240. "Auto" picks one that fits your window; the Wii goes up to 427x240. Rooms,
  battles, the mine cart, title and credits fill it with their own graphics. Around a room smaller than the view, its
  scenery goes on where that fits; elsewhere there is a darker mirror image, a plain colour or black. Enemies that
  walk off the original's screen fade out there and fade in when they return. Most minigames get a softened copy of
  themselves around them. Underneath, the game still works on its old screen, so cameras,
  enemies and timing are the original's.

  **Everything beyond the original's screen is experimental** and may be rough in places: it was never meant to be
  seen, and some of it is our own patchwork. "240x160" shows exactly what the original did.
- **Scaling** (PC only): "Sharp", the default, fills the window and blends only the edges between pixels. "Whole"
  allows only whole multiples, for perfectly even pixels and a border. "Smooth" blends everything.
- **Colors:** the game has two sets of them. "Handheld", the default, is the brighter one made for the GBA's unlit
  screen, and "TV" the one it kept for the Game Boy Player. "LCD" (PC only) shows the first roughly as the GBA's
  screen did.
- **Smooth motion** (PC only, off by default): on a screen faster than 60 Hz, extra pictures are drawn between two
  frames of the game, with camera, backgrounds and characters moved part of the way. For rooms and battles in a
  view larger than the original's. The game itself stays at its 60, it costs up to a frame of delay, and on a 60 Hz
  screen it does nothing.
- **In step with the screen** (PC only): the GBA drew 59.73 pictures a second. On a screen with 60 or a multiple of
  it, the game runs that half a percent faster, so that no picture stays twice as long as the others.
- **TV margin** (off by default): moves text, icons and battle displays in by up to 10%, for TVs that cut off the
  edges. Needs a view larger than the original's.

### Sound

- **Volume:** music and effects have their own, in steps of 10%.
- **Mixer:** the GBA mixed its samples in 8 bits at about 16 kHz, which is where the hiss and crunch come from.
  "Clean", the default, plays the same notes from the same samples, but mixes them with 24 bits and gives out 16. The
  four Game Boy channels are made for the rate they come out at, so high notes bring no false ones along. On
  PC it mixes straight at the rate of your sound device, up to 384 kHz, and follows when you switch devices
  (`sound_rate` in `mlss.ini` sets a fixed one); on the Wii at 48 kHz. "Original" mixes as the GBA did.
- **Instruments:** how the gaps between a sample's points are filled when it is played at another pitch. "Raw", the
  default, leaves the steps in, as the game mostly did. "Linear" and "Sinc" smooth them out; "Sinc" keeps more
  of the treble.

### Playing

- **Less delay:** a picture is shown as soon as the game has made it, not a frame (17 ms) later as on the console.
  A missed jump is now officially your fault. `input_lag = original` brings the excuse back.
- **Fast actions** (off by default): text appears at once, though pauses that belong to the dialogue stay. Holding A
  runs through a conversation; a choice still waits for a press of its own. It also runs through the results of a
  battle. A level up gets to the bonus in about three seconds instead of seven and goes on by itself after it. The
  pointer in a battle no longer takes its time to reach an enemy, saving takes less than a second instead of ten, and
  the game starts right at the title. When you are done buying in a shop, the shopkeeper lets you go without asking
  what else you want. New Bros. Attacks start at level 3 instead of 1; those you already have stay as you set them.
- **Skipping cutscenes:** hold the skip button and a cutscene runs silently at 16 times its speed, until you can
  act again or are asked something. Nothing is left out, so the story can't break.
- **Autosave** (off by default): saves to the slot you are playing, once per room and again after a battle, as soon
  as both brothers stand still together and nothing is going on. It holds what a save block would. On PC, the first
  one of a session keeps your previous save as `.sav.bak`.
- **Quality of life** (off by default): small conveniences.
  - When Luigi is hammered into the ground and Mario stands in front of him, Mario turns see-through. The same goes for
    Luigi in front of a Mario who was hammered small.
  - After a Bros. Attack that hits more than once, the total damage is shown.
  - At a level up, a small star marks each stat whose bonus roulette has the best numbers. They depend on how far a
    stat is behind, which the game never mentions.
- **Bug fixes** (off by default, they have tenure):
  - Fades of sound effects and of the music's tempo take their time instead of jumping to the end.
  - The pause menu can show 99 hours. The original says 00.
  - An item that raises a stat of your choice also works while one brother is away.
  - Raised BP stop at 999.
  - A jump pressed in the same frame in which an M or L block (or any other script) lets go of the brothers counts.
  - The POW block in *Mario Bros.* is drawn whole where the level wraps around.

  Crashes are fixed either way.

### Extras

- **Left on the cartridge:** an older mine cart game that nothing in the finished game starts, and the developers'
  debug menu. Both open from the options.
- **Sound test:** all 50 songs and 354 effects. A song goes on playing in the options and on the title screen.
- ***Mario Bros.*** is here as well, for one player.

## Planned

**Platforms**

- Linux
- Nintendo DS
- Nintendo 3DS
- Nintendo Switch
- GameCube
- Wii U

**Features**

- [RetroAchievements](https://retroachievements.org)

## Tested so far

| | By bots | By a human |
|---|---|---|
| **PC** | the whole story, side content, every room and battle | full playthrough in progress |
| **Wii** | the whole story, in an emulator | in progress on a real Wii with a 4:3 tube TV |

**Human playthrough on PC**, updated as it goes:

`▓▓▓▓▓░░░░░░░░░░░░░░░` about 25%: in the middle of Chucklehuck Woods, on the first visit (2026-12-30)

So the bots have seen the credits, but no human has yet. Each session of this playthrough still finds a moderate number
of things to fix, and they are fixed before it goes on. So far none was game-breaking: mostly how things look, sound
and feel, which bots have no opinion on. Expect more of the same in the parts it hasn't reached.

## Stability

What the bots did:

- **The story,** from a new game to the credits: almost 16 hours of recorded play, with generously boosted stats. It
  plays identically on PC and on the Wii version in an emulator, checked every 100 frames. A speedrun without
  glitches also plays through on PC.
- **Side content:** the beanlets, the beanstones, the minigames and about a hundred optional blocks, beans and
  scenes. A few corners are still unvisited.
- **Everything at random:** all 512 rooms and all 187 battles with random buttons, then billions of frames from
  moments all over the story. Every crash found on the way was fixed, even where the original has the same mistake.
  A few freezes that the original should have as well, and that take very odd timing, are known and still there.

New versions have to play the same recordings again and end up in the same place.

If something still goes wrong, the PC version notices crashes and hangs and says so. Every session leaves a file in
the folder `reports` with your settings, your save and every button you pressed in the game, so that we can play it
again and watch it break. The newest 50 are kept, they stay on your PC unless you send one, and new problems will
be fixed as soon as possible. If something only looks wrong, press F9 there and then: the picture flashes, and the
file remembers the moment. [Open an issue](../../issues) and attach the newest file.

## Say something

[Issues](../../issues) are open for anything: bugs, feature requests, questions, a room that looks odd, a platform you
miss, or just how it runs for you. There is no form to fill in and no idea too small. A report from a real Wii is worth
its weight in beans. Just please don't post the ROM or ask for one.

## Building

**For PC**, on Windows, in an [MSYS2](https://www.msys2.org) UCRT64 shell, with SDL3's development files for
MinGW from [its releases](https://github.com/libsdl-org/SDL/releases):

```sh
sh tools/setup_windows.sh                                  # once, a few minutes
export SDL=/path/to/SDL3/x86_64-w64-mingw32
python3 tools/port/configure.py
ninja -f build/port/build.ninja                            # build/port/mlss.exe
cp $SDL/bin/SDL3.dll build/port/
```

**For the Wii**, the same with devkitPPC and libogc from devkitPro:

```sh
export DEVKITPRO=/path/to/devkitPro
python3 tools/port/configure.py wii
ninja -f build/wii/build.ninja                             # build/wii/mlss.dol
```

It follows the console's own settings: 240p on a 4:3 TV, 480i on a wide one, 480p with component cables. On a
50 Hz TV the game still runs at full speed. "TV Mode" in the options menu overrides that. GameCube controller,
Classic Controller, Wii Remote held sideways, and Remote with Nunchuk are all in there.

**The original ROM** still comes out of the same code, byte for byte. That is how we know that nothing was
broken on the way: put your ROM here as `baserom.gba`, then `python3 configure.py && ninja`.

**Tests:** `tests/replay/run.py pc` or `wii` plays recordings of the whole game and compares every step of the way.
`tests/bot/run.py` plays by itself and looks for crashes. `tests/replay/report.py` plays a session from `reports`
again. They all explain themselves in their first lines. The recordings aren't here, as they are of little use without
the game.

## Who made this

The port was written by Claude, Anthropic's AI, with a human who said what it should become and then sensibly
went to do something else.

It stands on the [Superstar Saga decompilation](https://github.com/JohnSoellnerDev/mlss-decomp), which turned the
cartridge back into readable code. Without it there would be nothing here to port. That work in turn thanks
[pret](https://github.com/pret) for the compiler. [CONTRIBUTING.md](CONTRIBUTING.md) and
[docs/matching.md](docs/matching.md) come from there too.

## Licence

What was written for this port is under the [MIT licence](LICENSE), which lists what that is. The decompiled code has no
licence of its own, so it isn't ours to put under one.

The game belongs to Nintendo and AlphaDream. This project belongs to neither of them and has nothing to do with them.
