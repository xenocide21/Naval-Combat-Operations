# Online play (Orion NetCart)

Naval Combat Operations, the first official NetCart game, can link up to 4 consoles, one player and one screen
each, through the Orion web emulator's NetCart. NetCart is specified in SPEC.md in
the N64-NetCart repository (github.com/xenocide21/N64-NetCart). The driver is
`src/netcart.c`. On real hardware and other emulators there is no NetCart, so
the game simply plays offline.

## Session

- **Host:** the console that created the invite (node 0). It runs the whole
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

## Mailbox and ROM tag

- **Mailbox (NetCart spec 3):** at startup the driver sets up a mailbox in the
  game's own RAM: a header with the magic "ONET" "MBX3", then a send ring and a
  receive ring. The Orion player page finds it through the emulator's RAM
  export and services it once per frame, so the emulator core needs no
  changes. `net_present()` turns true once the page has found the mailbox.
- **ROM tag:** the ROM ends with the tag `ORION-NETCART:3:NAVAL COMBAT OPERATIONS`,
  so a frontend can tell it supports online play.

## Handshake and lobby

1. The page connects, and reports LINK, NODE, PEERS and HOST in the mailbox. The
   game switches to the online lobby and leaves any local battle.
2. Each guest sends **HELLO** to the host every 0.5 s until it gets
   **WELCOME**. That reply carries the game's network version, and a mismatch
   shows "GAME VERSIONS DIFFER".
3. The lobby shows the console number, the players present (out of 4) and the
   ping.
4. The host picks the map with the D-pad. When 2 or more consoles are in, the host presses **Start**, which sends
   **START** to everyone and opens the battle.
5. After the result screen, the host presses **Start** to send **LOBBY**, and
   everyone goes back to the lobby.

## Packets

Byte 0 is the packet type. Numbers are big-endian, and `f32` is an IEEE float.

| Type | Direction | Body |
|---|---|---|
| `H` HELLO | guest → host | version u8 |
| `W` WELCOME | host → guest | version u8 |
| `G` START | host → all | version u8 (3), ships per team u8, peers mask u8, map u8, then one class index u8 per ship (Allied fleet first) |
| `P` PICK | guest → host, once a second in the lobby | class index u8 of the guest's chosen ship |
| `C` COMMAND | guest → host, every frame | telegraph u8, rudder f32, aim bearing f32, aim elevation f32, fire count u8, secondary count u8 |
| `S` STATE | host → all, 15 per second | seq u16, game state u8, winner u8, ship count u8, then per ship: x, z, heading, speed, rudder, hp, sink time, gun elevation, aim bearing, aim elevation (f32 each), turret bearings and reloads (f32 per turret slot), secondary reload f32, telegraph u8, sinking u8, next gun u8, target u8 |
| `F` SHOTS | host → all, when guns fire | count u8, then per shell: owner u8, big u8, damage f32, position xyz f32, velocity xyz f32 |
| `L` LOBBY | host → all | (none) |

**Fire counts.** A guest counts its Z and R presses (mod 256). The host fires
once for each new count, up to 4 in one packet, so a press survives even when a
packet arrives late. Commands repeat every frame.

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

- `make`: normal ROM. It plays online automatically when run in Orion with an
  invite.
- `make AUTOTEST=1 NETPLAYERS=4 ROMNAME=naval_net`: a hands-free test ROM. The
  host starts the battle as soon as 4 consoles are in, and each console's
  player is driven by the demo script. Orion's `test-4p.js` runs it on 4
  emulated consoles over a simulated internet.
