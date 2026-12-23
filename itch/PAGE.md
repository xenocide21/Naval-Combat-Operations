# itch.io page: Naval Combat Operations

Settings and text for the game's itch.io page. itch.io's description is an
HTML block: paste **description.html** into the Description box (in its HTML
view). The description below is the same text, for reading; keep the two in
step when either changes.

## Settings

| Field | Value |
| --- | --- |
| Title | Naval Combat Operations |
| Short description | WWII naval battles for the Nintendo 64, with online play through NetCart |
| Classification | Games |
| Kind of project | Downloadable |
| Release status | In development (Alpha 0.10) |
| Genre | Strategy (or Action) |
| Tags | n64, nintendo-64, homebrew, world-war-ii, naval, ships, multiplayer, online, local-multiplayer, split-screen, retro, historical |
| Platforms | Windows, Linux (mark the uploads) |
| Uploads | `NavalCombatOperations-alpha-0.10-windows.zip` (Windows), `NavalCombatOperations-alpha-0.10-linux.tar.gz` (Linux), and the bare `NavalCombatOperations.z64` (no platform; for flash carts and other emulators) |
| Trailer | `trailer/NavalCombatOperations_trailer.mp4`, uploaded to YouTube; itch.io takes a YouTube or Vimeo link |
| Multiplayer | Local (up to 4, split screen) and online (2 to 4) |
| Inputs | Keyboard, Xbox controller, Gamepad (any) |
| Community | Comments |
| Content | Not adult content |

## Cover and screenshots

- **Cover:** `python3 itch/cover.py [out dir]` writes `cover.png` (1260x1000)
  and `cover-630x500.png` (itch.io's size): the title scene, the logo and
  "WWII naval battles for the Nintendo 64 / Online play with NetCart".
- **Screenshots** (1280x960, upload in this order): title screen; Bismarck
  burning under fire; gunnery with the HUD (King George V, on fire); King
  George V straddled; Fletcher's torpedo attack; a submarine's torpedo spread;
  Ship Select; the Pacific campaign; a briefing (Scapa Flow); the Dashboard;
  the battle report. All are real frames from the NetCart reference emulator:
  the battles from the TRAILER test builds (`tools/trailer/s_still.js`, with
  the trailer's camera hooks), the menus from the release ROM driven by
  scripted button presses (`tools/trailer/s_menu.js`). They are 640x240
  frames doubled to 4:3 in whole pixels.

## Description

**Command a warship of the Second World War, on the Nintendo 64.**

Naval Combat Operations is a naval battle game for the N64, with real ships
and real battles: battleships, cruisers, destroyers, submarines and
carriers of Britain, the United States, Germany and Japan, built to their
real guns, armour and speed.

**Rated T (Teen, 13+) for Violence.** Ships fire on, burn and sink each
other, with their crews aboard. No blood or gore. A self-assigned rating in
the ESRB style, not a rating by the ESRB.

### What's in it

- **Campaign:** fourteen real battles on maps of the real places, seven
  in the Atlantic and seven in the Pacific: the River Plate, the Denmark
  Strait, Bismarck's last battle, the North Cape, Midway, Savo Island,
  Surigao Strait, off Samar, Ten-Go and more. Play either side. Each battle
  has the history as it happened, and the ending as it might have been.
- **Gunnery by hand:** aim each salvo by bearing and range, gun by gun,
  with secondary batteries, torpedoes, depth charges and air strikes.
- **Submarines and carriers:** dive, hunt and evade; launch strikes and
  combat air patrols from the full map.
- **Captains:** three saved captains, each with credits, a fleet, a
  service record, historical refits and crew training.
- **Multiplayer:** up to 4 players in split screen, or 2 to 4 online.

### Online play with NetCart

NetCart is an open design for online play on the N64: an adapter for the
cartridge port, its specification, a reference emulator and NetCart
Desktop, all MIT licensed. Naval Combat Operations is the first game made
for it. The downloads come with **NetCart Desktop**: start it, choose
**Host online game** or **Join online game**, and meet in the game's
NETCART menu.

**Make your own NetCart game:** everything you need, from the spec to the
emulator, is at
[github.com/xenocide21/N64-NetCart](https://github.com/xenocide21/N64-NetCart).
The game's own source is at
[github.com/xenocide21/naval-combat-operations](https://github.com/xenocide21/naval-combat-operations).

### Downloads

- **Windows** and **Linux** (x86-64): the game with NetCart Desktop. Unzip
  and run *Play Naval Combat Operations.bat* (Windows) or *play.sh* (Linux).
- **ROM only** (`.z64`): for a real N64 with a flash cart (save type SRAM
  256K) or another accurate emulator such as Ares.

**Windows will ask whether you trust it.** NetCart Desktop is not
code-signed, so the first time you run it SmartScreen says "Windows protected
your PC": click **More info**, then **Run anyway**. Allow it through the
firewall when asked, for online play. Some antivirus programs flag unsigned
apps they haven't seen before; if yours blocks NetCart Desktop, add an
exception for the game's folder. Its full source is on GitHub.

Keyboard and gamepad both work; the controls are in README.txt, and the
full manual is MANUAL.md.

### Credits

By Xenocide21, built with AI assistance (Claude). Made with libdragon.
NetCart Desktop runs the mupen64plus-nx core from Orion's emulator build
(Angrylion, CXD4, GLideN64) in Electron.
