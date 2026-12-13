<div align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="res/logo-dark.png">
    <img src="res/logo-light.png" alt="Re:Fine" width="640">
  </picture>

  <p align="center">
    English
    •
    <a href="README.es.md">Español</a>
  </p>
</div>

# Overview

Re:Fine is a native PC port of *Hatsune Miku: Project DIVA F* for the PS3, built by static recompilation.

The game's PPU code and SPU programs are translated ahead of time into C++ with
[ps3recomp](https://github.com/sp00nznet/ps3recomp) and compiled into a Windows executable. A runtime takes the
place of the console's system libraries, and RSX graphics are translated to Vulkan, with Direct3D 12 as a
fallback. The original game logic runs unchanged; Re:Fine adds what the PS3 version could not do, such as
arbitrary frame rates, higher internal resolutions and modern controller support.

> [!NOTE]
> Re:Fine is in active development. Part of the work exists only in the local development tree and has not been
> published to this repository yet. See [Development status](#development-status).

# Setup

> [!IMPORTANT]
> Re:Fine does *not* provide any copyrighted assets, firmware or keys, and it contains no decryption code. You
> must provide your own copy of the original game.

> [!IMPORTANT]
> Re:Fine requires Windows 10 or 11 (x64) and a GPU with Vulkan or Direct3D 12 support. It has been tested on
> few machines so far.

### 1. Dump your game

Re:Fine supports the North American disc, BLUS31319 version 01.00, without updates. Dump it to a folder that
contains `PS3_GAME`. The [RPCS3 quickstart guide](https://rpcs3.net/quickstart) explains how.

You also need [RPCS3](https://rpcs3.net/) with its firmware installed. The installer uses it once to decrypt
`EBOOT.BIN`.

### 2. Install Re:Fine

No release has been published yet. The installer can be built from this repository with
`tools\installer\build_setup.ps1`, as described in [docs/INSTALLER.md](docs/INSTALLER.md). It translates and
compiles the game on your PC, which takes several minutes.

Press F1 in game to open the settings menu. Options, file locations and mod support are covered in
[docs/CONFIGURATION.md](docs/CONFIGURATION.md).

# Building

To build Re:Fine from source, read the [build instructions](docs/BUILD.md).

Contributions are welcome. Generated code is never edited by hand, and nothing from the game may be committed;
the full rules are in the build instructions.

Re:Fine is developed with the help of AI coding assistants.

# Development status

Available in this repository:

- *Project DIVA F* playable from start to finish
- Any frame rate from 30 to 1000, unlimited, or matched to the display; at 30 fps the game runs unchanged
- Vulkan and Direct3D 12 renderers, internal resolution up to 2160p
- Settings menu, controller support through SDL3, and file replacement mods
- An installer that builds the game on the user's PC

Implemented locally and not yet published:

- *Project DIVA F 2nd* as a second executable, chosen from a launcher
- Songs and charts from *Mega Mix+* mods, with their videos and separate score records
- Installing mods by dropping an archive or folder on the game window
- A redesigned launcher and settings menu

Planned:

- More consistent frame pacing and lower memory use
- Support for lower-end PCs
- A first public release
- Linux and Steam Deck

Current limitations are listed in [docs/KNOWN_ISSUES.md](docs/KNOWN_ISSUES.md).

# Credits

Re:Fine is built on [ps3recomp](https://github.com/sp00nznet/ps3recomp) and adapts fixes from
[ico-recomp](https://github.com/feanor-noldorin/ico-recomp) and
[JonathanDC64's fork of ps3recomp](https://github.com/JonathanDC64/ps3recomp).
[RPCS3](https://rpcs3.net/) served as a behavioral reference; none of its code is included. Third-party
libraries and fonts are listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

Re:Fine's own code is released under the [MIT License](LICENSE). It is a fan project with no affiliation with
SEGA or Crypton Future Media. Hatsune Miku and Project DIVA are trademarks of their respective owners.
