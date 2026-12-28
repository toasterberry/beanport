<!-- The sticker goes here: ![](...) -->

# Superstar Saga, for PC and Wii

*Mario & Luigi: Superstar Saga* (Game Boy Advance, 2003) as a program of its own: no emulator, and room on
the screen for both brothers. The PC version is playable. The Wii version plays the whole game too, but so far
only in an emulator, which rather misses the point.

There is **no game in here**: no ROM, graphics, music or text. You bring your own copy, and the port reads
everything from it.

## Playing

You need the European ROM, `Mario & Luigi - Superstar Saga (Europe) (En,Fr,De,Es,It)`, SHA-1
`fa2314c2fbe0db1ab17175f8be7cceb0ab084efc`. No other version works, however nicely you ask.

Put it next to `mlss.exe` and `SDL3.dll`, and start `mlss.exe`. There is no download yet, so
[build it](#building) first.

| Game Boy | Keyboard | Gamepad |
|---|---|---|
| D-pad | arrow keys | D-pad or left stick |
| A, B | X, Z | right, bottom face button |
| L, R | A, S | shoulders or triggers |
| Start, Select | Enter, Backspace | Start, Back |
| *hold to skip a cutscene* | Tab | left face button |

F11 is full screen. Your save lies next to the ROM as a `.sav`. If there is only a `.srm` from an emulator, the
game carries on from that and leaves the file alone.

If the game ever crashes or hangs, the newest file in the folder `reports` says where. It also holds your save and
every key you pressed, so that the whole session can be played again, mistakes included.

## What's new

- **Widescreen:** rooms, battles and the mine cart fill the whole window. The game itself doesn't notice, so
  enemies, cameras and jumps behave as they always did.
- **Smooth motion** on screens faster than 60 Hz, if you turn it on. The game still runs at its own 60.
- **Text at your speed**, and cutscenes you have seen before can be skipped.
- **Better sound**, mixed at full quality from the game's own samples. Or the original's, crunch included.
- **Less delay** between button and picture than on the Game Boy, so a missed jump is now officially your fault.
- **The colours the game kept for TVs**, or those for the Game Boy, or how they looked on its screen. With
  scanlines if you miss those.
- **Autosave**, for people who trust themselves less than Luigi does.
- **Bug fixes** for a few mistakes of the original, if you turn them on. They had tenure, so they stay by default.
- **What was left on the cartridge:** an older mine cart game that nothing started, the debug menu and a sound test.
- *Mario Bros.* is here as well, for one player.

It is all in the game's options menu (L and R turn the pages). Keys and the finer things are in `mlss.ini`,
which appears next to the program. Nearly everything can be set back to how it was in 2003.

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

The ROM goes to `sd:/apps/mlss/mlss.gba`.

It follows the console's own settings: 240p on a 4:3 TV, 480i on a wide one, 480p with component cables. On a
50 Hz TV the game still runs at full speed. "TV Mode" in the options menu overrides that. GameCube controller,
Classic Controller, Wii Remote held sideways, and Remote with Nunchuk are all in there, waiting for
somebody to try them on a real Wii.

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

The game belongs to Nintendo and AlphaDream. This project belongs to neither of them and has nothing to do with them.
