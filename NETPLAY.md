# Online play (NetCart)

Naval Combat Operations links up to 4 consoles, one player and one screen
each, through **NetCart**: a cartridge pass-through adapter with its own Wi-Fi.
The game talks to it through the register interface of the NetCart hardware
specification rev 0 (window at PI address 0x1FE00000). The driver is
`src/netcart.c`. With no NetCart plugged in, the NetCart menu says so and the
other modes play as usual.

## Menus

- **Main menu:** SINGLE PLAYER, SPLIT SCREEN, NETCART.
- **Single player:** pick your ship (D-pad up/down) and the map (D-pad
  left/right), Start begins. Your fleet against an AI fleet.
- **Split screen:** up to 4 players on one console. Players 2 to 4 press Start
  to join or leave; each picks a ship with their own D-pad; player 1 picks the
  map and presses Start (2 or more players).
- **NetCart:** HOST A GAME or JOIN A GAME.
  1. **Host:** the NetCart opens a lobby. Joined players appear with their
     ready state. When everyone is ready, the host presses Start.
  2. **Join:** the NetCart searches (1.5 s) and lists lobbies of this game;
     pick one with A. In the lobby, A toggles READY; B leaves.
  3. **Battle setup** (run by the game, after the lobby starts): everyone
     picks a ship and presses A to confirm; the host also picks the map (a new
     map makes everyone confirm again). When all have confirmed, the host
     presses Start. B unconfirms; B again leaves (guest) or goes back to the
     lobby (host).
  4. **After the battle:** the host presses Start and everyone returns to
     battle setup.

## Session

- **Host:** the console that hosted the NetCart lobby (seat 1). It runs the whole
  battle: AI, movement, gunnery, hits and damage.
- **Guests (nodes 1-3):** each guest runs the same simulation locally, so motion
  stays smooth. It only sends its player's commands, and takes the host's word
  for everything else.
- **Teams:** nodes alternate between them. Nodes 0 and 2 sail for the Allies
  and nodes 1 and 3 for the Axis, the same order as split screen. Each console
  picks its own ship on its side. AI ships fill each fleet up to the larger human
  team: 2 players is 1v1, 3 or 4 players is 2v2.
- **Leaving:**
  - A guest who leaves mid-battle hands their ship to the AI.
  - If the host leaves, everyone returns to the lobby.
  - Pause is off online.

## NetCart and ROM tag

- **Game ID:** the game sets GAME_ID to 0x4E434F31 ("NCO1") and GAME_VER to
  its network version (6). NetCart lists only lobbies with the same ID and
  refuses joins with a different version.
- **Detection:** at boot the driver writes the unlock key and reads the ID
  register. Without a NetCart the bus floats and the ID never matches.
- **ROM tag:** the ROM ends with `ORION-NETCART:4:NAVAL COMBAT OPERATIONS`, so
  an emulator front end can tell it supports NetCart.

## Who runs what

The NetCart device runs the lobby (seats, ready states, start). The packets
below are the game's own, sent with `net_send` once the lobby has started.

## Packets

Byte 0 is the packet type. Numbers are big-endian, and `f32` is an IEEE float.

| Type | Direction | Body |
|---|---|---|
| `G` START | host → all | version u8 (6), ships per team u8, peers mask u8, map u8, then one class index u8 per ship (Allied fleet first) |
| `P` PICK | guest → host, 4 per second in battle setup | class index u8, confirmed u8, setup round u8 |
| `U` SETUP | host → all, 4 per second in battle setup | setup round u8, map u8, confirmed mask u8, then a class index u8 per seat |
| `C` COMMAND | guest → host, every frame | telegraph u8, rudder f32, aim bearing f32, aim elevation f32, fire count u8, secondary count u8 |
| `S` STATE | host → all, 15 per second | seq u16, game state u8, winner u8, ship count u8, then per ship: x, z, heading, speed, rudder, hp, sink time, gun elevation, aim bearing, aim elevation (f32 each), turret bearings (f32 per turret slot, 5), each main gun's reload (u8 per gun of the ship's class, in 1/20 s), each secondary mount's reload (u8 per mount of the ship's class, in 1/20 s), telegraph u8, sinking u8, next gun u8, target u8 |
| `F` SHOTS | host → all, when guns fire | count u8, then per shell: owner u8, big u8, damage f32, position xyz f32, velocity xyz f32 |
| `L` LOBBY | host → all, after the result screen: back to battle setup | (none) |

**Fire counts.** A guest counts its Z and R presses (mod 256). The host fires
once for each new count, up to 4 in one packet, so a press survives even when a
packet arrives late. Each Z press fires one main battery gun. Commands repeat every frame.

**State.** On a guest, ships move with the local simulation. Each STATE then
eases them 35% of the way toward the host's position, or snaps them if they are
more than 8 units off. The guest keeps its own rudder, telegraph and aim local,
so the controls feel instant. Hull damage taken triggers the heavy rumble.

**Shots.** Shells from SHOTS fly on each guest the same way they do on the
host. Splashes and hits show everywhere, but only the host applies damage. The
bullet cam for a guest's killing salvo is worked out on the guest.

**Bandwidth (2v2).** About 4 KB/s per guest and 10 KB/s for the host, well
inside the 1400-byte MTU per packet.

## Builds

- `make`: normal ROM. The NetCart menu works whenever a NetCart is plugged in.
- `make AUTOTEST=1 NETPLAYERS=4 ROMNAME=naval_net`: a test ROM. The menus wait
  for controller input; in battle each console's player is driven by the demo
  script. `tools/test-netcart.js` in the N64-NetCart repository drives 4
  consoles of the reference emulator through the menus into a battle.
