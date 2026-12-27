<div align="center">

# Environmental Station Alpha for PSP

[Get started](#get-started) · [Steam saves](#steam-saves) · [Controls](#controls) · [What's different](#whats-different) · [Build guide](BUILD.md) · [Русский](README.ru.md)

</div>

Explore the station on a PSP. This unofficial port turns your own legacy Windows copy of *Environmental Station Alpha* into a native PSP application. The builder runs on your computer and creates a folder you can copy straight to a Memory Stick.

> [!IMPORTANT]
> You need [Environmental Station Alpha on Steam](https://store.steampowered.com/app/350070/). The repository contains the builder, engine adapters and patches. Your copy supplies the levels, graphics, dialogue, sound and music. Keep the generated package private.

## Get started

1. Get the [legacy Windows release from Steam](BUILD.md#steam-copy). The current Windows release uses a different format.
2. Follow the [one-time setup](BUILD.md#one-time-setup) on your Mac.
3. From this repository, run the commands below. Replace the example path with the folder containing the EXE.

```sh
python3 build.py --check "/path/to/ESA"
python3 build.py "/path/to/ESA"
```

4. Copy **the entire `CHOWDREN` folder** from `build/ESA-PSP/PSP/GAME/` into `PSP/GAME/` on a homebrew-capable PSP. Launch the game from the Game menu.

## Steam saves

Bring your PC progress with you. To convert saves without rebuilding, install Python 3 and Pillow and run this from the repository folder.

```sh
python3 build.py --saves "/path/to/MMFApplications"
```

The output goes to `build/Imported/save/MMFApplications/`. **Already playing on PSP?** [Merge with a PSP backup](BUILD.md#steam-saves) before copying files. Add `--saves` to a full build to put your saves in the unpacked folder. The ZIP excludes saves.

## Controls

| PSP | Default action |
| --- | --- |
| D-pad or analog stick | Move and aim |
| × | Jump, confirm |
| □ | Shoot |
| ○ | Interact, cancel in menus |
| R | Hookshot |
| △ | Dash |
| SELECT | Map |
| Hold L + R during gameplay | Open the alphabet for letter puzzles |

At a teleporter, press ○, move the cursor onto a revealed station with the D-pad and press ×. To cancel, release ○ and press it again. In the alphabet, select letters with the D-pad, enter them with × and release the shoulder buttons to close it.

## What's different

- The PSP options menu supports remapping, stick dead zone, scaling and sound settings.
- The renderer keeps the 160 × 128 game canvas. Choose Pixel, Fit or Stretch.
- Saving can briefly pause the game. Unchanged map files are skipped.

## Status

Isolated tests cover room loading, interactions, boss transitions and teleporting. A complete playthrough on hardware is still unverified. For a useful bug report, include your PSP model, room coordinates, buttons pressed and what happened. Please keep game files and saves out of public issues.

## How it works

The builder reads the Windows executable as data, translates Fusion events through [Anaconda and Chowdren](https://github.com/fnmwolf/Anaconda), packs rooms and audio locally, then compiles a PSP executable with [PSPDEV](https://github.com/pspdev/pspdev). It checks the MIPS payload, required symbols, package files and ZIP integrity. No game executable is launched during the build.

[Build details and troubleshooting](BUILD.md) · [Upstream GPLv3 text](patches/COPYING.txt)

Environmental Station Alpha belongs to its respective creators. This fan project is independent of the game's developers and publisher.
