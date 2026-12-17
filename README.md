# OpenStellar7

An unofficial, portable C++17/SDL2 reimplementation of Stellar 7 using
player-supplied original data. The project includes an original-presentation
player, an enhanced player and an experimental OpenXR cockpit.

You need the original game resources. OpenStellar7 creates its own settings
and high scores. Playing requires no emulator or reverse-engineering tools.

## What does Enhanced change?

**The original seven-level campaign is shared across modes.** Enhanced and
OpenXR keep the same missions, enemy waves, guardians, weapons, abilities
and difficulty rules. Switching to chase view or the VR cockpit keeps the
same steering, hitboxes and damage rules.

- **Cockpit and chase views.** Press F9 to switch views. Enhanced adds
  higher-resolution rendering, smoother motion, ground shadows and clearer
  effects for weapons and explosions.
- **Interactive briefings.** Inspect animated enemy models before a mission.
  Rotate, tilt, pan and zoom, or expand a model with Tab.
- **Display and controls.** F12 opens Enhanced settings for display, camera,
  effects, audio, keyboard and gamepad. F10 opens the original game preferences.
  Use + and - to adjust game speed without changing audio pitch.
- **Experimental OpenXR.** Look around an enclosed 3D cockpit with
  head tracking, stereo depth, ground detail and lighting.

We aim to preserve DOS gameplay. Timing and simulation fixes can still
affect a playthrough. For example, RC.3 corrects when a newly fired shot
first moves in Level 1, which can change when it hits. The native player
defaults to 25 simulation updates per second. Exact DOS timing remains
a work in progress.

## Gameplay showcase

**OpenXR cockpit and chase view** (42 seconds)

https://github.com/user-attachments/assets/14c46685-d0b6-463d-9f58-98a7f0220471

Scripted head movement shows the experimental XR cockpit, followed by
simultaneous cockpit and chase views of the same gameplay run.
[Download the full-resolution 1080p60 recording](media/OpenStellar7-OpenXR-and-chase.mp4).

**Enhanced rendering vs. original DOS** (10 seconds)

https://github.com/user-attachments/assets/39c7d487-372a-4c3f-83a0-f83d8171432e

Separate Level 1 runs show the original and enhanced cockpits side by side.
[Download the 60 fps recording with both audio tracks](media/OpenStellar7-high-res-vs-DOS.mp4).

## Download and play

