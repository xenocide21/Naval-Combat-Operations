# Naval Combat Operations

A WWII naval battle game for the Nintendo 64, built with [libdragon](https://github.com/DragonMinded/libdragon) (preview branch, OpenGL). By Xenocide21, built with AI assistance (Claude).

Rated T (Teen, 13+) for Violence: ships fire on, burn and sink each other; no blood or gore. A self-assigned rating in the ESRB style, not a rating by the ESRB.

The itch.io downloads (the ROM with NetCart Desktop for Windows and Linux) are built with `itch/package.sh`; `itch/PAGE.md` holds the store page's text and settings.

## Alpha 0.10.1

### Game modes

Pick one from the main menu:

| Mode | Players | How it works |
| --- | --- | --- |
| **Dashboard** | 1 | Your captain's home: their credits, fleet and record, and the way to the Campaign, the Shipyard, Buy Ships, NetCart battles and the service record. Shown as CAPTAINS until a captain is loaded |
| **Quick Play** | 1 | Choose your side (R: Allies or Axis), your ship in Ship Select and the map, then fight an AI fleet |
| **Multiplayer** | 2 to 4 on one console | Split screen. Players 2 to 4 press Start to join; each picks a ship in Ship Select (one player at a time), player 1 picks the map and the sides (R swaps them). Players 1 and 3 sail for player 1's side, 2 and 4 for the other; AI ships even out the fleets |
| **NetCart** | 2 to 4 consoles, one player and screen each | Host or join a lobby, mark ready, then everyone picks a ship in Ship Select (choosing it confirms). The host picks the map (any of the open seas or the campaign's real-world seas) and day or night (R). Needs a [NetCart](https://github.com/xenocide21/N64-NetCart) adapter, or an emulator that models one. See [NETPLAY.md](NETPLAY.md). Also on the Dashboard |

Without a NetCart plugged in, the NetCart menu says so and the other modes play as usual.

### Campaign

Fourteen real battles on maps of the real places, seven in each theatre. Atlantic: Scapa Flow, the River Plate, the Denmark Strait, Bismarck's last battle, the Barents Sea, the North Cape and the capture of U-505. Pacific: Midway, Savo Island, Guadalcanal, Tassafaronga, Surigao Strait, off Samar and Ten-Go. Each is fought with the real ships on both sides, seven of them at night, and you can play either side. Both sides have an objective and the computer plays to win: you have to finish yours before the enemy finishes theirs. Each battle opens as it did on the day, with scripted moments (Bismarck's rudders jammed by a Swordfish torpedo, Canberra crippled at Savo, U-505 holed and forced up), and has two endings: as it happened, and as it might have been. Each win unlocks one ship to buy, a different one for each side. Each captain picks Easy, Medium or Hard, which sets the enemy's gunnery, the damage you take and the pay. See [CAMPAIGN.md](CAMPAIGN.md).

### Captains and saves

The cartridge (32 KB of SRAM) keeps three captains. Each one keeps the side, ships and map it last chose and a service record: battles, wins, losses, ships sunk, damage done and hits for every ship class sailed, and its five best battles (most damage done). CAPTAINS on the title screen picks, names, renames and deletes them and shows the record. Picking one opens their Dashboard, and the title then shows DASHBOARD. Quick Play and Multiplayer ask for a captain the first time. A finished battle goes on the record of player 1's captain (online, of this console's player); a battle you quit doesn't. A captain can be copied to a Controller Pak in player 1's controller, as one note, and loaded from one into an empty slot, to take it to another cartridge. Without a save chip (some flash carts and emulators need the save type set to SRAM 256K), everything still works but is lost at power off.

### Credits and the Shipyard

