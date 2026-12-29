# Changelog

## Alpha 0.10.1 (2026-12-27)

- Built with a libdragon fix for a freeze on real consoles (`patches/libdragon-syncfull.patch`, in the fork since 73df9c6): with sound mixed while pictures overlap, the graphics chip could be given its next work too early and stop. Found and cured in Street Racer 64 on a PAL N64; NCO has the same pattern, but has not been seen to freeze and this build is not yet tried on a console. The Makefile refuses a libdragon without the fix
- Downloads come with NetCart Desktop 0.5.0 (was 0.2.1): the native ares core where the PC has Vulkan, a launch error fixed, steadier sound, a Controls menu, a controller test and controllers known by model
- A download for Intel Macs (macOS 12 or newer) with NetCart Desktop 0.5.1, not yet tried on a real Mac
- The player's manual as a PDF (`manual/`, made from MANUAL.md), and everything for the itch.io page (texts, pictures, devlog) in `itch/`

## Released on itch.io as Alpha 0.10 (2026-12-23)

- Ship select and Buy Ships, which draw a ship in 3D, are drawn at 30 fps like battles (the other menus stay at 60): the heaviest screens in the game for a software-rendering emulator. On the Orion web emulator, ship select's cost per TV frame fell by about 30% in our measure. The showroom's turning and the yard's messages count time, not frames
- Campaign difficulty also scales the damage the enemy takes from every weapon (Easy x1.2, Hard x0.9), so it counts in battles won by torpedoes, bombs and depth charges; milder gunnery and damage figures (Easy x1.4 aim error, x0.8 damage taken; Hard x0.8 and x1.15). Easy pays 60% (was 75%) so it no longer out-earns Medium. Measured: the side you play wins 87/63/45% (Allies) and 77/37/17% (Axis) on Easy/Medium/Hard (CAMPAIGN.md)
- Upgrades: the turbine overhaul is +4% top speed (was +6%; the balanced refit +2%, was +3%), and a scripted jam (Bismarck's rudder) lasts its set time whatever the damage-control training: both let a lone raider escape far more often than history allows. Measured effect of upgrades on the odds in CAMPAIGN.md
- Campaign re-balanced with a sounder measure (the computer's own targeting for every ship, starts nudged per run): Scapa's destroyers raise steam 3.5 minutes after the first hit; Guadalcanal's hold 4.9 minutes; Surigao's 4.5 (the 3.2 merged before was a leftover from tuning); Midway's limit 15 minutes. History's side wins 53-77% in all 14
- tools/aisim: `-J` nudges the starts, `-U` upgrades the player's own ship in a campaign battle, each run prints what the player's ship would be paid (the game's own `pay_battle()`, now shared); balance.py reports it
- Battles are drawn at 30 fps (25 on PAL), menus at 60: half the RSP and RDP work, so emulators keep full speed and the sound doesn't stutter. Sound ages and campaign messages now count time, not frames
- Campaign balance (CAMPAIGN.md): every battle tuned with the computer on both sides, at the 30 fps step, so the side that won in history wins 60-85% and a battle lasts about 6-12 minutes. New scripted moments from the day: Fraser holding his destroyers at the North Cape, Lee holding fire and South Dakota's power failure at Guadalcanal, Oldendorf holding fire at Surigao, Condition II at Savo, the torpedo squadrons at Midway. U-505's depth charges hole her only if she is still shallow
- Fixes: at Midway the 10:22 attack hit Hiryū instead of Sōryū and the 17:00 strike Sōryū instead of Hiryū; two destroyers at Surigao started on Hibuson Island; a scripted air strike was dropped when all 24 flight slots were in use (now 32 slots; NET_VERSION 14)
- Campaign, second round (see CAMPAIGN.md):
  - 14 battles, seven a theatre. New: Scapa Flow (1939), Bismarck's last battle (1941), the Barents Sea (1942) and the capture of U-505 (1944) in the Atlantic; Savo Island and Tassafaronga (1942), Surigao Strait (1944) and Operation Ten-Go (1945) in the Pacific. The first six were reworked
  - Objectives for both sides, and the computer plays to them: a ship that must escape runs for her goal, escorts screen the ship they guard, merchantmen turn away, hunters go for the ship that matters, a U-boat lies off an anchored target to fire. The first side to meet its objective, or to leave the other unable to, wins (the player's side on a tie); at the time limit the side history favours wins. Objectives: sink, survive, escape, reach a place, and capture (force a U-boat up, cripple her and come alongside)
  - Scripted moments, as on the day, told in a story panel and in the battle's log: air strikes (Ark Royal's Swordfish, Midway's dive bombers, Ten-Go's waves), torpedo hits (Bismarck's rudder, Canberra, Minneapolis and New Orleans, Fusō), a jammed rudder that can be freed, a holed U-boat forced to surface, radar blinded by land echo, orders to stand or to raise steam. Each battle has two endings, as it happened and as it might have been
  - Each battle unlocks one ship per side to buy (Royal Oak, U-48, Rodney, Tirpitz, Onslow, Lützow, Guadalcanal, U-505, Vincennes, Chōkai, Minneapolis, Kagerō, West Virginia, Yamashiro, Hornet, Musashi…); sisters are no longer for sale just because you own the class
  - In battle, a panel shows your objective's progress, the enemy's, and the time left
  - Night battles: dark sky and sea, fog closing to 8 km and a dimmed view; ships are seen by lookouts (7 km, 3 km for a surfaced U-boat), by radar out to its range, or by their gun flashes and fires (15 km). Seven campaign battles are fought at night
  - 13 new classes, armed as on the day: Royal Oak, Rodney, the O class (Onslow), Sheffield, Liberty ships (merchantmen, campaign only), the Edsall class (Pillsbury), U-505 (Type IXC), Aoba, Furutaka, Minneapolis (New Orleans class), Fusō, and Tennessee and West Virginia as rebuilt by 1944; and sisters for the battles (Z6, Z16, Hipper, Lützow, Tirpitz, Musashi, Canberra, Kagerō…). 50 classes in all. Six-turret ships are supported (Fusō)
  - The British 21-inch Mark VII torpedo (Exeter, Ajax, Jamaica, Sheffield) is now an estimate two grades below the Mark IX: 32/26 kn, 7,680/9,880 m, 272 kg. Flagged in SHIPS.md
  - Seven new maps from the real coastlines: Scapa Flow, the Atlantic west of Brest, the Barents Sea, off Cape Blanco, Surigao Strait and the East China Sea
- Battle report in five pages for every kind of battle (LEFT/RIGHT, L/R or C-left/right): RESULT (in the campaign, both sides' objectives and how they stood, the ending, the ship unlocked), SHIPS, WEAPONS (each player's accuracy, torpedoes, bombs, depth charges, damage done and taken; each side's totals), LOG (the timeline in battle minutes) and CREDITS (item by item)
- Credits only from the Dashboard: its CAMPAIGN and NETCART BATTLE pay; Quick Play, split screen and NetCart from the title screen don't (they still go on the service record)
- NetCart: the host can pick any of the campaign's real-world maps as well as the open seas, and day or night (R in battle setup); both go to every console. On a real-world map, a ship whose start is ashore is moved to open water. NET_VERSION 13 (turret fields are sent for the turrets a ship has, up to six, and the report's figures go in a packet of their own, so a battle of ten battleships stays inside one 1,400-byte packet)
- AI: a submarine attacking a stopped ship lies off on her beam, past the torpedoes' arming run, instead of closing to point-blank range
- aisim: `-c B` runs campaign battle B with the computer on both sides and prints its log, `-C` tabulates every battle, `-T` traces each minute, `-L` lists the campaign
- Campaign (see CAMPAIGN.md):
  - Six real battles on maps of the real places, in two theatres played in date order, from either side. Atlantic: the River Plate (1939), the Denmark Strait (1941) and the North Cape (1943). Pacific: Midway (1942), Guadalcanal (November 1942) and off Samar (1944). Each has the real ships on both sides, a briefing, and each side's real objective: sink the flagship or the carriers, escape, reach Lunga Point, or keep the escort carriers afloat for 25 minutes. A win opens the next battle
  - Difficulty per captain: Easy, Medium or Hard sets the enemy's gunnery, the damage your side takes and the pay (75 / 100 / 150%)
  - Winning a battle puts every ship that fought in it, on both sides, up for sale, and the first win on each side pays a bonus
  - 17 new classes, each armed as in her battle: Graf Spee, Scharnhorst, Hood, Exeter, Ajax, Jamaica, Norfolk, Saumarez, North Carolina, South Dakota, Yorktown, Gambier Bay, Kongō, Takao, Kaga, Sōryū and Hiryū, with new aircraft (F4F, FM-2, SBD, TBD) and guns. Sources and the flagged gaps are in SHIPS.md
  - Sister ships: every class has its real sisters (Prince of Wales and Duke of York, Washington, Enterprise and Hornet, Kirishima, Atago, Johnston and Hoel…), each her own ship with her own upgrades, and Flugzeugträger B, Graf Zeppelin's sister. A captain can own up to 64 ships
  - Maps: the six battle maps are drawn from the real coastlines, with pack ice in the Denmark Strait, and are kept for the campaign; quick battles still use the three open seas
- Captain's dashboard: choosing a captain from the title opens the Dashboard, with the captain's credits, fleet, best rating, battles and campaign progress. From it: CAMPAIGN, SHIPYARD (upgrades), BUY SHIPS, NETCART BATTLE, SERVICE RECORD and CHANGE CAPTAIN. The title screen is now DASHBOARD (CAPTAINS until one is loaded), QUICK PLAY (formerly Single Player), MULTIPLAYER (split screen) and NETCART
- Buy Ships: the list of ships for sale beside a window showing the chosen ship in the water, turning, with her name, hull number, class, side, speed, tonnage and price
- Ship Select shows the rating, crew training, refit and tiers of each of the captain's ships
- Saves moved from EEPROM to 32 KB SRAM, to fit the larger fleets. Captains saved on the EEPROM in alpha 0.10 don't carry over, but a copy on a Controller Pak converts when loaded
- Netplay: the ship's hull travels with each pick, so two players can sail different ships of one class. NET_VERSION 12
- Test builds: `CAMPTEST=n` (with `AUTOTEST=1`, and `CAMPSIDE=1` for the Axis) starts campaign battle n directly; with `SAVETEST=1` the enemy starts nearly sunk
- Credits and the Shipyard:
  - Credits for every finished battle: the result (1000 / 600 / 300), damage done for the size of your ship (up to 3000), 400 a ship sunk, 5 a hit. Ships commanded by people pay double for damage and 800 more for a sinking; online battles pay half as much again. Shown on the battle report and the title screen
  - Each captain owns ships, one of each class to start, and each ship keeps her own upgrades (up to 24 ships a captain; captains saved before this get their ships on loading)
  - SHIPYARD on the title screen: each ship's rating, and her yard: the real later refit where she had one (KGV and Belfast 1945, Tartar's Type 285, Fletcher 1943, Prinz Eugen and Yamato 1945, Yukikaze 1945 with X turret landed), crew training on four tracks, and four dockyard tiers of two or three choices. Crew training and the tiers are game upgrades and are marked so; the refits are sourced in SHIPS.md
  - Stock ships: a switch in the Shipyard that sails everyone unimproved (player 1's or the host's captain decides)
  - Online: a guest's pick carries the upgrades of the ship picked, and the host's START carries every ship's; the end-of-battle state carries damage and sinkings against people's ships. NET_VERSION 11
  - A stock ship fights exactly as before: the SIMCHECK hashes match the previous build. aisim takes `-U HEX` for the Allied ships' upgrades: fully upgraded, KGV beat Bismarck 31 times in 40 against 22 stock
- Sides: player 1 now picks Allies or Axis (R on the single player and split-screen setup), so one player can sail every ship. In split screen, player 3 sails with player 1 and players 2 and 4 take the other side. Switching sides swaps every player's ship for its counterpart on the other side. Online games keep their fixed seats (odd seats Axis)
- Saves, on a 16 Kbit cartridge EEPROM:
  - Three captains, each named on a letter grid. Each keeps the side, ships and map it last chose, and a service record: per ship class, battles, wins, losses, ships sunk, damage done (as the battle report counts it) and hits out of rounds fired; and the five best battles by damage done
  - CAPTAINS on the title screen: pick (SAIL AS THIS CAPTAIN), see the SERVICE RECORD (totals, most-sailed ship, best battles, then a page per eight classes sailed), RENAME, COPY TO CONTROLLER PAK, DELETE. An empty slot offers NEW CAPTAIN or LOAD FROM CONTROLLER PAK. The title shows the captain sailing; starting a mode with none asks for one
  - Recorded when a battle ends, for player 1 (online, this console's player). A battle quit from the pause screen isn't recorded
  - The EEPROM is written in the background, and only the 8-byte blocks that changed. Each captain has a checksum; one that fails it reads as an empty slot. 116 bytes per captain were kept for credits and upgrades
  - Controller Pak: a captain is one note (`NCO <NAME>`) in player 1's controller, so it can be taken to another cartridge
  - With no save chip, captains last until power off. The ROM header asks for EEPROM 16K, so flash carts and emulators that read it set it up
  - The game reads the EEPROM itself with the standard 8-byte read: libdragon's own read asks for a ninth (status) byte, which mupen64plus answers with nothing, so every save read back empty there
  - Test build: `SAVETEST=1` (with `AUTOTEST=1`) sails as captain TEST in slot 1 and starts P1's enemies nearly sunk, so the battle ends and is recorded
- Graphics, second round:
  - Islands: each has its own shape, with rings from the shallows up wobbled so no two are alike and the summit off centre, and runs from beach to grass, forest and, on tall ones, bare rock, lit from one side. They are drawn out to 36 km and come out of the haze as you close them, instead of popping up a few kilometres off as flat domes. Islands still hide ships behind them. Ships still ground on the same circle as before, and the maps are unchanged
  - Shell splashes: a column of water that rises, collapses and falls back, spray blown from its foot and a ring of foam that spreads and fades. Explosions leave smoke
  - Wakes: churned white at the stern and fading as they spread; a bow wave and foam along the sides that grow with speed
  - Funnel smoke from every funnel (from Akagi's trunked funnel, over her side), darker and heavier the harder she steams or with her engine room damaged. It trails behind as she steams on and drifts with the wind
  - Fires: tongues of flame on the side toward you, under a thick black column of smoke. A badly damaged section smokes, and the worst ones show flames, so you can see where a ship has been hurt. Nothing is added to the network packets: it is all worked out from what is already sent
  - Ships: a dark boot-topping band at the waterline, sides that flare out to the deck edge, bridge windows and a yard on the mast
  - Smoke, spray, foam and wakes are see-through, and fade into the haze by hand (libdragon's fog can't be used with see-through drawing)
  - Each map's island shapes are built the first time it is played, not at boot, so the title screen still comes up as fast
  - Speed, in the 5 vs 5 benchmark (one view, two, four): Open Atlantic 57.8 / 45.3 / 27.1 fps against 57.8 / 46.9 / 29.5 before; Archipelago 54.6 / 37.4 / 23.5 against 56.7 / 42.6 / 27.2; Coastal Strait 57.6 / 40.4 / 24.6 against 57.8 / 42.5 / 27.0. Split-screen views draw fewer smoke puffs, coarser wakes, and no bow waves or side spray
  - Test builds: `SEA=n` starts on map n without the map demo. `SCENE=1` (with `AUTOTEST=1 SEA=1` or `2`) moves the demo ship between viewpoints every 4 s, near and far from land. `SHOWFIRE=1` now also damages the bow and stern
- Fonts and graphics:
  - New HUD and menu font: Silkscreen, set on the same fixed 6-pixel grid as before so every layout still lines up, with a dark outline so it reads over sea and sky. Headings are in Saira Stencil One. Both are open-licensed (SIL OFL)
  - Title screen: a battleship firing at dusk, the name in stencil letters, the version, and the three modes on a plate
  - The other menus, Ship Select, the battle report and the pause screen have stencil headings over a darkened sea
  - HUD: dark see-through plates behind the top and bottom text, icons beside each line in the full-size layouts, and bracketed minimap frames
  - All art is drawn by `tools/gen_art.py` and the HUD font made by `tools/gen_fonts.py`; the results are committed, so the build needs no Python. If the files are missing from the ROM, the game falls back to the old debug font and plain colours
- Carriers and aircraft:
  - Essex, Ark Royal, Graf Zeppelin and Akagi are playable, with flight decks, islands (Akagi's to port, with her funnel trunked down to starboard) and their real air groups on their dates: 36 Hellcats, 36 Helldivers, 18 Avengers; 18 Fulmars, 36 Swordfish; 12 Bf 109Ts, 30 Ju 87Cs; 24 Zeros, 18 Vals, 18 Kates. Aircraft speeds, bombs and the Mark 13, Mark XII and Type 91 aircraft torpedoes are the real ones (sources and game figures in SHIPS.md)
  - Air orders on the full map: the D-pad picks TORPEDO, DIVE, ESCORT, CAP or RECALL, Z gives it at the cursor. A flight of up to 12 planes takes off one at a time, forms up over the carrier, flies out, attacks, and comes home to land one at a time and rearm (20 minutes real). The map shows every flight your side can see, with your strikes' lines to their targets; zoomed in, their plane counts
  - Torpedo bombers come down to 30 m and drop on a lead inside 1 km; dive bombers dive one after another from 1,200 m and their bombs fall like shells, aimed where the ship will be. Fighters patrol a point or stay over a friendly ship, going after enemy flights (bombers first) out to 30 km with radar in the fleet; escorts take on the fighters that come at their strike
  - Anti-aircraft fire: every ship's light AA (Bofors, Oerlikon, pom-poms, 3.7 cm, 2 cm, Type 96...) and dual-purpose guns (with the proximity fuze on US ships from 1944) fire at the flights in reach with their real rates and ranges; planes go down one at a time, with flak bursts round them
  - A bomb on a carrier wrecks planes on board and closes her flight deck for a while
  - HUD: the carrier's squadrons ready and planes up; an AIRCRAFT warning with count, type, bearing and range when an enemy strike your side can see comes within 15 km. The battle report gives a carrier's bomb hits (MAIN) and aircraft torpedo hits (TT)
  - Computer fleets now go battleship, carrier, destroyer, cruiser, submarine; the carrier starts 4 km behind and keeps 25 km from the enemy. Her air officer keeps fighters over the fleet and sends escorted torpedo and dive bomber strikes, carriers first
  - Network version 10: the AIRCRAFT packet (flights and carriers' squadrons, 5 a second), the air order and map cursor in COMMAND, the bomb bit in SHOTS, and air figures in the battle report
  - Test build: `AIR=1` (with `AUTOTEST=1 PCLASS=3`) starts the demo player's Essex 12 km from the enemy carrier and orders strikes on the map. `tools/aisim` takes `V` for a carrier and reports bombs, aircraft torpedoes and planes lost
- Maps and radar:
  - L opens the full map in your own screen (the battle carries on; online too). Every surface ship shows live, with a course line 3 minutes ahead; your side's submarines dimmed when submerged; enemy submarines only when sighted, or as sonar contacts. Torpedoes running (the enemy's only by their wakes), a 10 km grid and your guns' range ring. The stick moves a cursor (range and bearing from you, and the ship under it); A / B zoom to 2x and 4x. C buttons still steer, Z still fires
  - HUD minimap of the whole sea, and a radar scope (ship's head up, sweeping) with each ship's real radar set and range, sourced in SHIPS.md. Ships with no radar on their date show NO RADAR and what their lookouts see (15 km). Echoes fade after the sweep passes; sonar contacts show in orange
  - Ship Select shows each ship's radar
  - Speed: the minimap and radar faces are drawn once per battle and copied each frame. In the benchmark they cost about 2 fps with two views (48.5 against 50.9) and about 3 with four (32 against 35); one view is unchanged at 58. A view with the full map open is cheaper than a 3D view
  - The FPS readout moved from L to L on the pause screen
  - Fixed: the sonar contact's bearing on the HUD was mirrored (it now reads clockwise, like the gun bearing)
  - Test build: `MAP=1` (with `AUTOTEST=1`) opens the map, runs the cursor to the enemy, zooms, closes and reopens it; with `PERFTEST=1`, players 2 and 4 keep the map open
- Submarines:
  - Gato, Upholder, U-47 and I-58 are playable, in Ship Select and in computer fleets (a submarine takes the fourth slot of each fleet). Each has her real torpedoes (Mark 14, Mark VIII\*\*, G7e, Type 95), bow and stern tubes and reloads, her real surfaced and submerged speeds, diving time, test depth and battery endurance; I-58 has no deck gun, as in July 1945. SHIPS.md lists the figures, the sources and the game figures
  - D-pad up/down: surfaced, periscope depth or deep. Diving takes her real diving time. Submerged she runs on her battery, which runs down faster at speed and recharges on the surface; at periscope depth she fires torpedoes and the scope view is at the water's surface; deep she is hidden and can't fire. Shells and torpedoes pass over a submerged boat. A shell through her hull on the surface may hole it: she can't dive again
  - Fixed tubes fire up to 90 degrees either side of the bow (or stern)
  - Her own side sees a submerged submarine as a dark shape under the water; anyone may see her periscope and its feather. Enemies see her (and mark her) only when a periscope is sighted close in
  - Computer submarines start on patrol ahead of their fleet, transit on the surface, dive when the enemy is in sight, work ahead of their target and fire from within 2.5 km (down the throat at an escort bearing down on them), go deep when an escort holds them, and surface to recharge when it is safe
- Anti-submarine warfare:
  - Fletcher, Tartar, Z1, Yukikaze and Belfast carry sonar and their real depth charges (Mark 6, Mark VII, WBD, Type 95), racks, throwers and loads
  - Sonar finds a submerged submarine out to 2.3 km, loses her inside 150 m and is deaf above 20 knots. Contacts are shared by the side and shown as an orange diamond; the HUD gives the nearest one's distance and bearing
  - D-pad down drops a pattern: throwers fire abeam, the racks roll charges astern. D-pad left/right sets the depth. A charge does full damage within its real lethal distance, a third at twice that (and may hole the boat, forcing her up), and some out to five times it
  - Computer escorts hunt contacts (one escort to each), slowing so their sonar can hear, attacking where the boat will be when the charges reach the setting, and trying a new depth each time. Ships without depth charges keep clear of contacts and shoot surfaced submarines. With only submerged submarines left, computer ships keep to the middle of the sea and escorts search for them
  - New damage reports: PRESSURE HULL HOLED, DEPTH CHARGES CLOSE ABOARD; a depth-charge burst sound
- Network version 9: the DEPTH CHARGES packet; ordered depth, pattern count and depth setting in COMMAND; submarines' depth, battery and holed hull, and escorts' charges in STATE; depth charges dropped and damaging with the end-of-battle figures (not shown on the report screen yet)
- Test builds: `SUB=1` (with `AUTOTEST=1 PCLASS=4`) puts the demo player's Gato at periscope depth with a Z1 crossing ahead; `SUB=2` (with `PCLASS=2`) the demo player's Fletcher with U-47 ahead, hunted with sonar and depth charges. `tools/aisim` takes `S` for a submarine in a fleet list and reports submarines sunk, ships they sank, time at each depth, and depth charges dropped and damaging
- Torpedoes:
  - Fletcher, Belfast, Tartar, Prinz Eugen, Z1, Mogami and Yukikaze fire the torpedoes they really carried (Mark 15, Mark IX or IX**, G7a, Type 93), from launchers where the real ones were, with each torpedo's real speed settings, ranges and warhead. Z1, Mogami and Yukikaze carry their reloads (18 minutes to reload, real time). SHIPS.md lists the figures and sources
  - Hold R to aim: dots along the track to the setting's range (yellow if a launcher bears, red if not) and a diamond where to aim to meet the target. R+Z fires a spread from every loaded launcher that bears; R+C-up/C-down changes the speed setting. A tap of R still fires the secondaries (now on release)
  - Torpedo HUD line (loaded, setting, range, reload); TORPEDO HIT hit marker and damage reports; a warning with bearing and side for a track coming at you; wakes on the water (barely visible for the Type 93); torpedo explosion sound
  - A hit floods the ship and may damage the engines or jam the steering; battleships' torpedo protection takes a quarter off the damage
  - Computer ships launch at targets holding a steady course inside range, keep clear of their own ships, close in to use torpedoes against stronger ships, and comb the tracks they see
  - The battle report has a TT column: torpedo hits out of torpedoes fired
  - Network version 8: the TORPEDOES packet, a torpedo count and speed setting in COMMAND, each ship's tubes, reload and setting in STATE, and torpedo figures in the battle report
  - Test builds: `PCLASS=n` (with `AUTOTEST=1`) picks the demo player's ship; the demo player fires torpedoes. `tools/aisim` reports torpedoes launched and hits
- Ship Select: A on the single-player, split-screen and NetCart setup screens opens a window with one tab per ship type (battleship, cruiser, destroyer, carrier, submarine). L and R change the tab, the D-pad left/right the ship. The ship is shown close up in open water, the camera circling it (the stick turns it), with its particulars: nation, tonnage, speed, main and secondary guns, gun range, belt, reload, torpedo tubes and the battle it is fitted for. Carriers and submarines can be looked at but not chosen yet. In split screen each player opens their own in turn; in NetCart games choosing a ship also confirms it. The D-pad up/down on the setup screens still steps through the ships
- Menu text is centred for the HUD font's real width (6 pixels, not 8)
- Battle feedback and damage:
  - Hits land somewhere: bow, forward turrets, midships, after turrets or stern. A shell through the belt can knock out the turret it strikes (40 s to repair; wrecked if hit again meanwhile), hit the engine rooms (15% less speed each time, down to 40%), jam the steering gear (rudder stuck for about 20 s) or, low on the hull, start flooding. Hits above the deck and shells that burst on the armour start fires. Fires and flooding do damage until the crew get them under control
  - Hit marker: HIT, HIT - NO PENETRATION, or SEC HIT
  - Damage reports for your ship (red) and the ships you hit (yellow)
  - A damage diagram of your hull by section at the top right, with fire and flooding marks; a line of what is still burning, flooding or jammed and your engines' state; knocked-out turrets in red on the gun bars, wrecked ones as X
  - Flames and smoke on burning ships
  - After the battle, a report of every ship: hull left, main battery and secondary hits out of rounds fired, damage done, ships sunk, and the battle's length
- Ships are hit only where their model is (hull up to the deck, deckhouse, bridge tower, funnels, turrets), not anywhere in a box 60 m tall over the whole hull. Shells on flat trajectories that would pass over the deck now miss, so short-range fire is no longer nearly certain to hit. Main battery hit rates in AI battles fell from 6-8% to 3-6%, close to the real figures of the war; battles last about a third longer
- Secondaries have realistic fire control: each mount's salvo has its own error, larger at long range. Their hit rate fell from about 45% to 5-15%
- Network version 7: STATE carries each ship's damage (turrets, engines, fire, flooding, steering, sections), the battle time, and on the result screen the battle report's figures
- Test builds: `SHOWFIRE=1` (with `SHOWCASE`) sets every ship on show on fire. `tools/aisim` counts damage reports per battle and takes `-d KM` to start the fleets closer
- AI rework. Each computer ship now:
  - chooses its target by what it can do to it (can its shells get through her belt at this range?), how damaged she is, and whether she is shooting at it, and sticks with it unless a much better one turns up
  - chooses a range to fight at from both ships' guns and armour: a ship that outguns its target closes in, a weaker one keeps its distance
  - holds the range with its guns bearing: broadside at the chosen range, turning in or away to close or open it, pointing in hard to catch a ship running away
  - zigzags when enemy heavy shells fall close
  - looks ahead along its real turning circle for islands, the map edge and other ships, spreads out from its own ships, and goes astern if it does get stuck
  - ranges in like a WWII gunnery officer: the first salvos miss by up to 4% of the range and walk in salvo by salvo; it fires half salvos (one gun per turret) while ranging and full broadsides once on target. A target's change of course or speed spoils the solution, so evasive steering pays off
  - fires its secondaries whenever an enemy is in their reach (before, it rarely got close enough)
- In mirror matches (same ships both sides) the new AI beats the old one in 78-100% of battles. It also uses less of the N64's time per frame: about 0.4 ms for 10 ships, against 0.5 ms
- New tool: `tools/aisim`, the game's simulation and AI built for a PC, plays out hundreds of AI battles in seconds and reports win rates, hit rates, ranges, groundings and collisions
- Sound, using libdragon's mixer: gunfire in three calibres plus distant gunfire, shell whistle for enemy heavy shells landing near you, big and small splashes, hits, dust on islands, sinking, two engine loops cross-faded with the telegraph, sea, menu move/select/back/alert sounds and an original menu theme. Sounds are panned by bearing in single view, quieter with distance, and arrive at the speed of sound. Everything is synthesised by `tools/gen_audio.py` and converted at build time to VADPCM in the ROM filesystem; effects are preloaded (about 1.5 MB RAM), the theme streams. Sound uses its own random numbers, so battles play out exactly as before (SIMCHECK unchanged)
- Historically accurate armament: every ship carries the secondary guns, light AA and torpedo tubes it had at its most famous battle (Bismarck at the Denmark Strait, Yamato off Samar, King George V on 27 May 1941 and so on). SHIPS.md lists each fit with its sources
- Secondary battery rebuilt: each mount is modelled where it was on the real ship (Iowa's ten twin 5-in, Bismarck's 15 cm and 10.5 cm turrets, Yamato's two remaining 15.5 cm triples) and fires on its own reload. Range, damage, penetration and rate come from each gun's real figures, like the main battery: Iowa's 5-in reach 15.9 km, King George V's 5.25-in 22 km
- HMS Tartar now has three twin 4.7-in turrets (A, B, Y) and a twin 4-in HA mount in X position, as refitted in late 1940
- Ships that had no secondary battery have none; the HUD's SEC readout shows only on ships that have one
- Network version 6: STATE carries each secondary mount's reload (one byte per mount, in 1/20 s)
- Test builds: `CLOSE=1` starts the flagships 12 km apart to test secondaries, `SHOWCLOSE=1` orbits the showcase camera close in, and SIMCHECK reports how many secondary rounds were fired

- Main battery fires gun by gun: each press of Z fires one gun instead of a whole turret, and each gun reloads on its own, so a ship gets one shot per gun per reload (King George V 10, Belfast 12). Guns take turns across the turrets. Shells leave from their own barrel, not the turret centre
- Gun bars are split into one segment per gun; the white tick and the reticle's gun marker show the gun that will really fire next (the next loaded gun on target)
- AI ships fire gun by gun too, spacing their shots over the reload
- Network version 5: STATE carries each gun's reload (one byte per gun, in 1/20 s) instead of one float per turret; a 4-console battle sends about 10% less data
- Source split into modules: the 2,800-line `main.c` is now `battle.c`, `sim.c`, `ai.c`, `input.c`, `render.c`, `hud.c`, `menu.c` and `netplay.c`, each with a header, plus a short `main.c`. No change to gameplay: the simulation check below gives identical results before and after
- New `SIMCHECK=1` test build and `tools/simcheck.js`: fixed time step and random seed, strict float maths, and a hash of the battle each simulated second, read from the emulator, so code changes can be checked against the previous build
- Gun dispersion: the random bearing, elevation and speed spread of each shell are now drawn in a fixed order (they were drawn inside one function call, where C leaves the order to the compiler)

## Alpha 0.10 (2026-12-10)

- New main menu with three modes: SINGLE PLAYER (pick a ship and a map), SPLIT SCREEN (up to 4 players on one console, players 2-4 press Start to join) and NETCART
- NetCart: HOST A GAME or JOIN A GAME (search, list, join), a lobby with ready states, then battle setup where everyone picks and confirms a ship and the host picks the map; the host starts when all have confirmed; after a battle everyone returns to battle setup
- The NetCart driver now uses the NetCart hardware specification rev 0: a register window at PI address 0x1FE00000, unlocked by key, with DMA for packets. The game identifies itself as "NCO1", network version 4
- The RDRAM mailbox (spec 3) is gone from the game; online play needs a NetCart, or an emulator that models the rev 0 registers
- Pause: B quits to the menu
- ROM tag is now `ORION-NETCART:4:NAVAL COMBAT OPERATIONS`

## Alpha 0.9.1 (2026-12-09)

- NetCart spec 3: the game keeps a mailbox in its own RAM, and the Orion player page services it through the emulator's existing RAM export. Online play now works on the stock Orion N64 core, with no core changes (tested: 4 consoles in one battle on the unmodified core)
- The ROM tag is now `ORION-NETCART:3:NAVAL COMBAT OPERATIONS`
- Offline play is unchanged; without the Orion page the game never sees NetCart

## Alpha 0.9 (2026-12-08)

- The first official NetCart game: unlocks the adapter with its key (NetCart spec 2, where the adapter stays a pure pass-through until a game asks for it, so it can never collide with a full-size ROM), and the ROM is tagged `ORION-NETCART:2:NAVAL COMBAT OPERATIONS` (`tools/netcart_tag.py`) so a frontend can tell it supports online play
- Online, each console now starts with its seat's default ship (KGV, Bismarck, Iowa, Yamato); change it in the lobby
- Needs the Orion core with NetCart spec 2 to play online; offline play is unchanged

## Alpha 0.8 (2026-12-08)

- Ship data table (`src/ships.c`, documented in SHIPS.md): all 20 ships of the roster with real length, displacement, speed, gun range, reload, shell weight and belt armour; game values are worked out from them
- 12 playable ships: Iowa, Baltimore, Fletcher, King George V, Belfast, Tartar, Bismarck, Prinz Eugen, Z1 Leberecht Maass, Yamato, Mogami, Yukikaze, each with its own model built from its turret layout. Carriers and submarines are in the table, locked until aircraft and diving exist
- Teams are now Allies (US, UK) vs Axis (Germany, Japan). Each player picks a ship with the D-pad up/down on the title screen; online, each console picks for its seat and the host sends everyone's fleet. AI fills fleets with counterparts (US vs Japan, UK vs Germany) or battleship, cruiser, destroyer, cruiser, destroyer
- Armour: penetration falls with range; shells that can't pierce a belt do a quarter damage
- Up to 5 main turrets per ship (Mogami, Fletcher, Z1)
- HUD shows hull or pennant numbers; destroyers have no secondary battery readout
- libdragon fix (patches/): the GL vertex-loader DMA copies one word more than the loader, and the RSP ran that word; it was stale memory, which crashed some builds at random (the RSP "invalid overlay" crash and stray triangles). It now always holds a NOP
- Network version 3 (ship picks, fleet list in START); test switches `SHOWCASE=1/2` and `SHOWMASK=bits` orbit every ship model; title shows heap use in test builds

## Alpha 0.7 (2026-12-08)

- Three 100 km x 100 km maps, chosen with the D-pad on the title screen (the online host's choice is sent to everyone): Open Atlantic (a few islets, long-range duel), Archipelago (40 islands: a dense group about 40 km across with channels, more farther out), Coastal Strait (mountainous coast the length of the map, island chain with gaps, 43 km channel); islands placed by `tools/genmaps.py` with a fixed seed
- Real gun ranges with 4x time: King George V about 33.5 km, Bismarck about 36.5 km; shells fly about 6-12 s; secondaries still reach 2.2 km. Fleets start 45 km apart, out of gun range, so battles open with an approach
- Camera-relative rendering, scaled for long views, so the big maps stay within the N64's 16-bit vertex range; the scope sees out to about 39 km, clear to the fall of shot
- Enemy markers keep their on-screen size in the scope
- Shells take fine steps near the water so fast shells can't pass through a hull
- AI closes to about 55-70% of its gun range and opens the range under 35%
- Network version 2 (START carries the map); test switch `MAP=n`

## Alpha 0.6 (2026-12-08)

- Online play for up to 4 consoles (one player and one screen each) through the Orion web emulator's NetCart adapter: invite link, handshake, online lobby with ping, host-run battles with guests sending commands, AI takes over a ship whose player leaves; see NETPLAY.md
- `src/netcart.c`: libdragon driver for the adapter (plays offline when there is none)
- Built with a libdragon fix for a GL display-list bug that crashed 3D in the Orion emulator (patch in `patches/`)
- Test build switch `NETPLAYERS=n` (with `AUTOTEST=1`): the online host starts once n consoles are in

## Alpha 0.5 (2026-12-08)

- Up to 10 ships in two teams (5 per team) and up to 4 players in split screen (1 full, 2 stacked, 3-4 in quarters); players 2-4 join with Start on the title screen
- Targeting: AI ships engage the nearest enemy; a player's target is the enemy nearest their reticle (yellow marker); friendly ships show smaller blue markers
- Compact HUD for quarter-screen views
- Team victory when the other fleet is sunk; no friendly fire for now
- Collision warnings run for human players only, about 5 times a second, staggered
- Performance work (5 vs 5, 1 view: about 4 fps to 56 fps): ship, island, sea and map-edge geometry in display lists; three ship detail levels by on-screen size; view culling for ships, islands, posts, wakes, shells and particles; sea as rings around the camera, drawn only in front; wakes as single ribbons; shells and particles as camera-facing quads; narrower vertical field of view in wide split-screen views; shorter draw distance in quarter views
- L toggles a frame counter; `PERFTEST=1` benchmark build and `PROFILE=1` per-section timings
- Expansion Pak detected and shown on the title screen

## Alpha 0.4 (2026-12-08)

- Collision warning: course projected 8 s ahead on current speed and rudder; red arrow toward the obstacle (scope: in the black area; other views: screen edge) with a countdown, blinking under 3 s
- Rumble Pak support: light pulsed rumble for an imminent collision, heavy rumble for hits taken, grounding and ramming
- Ships now collide with each other (both stop), not only with islands
- Controller diagram with the button layout on the title and pause screens
- Test build switch `COLLIDE=1` steams the demo ship straight at an island

## Alpha 0.3 (2026-12-08)

- Aim reticle in every view: a white cross on the water where shells will land, visible even when not zoomed
- Gun marker showing where the next turret actually points (green on target, yellow training, orange reloading)
- Smoother, quicker aiming: the reticle moves at a steady on-screen speed at every zoom level, eases in and out, and up/down moves the aim point by range
- Turrets traverse at a slower, realistic rate (KGV about 10 degrees/s, Bismarck about 11, in game time), separate from the reticle
- Bullet cam only on the salvo predicted to sink the target
- Test build switch `KILLCAM=1` starts Bismarck nearly sunk

## Alpha 0.2 (2026-12-08)

- New control scheme: analog stick aims the reticle (bearing and elevation); C-up/C-down engine telegraph; C-left/C-right rudder; Z fires one salvo; R secondary battery; A/B zoom in/out
- Z fires one turret at a time, rotating to the next loaded turret, so well-timed shots keep up continuous fire
- HUD gun bars, one per main turret: empty on firing and refill over the reload (green ready, yellow training or blocked, orange reloading; white tick marks the next gun)
- AI ripple-fires one turret at a time
- HUD moved into the TV-safe area
- Demo build (`make AUTOTEST=1`) drives KGV through simulated controller input

## Alpha 0.1 (2026-12-08)

- First playable build: HMS King George V vs Bismarck on a 10 km sea with seven islands
- Engine telegraph, rudder, island grounding, map edge
- Main battery with turret arcs, traverse and elevation, ballistic shells with dispersion and flight time
- Secondary battery with automatic lead (about 2.2 km range)
- 10 zoom levels: chase views (1-3) and a round scope from the bridge (4-10)
- Bullet cam: follows a shell predicted to hit, then holds about 300 m short of the target to show the impact
- 1 player vs AI Bismarck, or 2-player split screen (player 2 presses Start to join)
- Fixes found in Ares: title-screen text escape crash, sea and fog exceeding the RSP fixed-point range, mutual destruction shown as a draw
