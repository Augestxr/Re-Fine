# Known issues

## High frame rates

- The short hair pieces and the chest physics still update 30 times per second and are blended between
  updates.
- Cloth has not been checked in every song, and not every song has been checked at high frame rates.
- At 60 fps a few frames still arrive unevenly.
- With V-Sync on, a frame rate that does not divide the monitor's refresh rate (120 on a 180 Hz screen, for
  example) looks uneven. Use `display` instead.
- `display` only reads the main monitor, so it can pick the wrong rate when the window is on another one.

## Controllers

Vibration, remapping and double stars have not been fully tested on physical controllers.

## Hardware and installation

- Testing has been limited to a few PCs. Machines with little memory have not been tried.
- Install paths with non-ASCII characters have not been tried.
- The disk space the build needs (around 10 GB) is an estimate that has not been measured on a clean system.
