# Naval Combat Operations

A WWII naval battle game for the Nintendo 64, built with [libdragon](https://github.com/DragonMinded/libdragon) (preview branch, OpenGL). By Xenocide21, built with AI assistance (Claude).

## Alpha 0.1

- One 10 km x 10 km sea with seven islands and a marked map edge
- HMS King George V (10 x 14-inch guns in A quad, B twin and Y quad turrets) vs Bismarck (8 x 15-inch guns in Anton, Bruno, Caesar and Dora)
- Engine telegraph from Full Astern to Full Ahead, rudder, island grounding
- Main battery: turrets train toward your gun bearing within their firing arcs, barrels elevate, shells fly real arcs with dispersion and flight time
- Secondary battery: aims itself at the enemy when in range
- 10 zoom levels: levels 1 to 3 are chase views, 4 to 10 are a large round scope from the bridge that looks where your guns will land
- Bullet cam: when a salvo will hit, the camera rides the shell in, then holds on the impact for two seconds
- 1 player vs an AI Bismarck, or 2 players in split screen: player 2 presses Start on the title screen to join and command Bismarck

## Controls

| Input | Action |
| --- | --- |
| Control stick left/right | Rudder |
| D-pad up/down | Engine telegraph up/down |
| B | All stop |
| C-left / C-right | Train the main guns |
| C-up / C-down | Raise / lower gun elevation (sets range) |
| A | Fire main battery (turrets marked RDY) |
| Z | Fire secondary battery |
| R / L | Zoom level up / down |
| Start | Start game, pause |

HUD: `BRG` gun bearing from the bow, `EL` elevation, `RNG` where shells will land, `TGT` range to the enemy, and each main turret as `RDY` (loaded and on bearing), `TRN` (still training) or seconds left to reload.

## Building

1. Install the libdragon toolchain and the libdragon **preview** branch, and set `N64_INST` to the install path.
2. Run `make` in this folder. The ROM is `naval.z64`.

Recommended for testing: Ares, or real hardware via a flash cart. libdragon's OpenGL output needs an accurate RDP, so older high-level emulator plugins may draw it wrong.