Battles started from the Dashboard (CAMPAIGN and NETCART BATTLE) pay the captain credits; Quick Play, split screen and NetCart started from the title screen are practice and pay nothing. A paying battle gives: 1000 for a win, 600 for a draw, 300 for a loss, plus up to 3000 for damage done (a whole hull of your own ship's size pays 1000), 400 for each ship sunk and 5 for each hit. Damage to ships commanded by people pays double and sinking one pays 800 more; an online battle pays half as much again on top. A battle quit from the pause screen pays nothing. The battle report's CREDITS page shows the pay item by item.

A new captain owns one ship of each class, and each ship keeps her own upgrades: if a captain owns two of a class, each is upgraded separately. More ships are bought in BUY SHIPS (on the Dashboard, or Z in the Shipyard): each campaign win unlocks one. SHIPYARD on the Dashboard lists them with their ratings (100 stock); A opens a ship's yard:

- **Refit (historical):** where the real ship had a later wartime refit, she can be given it, and nothing she never had: King George V as in 1945 (Type 277 and Type 274 gunnery radar, 64 pom-poms, Bofors), Belfast as in May 1945, Tartar with her Type 285 gunnery radar, Fletcher's 1943 Bofors, Prinz Eugen's and Yamato's 1945 light AA, and Yukikaze as in 1945, X turret landed for 25 mm guns and radar fitted. Ships whose fit was already their last get none. Sources in [SHIPS.md](SHIPS.md#refits). 5000 credits
- **Crew training (game upgrade):** gunnery, loading, damage control and engineering, three levels each (1500, 3000, 6000 credits)
- **Dockyard tiers (game upgrade, not historical):** four tiers bought in order, each a choice of fits for the way you fight: I propulsion (turbine overhaul, steering gear or a balance of both), II fire control (turret drives, rangefinders or a secondary director), III protection (added plating or subdivision against flooding), IV armament (heavy shells, capped AP or ready racks). 2000, 4000, 7000 and 10000 credits; changing a tier's fit costs it again

The rating goes up with each upgrade and is shown in the Shipyard, in Ship Select and on the Quick Play setup. R in the Shipyard turns on **stock ships**: player 1's captain (online, the host's) then sails every ship in the battle unimproved. Online, each player's ship sails with her own captain's upgrades.

### Features

