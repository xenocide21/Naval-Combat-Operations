# Trailer tools

These scripts make the game trailer from real game footage. They record
the game in the NetCart reference emulator, write an original score with
the game's own synth instruments, and cut everything together at 1080p30.
The output is a video, which is not committed.

## Build the test ROMs

The `TRAILER=1` hooks exist only in test builds; a normal build doesn't
have them.

```bash
make AUTOTEST=1 TRAILER=1 PCLASS=5 ROMNAME=naval_tr BUILD_DIR=build_tr
make TRAILER=1 ROMNAME=naval_trnet BUILD_DIR=build_trnet
make AUTOTEST=1 TRAILER=1 CLOSE=1 PCLASS=2 ROMNAME=naval_tr_torp BUILD_DIR=build_tr_torp
make AUTOTEST=1 TRAILER=1 SUB=1 PCLASS=4 ROMNAME=naval_tr_sub BUILD_DIR=build_tr_sub
make AUTOTEST=1 TRAILER=1 AIR=1 PCLASS=3 ROMNAME=naval_tr_air BUILD_DIR=build_tr_air
```

The recorder sets these hooks through RAM (`src/render.c`):

| Hook | What it does |
|---|---|
| `trailer_cam` | Cinematic camera: framed on a ship, or a fixed eye in the world |
| `trailer_hud` | Hides the HUD |
| `trailer_tscale` | Slow motion |
| `trailer_dist_km` | How far apart the fleets start |
| `trailer_fleet` | Ships per side |
| `trailer_fire` | Scripted Z presses |
| `trailer_demo` | In a NetCart game, the demo player drives each console's ship |
| `trailer_pad` | Log of the demo player's buttons, for the controls panel |
| `trailer_info` | Per-ship positions, shots, hits and hit points, for finding the action |

In a TRAILER build the frame time is fixed, so every take replays the same
battle from power-on, whatever the camera does. Save states can't be used:
the core's state load crashes.

## Record

Run these from an output folder, which needs `takes/`, `x/` and `net/`.
`NETCART` is the N64-NetCart checkout, used for the reference core, its
ESP32 model and the simulated Wi-Fi.

| Script | What it records |
|---|---|
| `takes.py all` | The single-player takes in `takes.py`, through `rec.js` and the shot script `s_cam.js` |
| `x/*` | Game-camera takes of the torpedo, submarine and carrier builds: `s_cam.js` with `DIST=0 CAM='[[0,{"mode":0}]]'` |
| `rec_net.js` | Four consoles with NetCarts in one simulated room. Each console makes a captain, console 1 hosts and the others join, everyone picks a ship and the demo player fights. Each console's screen and sound are recorded separately. |

`rec_net.js` is run as
`node rec_net.js <core n64.js> naval_trnet.z64 net build_trnet/naval_trnet.elf`.

To find the battle's events (salvos, hits, sinkings) for planning shots,
use `analyze.py` and `events.py`.

## Score and edit

- `music.py` writes `audio/score.wav`: 88 s at 120 BPM in D minor, built on
  the menu theme's opening motif, with `tools/gen_audio.py`'s instruments.
- `edit.py` holds the cut (its `S` list), the captions, the gameplay demo's
  controls panel (lit by the recorded presses), the NetCart card and grid,
  and the title. It mixes the score with the game's own sound and renders
  `trailer.mp4`.
- `edit.py --still T...` renders single frames to check.
