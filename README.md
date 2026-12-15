# FS2D Open Skies

A side-scrolling flight simulator for the PS Vita, drawn with simple vector shapes.

- Fly 7 planes, from a little two-seat prop plane to a giant jumbo jet.
- An endless world that is made up as you fly: hills, mountains, islands, and big oceans between continents.
- Airports everywhere: grass strips, regional airports and big international ones.
- Take jobs at airport terminals (passengers, cargo and mail) and deliver them to earn money and points.
  Points unlock the bigger planes in the hangar.
- Get out and walk around airports, and walk through the cabin of an airliner while the autopilot flies.
- Fuel: every plane burns fuel. Buy more at the fuel pump.
- Autopilot on every plane. With the autopilot on you can speed up time (up to x64) for long trips.
- Weather that changes as you fly (clouds, rain, fog and thunderstorms) and a full day and night cycle.
- Sound: engines that change with power (piston, turboprop and jet), wind, rain and thunder, cabin and airport
  sounds, footsteps, landing gear, touchdowns, the stall horn, the autopilot chime, a cash sound for deliveries,
  and title music. All made with ElevenLabs.
- Settings for graphics (terrain detail, clouds, rain, stars, city lights, scenery), day length, weather, units,
  controls, and sound effects and music volume.

## Installing straight from GitHub on the Vita

Once this repository is public, the newest VitaDrop can download the game without a phone:
open **VitaDrop**, press **SELECT**, pick `erinthegato/fs2d`, press **X**, then press **SQUARE** to open VitaShell,
go to `ux0:data/VitaDrop/`, select **fs2d.vpk** and press **X** to install.

## Installing on your Vita with VitaDrop

Your Vita needs HENkaku/Ensō with VitaShell, and [VitaDrop](https://github.com/erinthegato/VitaDrop) installed.

1. On your phone, open this repository on GitHub and tap **Releases**.
   (This repository is private, so you need to be signed in to GitHub in your phone's browser.)
2. Open the newest release (or **preview** for the newest test build) and download **fs2d.vpk**.
3. On the Vita, open **VitaDrop**. Scan the QR code it shows with your phone's camera.
4. On the page that opens, choose **fs2d.vpk** from your downloads and send it.
5. On the Vita, open **VitaShell**, go to `ux0:data/VitaDrop/`, select **fs2d.vpk** and press **X** to install.
6. Start **FS2D Open Skies** from the home screen.

Your saved game and settings are kept in `ux0:data/FS2D/`.

## Controls

| Flying | |
|---|---|
| Left stick (or D-pad up/down) | pull back to raise the nose, push to lower it |
| R / L | more / less power |
| X (hold) | brakes on the ground |
| Square | flaps (0 to 3) |
| Circle | landing gear up / down |
| D-pad left/right, or flick the right stick | turn around |
| Right stick up/down | zoom |
| Triangle | autopilot on / off. With it on, D-pad up/down sets the height and left/right the speed |
| SELECT | speed up time (autopilot on, well above the ground) |
| START | menu |
| Touch WALK / MAP / MENU | get out and walk, world map, menu |

| Walking | |
|---|---|
| Left stick | walk (hold R to run) |
| Circle | jump |
| X | use the terminal (jobs), fuel pump, hangar, or get back in the plane |

**Take-off:** hold R for full power, press Square once (flaps 1), and gently pull back once you pass take-off speed.
**Landing:** flaps 3, gear down, low power, keep the nose slightly up and touch down softly. Hold X to brake.

## How it is built

- `src/` is the game, in C. `plat_vita.c` is the only Vita-specific file (it uses vita2d and the Vita's audio output).
- `snd/` holds the sounds as small .ogg files. `src/audio.c` mixes them, using
  [stb_vorbis](https://github.com/nothings/stb) (public domain, `src/stb_vorbis.c`) to decode them.
- `tests/` runs the same game on a normal computer: a robot pilot flies every plane, lands, walks
  around and opens every menu, and saves screenshots. Run it with `make -C tests && ./tests/fs2d_test shots`.
- GitHub Actions builds `fs2d.vpk` on every push. Pushes to `main` publish a numbered release;
  other branches update the **preview** pre-release.
- To build it yourself, install [VitaSDK](https://vitasdk.org) and run
  `cmake -S . -B build && cmake --build build`.
