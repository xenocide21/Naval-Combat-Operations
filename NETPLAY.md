# Online play (NetCart)

Naval Combat Operations links up to 4 consoles, one player and one screen
each, through **NetCart**: a cartridge pass-through adapter with its own Wi-Fi.
The game talks to it through the register interface of the NetCart hardware
specification rev 0 (window at PI address 0x1FE00000). The driver is
`src/netcart.c`. With no NetCart plugged in, the NetCart menu says so and the
other modes play as usual.

## Menus

- **Main menu:** DASHBOARD (or CAPTAINS), QUICK PLAY, MULTIPLAYER, NETCART. NETCART BATTLE on the captain's Dashboard leads to the same screen.
- **Single player:** A opens Ship Select to pick your ship (D-pad up/down
  also steps through them), D-pad left/right picks the map, Start begins. Your fleet against an AI fleet.
- **Split screen:** up to 4 players on one console. Players 2 to 4 press Start
  to join or leave; each picks a ship with their own A (Ship Select, one
  player at a time) or D-pad up/down; player 1 picks the
  map and presses Start (2 or more players).
- **NetCart:** HOST A GAME or JOIN A GAME.
  1. **Host:** the NetCart opens a lobby. Joined players appear with their
     ready state. When everyone is ready, the host presses Start.
  2. **Join:** the NetCart searches (1.5 s) and lists lobbies of this game;
     pick one with A. In the lobby, A toggles READY; B leaves.
  3. **Battle setup** (run by the game, after the lobby starts): everyone
     presses A, picks a ship in Ship Select and chooses it with A, which
     confirms it (Ship Select is local; only the choice is sent); the host also picks the map (a new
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
  its network version (14). NetCart lists only lobbies with the same ID and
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
| `G` START | host → all | version u8 (14), ships per team u8, peers mask u8, map u8, then one class index u8 per ship (Allied fleet first) |
| `P` PICK | guest → host, 4 per second in battle setup | class index u8, confirmed u8, setup round u8 |
| `U` SETUP | host → all, 4 per second in battle setup | setup round u8, map u8, confirmed mask u8, then a class index u8 per seat |
| `C` COMMAND | guest → host, every frame | telegraph u8, rudder f32, aim bearing f32, aim elevation f32, fire count u8, secondary count u8, torpedo count u8, torpedo speed setting u8, ordered depth u8 (0 surfaced, 1 periscope, 2 deep), depth-charge pattern count u8, depth-charge setting u8, air order count u8, air order u8 (0 torpedo strike, 1 dive bombers, 2 escort, 3 combat air patrol, 4 recall), map cursor x f32, z f32 |
| `S` STATE | host → all, 15 per second | seq u16, game state u8, winner u8, ship count u8, then per ship: x, z, heading, speed, rudder, hp, sink time, gun elevation, aim bearing, aim elevation (f32 each), turret bearings (f32 per turret slot, 5), each main gun's reload (u8 per gun of the ship's class, in 1/20 s), each secondary mount's reload (u8 per mount of the ship's class, in 1/20 s), telegraph u8, sinking u8, next gun u8, target u8, then damage: turret states u16 (2 bits per turret slot: 0 in action, 1 knocked out, 2 wrecked), each turret slot's repair time u8 (s), engine speed fraction u8 (/255), flags u8 (1 fire, 2 flooding, 4 steering jammed), jammed rudder i8 (/127), fire position i8 (/127 of the half length, + toward the bow), damage per section u8 x5 (bow to stern, % of a fifth of full hit points), last ship to hit her u8, then, only for classes with torpedo tubes: tubes loaded u8 x2 (4 bits per launcher slot, 4 slots), reload time u8 (in 2 s), spare torpedoes u8, speed setting u8, then, only for submarines: depth u8 (m), ordered depth u8 (+4 if her hull is holed), battery u8 (/255), then, only for classes with depth charges: charges left u8, depth setting u8, thrower reload u8 (in 1/4 s), rack charges still to roll u8. After the ships: battle time f32 (s). On the result screen, then per ship: main shots u16, main hits u16, secondary rounds u16, secondary hits u16, damage done f32, damage taken f32, ships sunk u8, torpedoes fired u8, torpedo hits u8, depth charges dropped u8, depth charges that did damage u8, bombs dropped u8, bomb hits u8, planes lost u8, enemy planes shot down u8 |
| `F` SHOTS | host → all, when guns fire or bombs drop | count u8, then per shell: owner u8, kind u8 (bit 0 main battery, bit 1 a bomb), damage f32, position xyz f32, velocity xyz f32 |
| `T` TORPEDOES | host → all, when torpedoes are launched | count u8, then per torpedo: owner u8, wakeless u8, x f32, z f32, heading f32, speed f32 (units/s), run left f32 (units), damage f32 |
| `D` DEPTH CHARGES | host → all, when depth charges go in | count u8, then per charge: owner u8, x f32, z f32, depth setting u8 (m) |
| `A` AIRCRAFT | host → all, 5 per second | flight count u8, then per flight: slot u8, carrier u8, squadron u8, planes u8, mission and state u8 (mission in the low 4 bits: 0 strike, 1 patrol, 2 escort; state in the high 4: 0 launching, 1 outbound, 2 attacking, 3 homeward, 4 landing), target u8 (255 none), x f32, z f32, altitude u16 (/100 units), heading u16 (radians + pi, x 10000), speed u16 (/100 units/s); then per carrier: ship u8, ready u8 and rearming u8 per squadron (3), launching flight u8 (255 none), planes still to launch u8, flight deck out of action u8 (s); then 255 |
| `L` LOBBY | host → all, after the result screen: back to battle setup | (none) |

