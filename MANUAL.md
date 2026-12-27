# Naval Combat Operations: Player's Manual

Alpha 0.10.1, for the Nintendo 64.

You command a WWII warship: a battleship, cruiser, destroyer, aircraft carrier or submarine of the United States, Britain, Germany or Japan. Every ship sails with her real speed, guns, gun range, reload, armour, torpedoes and radar. Fight the computer, up to three friends on one console, or up to three more consoles online, and play through fourteen real battles of the war.

## Contents

1. [Getting started](#1-getting-started)
2. [The controller](#2-the-controller)
3. [The title screen and game modes](#3-the-title-screen-and-game-modes)
4. [Captains](#4-captains)
5. [Ship Select](#5-ship-select)
6. [Commanding your ship](#6-commanding-your-ship)
7. [Gunnery](#7-gunnery)
8. [Torpedoes](#8-torpedoes)
9. [Submarines and depth charges](#9-submarines-and-depth-charges)
10. [Carriers and aircraft](#10-carriers-and-aircraft)
11. [Maps and radar](#11-maps-and-radar)
12. [Damage](#12-damage)
13. [The screen in battle](#13-the-screen-in-battle)
14. [The campaign](#14-the-campaign)
15. [After the battle](#15-after-the-battle)
16. [Credits, the Shipyard and buying ships](#16-credits-the-shipyard-and-buying-ships)
17. [Playing with friends](#17-playing-with-friends)
18. [Tips](#18-tips)

---

## 1. Getting started

**On a console:** put the ROM on a flash cart and set its save type to **SRAM 256K** (32 KB) if your cart asks. The game keeps your captains there. Without a save, everything still works but is lost when you switch off. A Rumble Pak and a Controller Pak are optional. An Expansion Pak is detected but not needed. Nobody has confirmed the game on a real console yet; versions before 0.10.1 may freeze there while sound plays, so use 0.10.1 or later. If you try it, tell us in a comment on the itch.io page how it went.

**In an emulator:** the game is built with libdragon and needs an accurate emulator. It runs in Ares, in NetCart Desktop and on the Orion web player. Set the save type to SRAM if your emulator asks. No BIOS file is needed. NetCart Desktop picks its fast core, ares, by itself where the graphics card has Vulkan; without it, it plays on a slower one.

**Speed:** battles are drawn at 30 frames a second, which is normal and keeps emulators at full speed. Menus run at 60.

Switch on, and the title screen shows a battleship firing at dusk. To jump straight into a battle, choose **QUICK PLAY**, make a captain when asked (section 4), press **A** to choose a ship, then **Start**.

---

## 2. The controller

Hold the control stick with your left hand and the C buttons with your right.

### In battle

| Button | What it does |
| --- | --- |
| **Control stick** | Move the aiming reticle: left/right swings it round, up/down moves it out and in by range |
| **C-up / C-down** | Engine telegraph up / down (from Full Astern to Full Ahead) |
| **C-left / C-right** | Rudder. Hold to turn; it eases back to amidships when you let go |
| **Z** | Fire the next loaded main gun |
| **R** (tap) | Fire the secondary battery |
| **R** (hold) **+ Z** | Fire torpedoes |
| **R** (hold) **+ C-up / C-down** | Torpedo speed setting |
| **L** | Open or close the full map |
| **A / B** | Zoom in / out |
| **D-pad up / down** (submarine) | Shallower / deeper |
| **D-pad down** (escort) | Drop depth charges |
| **D-pad left / right** (escort) | Depth-charge depth setting |
| **Start** | Pause |

### On the full map (L)

| Button | What it does |
| --- | --- |
| **Control stick** | Move the cursor (it shows range and bearing from your ship, and names the ship under it) |
| **A / B** | Zoom the map to 2x and 4x, and back |
| **D-pad left / right** (carrier) | Pick an air order |
| **Z** (carrier) | Give the order at the cursor |
| **L** | Close the map |

### In menus

| Button | What it does |
| --- | --- |
| **D-pad** | Move through the choices |
| **A** | Select, confirm |
| **B** | Back |
| **Start** | Start the battle |

### Paused

**Start** resumes, **B** quits to the menu (a quit battle doesn't count on your record and pays nothing), and **L** shows the frame counter. NetCart battles can't be paused.

The title screen, the Quick Play setup and the pause screen show the controls on a controller diagram.

---

## 3. The title screen and game modes

| Menu item | Players | What it is |
| --- | --- | --- |
| **CAPTAINS** / **DASHBOARD** | 1 | Your captain's home: credits, fleet, record, the campaign and the shipyard. It reads CAPTAINS until you load a captain, then DASHBOARD |
| **QUICK PLAY** | 1 | Your ship and fleet against a computer fleet, on a sea you pick |
| **MULTIPLAYER** | 2 to 4 | Split screen on one console |
| **NETCART** | 2 to 4 consoles | Online play, one console and screen each |

**Quick Play setup:** the D-pad left/right picks the sea, **R** picks your side (Allies or Axis), and **A** opens Ship Select. **Start** begins. The screen shows your ship's name, rating, speed and gun range.

**The seas:** three 100 km by 100 km seas: the Open Atlantic, the Archipelago and the Coastal Strait. Fleets start 45 km apart, out of gun range. Posts every 4 km mark the edges. Online games can also use the campaign's twelve real seas, by day or by night.

**Time runs four times fast:** ships and shells move four times faster than in life, so a battle takes minutes, not hours. The speed readout still shows real knots.

**Practice or pay:** Quick Play, split screen and NetCart started from the title screen are practice: they go on your record but pay no credits. Battles started from the Dashboard (CAMPAIGN and NETCART BATTLE) pay credits (section 16).

---

## 4. Captains

A captain is your save. The cartridge holds three. Each keeps:

- the side, ships and sea you last chose;
- credits, the ships you own and their upgrades;
- campaign progress and difficulty;
- a **service record**: battles, wins, losses, ships sunk, damage done and hits for every class you've sailed, and your five best battles (by damage done).

**CAPTAINS** on the title screen lists the three slots. Pick an empty one for **NEW CAPTAIN** or **LOAD FROM CONTROLLER PAK**. Pick a used one for **SAIL AS THIS CAPTAIN**, **SERVICE RECORD**, **RENAME**, **COPY TO CONTROLLER PAK** or **DELETE**.

**Naming:** move over the letter grid with the D-pad, **A** types a letter, **B** deletes one, **Start** finishes, and **Z** cancels.

**Controller Pak:** a captain copies to a Controller Pak in player 1's controller as one note. Load it from there into an empty slot to take your captain to another cartridge or a friend's console.

Quick Play and Multiplayer ask for a captain the first time. A finished battle goes on the record of player 1's captain (online, this console's player).

### The Dashboard

Loading a captain opens their Dashboard:

| Item | What it does |
| --- | --- |
| **CAMPAIGN** | The fourteen historical battles (section 14) |
| **SHIPYARD: UPGRADES** | Your ships and their upgrades (section 16) |
| **BUY SHIPS** | Ships your campaign wins have unlocked |
| **NETCART BATTLE** | Online play that pays credits |
| **SERVICE RECORD** | Your record, page by page (left/right) |
| **CHANGE CAPTAIN** | Back to the captain list |

---

## 5. Ship Select

Press **A** on any setup screen to open it.

- **L / R** switch between the tabs: battleship, cruiser, destroyer, carrier and submarine.
- **D-pad left / right** goes through your side's ships of that type.
- **The stick** turns the camera round the ship.
- **A** chooses her, **B** goes back without changing.

The chosen ship is shown close up in the water, with her nation, tonnage, speed, main and secondary guns, gun range, belt armour, reload, torpedo tubes, radar and the battle her armament comes from. Submarines also show their diving time, test depth and battery; escorts show their depth charges. The bar at the top shows her **rating** (100 for a stock ship; upgrades raise it), crew training and dockyard tiers.

There are 50 classes and their sister ships. Every captain starts with one ship of each of the twenty original classes. The campaign's ships are unlocked by winning its battles (section 14).

---

## 6. Commanding your ship

**Engines:** C-up and C-down move the engine telegraph one step at a time, from Full Astern through Stop to Full Ahead. The ship takes time to gather speed and to slow down, more so the bigger she is.

**Rudder:** hold C-left or C-right to put the rudder over. Let go and it eases back amidships. Big ships turn wide and slowly.

**Islands and collisions:** your course is projected 8 seconds ahead. If it runs into an island or a ship, a **red arrow** points the way to the danger, with a countdown that blinks faster under 3 seconds. The Rumble Pak pulses too. Running aground or ramming damages your ship.

**Zoom:** A and B step through ten zoom levels. Levels 1 to 3 are chase views behind your ship. Levels 4 to 10 are a round scope from the bridge, looking where your guns will land: the higher the level, the closer it looks.

---

## 7. Gunnery

### Aiming

The stick moves a **white cross** on the water: where your shells will land. In the scope, the crosshair's centre does this. Left/right swings it round the ship; up/down moves it out and in. It moves at the same speed on screen at every zoom level.

Your turrets follow at their real, slower speed. A **small square** shows where the turret of the next gun to fire is pointing now: **green** when it's on the reticle, **yellow** while it trains round, **orange** while that gun reloads. Turrets can only fire within their real arcs: a ship's after turrets can't fire over her bow.

### Firing, gun by gun

**Each press of Z fires one gun**, not a whole turret. The guns take turns across the turrets (the first gun of each turret, then the second, and so on), and each reloads on its own. A ship gets as many shots per reload as she has guns: King George V ten, Bismarck eight, Belfast twelve.

- Tap Z quickly for a full **broadside**.
- Space your shots out for a steady stream of fire, and walk them onto the target.

Shells fly real arcs, with dispersion and flight time. At long range a shell is in the air for a long while, and a moving target won't be where it was. Aim where she'll be.

### Gun bars

Each main turret has a bar with one segment per gun:

| Colour | Meaning |
| --- | --- |
| Green | Loaded and on the reticle |
| Yellow | Loaded, turret still training |
| Orange | Reloading (it refills over the reload time) |
| Red | Turret knocked out |

A white tick marks the gun the next Z fires.

### The readout

| Label | Meaning |
| --- | --- |
| **BRG** | Gun bearing from the bow |
| **EL** | Gun elevation |
| **RNG** | Range where your shells will land |
| **TGT** | Range to the enemy |

### Secondary battery

Tap **R** (it fires when you let go) to fire every loaded secondary mount that bears on the nearest enemy. These are the ship's real secondary guns, mounted where they were. Each aims itself with lead, at its real range and rate of fire. Destroyers had none.

### Bullet cam

When a shot is predicted to sink the enemy, the camera rides the shell in and holds about 300 m short of the target to show the impact.

---

## 8. Torpedoes

Destroyers and cruisers carry the tubes and torpedoes they really had: Fletcher's ten Mark 15s, the Japanese Type 93 "Long Lance" with reloads, Prinz Eugen's G7a, and so on.

1. **Hold R** to aim. A line of dots shows the torpedoes' track out to the setting's range. It's **yellow** when a launcher bears and **red** when none does. A **diamond** marks where to aim to meet the target.
2. While holding R, **C-up / C-down** changes the speed setting: faster, or slower and longer-ranged.
3. **R + Z** fires a spread from every loaded launcher that bears.

The torpedo line above the gun readout shows the torpedoes loaded, the speed setting and its range, and the time left on a reload with the spares still aboard.

**Torpedoes coming at you:** steam torpedoes leave a wake you can see; the Type 93's is almost invisible. A track heading for you is called out (TORPEDO TRACK 140 STBD). Turn toward or away from it to "comb" the track and present your narrow end.

---

## 9. Submarines and depth charges

### Commanding a submarine

Gato, Upholder, U-47 and I-58 are playable. **D-pad up / down** changes depth:

| Depth | What it means |
| --- | --- |
| **Surfaced** | On her diesels, deck gun ready, seen like any ship. The battery recharges |
| **Periscope depth** | On the battery at her slow submerged speed. Torpedoes ready; only the periscope shows. The view is at the water's surface |
| **Deep** | Hidden. No firing, and below the reach of depth charges set too shallow |

Diving and surfacing take her real time (the line shows DIVING or SURFACING). Submerged, the **battery** runs down, faster at speed, and turns red below 20%; surface to recharge it. A periscope sighted close in gives you away.

Bow tubes fire at targets up to 90 degrees either side of the bow; stern tubes the same off the stern.

### Hunting a submarine

Fletcher, Tartar, Z1, Yukikaze and Belfast carry **sonar** and their real depth-charge racks and throwers.

- Sonar finds a submerged submarine out to **2.3 km**, loses her close in, and is deaf above **20 knots**. Contacts show as an **orange diamond**.
- **D-pad left / right** sets the charges' depth. Sonar can't tell you her depth: it's your guess.
- **D-pad down** drops a pattern: throwers fire abeam, racks roll charges off the stern. Run over the contact and drop.

The escort's line shows the charges left, the depth setting, and the distance and bearing of the nearest contact.

---

## 10. Carriers and aircraft

Essex, Ark Royal, Graf Zeppelin and Akagi carry their real air groups: Hellcats, Helldivers and Avengers; Fulmars and Swordfish; Bf 109Ts and Ju 87Cs; Zeros, Vals and Kates.

Air orders are given from the full map:

1. Press **L** to open the map.
2. **D-pad left / right** picks an order:

| Order | What the planes do |
| --- | --- |
| **TORPEDO** | Torpedo bombers fly out, come down low and drop on a lead |
| **DIVE** | Dive bombers dive one after another |
| **ESCORT** | Fighters escort a strike |
| **CAP** | Fighters patrol over a point or a ship and attack enemy planes |
| **RECALL** | Bring a flight home |

3. Move the cursor to the target or place, and press **Z**.

The planes take off one at a time, form up and fly out at their real speed: you can watch them on the map. After the attack they come home to land and rearm. Every ship's anti-aircraft guns fire at planes in reach, and planes go down one at a time, so escort your strikes and keep fighters over your fleet. Computer fleets with a carrier do the same.

---

## 11. Maps and radar

**Full map (L):** the whole sea from overhead, live, while the battle goes on. It shows:

- every surface ship, with a line showing her course 3 minutes ahead;
- torpedoes running (the enemy's by their wakes);
- sonar contacts;
- your guns' reach.

The cursor gives range and bearing from your ship and names the ship under it. A and B zoom to 2x and 4x.

**Minimap:** the whole sea, in the corner of the screen.

**Radar scope:** your ship's head is always up. It uses the ship's real radar set and range (SG on American ships, Type 273 on Belfast, FuMO 23 on Bismarck, Type 22 on Yamato). Ships that had no radar on their date show **NO RADAR**, and only what their lookouts can see.

**At night**, lookouts see only 7 km (3 km for a surfaced U-boat), and fog closes in to 8 km. Radar sees out to its range, and a ship firing her guns or on fire gives herself away out to 15 km: hold fire until you're ready to fight.

---

## 12. Damage

Shells hit where they land on the ship: the bow, forward turrets, midships, after turrets or stern. Hits only count on the ship's model, so a shell through the space between masts misses.

A shell that **gets through the belt armour** can:

- knock out a **turret** (wrecked for good if hit again before the crew repair it);
- damage the **engines** (lost speed);
- jam the **steering gear**;
- let the sea in (**flooding**).

Hits above the deck and shells that burst on the armour start **fires**. Your crew fight fires, stop flooding and repair turrets and steering over time. Damage-control training makes them quicker (section 16).

A hit that doesn't get through shows **HIT - NO PENETRATION**: you need closer range or bigger guns.

---

## 13. The screen in battle

- **Top left:** your ship's name, her hull left, the engine order, speed and rudder.
- **Top right:** the damage diagram of your hull, section by section.
- **Bottom:** the gun bars, gun bearing, elevation and ranges, with torpedo, depth and depth-charge lines above them on ships that have them.
- **Right side:** the minimap and the radar scope.
- **Middle:** hit markers for your hits, and damage reports for your ship and your targets (B TURRET KNOCKED OUT, BISMARCK: ON FIRE).
- **Campaign:** a panel under your ship's name shows your objective's progress, the enemy's, and the time left. The battle's story appears across the middle of the screen as it happens.

**Split screen** gives each player their own view, with the same HUD.

**Sound** tells you a lot: distant guns rumble, a whistle means an enemy shell is about to land near you, and sound arrives late from far away, at the speed of sound.

---

## 14. The campaign

From the Dashboard choose **CAMPAIGN**. Fourteen real battles on maps of the real places, seven in each theatre, in date order:

| Atlantic | Pacific |
| --- | --- |
| Scapa Flow (1939) | Midway (1942) |
| The River Plate (1939) | Savo Island (1942) |
| The Denmark Strait (1941) | Guadalcanal (1942) |
| Bismarck's last battle (1941) | Tassafaronga (1942) |
| The Barents Sea (1942) | Surigao Strait (1944) |
| The North Cape (1943) | Off Samar (1944) |
| The capture of U-505 (1944) | Ten-Go (1945) |

Each is fought with the real ships on both sides, seven of them at night, and you can play either side. Winning a battle opens the next one in its theatre.

### The campaign screen

- **Left / right:** switch theatre. **Up / down:** pick a battle.
- **R:** your side. **Z:** difficulty. **A:** the briefing.
- **A** or **X** beside a battle means you've won it as the Allies or the Axis.

### The briefing

The situation as it was, your objective, whether it's at night, the ship a win unlocks, and both fleets. **Up / down** picks which ship of your fleet you command; the computer sails the rest. A ship you own sails with her upgrades; one you don't sails as she was. **A** or **Start** begins.

### Objectives

Both sides have one, and the computer plays to win: to sink a ship, survive, escape, reach a place, or capture a U-boat. The battle ends when one side has done what it came for, or the other can no longer do it. If both happen at once, you win. When the clock runs out, the side history favoured at that point wins.

Each battle starts the way it did on the day, with scripted moments: a torpedo hit, a jammed rudder, an air strike, an order to hold fire. Each has two endings: **as it happened**, and **as it might have been**.

### Difficulty

Each captain keeps one setting, for every campaign battle:

| | Enemy gunnery | Damage you take | Damage the enemy takes | Pay |
| --- | --- | --- | --- | --- |
| **Easy** | Worse | x0.8 | x1.2 | 60% |
| **Medium** | As in any battle | x1.0 | x1.0 | 100% |
| **Hard** | Better | x1.15 | x0.9 | 150% |

The history side usually has the better odds; playing the other side, or Hard, is a real challenge.

### Unlocks and bonuses

Each battle unlocks one ship for each side, to buy under **BUY SHIPS**: a ship from the battle, one you fought, or one tied to its story (Bismarck's last battle unlocks Tirpitz; Ten-Go unlocks Musashi). Your first win on each side also pays the battle's bonus.

---

## 15. After the battle

The battle report has five pages (D-pad left / right):

1. **Result:** in the campaign, each side's objective and the ending.
2. **Ships:** every ship's hull left, hits out of rounds fired, damage done and kills.
3. **Weapons:** each player's weapons in detail, and each side's totals.
4. **Timeline:** the sinkings and events, in order.
5. **Credits:** the pay, item by item.

---

## 16. Credits, the Shipyard and buying ships

### Earning credits

Only battles started from the Dashboard pay (CAMPAIGN and NETCART BATTLE):

| Item | Pay |
| --- | --- |
| Win / draw / loss | 1000 / 600 / 300 |
| Damage done | Up to 3000 (a whole hull of your own ship's size pays 1000) |
| Each ship sunk | 400 |
| Each hit | 5 |
| Damage to ships commanded by people | Double, and 800 more for sinking one |
| Online battle | Half as much again on top |
| First campaign win on a side | The battle's bonus |

Campaign pay is scaled by difficulty. A battle quit from the pause screen pays nothing.

### The Shipyard

**SHIPYARD: UPGRADES** lists your ships with their ratings. **A** opens a ship's yard. Each ship keeps her own upgrades: two ships of one class are upgraded separately.

| Upgrade | What it is | Cost |
| --- | --- | --- |
| **Refit (historical)** | Where the real ship had a later wartime refit, she can have it (King George V as in 1945, Belfast as in May 1945, Fletcher's 1943 Bofors, Yamato's 1945 AA...), and nothing she never had | 5000 |
| **Crew training** | Gunnery, loading, damage control and engineering, three levels each | 1500, 3000, 6000 |
| **Dockyard tiers** (a game feature, not historical) | Four tiers bought in order, each a choice of fits: I propulsion, II fire control, III protection, IV armament | 2000, 4000, 7000, 10000 |

The dockyard tiers' choices:

- **I propulsion:** turbine overhaul (top speed), steering gear (turning), or a balance of both.
- **II fire control:** turret drives, rangefinders, or a secondary director.
- **III protection:** added plating, or subdivision against flooding.
- **IV armament:** heavy shells, capped AP, or ready racks.

Changing a tier's fit costs the tier again. The rating rises with each upgrade.

**Stock ships:** **R** in the Shipyard makes player 1's captain (online, the host's) sail every ship in the battle unimproved. That's fair for friendly matches.

### Buying ships

**BUY SHIPS** (on the Dashboard, or **Z** in the Shipyard) lists the ships your campaign wins have unlocked, shown turning in a window. Prices: destroyer 4000, submarine 5000, cruiser 9000, carrier 18000, battleship 20000.

---

## 17. Playing with friends

### Split screen (MULTIPLAYER)

Up to four players on one console. Players 2 to 4 press **Start** to join or leave. Each picks a ship with their own **A** in Ship Select, one player at a time. Player 1 picks the sea and the sides (**R** swaps them) and presses **Start**. Players 1 and 3 sail for player 1's side, 2 and 4 for the other. The computer adds ships to even out the fleets.

### Online (NETCART)

Two to four consoles, one player each, through a **NetCart** adapter. NetCart Desktop and other emulators that model one also work. Without one, the NetCart menu says so.

1. **Host:** choose HOST A GAME to open a lobby. When everyone is ready, press Start.
2. **Join:** choose JOIN A GAME, pick a lobby with **A**, and press **A** to mark yourself ready. **B** leaves.
3. **Battle setup:** everyone picks a ship in Ship Select; choosing her confirms. The host picks the sea (the open seas or the campaign's real seas) and day or night (**R**), then presses Start when all have confirmed. **B** unconfirms.
4. **After the battle**, the host presses Start and everyone returns to setup.

Players alternate between the sides. Each ship sails with her own captain's upgrades, unless the host has stock ships on. From the Dashboard's **NETCART BATTLE**, online battles pay credits; from the title screen they're practice.

---

## 18. Tips

- **Change course or speed when shells start falling close.** The computer's gunnery ranges in, salvo by salvo, and a turn spoils its solution.
- **Know your ship.** A battleship that outguns her enemy should close in; a weaker ship should keep her distance, or close fast to use torpedoes.
- **Walk your fire in.** Fire a gun or two, watch the splashes, adjust the reticle, then fire a broadside once you're on.
- **Watch the gun bars.** Yellow means the turrets are still training. Wait for green before you fire a broadside.
- **Use the map.** L shows every ship's course; lead your shots and torpedoes where she'll be.
- **Comb torpedo tracks.** Turn toward or away from a reported track, not across it.
- **In a submarine,** close in at periscope depth, fire, and go deep before the escorts arrive. Watch the battery.
- **Hunting a submarine,** slow below 20 knots to listen, run over the contact, and try different depths.
- **Escort your air strikes.** Unescorted bombers die to fighters and flak.
- **Upgrades count most when your ship is the whole side,** as with Graf Spee at the River Plate. Damage-control training helps every ship.
- **Practice in Quick Play,** then earn credits in the campaign.

For the ships' real figures and sources, see [SHIPS.md](SHIPS.md). For the campaign's battles in detail, see [CAMPAIGN.md](CAMPAIGN.md).