[Download 0.1.0-rc.3](https://github.com/jckhng/OpenStellar7/releases/tag/v0.1.0-rc.3)
or [build from source](BUILDING.md). Each platform ZIP includes Enhanced
desktop and experimental OpenXR. The original-presentation player is
available as a separate source build. See the [release notes](CHANGELOG.md).

1. Extract the ZIP and open the `Stellar7` folder.
2. Create `datafile` beside the executable and put the 20 supported original
   `.RES` files inside. You can also pass `--data-dir PATH` to the launcher.
3. Start the desktop player or launch XR with a configured OpenXR runtime.

| Platform | Desktop | Experimental XR |
| --- | --- | --- |
| Windows x64 | `Play.cmd` | `Play-XR.cmd` |
| Ubuntu 24.04 x86_64 | `./Play.sh` | `./Play-XR.sh` |

Windows bundles SDL2 and uses a static C++ runtime. Use `Play-safe.cmd` to
disable controller discovery. Linux uses system SDL2 and C++ libraries.
If needed, run `chmod +x stellar7 Play.sh Play-XR.sh` after extraction.
Linux XR requires OpenGL 3.3+, EGL and a runtime supporting
`XR_KHR_opengl_enable` and `XR_MNDX_egl_enable`.

Use `stellar7 --supported-data` (`stellar7.exe` on Windows) to identify the
supported resource edition. Original executables and saves are not required.

## Build from source

See [BUILDING.md](BUILDING.md). Compile from `reimpl/`, then place your original
resources in `datafile/` beside the installed executable or pass
`--data-dir PATH`. `--supported-data` prints the required files and supported
hashes; `--verify-install` checks data, writable saves and adjacent gameplay.

The executable is currently named `stellar7`. Windows installs include `Play.cmd`;
Linux installs include `Play.sh`. Saves/settings use a writable platform profile.
`--user-dir PATH` chooses a separate profile. Original source data is not modified.
High scores/preferences persist; mid-campaign save/resume is not implemented.

## Modes and controls

Arrows drive, Space fires, Tab cycles abilities and Enter activates one.
Enhanced also accepts W/A/D for driving. F9 switches cockpit and chase
views, F10 opens game preferences and F12 opens Enhanced options.

In F12, use the arrow keys or D-pad to navigate and Enter or A to select.
Click a slider or use Left and Right to adjust it. Escape or B goes back.
Choose Keyboard or Gamepad → Buttons to reassign a control. Delete, Y
or right-click clears it. Defaults resets only that device after confirmation.
Press Escape to cancel an assignment, or Back and Start together on a gamepad.

In the Enhanced desktop briefing, use Page Up/Down to browse dossiers.
Drag a visible model to turn and tilt it, right-drag to pan, and scroll to zoom.
Double-click to reset, press Space to pause or resume rotation, or press Tab
to expand the model. Escape returns from the expanded view to the dossier.
The camera stays above the model. The Skimmer, Guardian and Warplink
keep animating even when you pause rotation.

Both SDL builds support Z (4x zoom), P (pause),
F2 (both audio channels), Alt+S/M (sounds/music), Alt+J/D (joystick/mouse),
and Alt+C (joystick calibration). Escape asks to abort the mission; Alt+Q asks
to quit. Both confirmations default to No; use Up/Down then Enter/Space.
P, Enter or Space resumes pause after release. Enhanced also accepts plain Q
for quit. Escape, P, Q, Z and F2 are reserved keyboard shortcuts in Enhanced.
XR: F8 seated recenter. Keep the game focused for keyboard input.
See [docs/CONTROLLERS.md](docs/CONTROLLERS.md) for Xbox/XInput and Pico controls, launchers
and the controller acceptance checklist. Text entry still requires a keyboard.

The original-presentation build uses indexed graphics and preserves
animation quirks such as the four-pose Level 3 minion walk. Enhanced
shows all eight poses. Rendering more frames per second does not speed
up the simulation.

## Status

RC.3 is a prerelease for wider testing. Automated Easy, Standard and Hard
runs complete all seven levels, reach the ending and high-score hall, and
start a new game. Easy also exercises death and Continue. A full human
playthrough is still pending. See the [test record](docs/TESTING.md) for
coverage and the physical playtest checklist. Earlier headset feedback
came from a Pico 4 through SteamVR on Windows. RC.3 has not been
playtested in a headset.

A moving sandsled can still be present when the Level 1 guardian arrives.
The final enemy and the guardian delivery craft can spawn in the same
update. We reproduced this in a controlled DOS run and a separate
OpenStellar7 playthrough with scripted inputs.

Developer guidance covers runtime ownership, contributing and publication.
See [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md).

## Known limitations

- Original CPU/device timing has bounded recovered domains, not global fidelity.
  The explicit native speed control does not recover missing CPU work.
  Enhanced/XR title pacing adds a one-second minimum display; original loading-time
  costs and exact full-intro timing remain unrecovered.
- Physical campaign playthroughs, controller calibration and a separate
  clean-machine Windows install require additional sign-off.
- Some unsupported provenance/state domains still reject explicitly. A reached
  rejection/crash on an ordinary supported route is a release-blocking defect.
- Speech clarity, physical input latency, perceived speed, focus/quit behavior and
  long-session stability require human checks; headless results cannot certify them.
- Enhanced hardware rendering retains a software fallback. The cause of an earlier
  whole-machine lockup was not conclusively established.
- XR is experimental: controller actions have automated coverage but need live
  Pico/SteamVR validation. XR scene interpolation is incomplete; authored
  cockpit/world scale and comfort need headset validation.
- Enhanced on Windows enables XInput by default. `Play-gamepad.cmd` selects
  windowed gamepad mode. Real-device mapping and hotplug checks are open.
- Mid-campaign save/load is not implemented; writable persistence covers settings
  and high scores. macOS and PortMaster builds are not yet qualified.

## License and credits

Developed with [DOS RE Harness](https://github.com/jckhng/dos-re-harness).

The source code and documentation are licensed under the [MIT License](LICENSE).
See [NOTICE.md](NOTICE.md) for third-party licences and original-game rights.

Stellar 7 and its original artwork, audio and trademarks belong to their
respective rights holders.
