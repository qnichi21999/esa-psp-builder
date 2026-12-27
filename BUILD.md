# Build and install

The tested host is an Apple Silicon Mac. The builder uses Python 3 for packaging and a separate PyPy 2.7 interpreter for the legacy Fusion reader. You only need Python 3 and Pillow for [save conversion](#steam-saves). Windows and Linux hosts have not been tested.

## Steam copy

Use the legacy Windows release from a Steam account that owns [Environmental Station Alpha](https://store.steampowered.com/app/350070/). The local reference files matched the Steam manifest below. Availability depends on Steam and your account.

| Input | Expected value |
| --- | --- |
| App | `350070` |
| Depot | `350071` |
| Manifest | `6718298598737953408` |
| EXE SHA-256 | `db8443a5a533ff140395c86bd057f3afdfc3b55a0736281eed5c51533e3dfb25` |

If you already have this depot, skip the download. Otherwise open `steam://open/console` in the Steam client and enter the following in the Steam console.

```text
download_depot 350070 350071 6718298598737953408
```

Use the download directory printed by Steam. Keep it outside the repository. The folder should contain all three entries below.

```text
depot_350071/
├── Environmental Station Alpha.exe
├── Data/
└── In-game music/
```

Check the directory with Python 3 before setting up the toolchain. This reads the EXE and 302 data files locally. The builder rejects a different release or modified data.

```sh
python3 build.py --check "/path/to/depot_350071"
```

## One-time setup

Clone the builder and open its directory.

```sh
git clone https://github.com/qnichi21999/esa-psp-builder.git
cd esa-psp-builder
python3 -m venv .venv
source .venv/bin/activate
python3 -m pip install -r requirements.txt
```

For a full game build, install the Xcode command line tools, Git, Make, FFmpeg and the following two dependencies.

- [PSPDEV](https://github.com/pspdev/pspdev/releases) with PSPSDK, libogg, libvorbis and libvorbisfile. The reference build used PSP GCC 15.2.0. Check that `psp/lib/libvorbisfile.a` is present.
- [PyPy 2.7](https://downloads.python.org/pypy/) for your Mac architecture. The reference build used PyPy 7.3.23. Use a dedicated interpreter for these legacy dependencies.

Set the two paths to the locations of your unpacked tools. Keep these environment variables set in each new shell.

```sh
export PSPDEV="$HOME/toolchains/pspdev"
export PYPY2="$HOME/toolchains/pypy2/bin/pypy"
"$PYPY2" -m ensurepip
"$PYPY2" -m pip install -r requirements-pypy2.txt
python3 build.py --setup
```

The first setup fetches [Anaconda/Chowdren at a pinned revision](https://github.com/fnmwolf/Anaconda/tree/9b00bb4227cc3ddd6f7baefe06120368bd7226e9), applies [the PSP patch](patches/anaconda.patch) and compiles the reader in `vendor/anaconda`. The upstream license is included in [COPYING.txt](patches/COPYING.txt). No Windows runtime, recovered MFA or emulator is required.

## Build

```sh
python3 build.py "/path/to/depot_350071"
python3 build.py --verify
```

The build produces `build/ESA-PSP.zip`, an unpacked installation folder and a checksum manifest. Verification checks the 304 installed package files against `build/ESA-PSP/build.json`. The builder does not touch the Memory Stick. It leaves out optional Steam library artwork, so the PSP menu icon can differ from other builds.

For a new installation copy `build/ESA-PSP/PSP/GAME/CHOWDREN/` to `PSP/GAME/CHOWDREN/` on the PSP. Keep `Assets.dat`, `Data/` and `In-game music/` beside `EBOOT.PBP`. Back up any existing save folder before updating.

## Steam saves

Use the directory containing `ESA_save.lar`, `Map1.arr`, `LMap1.arr` and the matching map pairs for any other occupied slots. On Windows check `%APPDATA%\\MMFApplications`. In a CrossOver bottle check `drive_c/users/<user>/AppData/Roaming/MMFApplications`. Close the game before copying its files.

**Convert saves only** with Python 3 and Pillow. No compiler or game installation is required for this step.

```sh
python3 build.py --saves "/path/to/MMFApplications"
```

**Keep existing PSP progress** by copying the PSP's entire `save/` folder to a separate backup on your computer. Use that copy as the merge source. Choose one Steam slot with `--slot 1`, `--slot 2` or `--slot 3`, or omit the option to import all occupied slots.

```sh
python3 build.py --saves "/path/to/MMFApplications" --merge-from "/path/to/backup/save" --slot 1
```

The importer keeps occupied PSP slots and assigns Steam saves to free slots. It prints each assignment and stops if there is insufficient space. Shared numeric unlock flags retain their higher values. Each pair of PNG maps is converted to PSP bit masks. PC controls and settings are excluded.

Copy the **contents** of `build/Imported/save/MMFApplications/` into `PSP/GAME/CHOWDREN/save/MMFApplications/` on the PSP. Keep other files in place. The new `ESA_save.lar` contains every imported slot. Copying an unmerged file over an existing save will replace your slot list.

**Build and import together** by adding the same options to the build command.

```sh
python3 build.py "/path/to/depot_350071" --saves "/path/to/MMFApplications"
```

With a game build the converted saves go directly into the unpacked installation folder. The ZIP always excludes saves. Neither input folder is modified.

## Troubleshooting

| Symptom | Check |
| --- | --- |
| Unsupported EXE | Check the manifest above. Renaming a modern EXE does not convert it. |
| Missing map | Use a matched copy of the slot file and both map sizes from the same PC. |
| Output already exists | Move the previous `build/ESA-PSP/` and `build/ESA-PSP.zip` or `build/Imported/` to a safe location before retrying. |
| Pillow fails under PyPy | Install JPEG and zlib development files. On macOS, make sure your compiler can find the SDK headers and libraries. |
| Export failed | Check `build/export.log` locally. Keep logs and generated files private. |
| Patch fails after an update | Move `vendor/anaconda/` aside and rerun `python3 build.py --setup`. |

For local tests run `python3 -m unittest discover -s tests`. The fixtures use generated data only.
