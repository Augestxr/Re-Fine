# Configuration

## Settings menu

F1 opens the port's menu at any time. On a controller, hold SELECT for half a second or press the touchpad on
PS4 and PS5 pads.

The menu covers display mode, renderer, internal resolution (360p to 2160p), frame rate, anisotropic
filtering, sharpening, output resampling, audio device and volume, and controller settings, including
remapping, stick dead zones and star thresholds. Keyboard input always works; controllers go through SDL3, and
the mouse can be used in the game's menus.

These additions are off by default:

- Judgement offset, with an on-screen timing display
- Skipping the intro movie
- Save backups
- F12 screenshots, saved as PNG to your Pictures folder
- Muting while the window is in the background
- Discord Rich Presence
- Unlocking every song, module and item

The hold sound, a sustained sound made from a sound on your disc that plays while you hold a note, is on by
default and can be turned off under Audio.

## Frame rate

On the PS3 the game logic advances 30 times per second. Re:Fine keeps that logic as it is and draws extra
frames in between, placing the camera and the characters where they would be at that moment in the song, so the
game keeps its normal speed at any frame rate. Note judgement and audio stay on the audio clock, as on the
console. At 30 fps nothing is changed.

The default is 60. The menu offers presets up to 360 and an unlimited mode. `fps_target` in `refine.ini`
accepts any value from 30 to 1000, `unlimited`, or `display` to follow the main monitor's refresh rate.

Each high frame rate fix has its own `REFINE_*` environment variable that turns it off and restores the
original behaviour.

## Files

Everything the port writes goes to `%LOCALAPPDATA%\ReFine`. Nothing is written next to the executable.

- `refine.ini` holds the settings. Close the game before editing it by hand.
- `hdd0\` holds the game's saves.
- `logs\refine.out.log` and `logs\refine.err.log` are the logs of the last session. The previous session's
  logs are kept as `refine.anterior.*.log`.

## Mods

A mod is a folder inside `mods\`, next to the executable, with this layout:

```
mods\
  <folder>\
    mod.ini
    rom\...
```

`mod.ini` has a `[mod]` section with `title`, `author`, `version`, `description`, `game` and `priority`. An empty
`game` means the mod applies to any game. `rom\` mirrors the disc's `PS3_GAME\USRDIR`.

When the game opens a file, the first enabled mod that provides it is used, ordered by priority (highest
first) and then by folder name. Mods are turned on and off in the Mods tab, and changes take effect after a
restart. Setting `REFINE_MODS_DIR` uses another folder, and `REFINE_MODS_LOG=1` prints each redirected path
once.

## Performance

On the development PC (Ryzen 5 5600G, RTX 3060), a song uses about 730 MB of RAM and the main thread uses less
than a fifth of one CPU core at 60 fps. These are single measurements on one machine.