- Three 100 km x 100 km seas, picked with the D-pad left/right: Open Atlantic, Archipelago and Coastal Strait; fleets start 45 km apart, out of gun range; map edges marked with posts every 4 km. NetCart games can also use the 12 real-world seas of the campaign, by day or night
- Real gun ranges (King George V about 33.5 km, Bismarck about 36.5 km) with time running 4x: ships and shells move 4 times faster than real life, the speed readout shows real knots
- 50 WWII classes, Allies (US, UK) vs Axis (Germany, Japan), and their sister ships: Iowa, Baltimore, Fletcher, King George V, Belfast, Tartar, Bismarck, Prinz Eugen, Z1 Leberecht Maass, Yamato, Mogami and Yukikaze, the submarines Gato, Upholder, U-47 and I-58, the carriers, and the 30 classes of the campaign (Hood, Rodney, Royal Oak, Scharnhorst, Graf Spee, Kongō, Fusō, North Carolina, West Virginia, Yorktown, Kaga, U-505 and more), with real speeds, gun ranges, reloads and armour (see [SHIPS.md](SHIPS.md)); pick yours in Ship Select
- Engine telegraph from Full Astern to Full Ahead, rudder, island grounding
- Main battery: turrets train toward your gun bearing within their firing arcs, barrels elevate, shells fly real arcs with dispersion and flight time
- Secondary battery: the ship's real secondary guns (not the main turrets, not AA), mounted where they were on the real ship. R fires every loaded mount that bears on the nearest enemy; each gun aims itself with lead and has its real range and rate of fire. Ships that had no secondaries (destroyers) have none
- Torpedoes: destroyers and cruisers carry the tubes and torpedoes they really had (Fletcher's ten Mark 15s, Yukikaze's and Mogami's Type 93 "Long Lance" with reloads, Prinz Eugen's G7a...), each with its real speed settings, ranges and warhead. Hold R to aim: a line of dots shows the track to the setting's range (yellow when a launcher bears, red when none does) and a diamond marks where to aim to meet the target. R+Z fires a spread from every loaded launcher that bears; R+C-up/C-down changes the speed setting. Steam torpedoes leave a wake you can see coming; the Type 93's is almost invisible. A track coming at you is called out (TORPEDO TRACK 140 STBD), and computer ships turn to comb the ones they see. See [SHIPS.md](SHIPS.md)
- Submarines: Gato, Upholder, U-47 and I-58, with their real torpedoes, bow and stern tubes, reloads, surfaced and submerged speeds, diving times, test depths and battery endurance. Three depths on the D-pad: surfaced (diesels and the deck gun, seen like any ship), periscope depth (on the battery at her slow submerged speed, torpedoes ready, only the periscope shows, the view at the water's surface) and deep (hidden, no firing, below the reach of charges set too shallow). The battery runs down submerged, faster at speed, and recharges on the surface. A periscope sighted close in gives her away. Computer submarines start on patrol ahead of their fleet, dive as the enemy comes in sight, work ahead of their target, fire from close in and go deep when an escort has them
- Anti-submarine warfare: Fletcher, Tartar, Z1, Yukikaze and Belfast have sonar and their real depth-charge racks, throwers and loads (Mark 6, Mark VII, WBD, Type 95). Sonar finds a submerged submarine out to 2.3 km, loses her close in, and is deaf above 20 knots; contacts show as an orange diamond. D-pad down drops a pattern (throwers abeam, racks rolling charges astern), D-pad left/right sets the depth: sonar gives none, so it is your guess. Computer escorts hunt contacts, slowing to listen and coming round for attack after attack; ships without depth charges keep clear
- Maps and radar: L opens a full map of the sea in your own screen while the battle goes on. It shows every surface ship live from overhead, with course lines 3 minutes ahead, running torpedoes (the enemy's by their wakes), sonar contacts and your guns' reach. The stick moves a cursor that gives range and bearing from you and names the ship under it; A / B zoom to 2x and 4x. The HUD has a minimap of the whole sea and a radar scope, ship's head up, with the ship's real radar set and range from SHIPS.md (SG on the American ships, Type 273 on Belfast, FuMO 23 on Bismarck, Type 22 on Yamato). Ships that had no radar on their date show NO RADAR and only what their lookouts see. On a carrier, the map's cursor aims your air strikes
- Carriers: Essex, Ark Royal, Graf Zeppelin and Akagi, with their real air groups (Hellcats, Helldivers and Avengers; Fulmars and Swordfish; Bf 109Ts and Ju 87Cs; Zeros, Vals and Kates) and aircraft torpedoes. On the full map the D-pad picks an order (TORPEDO, DIVE, ESCORT, CAP, RECALL) and Z gives it at the cursor: the planes take off one at a time and form up, fly out at their real speed while you watch them live on the map, attack, and come home to land and rearm. Torpedo bombers come down to drop on a lead; dive bombers dive one after another and their bombs fall like shells. Fighters patrol over a point or a ship and go after enemy flights, or escort a strike. Every ship's light AA and dual-purpose guns fire at planes in reach with their real rates and ranges, and planes go down one at a time. Computer fleets bring a carrier with an air officer who keeps fighters over the fleet and sends escorted strikes, carriers first. Figures and the game figures behind them: SHIPS.md
- 10 zoom levels: levels 1 to 3 are chase views, 4 to 10 are a large round scope from the bridge that looks where your guns will land
- Bullet cam: on the shot predicted to sink the enemy, the camera rides the shell in, then holds about 300 m short of the target to show the impact
- Collision warning: your course is projected 8 seconds ahead; a red arrow points toward a predicted collision with an island or ship (in the black area around the scope, or at the screen edge), with a countdown, blinking faster under 3 seconds
- Rumble Pak: light pulses when a collision is under 3 seconds away; heavy rumble when you're hit, run aground or ram another ship
- Ship Select: press A on the setup screen. One tab per ship type (battleship, cruiser, destroyer, carrier, submarine), switched with L and R; the D-pad left/right goes through your side's ships of that type. The chosen ship is shown close up in the water, the camera circling it (the stick turns it), with its nation, tonnage, speed, main and secondary guns, gun range, belt armour, reload, torpedo tubes and the battle its armament is taken from. A chooses, B goes back. Submarines show their diving time, test depth and battery; escorts their depth charges
- The main menu, the single-player setup and the pause screen show the controls on a controller diagram
- Damage where the shell lands: hits are placed on the bow, forward turrets, midships, after turrets or stern, and a shell that gets through the belt can knock out a turret (wrecked if hit again before the crew repair it), damage the engines (lost speed), jam the steering gear or let the sea in; hits above the deck and shells that burst on the armour start fires. The crew put out fires, stop flooding and repair turrets and steering over time. Ships are hit only where their model is: the hull up to the deck, deckhouse, bridge, funnels and turrets
- Battle feedback: a hit marker for your hits (HIT, or HIT - NO PENETRATION when the belt held), damage reports for your ship and your targets (B TURRET KNOCKED OUT, BISMARCK: ON FIRE...), a damage diagram of your hull by section, knocked-out turrets in red on the gun bars, flames and smoke on burning ships, and an after-battle report in five pages (LEFT/RIGHT): the result and, in the campaign, each side's objective and the ending; every ship's hull left, hits out of rounds fired, damage done and kills; each player's weapons in detail and each side's totals; the timeline of sinkings and events; and the credits paid, item by item
- Computer-controlled ships fight like their captains would: each picks a target it can hurt, and a range from both ships' guns and armour (a stronger ship closes in, a weaker one keeps its distance). It steers to keep its guns bearing, zigzags when shells fall close, and keeps clear of islands, the map edge and its own ships. Its gunnery ranges in: the first salvos fall off target and walk in, with half salvos while ranging and full broadsides once on. Change course or speed and its solution is spoiled, so evasive steering pays off. It fires its secondaries whenever an enemy is in their reach, and launches torpedoes at a target that holds its course inside their range, keeping clear of its own ships' path; a weaker ship with torpedoes closes in to use them
- Fonts and art: a title screen (a battleship firing at dusk, the name in stencil letters), the menus over a darkened sea with stencil headings, and a HUD with dark see-through plates behind its text, icons beside its lines (ship type, telegraph, damage, bearing, guns, torpedoes, depth, aircraft, depth charges) and bracketed minimap frames. The HUD font is Silkscreen redrawn on a fixed 6-pixel grid with an outline, so it reads over sea and sky; headings are Saira Stencil One. All the art is drawn by `tools/gen_art.py`; see Building
- Islands with their own shapes, beaches, forest and rock, seen on the horizon from 36 km away and coming out of the haze as you close them; shell splashes that rise and collapse into foam; wakes and bow waves; funnel smoke; and fire and smoke where a ship has been hit
- Sound: gunfire by calibre (distant guns rumble), shell whistle for enemy shells about to land near you, splashes, hits, sinking, engine and sea, menu sounds and an original menu theme. Sounds are placed by distance and bearing (panned in single view) and arrive late from far away, at the speed of sound. All sounds are made by `tools/gen_audio.py`

## Controls

Hold the control stick with your left hand and the C buttons with your right.

| Input | Action |
| --- | --- |
| Control stick | Move the reticle: left/right swings it, up/down moves it out/in by range. It moves at a steady on-screen speed at every zoom level |
| C-up / C-down | Engine telegraph up / down |
| C-left / C-right | Rudder (hold to turn; eases back amidships when released) |
| Z | Fire the next loaded gun of the main battery |
| R (tap) | Fire secondary battery (on release) |
| R (hold) + Z | Fire torpedoes along the gun bearing |
| R (hold) + C-up / C-down | Torpedo speed setting: faster / slower and longer-ranged |
| L | Full map (L again closes it): stick moves the cursor, A / B zoom |
| D-pad left / right, then Z (carrier, map open) | Pick an air order (torpedo strike, dive bombers, escort, fighter patrol, recall), and give it at the cursor |
| D-pad up / down (submarine) | Shallower / deeper: surfaced, periscope depth, deep |
| D-pad down (escort) | Drop a depth-charge pattern |
| D-pad left / right (escort) | Depth-charge depth setting |
| A / B | Zoom in / out |
| Start | Start the battle; pause (not in NetCart games); in split screen, players 2-4 press Start to join |
| D-pad (menus) | Choose; left/right picks the map, up/down steps to the next ship |
| A (setup screens) | Open Ship Select: L/R change the ship type, D-pad left/right the ship, stick turns the view, A chooses, B goes back |
| A / B (menus) | Select or confirm / back; B on the pause screen quits to the menu |

**Firing, gun by gun:** each press of Z fires one gun, not a whole turret. The guns take turns across the turrets (first gun of A, B and Y, then the second of each, and so on), and each gun reloads on its own, so a ship gets as many shots per reload as it has guns: King George V 10, Bismarck 8, Belfast 12. Tap Z quickly for a full broadside, or space the shots out to keep a steady stream of fire and walk them onto the target.

**Gun bars:** each main turret has a bar split into one segment per gun (King George V's quad turrets show four). A segment empties when its gun fires and refills over the reload time. Green = loaded and on the reticle, yellow = loaded but the turret is still training, orange = reloading. A white tick marks the gun the next press of Z fires.

**Reticles:** a white cross on the water marks where your shells will land (in the scope, the crosshair centre does this). A small square marks where the turret of the gun that fires next is actually pointing right now: green when it's on the reticle, yellow while it trains, orange while reloading. The reticle moves quickly; the turrets follow at their real, slower traverse speed.

The HUD also shows `BRG` gun bearing from the bow, `EL` elevation, `RNG` where shells will land, and `TGT` range to the enemy.

**Torpedoes:** on ships with tubes, a line above the gun readout shows the torpedoes loaded, the speed setting and its range, and the time left on a reload with the spares still aboard. It turns yellow while R is held.

**Submarines and depth charges:** a submarine's line above that shows the depth ordered and her depth now (DIVING or SURFACING while she changes), and the battery (red below 20%). A submarine's bow tubes fire at targets up to 90 degrees either side of the bow, her stern tubes the same off the stern. An escort's line shows the depth charges left, the depth setting, and the distance and bearing of the nearest sonar contact.

## Performance

Battles are drawn at 30 fps: every other TV frame, 25 fps on PAL. So are ship select and Buy Ships, which draw a ship in 3D; the other menus are drawn at 60 fps. Drawing half as many frames halves the RSP and RDP work per second. That keeps emulators at full speed, so the sound doesn't stutter, and leaves the console room in heavy scenes. The limit is `display_set_fps_limit` in `main.c`. The benchmark, trailer and fixed-step test builds draw every frame. Target: 20 fps minimum in heavy scenes. Pause and press **L** to show the frame counter.

Benchmark ROM: `make PERFTEST=1 BUILD_DIR=build_perf ROMNAME=naval_perf` runs a 5 vs 5 AI battle, cycling 1, 2 and 4 views with the chase camera and the scope, and shows a results table. Add `PROFILE=1` for per-section timings (these pause at each step, so frame rates read lower).

Results in Ares, alpha 0.5, 10 ships in combat (measured on the N64's own clock; real hardware still to confirm):

| Views | Chase | Scope |
| --- | --- | --- |
| 1 | 56 fps | 47 fps |
| 2 | 33 fps | 33 fps |
| 4 | 25 fps | 22 fps |

**Expansion Pak:** detected and shown on the menus ("8MB"). Not required yet; planned for later builds.

## Not in yet

- More campaign battles, and more ships for each side
- Deck armour against bombs (a bomb is never stopped by armour yet)

See [MANUAL.md](MANUAL.md) for the player's manual (as a PDF: [manual/](manual/NavalCombatOperations-Manual.pdf)) and [CHANGELOG.md](CHANGELOG.md) for what changed in each build.

## Fonts

Both fonts are under the SIL Open Font License 1.1; the licences are in `assets/fonts/src/`.

- **Silkscreen**, by Jason Kottke (Copyright 2001 The Silkscreen Project Authors). The HUD font `assets/fonts/nco_hud.ttf` ("NCO HUD") is a modified version: the same glyphs set on a fixed 6-pixel grid, with a serifed I. It stays under the OFL.
- **Saira Stencil One**, by Omnibus-Type (Copyright 2019 The Saira Stencil Project Authors), used as it is for headings and the logo.

## Building

1. Install the libdragon toolchain, and libdragon itself from the fixed fork [xenocide21/libdragon](https://github.com/xenocide21/libdragon) (default branch `preview`): the upstream preview branch plus two OpenGL vertex-loader fixes and a fix for a freeze on real consoles (also in `patches/`). Without the first two the 3D can crash at random; without the last the picture can freeze on a real N64 while sound plays, which no emulator shows, so `make` refuses a libdragon that lacks it. Upstream libdragon was archived on 1 Oct 2026, so the fixes live in the fork. Set `N64_INST` to the install path.
2. Run `make` in this folder. The sounds in `assets/audio/`, the fonts in `assets/fonts/` and the pictures in `assets/gfx/` are converted into the ROM's filesystem. They are made by scripts and committed, so the build needs no Python packages: `python3 tools/gen_audio.py` (needs numpy) regenerates the sounds, `python3 tools/gen_fonts.py` (needs fonttools and Pillow) the HUD font, `python3 tools/gen_art.py` (needs Pillow) the pictures. To use your own art, replace a PNG in `assets/gfx/` with one of the same size. The ROM is `naval.z64`, tagged at the end as a NetCart game.

Recommended for testing: Ares, or real hardware via a flash cart. libdragon's OpenGL output needs an accurate RDP, so older high-level emulator plugins may draw it wrong.

**Testing NetCart:** no NetCart hardware exists yet. The [N64-NetCart](https://github.com/xenocide21/N64-NetCart) repository has a reference emulator that models it, and a test that drives four consoles through the menus into a battle. `make AUTOTEST=1 NETPLAYERS=4 ROMNAME=naval_net` builds the test ROM it uses.

**Simulation check:** `make AUTOTEST=1 SIMCHECK=1 BUILD_DIR=build_sim ROMNAME=naval_sim` (or `PERFTEST=1` instead of `AUTOTEST=1` for a 5 vs 5 battle) builds a ROM with a fixed time step, random seed and strict float maths that records a hash of every ship and shell each simulated second. `node tools/simcheck.js <reference core n64.js> naval_sim.z64 [frames]` runs it in the NetCart reference emulator and prints the hashes. Build the same check ROM before and after a change and compare the output: if they match, the battle plays out exactly the same.

## Source layout

| File | What it does |
| --- | --- |
| `src/main.c` | Start-up and the frame loop |
| `src/battle.c` | Battle state (ships, shells, players) and setting up a battle |
| `src/sim.c` | Ballistics, gunnery, hits and armour, ship movement, collisions, bullet cam |
| `src/damage.c` | Hit locations, turrets, engines, steering, fires, flooding, repairs, battle statistics and damage reports |
| `src/ai.c` | Computer-controlled ships: targets, range, steering, fire control, torpedo attacks, hunting submarines, the submarine captain |
| `src/torpedo.c` | Torpedoes: launchers, spreads, running, hits, reloads, warnings |
| `src/sub.c` | Submarines: diving, the battery, who can see her; sonar contacts; depth charges |
| `src/input.c` | Controller input, the AUTOTEST demo player, Rumble Pak |
| `src/render.c` | 3D drawing and cameras |
| `src/hud.c` | 2D overlay (HUD, scope, warnings, controls diagram) and the whole battle frame |
| `src/tacmap.c` | The full map (L), the HUD minimap and the radar scope; carriers' air orders |
| `src/air.c` | Aircraft: flights, launches and landings, strikes, fighters, air combat, anti-aircraft fire, the AI air officer |
| `src/menu.c` | Menus: the title, the captain's Dashboard, captains and service record, Shipyard, Buy Ships, the campaign screens |
| `src/campaign.c`, `src/campaign_data.c` | The campaign: its battles (fleets, positions, briefings, objectives), difficulty, unlocks |
| `src/save.c` | Saves: the three captains in SRAM, battle records, owned ships, campaign progress, Controller Pak copies |
| `src/shipsel.c` | Ship Select: tabs by ship type, close-up of the ship in the water, its particulars |
| `src/netplay.c` | Online play: the game's packets over NetCart (see NETPLAY.md) |
| `src/netcart.c` | NetCart driver |
| `src/gfx.c` | Fonts, title and menu pictures, HUD plates and icons |
| `src/audio.c` | Sound effects, engine and sea loops, menu theme (libdragon mixer) |
| `src/ships.c` | Ship data table and ship models (see SHIPS.md) |
| `src/maps.c` | Maps, generated by `tools/genmaps.py` |

`tools/aisim/` builds the simulation and AI for a PC to play out many battles in seconds (`make -C tools/aisim`, options at the top of `aisim.c`): win rates, hit rates, ranges fought at, groundings and collisions. `-o` gives the Axis the AI as it was in alpha 0.10, for comparison. `tools/aisim/balance.py` runs the campaign's battles in parallel and prints, per battle, the historical winner's share, the length and the credits a replay pays, at a difficulty (`-D`), for a side (`-P`) and with the player's ship upgraded (`-U`); see CAMPAIGN.md. It does not rebuild `aisim`: run `make -C tools/aisim` first.

Each `.c` file has a matching header listing what other files use from it; `src/game.h` holds the shared ship and map types.

## License

MIT, see [LICENSE](LICENSE). The two fonts are not covered by it; they stay under the SIL Open Font License, see [Fonts](#fonts).
