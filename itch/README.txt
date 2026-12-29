NAVAL COMBAT OPERATIONS  -  Alpha 0.10.1
A WWII naval battle game for the Nintendo 64, by Xenocide21
Rated T (Teen, 13+) for Violence. Self-rated, ESRB style; not rated by the ESRB.

------------------------------------------------------------------------
PLAYING
------------------------------------------------------------------------
This download has the game's N64 ROM and NetCart Desktop, an N64 emulator
with NetCart online play, set up to start the game.

  Windows:  double-click "Play Naval Combat Operations.bat"
  Linux:    run ./play.sh   (x86-64; if it closes at once, see below)
  Mac:      UNTESTED, see MAC below   (Intel, macOS 12 or newer)

MAC (UNTESTED): this game has not been tried on a real Mac yet. Please tell
us in a comment on the itch.io page how it runs on yours.
Requirements:
  - macOS 12 Monterey or newer
  - an Intel processor. A Mac with an Apple processor may run it through
    Rosetta; that is untested too
  - for full speed, graphics with Metal (System Report > Graphics/Displays
    shows it). Without Metal it plays on the slower core, which may be too
    slow on old Macs
  - about 400 MB of free disk space
The first time:
  1. Right-click "NetCart Desktop" and choose Open, then Open again. The app
     has no Apple signature, so macOS blocks a normal double-click.
     From macOS 15: double-click it once, then go to System Settings,
     Privacy & Security, and click Open Anyway.
  2. Click "Choose ROM..." and pick NavalCombatOperations.z64 from this
     folder. The app remembers it: next time, open it and press Start.

WINDOWS WARNINGS: NetCart Desktop is not code-signed (signing certificates
cost money), so Windows will ask whether you trust it the first time:
  - SmartScreen ("Windows protected your PC"): click More info, then
    Run anyway.
  - Windows Firewall, when you host or join online: allow it, or online
    play cannot connect.
  - Some antivirus programs flag unsigned apps they haven't seen before.
    If yours blocks or quarantines NetCart Desktop, add an exception for
    the folder you unzipped the game into.
The app's full source is public (see below) if you want to check it.

NetCart Desktop opens with the game chosen. Press Start, and pick:
  Play offline       - the game on its own: Quick Play, Campaign,
                       split screen for up to 4 players
  Host online game   - others join you over the internet (UDP port 6464);
                       then NETCART > HOST A GAME in the game's menu
  Join online game   - type the host's address; then NETCART > JOIN A GAME

Esc opens the emulator's pause menu. F11 is fullscreen. Your captains are
saved by NetCart Desktop automatically.

The ROM (NavalCombatOperations.z64) also runs in the Ares emulator. Online
play needs NetCart Desktop (or a NetCart adapter, once the hardware exists).

Updating? Your captains carry on, as long as the ROM keeps its name.

------------------------------------------------------------------------
ON A REAL N64
------------------------------------------------------------------------
The ROM is made for a real N64 too: put it on a flash cart and set the save
type to SRAM 256K. Version 0.10.1 has a repair for a freeze that our other
N64 game, Street Racer 64, had on a real console while sound played. We
have no report yet of this game on a real console. If you try it, tell us
in a comment on the itch.io page how it went, with your console (NTSC or
PAL) and flash cart.

------------------------------------------------------------------------
CONTROLS IN BATTLE
------------------------------------------------------------------------
N64 button            Keyboard        Gamepad (Xbox layout)
Aim (stick)           W A S D         Left stick
Engine up / down      I / K           Right stick up / down, Y / B
Rudder left / right   J / L           Right stick left / right
Fire main guns (Z)    Space           Left trigger
Secondary guns (R)    E (tap)         Right bumper
Torpedoes             hold E + Space  hold RB + LT
Full map (L)          Q               Left bumper
Zoom in / out (A/B)   U / O           A / X
D-pad                 Arrow keys      D-pad
Start / pause         Enter           Start

In menus: arrows to move, U (A) to choose, O (B) to go back, Enter to start.
The full guide to every mode, ship and battle is Manual.pdf.

------------------------------------------------------------------------
MAKE YOUR OWN NETCART GAME
------------------------------------------------------------------------
NetCart is an open design for online play on the N64: a cartridge-port
adapter, its specification, a reference emulator and this desktop app, all
MIT licensed. Naval Combat Operations is the first game to use it, and we
would love to see more.
  NetCart (spec, emulator, NetCart Desktop):
    https://github.com/xenocide21/N64-NetCart
  This game's source:
    https://github.com/xenocide21/naval-combat-operations

------------------------------------------------------------------------
LINUX NOTES
------------------------------------------------------------------------
play.sh starts the app with --no-sandbox, because Ubuntu 24.04 and later
block Chromium's sandbox for programs not installed by the package
manager. The app loads only its own files and your ROMs. The fast core,
ares, needs a graphics card with a Vulkan driver and a system from about
2022 or newer (Ubuntu 22.04, Debian 12, a current SteamOS). Without them
the app plays on Mupen64Plus, which needs a faster PC.

------------------------------------------------------------------------
CREDITS
------------------------------------------------------------------------
Game and NetCart by Xenocide21, built with AI assistance (Claude).
Made with libdragon. Emulator cores: ares, and mupen64plus-nx from Orion's
emulator build, with Angrylion, CXD4 and GLideN64; NetCart Desktop runs on
Electron.
Fonts under the SIL Open Font License 1.1. Ship data from published
sources; see SHIPS.md in the game's repository.
