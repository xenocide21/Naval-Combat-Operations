# itch.io page: Naval Combat Operations

Settings and text for the game's itch.io page. itch.io's description is an
HTML block: paste [description.html](description.html) into the Description box
(in its HTML view, `<>`). Page: https://xenocide21.itch.io/naval-combat-operations

## Settings

| Field | Value |
| --- | --- |
| Title | Naval Combat Operations |
| Short description | WWII naval battles for the Nintendo 64, with online play through NetCart |
| Classification | Games |
| Kind of project | Downloadable |
| Release status | In development |
| Genre | Simulation (and the tag strategy) |
| Tags | n64, nintendo-64, homebrew, world-war-ii, naval, ships, multiplayer, online, local-multiplayer, split-screen, retro, historical |
| Platforms | Windows, Linux, macOS (mark the uploads) |
| Uploads | `NavalCombatOperations-alpha-0.10.1-windows.zip` (Windows), `NavalCombatOperations-alpha-0.10.1-linux.tar.gz` (Linux), `NavalCombatOperations-alpha-0.10.1-mac-intel.zip` (macOS; display name: for Intel Macs, macOS 12 or newer, UNTESTED), and the bare `NavalCombatOperations.z64` (no platform; for flash carts and other emulators); `Naval Combat Operations - Players Manual.pdf` (no platform; type: book or document) |
| Trailer | `trailer/NavalCombatOperations_trailer.mp4`, uploaded to YouTube; itch.io takes a YouTube or Vimeo link |
| Multiplayer | Local (up to 4, split screen) and online (2 to 4) |
| Inputs | Keyboard, Xbox controller, Gamepad (any) |
| Community | Comments |
| Content | Not adult content |

## Cover and screenshots

- **Cover:** `images/cover-630x500.png`, or `cover.png` for sharp screens. `python3 itch/cover.py [out dir]` writes `cover.png` (1260x1000)
  and `cover-630x500.png` (itch.io's size): the title scene, the logo and
  "WWII naval battles for the Nintendo 64 / Online play with NetCart".
- **Screenshots** (`images/01-…` to `11-…`, 1280x960, upload in this order): title screen; Bismarck
  burning under fire; gunnery with the HUD (King George V, on fire); King
  George V straddled; Fletcher's torpedo attack; a submarine's torpedo spread;
  Ship Select; the Pacific campaign; a briefing (Scapa Flow); the Dashboard;
  the battle report. All are real frames from the NetCart reference emulator:
  the battles from the TRAILER test builds (`tools/trailer/s_still.js`, with
  the trailer's camera hooks), the menus from the release ROM driven by
  scripted button presses (`tools/trailer/s_menu.js`). They are 640x240
  frames doubled to 4:3 in whole pixels.

## For the next version

1. Raise `VERSION_LINE` in `src/menu.c` and the version in `MANUAL.md`, `itch/README.txt`, `itch/package.sh` and `itch/description.html`; add it to `CHANGELOG.md`
2. `make`, and copy the ROM to `builds/NavalCombatOperations.z64`. Keep that name: NetCart Desktop names the save after it
3. `python3 manual/build.py`
4. `itch/package.sh …` (its first lines say how), and upload the files, then the description, then `devlog.md` as a devlog post

If a player confirms the game on a real console, say so in `description.html`, `README.txt` and `MANUAL.md`, which now say that there is no report yet.
