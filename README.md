# FS2D Open Skies

A 3D flight simulator for the PS Vita with a PS1 look: chunky low-poly planes and hills, wobbly textures,
shaky corners and dithered colours. You fly from inside a cockpit you can touch, or pick a cinematic camera.

- First-person cockpits for every plane. Tap switches, buttons, knobs and levers on the touch screen: they move,
  click and change the plane (lights, park brake, flaps, gear, throttle, autopilot, fuel pump and more).
  Light planes have round dials; the jets have screens.
- Cameras: cockpit, chase, wing, tower, fly-by, orbit and a cinematic camera that cuts between shots on its own.
  Tap CAM or press SELECT to change. The right stick looks around.

- Fly 7 planes, from a little two-seat prop plane to a giant jumbo jet.
- An endless world that is made up as you fly: hills, mountains, islands, and big oceans between continents.
- Airports everywhere: grass strips, regional airports and big international ones.
- Take jobs at airport terminals (passengers, cargo and mail) and deliver them to earn money and points.
  Points unlock the bigger planes in the hangar.
- Get out and walk around airports in first person, and walk through the cabin of an airliner while the autopilot flies.
- Fuel: every plane burns fuel. Buy more at the fuel pump.
- Autopilot on every plane. With the autopilot on you can speed up time (up to x64) for long trips.
- Weather that changes as you fly (clouds, rain, fog and thunderstorms) and a full day and night cycle.
- Sound: engines that change with power (piston, turboprop and jet), wind, rain and thunder, cabin and airport
  sounds, footsteps, landing gear, touchdowns, the stall horn, the autopilot chime, a cash sound for deliveries,
  and title music. All made with ElevenLabs.
- Settings for graphics (view distance, trees, clouds, rain, stars, lights, PS1 wobble and shake, dithering),
  day length, weather, units, controls, and sound effects and music volume.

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
| Left stick | pull back to raise the nose, push to lower it, left/right to bank |
| D-pad up/down | also moves the nose |
| D-pad left/right | rudder (and steering on the ground) |
| R / L | more / less power |
| X (hold) | brakes on the ground |
| Square | flaps |
| Circle | landing gear up / down |
| Right stick | look around |
| Triangle | autopilot on / off. With it on, D-pad sets height and heading, L / R set the speed |
| SELECT, or tap CAM | change camera |
| Tap TIME | speed up time (autopilot on, well above the ground) |
| START | menu |
| Touch the cockpit | use switches, buttons, knobs and levers (hold a knob or the throttle to keep turning it) |
| Tap WALK / MAP / MENU | get out and walk, world map, menu |

Light planes start with the parking brake on: tap the PARK handle (or press X) to let it go.

| Walking | |
|---|---|
| Left stick | walk (hold R to run) |
| Right stick | look around |
| Circle | jump |
| X | use what is in front of you: terminal (jobs), fuel pump, hangar, or get back in the plane |

In an airliner on autopilot, tap WALK to get up and walk through the cabin. Tap SEAT to go back.

**Take-off:** release the park brake, full power, flaps 1, and gently pull back once you pass take-off speed.
**Landing:** flaps 3, gear down, low power, keep the nose slightly up and touch down softly. Hold X to brake.

## How it is built

- `src/` is the game, in C. `plat_vita.c` is the only Vita-specific file (it uses vita2d and the Vita's audio output).
- The 3D is drawn by our own small software renderer (`src/r3d.c`) at 480x272, which is the PS1 look, and spread
  over the Vita's CPU cores. `scene.c` draws the world, `model.c` the planes and cabins, `cockpit.c` the cockpits,
  `view.c` the cameras.
- `snd/` holds the sounds as small .ogg files. `src/audio.c` mixes them, using
  [stb_vorbis](https://github.com/nothings/stb) (public domain, `src/stb_vorbis.c`) to decode them.
- `tests/` runs the same game on a normal computer: a robot pilot flies every plane, lands, walks
  around and opens every menu, and saves screenshots. Run it with `make -C tests && ./tests/fs2d_test shots`.
- GitHub Actions builds `fs2d.vpk` on every push. Pushes to `main` publish a numbered release;
  other branches update the **preview** pre-release.
- To build it yourself, install [VitaSDK](https://vitasdk.org) and run
  `cmake -S . -B build && cmake --build build`.
