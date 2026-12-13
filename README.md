<!-- Top banner slot. Own art only, no game assets or official logos. Upload the image through GitHub's
     web editor and uncomment:
<img src="BANNER_URL" alt="Re:Fine" width="100%">
-->

# Re:Fine

Re:Fine is a native Windows port of *Hatsune Miku: Project DIVA F* for the PS3, built by statically recompiling
the game's executable. It is a fan project with no connection to SEGA or Crypton Future Media. The repository
does not contain any game files, firmware, keys or assets, and the build never downloads them. You need your own
copy of the disc.

## How it works

The PS3 executable (BLUS31319, USA, version 01.00) is translated ahead of time into C and C++ with
[ps3recomp](https://github.com/sp00nznet/ps3recomp). This covers the PPU code and the SPU programs. The output is
compiled with clang-cl and linked against a runtime that takes the place of the console: memory, threads, file
system, audio, video decoding, input and the RSX graphics chip. RSX command streams are turned into Vulkan calls
at run time, with Direct3D 12 as a fallback. The game's shaders are converted on first use and cached on disk.

Nothing emulates the CPU. What runs is the original game code, compiled as a regular x64 program on your machine
from your own disc. The translated code is created during the build and is never stored in this repository. The
repository holds everything around it: patches to ps3recomp, hooks into specific game functions, the settings
menu, and the scripts that lift, build and test the port.

The game is playable from start to finish.

## Frame rate

On the PS3 the game logic advances 30 times per second. Re:Fine keeps that logic as it is and draws extra frames
in between, placing the camera and the characters where they would be at that moment in the song. The game runs
at its normal speed at any frame rate. The default is 60. The settings menu has presets up to 360 plus an
unlimited mode, and `refine.ini` accepts any value from 30 to 1000, `unlimited`, or `display` to follow the main
monitor's refresh rate.

Note judgement and audio stay on the audio clock, as on the console. At 30 fps the port runs the game unchanged.
Every high frame rate fix has its own `REFINE_*` environment variable that turns it off.

## Requirements

- Windows 10 or 11, 64-bit
- A GPU with Vulkan support, or Direct3D 12
- The disc BLUS31319 version 01.00 with no update applied, extracted to a folder that contains `PS3_GAME`
- [RPCS3](https://rpcs3.net/) with its firmware installed, used once to decrypt `EBOOT.BIN`
  (Utilities > Decrypt PS3 Binaries). Re:Fine has no decryption code of its own.

The game is compiled on your PC as part of the install. On the development machine (Ryzen 5 5600G) the compile
step alone takes about six minutes using every thread. Expect it to need around 10 GB of disk space, although
that figure has not been measured on a clean system.

## Installing

No release has been published yet. Until there is one, build the installer from this repository:

```powershell
powershell -ExecutionPolicy Bypass -File tools\installer\build_setup.ps1 -Version <x.y.z>
```

This writes `dist\ReFineSetup-<x.y.z>\`, which contains the sources and tools but no compiled game. Run
`ReFineSetup.exe` and choose your game folder. The installer looks for LLVM, Python 3.9 or newer and the Visual
Studio C++ Build Tools, and offers to download any that are missing from their official sources. LLVM and Python
are checked against pinned SHA-256 hashes and the Build Tools against Microsoft's signature, which needs one
administrator prompt. It then uses your RPCS3 to decrypt the executable, lifts the PPU and SPU code, and compiles
`ReFine.exe` into the install folder. The full steps are in [docs/INSTALLER.md](docs/INSTALLER.md).

When you uninstall, it asks whether to keep your saves and settings.

## Building from source

You need Git, PowerShell 5.1, Python 3.9 or newer, LLVM (clang-cl), CMake and the Visual Studio Build Tools with
the C++ workload.

```powershell
git clone https://github.com/Augestxr/Re-Fine.git
cd Re-Fine
git submodule update --init external/ps3recomp
powershell -ExecutionPolicy Bypass -File tools\apply_patches.ps1
powershell -ExecutionPolicy Bypass -File tools\fetch_ffmpeg.ps1
powershell -ExecutionPolicy Bypass -File tools\fetch_sdl3.ps1
powershell -ExecutionPolicy Bypass -File tools\fetch_rmlui.ps1
powershell -ExecutionPolicy Bypass -File tools\fetch_vulkan.ps1
```

`apply_patches.ps1` resets ps3recomp to its pinned commit and applies everything in `patches\`. Each fetch
script checks its download against a pinned SHA-256. Next, put your decrypted executable at `game\EBOOT.elf`
and run the lift and the build:

```powershell
powershell -ExecutionPolicy Bypass -File tools\lift.ps1
powershell -ExecutionPolicy Bypass -File tools\lift_spu.ps1
powershell -ExecutionPolicy Bypass -File tools\build.ps1 -InlineMem
```

The result is `build\ReFine.exe`. If you leave out `-InlineMem` you get a development build that compiles faster
and runs slower, which is handy when you are only changing `src\`. `build.ps1` looks for clang-cl in
`REFINE_LLVM_BIN` and then in `C:\Program Files\LLVM\bin`.

To check a build, `tools\smoke.ps1` boots the game, plays part of a song and prints the exit code, any unresolved
imports, shader failures and frame pacing. More detail is in [docs/BUILD.md](docs/BUILD.md).

## Playing

F1 opens the port's menu at any time. On a controller you can hold SELECT for half a second, or press the
touchpad on PS4 and PS5 pads. The menu has display mode, renderer, internal resolution from 360p to 2160p, frame
rate, anisotropic filtering, sharpening, audio output and volume, and controller settings including remapping
and stick dead zones. The game takes keyboard input, controllers through SDL3, and the mouse in its menus.

Some additions are off by default: a judgement offset with an on-screen timing display, skipping the intro
movie, save backups, F12 screenshots, muting in the background, Discord Rich Presence, and unlocking every song,
module and item. The hold sound, which plays a sustained tone made from a sound on your disc while you hold a
note, is on by default and can be turned off under Audio.

Settings live in `%LOCALAPPDATA%\ReFine\refine.ini`. Saves and logs are kept in the same folder, and nothing is
written next to the executable.

## Mods

A mod is a folder inside `mods\` next to the executable. It holds a `mod.ini` (title, author, version,
description, game and priority) and a `rom\` folder laid out like the disc's `PS3_GAME\USRDIR`. When the game
opens a file, the first enabled mod that provides it wins, ordered by priority and then by folder name. Mods are
turned on and off in the Mods tab, and changes take effect after a restart.

## Known issues

- Above 30 fps the short hair pieces and the chest physics still update 30 times per second and are blended
  between updates. Cloth has not been checked in every song, and not every song has been checked at high frame
  rates.
- At 60 fps a few frames still arrive unevenly. With V-Sync on, a frame rate that does not divide the monitor's
  refresh rate (120 on a 180 Hz screen, for example) looks uneven. Use `display` instead.
- `display` only reads the main monitor, so it can pick the wrong rate if the window is on another one.
- Vibration, remapping and double stars have not been fully tested on physical controllers.
- Testing has been limited to a few PCs. Machines with little memory and install paths with non-ASCII
  characters have not been tried.

## Repository layout

- `src/` is the port's own code: game hooks, timing and interpolation, input, mods and the settings menu
  (`src/port_menu`, built with RmlUi).
- `patches/` holds numbered patches applied on top of ps3recomp, which is pinned as a submodule in `external/`.
- `config/` lists the function hooks and instruction patches the lifter applies, identified by address and hash.
- `tools/` has the lift, build, test and measurement scripts, and the installer.
- `third_party/` contains bundled libraries and fonts with their licenses.
- `docs/` covers building, the installer and video decoding.

## Contributing

Generated code is never edited by hand. Fixes go in `src/`, in `config/`, or in a new numbered patch under
`patches/`, followed by a rebuild. Nothing from the game can go into git: no executables, firmware, assets,
logs, captures or saves. `tools\install_hooks.ps1` installs a pre-commit hook that rejects those files. RPCS3 is
GPL-2.0 and is only used to compare behaviour, so do not copy its code into this repository.

## License

Re:Fine's own code is released under the [MIT License](LICENSE). Third-party code and its licenses are listed in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

The port is built on [ps3recomp](https://github.com/sp00nznet/ps3recomp) (MIT) and adapts fixes from
[ico-recomp](https://github.com/feanor-noldorin/ico-recomp) and
[JonathanDC64's fork of ps3recomp](https://github.com/JonathanDC64/ps3recomp). It uses SDL3, FFmpeg (LGPL-3.0,
as separate DLLs), RmlUi, FreeType, the DirectX Shader Compiler, Vulkan-Headers and stb, and the fonts Inter,
Barlow, Chakra Petch, Delagothic One and IBM Plex Mono (SIL OFL 1.1). Hatsune Miku and Project DIVA are
trademarks of their respective owners.