**Fire counts.** A guest counts its Z and R presses, and its R+Z torpedo launches (mod 256). The host fires
once for each new count, up to 4 in one packet, so a press survives even when a
packet arrives late. Each Z press fires one main battery gun; each torpedo launch fires every loaded launcher that bears along the guest's aim bearing, at the setting in its COMMAND. Commands repeat every frame.

**State.** On a guest, ships move with the local simulation. Each STATE then
eases them 35% of the way toward the host's position, or snaps them if they are
more than 8 units off. The guest keeps its own rudder, telegraph and aim local,
so the controls feel instant. Hull damage taken triggers the heavy rumble.

**Shots.** Shells from SHOTS fly on each guest the same way they do on the
host. Splashes and hits show everywhere, but only the host applies damage.
A guest shows its own hit markers from the shells it flies, and the damage
reports (turret knocked out, fire, flooding...) from the changes it sees in
STATE, so they match the host's. The
bullet cam for a guest's killing salvo is worked out on the guest.

**Torpedoes.** Only the host launches them (its own, the AI's, and guests' on
their launch count). TORPEDOES sends each one as it enters the water, and every
console runs it the same way from there; only the host applies a hit's damage.
Tubes loaded, the reload and the speed setting come back in STATE.

**Submarines and depth charges.** A guest's D-pad orders its submarine's depth
in COMMAND, and its depth-charge patterns are counted like its fire presses.
The host drops the charges; DEPTH CHARGES sends each one as it goes in, and
every console sinks it and shows its burst; only the host applies damage.
Depths, batteries, charges left and the racks' progress come back in STATE.
Each console works out sonar contacts and sighted periscopes from the ships'
positions itself.

**Aircraft.** Only the host flies them: launches, landings, attacks, air
combat and anti-aircraft fire. A guest's air order (picked on its map with the
D-pad, given with Z) goes in COMMAND with the map cursor, counted like a fire
press; the host carries it out at that point. AIRCRAFT sends every flight in
the air and every carrier's squadrons five times a second; between them a
guest moves each flight on along its heading and eases it halfway to the next
report. A plane shot down (a flight's count going down) shows as a burst where
the flight is. Bombs come as SHOTS with the bomb bit set, and aircraft
torpedoes as TORPEDOES, so they fall and run the same everywhere.

**Bandwidth (2v2).** About 4.5 KB/s per guest and 11 KB/s for the host. A
5 v 5 STATE is at most about 1090 bytes (ten Belfasts), and about 1300 with
the result figures, inside the 1400-byte MTU per packet.

## Builds

- `make`: normal ROM. The NetCart menu works whenever a NetCart is plugged in.
- `make AUTOTEST=1 NETPLAYERS=4 ROMNAME=naval_net`: a test ROM. The menus wait
  for controller input; in battle each console's player is driven by the demo
  script. `tools/test-netcart.js` in the N64-NetCart repository drives 4
  consoles of the reference emulator through the menus into a battle.
