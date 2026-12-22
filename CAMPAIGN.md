# Campaign

The campaign is 14 real battles, each fought on a map of the real place with the real ships on both sides, armed as they were on the day. There are two theatres, the Atlantic and the Pacific, each a chain of seven battles in date order. You can play either side, and winning a battle opens the next one in its theatre.

Each battle gives **both sides an objective**, and the computer plays its side to win: a ship that must escape runs for it, escorts screen the ship they guard, a convoy turns away, and hunters go for the ship that matters. The battle ends when one side has done what it came for, or the other side can no longer do it. If both happen at once, the player's side wins. When the clock runs out, the side that history favours at that point wins (each battle says which). Some battles are a fire-fight, some a chase, an ambush or a hunt, and each one starts the way it did on the day, with scripted moments (a torpedo hit, a jammed rudder, an air strike) told as the battle goes. Each has two endings: **as it happened**, and **as it might have been** if the other side had won.

Open it from the captain's **Dashboard**: choose DASHBOARD on the title screen (CAPTAINS until a captain is loaded), then CAMPAIGN.

- **Campaign screen:** LEFT/RIGHT switches theatre and UP/DOWN picks a battle. R picks your side and Z sets the difficulty. A opens the briefing. "A" or "X" beside a battle means it was won as the Allies or as the Axis.
- **Briefing:** the situation as it was, your objective, whether it's fought at night, the ship a win unlocks, and both fleets. UP/DOWN picks which ship of your fleet you command; the computer sails the rest. A ship you own sails with her upgrades; one you don't own sails as she was. A or START begins the battle.
- **In battle:** a panel under your ship's name shows your objective's progress, the enemy's, a bar for each, and the time left. The story's lines appear across the middle of the screen as they happen.
- **After the battle:** the report (see below).

## Difficulty

| | Enemy gunnery | Damage your side takes | Damage the enemy takes | Pay |
| --- | --- | --- | --- | --- |
| Easy | aiming errors x1.4, ranges in more slowly | x0.8 | x1.2 | 60% |
| Medium | as in any battle | x1.0 | x1.0 | 100% |
| Hard | aiming errors x0.8, ranges in faster | x1.15 | x0.9 | 150% |

Damage counts every weapon: shells, torpedoes, bombs and depth charges. A scripted moment lasts as long as it did on the day whatever the difficulty or your ship's training (Bismarck's rudder stays jammed for its set time even with a trained damage-control party).

With the computer sailing your side too, the side you play wins this often on average over the 14 battles (60 runs each, `tools/aisim/balance.py -D level -P side`):

| | Easy | Medium | Hard |
| --- | --- | --- | --- |
| Playing the Allies | 87% | 63% | 45% |
| Playing the Axis | 77% | 37% | 17% |

Easy pays 60% so that it doesn't out-earn Medium: you win more and do more damage, and the computer's ship earned about 77% of Medium's credits a battle on Easy and about 125% on Hard.

Each captain keeps a difficulty setting (Z on the campaign screen), and it applies to every campaign battle that captain plays.

### Upgrades and credits

Upgrades (README, SHIPS.md) go with your own ship into a campaign battle. Measured the same way at Medium, the side you play wins on average:

| Your ship | Playing the Allies | Playing the Axis |
| --- | --- | --- |
| Stock | 63% | 37% |
| Crew training at level 1, turbine overhaul and turret drives (12,000 credits) | 66% | 47% |
| Fully trained, refitted, a choice taken in every dockyard tier (70,000 credits) | 76% | 63% |

They count most where your ship is the whole side: a fully upgraded Graf Spee breaks out at the River Plate nine times in ten. That is the reward for some 45 battles' credits.

A replay pays the computer's ship about 1,400 credits at Medium (from about 500 at Scapa Flow to 2,500 at Midway); a first win adds its bonus (2,000 to 5,000; about 50,000 for one side's 14). One side's 14 unlocks cost about 200,000 to buy (destroyer 4,000, submarine 5,000, cruiser 9,000, carrier 18,000, battleship 20,000).

## Unlocking ships

**Each battle unlocks one ship for each side**: a ship you sailed in that battle, one you fought, or one with a story tied to it (Bismarck's last battle unlocks her sister Tirpitz; Ten-Go unlocks Yamato's sister Musashi). Winning puts that ship up for sale under BUY SHIPS on the Dashboard, and the first win on each side pays the battle's bonus on top of the usual credits. Ships are no longer for sale just because you own one of their class: every ship you can buy, beyond the 20 every captain starts with (one of each of the original classes), comes from a campaign win. 28 ships can be unlocked, two per battle.

Prices: battleship 20000, carrier 18000, cruiser 9000, destroyer 4000 and submarine 5000 credits.

## Credits come only from the Dashboard

Battles started from the Dashboard (CAMPAIGN and NETCART BATTLE) pay credits to the loaded captain. **Quick Play, split-screen Multiplayer and NetCart started from the title screen pay nothing**: they're for practice. Every battle still goes on the captain's service record.

## The battle report

After every battle (campaign, Quick Play, split screen or NetCart) the report has five pages, turned with LEFT/RIGHT (or L/R, C-left/C-right):

1. **Result:** the battle, its date and length. In the campaign: each side's objective, whether it was met and where it stood at the end, a note if the time limit was reached, the ending (*as it happened* or *as it might have been*), and the ship it unlocked. Outside the campaign: each side's ships lost and damage done.
2. **Ships:** every ship's hull left (or SUNK), main battery and secondary hits out of rounds fired, torpedo hits out of torpedoes (for a carrier: her aircraft's bombs and torpedoes), damage done and ships sunk.
3. **Weapons:** each player's ship in detail (main battery and secondary accuracy, torpedoes, bombs and depth charges, damage done and taken, kills), and each side's totals.
4. **Log:** the timeline, in battle minutes: every ship sunk and by whom, the campaign's story, objectives met and lost, and the time limit.
5. **Credits:** the pay item by item (the result, damage done for her size, ships sunk, hits, ships sailed by people, the online bonus, the first-win bonus, the difficulty), the total and the captain's credits. A battle that pays nothing says why.

## Night battles

Scapa Flow, the Barents Sea (the Arctic twilight), the North Cape, Savo Island, Guadalcanal, Tassafaronga and Surigao Strait are fought at night: a dark sky and sea, fog closing in to 8 km, and a dimmed view. At night a ship is seen only:

- by lookouts within 7 km (3 km for a surfaced submarine),
- by radar, out to her set's range (ships without radar have only their lookouts),
- by anyone within 15 km while she is firing (gun flashes, for about 20 seconds after each salvo) or burning.

What can't be seen can't be targeted. These ranges are game figures, chosen to make radar and gun flashes matter as they did; they aren't sourced. A NetCart host can also choose night for any battle (see the README).

## The battles

Each map is 100 km square, laid out in kilometres from the real coastlines. The opening positions are closer than they really were where noted, so the fleets meet within a game's length, and the time limits are in minutes of play (battle time runs four times faster: the report's minutes are battle minutes). The objectives, limits and scripted moments were tuned by running every battle with the computer on both sides (`tools/aisim/balance.py`, at the game's 30 fps step). The aim: the side that won in history wins 60–75% of the time, never over 85%, and a battle lasts 6–12 minutes. The last column is that side's share of 200 such runs, each with the ships' starts nudged a little (up to 0.5 km and 5°) so the runs don't replay one line of play. Played by you, the odds move with your shooting and your choices.

### Atlantic

| Battle | Allies | Axis | Objectives (Allies / Axis) | Limit, at time-out | Unlocks (Allies / Axis) | History's side wins |
| --- | --- | --- | --- | --- | --- | --- |
| **Scapa Flow**, 14 Oct 1939, night | Royal Oak at anchor, Cossack, Eskimo | U-47 | Sink U-47 or keep Royal Oak afloat / Sink Royal Oak, then out by Kirk Sound | 13 min, Allies | Royal Oak / U-48 | Axis 73% |
| **The River Plate**, 13 Dec 1939 | Exeter, Ajax, Achilles | Admiral Graf Spee | Sink Graf Spee or hold her 12 min / Break out east | 12 min, Allies | Exeter / Graf Spee | Allies 77% |
| **The Denmark Strait**, 24 May 1941 | Hood, Prince of Wales | Bismarck, Prinz Eugen | Sink Bismarck / Sink Hood | 30 min, Axis | Prince of Wales / Hood | Axis 53% |
| **Bismarck's Last Battle**, 26–27 May 1941 | King George V, Rodney, Norfolk, Dorsetshire, Ark Royal | Bismarck | Sink Bismarck / Free the rudders, then run for France | 15 min, Allies | Rodney / Tirpitz | Allies 64% |
| **The Barents Sea**, 31 Dec 1942, twilight | Onslow, Obedient, Orwell, two Liberty ships of JW 51B, Sheffield, Jamaica (Force R) | Admiral Hipper, Lützow, Z16 Friedrich Eckoldt | Bring both merchantmen through, 12 min / Sink a merchantman | 12 min, Allies | Onslow / Lützow | Allies 64% |
| **The North Cape**, 26 Dec 1943, night | Duke of York, Jamaica, Belfast, Norfolk, Saumarez, Scorpion, Stord | Scharnhorst | Sink Scharnhorst / Break away south-east to the coast | 14 min, Axis | Duke of York / Scharnhorst | Allies 72% |
| **U-505**, 4 Jun 1944 | Guadalcanal, Pillsbury, Chatelain, Pope, Flaherty | U-505 | Force her up and board her / Slip away north | 15 min, Axis | Guadalcanal / U-505 | Allies 66% |

### Pacific

| Battle | Allies | Axis | Objectives (Allies / Axis) | Limit, at time-out | Unlocks (Allies / Axis) | History's side wins |
| --- | --- | --- | --- | --- | --- | --- |
| **Midway**, 4 Jun 1942 | Yorktown, Enterprise, Hornet | Akagi, Kaga, Hiryū, Sōryū, Isokaze, Hamakaze, Tanikaze | Sink three of the four carriers / Sink a carrier before losing three | 15 min, Allies | Enterprise / Hiryū | Allies 74% |
| **Savo Island**, 9 Aug 1942, night | Canberra, Vincennes, Quincy, Astoria | Chōkai, Aoba, Kinugasa, Furutaka, Kako | Sink three of Mikawa's cruisers / Sink three Allied cruisers | 25 min, a draw | Vincennes / Chōkai | Axis 76% |
| **Guadalcanal**, 14–15 Nov 1942, night | Washington, South Dakota | Kirishima, Atago, Takao | Sink Kirishima / Bring her to Lunga Point | 14 min, Allies | Washington / Kirishima | Allies 72% |
| **Tassafaronga**, 30 Nov 1942, night | Minneapolis, New Orleans, Fletcher | Kagerō, Kuroshio, Oyashio | Sink two destroyers in 9 min / Sink a cruiser | 9 min, Axis | Minneapolis / Kagerō | Axis 56% |
| **Surigao Strait**, 25 Oct 1944, night | West Virginia, Maryland, Tennessee, California, Minneapolis, Newcomb, Richard P. Leary | Yamashiro, Fusō, Mogami | Sink Yamashiro / Break through to Leyte Gulf | 18 min, Allies | West Virginia / Yamashiro | Allies 70% |
| **Off Samar**, 25 Oct 1944 | Gambier Bay, St. Lo, Johnston, Hoel, Heermann | Yamato, Kongō, Haruna, Chōkai, Kumano | Keep a carrier afloat 8 min / Sink both escort carriers | 8 min, Allies | Johnston / Kongō | Allies 68% |
| **Operation Ten-Go**, 7 Apr 1945 | Essex, Yorktown (CV-10), Hornet (CV-12) | Yamato, Yukikaze, Isokaze, Hamakaze | Sink Yamato / Reach Okinawa | 15 min, Allies | Hornet / Musashi | Allies 77% |

Sources: the Wikipedia article on each battle (Sinking of HMS Royal Oak, Battle of the River Plate, Battle of the Denmark Strait, Last battle of the battleship Bismarck, Battle of the Barents Sea and Convoy JW 51B, Battle of the North Cape, German submarine U-505, Battle of Midway, Battle of Savo Island, Naval Battle of Guadalcanal, Battle of Tassafaronga, Battle of Surigao Strait, Battle off Samar, Operation Ten-Go), for the orders of battle, dates, places, what each side set out to do, and the scripted moments. The ships' figures are sourced in [SHIPS.md](SHIPS.md).

### The scripted moments

| Battle | What happens, as it did on the day |
| --- | --- |
| Scapa Flow | Royal Oak lies at anchor without steam. U-47's first salvo hits forward and is taken for an explosion in the paint store; the destroyers raise steam three and a half minutes after it, and Royal Oak gets steam on one boiler (the game's own) |
| The River Plate | Exeter turns away to split Graf Spee's fire |
| The Denmark Strait | Hood opens on Prinz Eugen, taking her for Bismarck, then shifts to Bismarck; Prince of Wales's turrets fail, a gun and then Y turret |
| Bismarck's Last Battle | Ark Royal's 15 Swordfish attack; a torpedo hits right aft and jams the rudders 12° to port, and her speed falls. The jam lasts 4 minutes: free, she can run for France (the alternative history). Tovey's battleships close from the north-west |
| The Barents Sea | Obdurate sights the German destroyers; Hipper's orders not to risk the heavy ships; Force R comes down from the north. Lützow starts well to the south-east: on the day she passed the convoy in the snow without pressing an attack |
| The North Cape | Belfast illuminates with star shell. Fraser holds his destroyers with Duke of York until her shells hit Scharnhorst, then sends them in with torpedoes. Scharnhorst breaks away south-east, as she turned east and for a time outran Duke of York |
| U-505 | Chatelain's sonar contact. 2½ minutes in comes her depth-charge attack: if the boat is still shallower than 100 m it holes her and she must surface, as on the day; if she has got deep, the pattern bursts above her. At her 230 m test depth no US charge of 1944 could reach her (Mark 6 to 91 m, Mark 9 to 183 m: NavWeaps) |
| Midway | Both sides launch at 07:00; the torpedo squadrons (VT-8, VT-6, VT-3) attack first and draw the Japanese fighters down; the 10:22 dive-bomber attack on Kaga, Akagi and Sōryū; Hiryū's two strikes on Yorktown (her first, 18 Vals, flown as two groups); Enterprise's bombers find Hiryū at 17:00. Scripted strikes are flown by other carriers' aircraft and don't draw on the carriers' decks |
| Savo Island | Chōkai's lookouts see the Allies first; the Allied SC radars, lost against Savo Island's land echo, see nothing for the first 3 minutes; a torpedo and shells cripple Canberra; at Condition II, half the crews at their stations, the northern cruisers each have a turret unmanned for the first minutes |
| Guadalcanal | Lee holds his battleships' fire while the contacts merge with Savo's echo (Washington opened on Kirishima at 8,400 yards); then South Dakota loses all power, her radar and turrets with it (23:33) |
| Tassafaronga | A Long Lance takes Minneapolis's bow; New Orleans loses hers |
| Surigao Strait | The destroyers' torpedoes hit Fusō, which falls out of line burning; Oldendorf's battle line holds the mouth of the strait and its fire for the first four and a half minutes (he opened at 20,800 yards at 03:51, nearly an hour after the destroyers' first attack); Newcomb and Richard P. Leary attack once it has |
| Off Samar | Yamato opens fire; Evans takes Johnston in alone; Taffy 2's and Taffy 3's Avengers attack the cruisers and Kongō |
| Ten-Go | Three waves from Task Force 58: the first (12:32), the second (13:33), the last (14:00), aimed at her port side, with a few dive bombers behind it |

### What was left out or changed

- **Ten ships at most per battle.** Escorts beyond that are left out: Sheffield at the North Cape; the US destroyers at Guadalcanal and the Japanese screen; most of the destroyers at Midway and the US cruisers and destroyers; Taffy 3's destroyer escorts and its other escort carriers at Samar; at Savo, Chicago, Bagley, Blue and Ralph Talbot and the Japanese light cruisers Tenryū and Yūbari; at Tassafaronga, Pensacola, Northampton, Honolulu and most of the destroyers on both sides; at Surigao, Mississippi, most of the cruisers and all the PT boats and Shigure; at Ten-Go, Yahagi and four destroyers; at the Barents Sea, the other merchantmen and escorts of JW 51B and the other German destroyers.
- **Scapa Flow:** no destroyers fought U-47 on the night; the two Tribals at Lyness are a game invention, to give the Allies a side to play. Royal Oak is moored where she lay in Scapa Bay, and U-47 starts inside the Flow having come through Kirk Sound.
- **Distances and times are shortened.** The opening ranges are closer than they were (Midway, the River Plate, the North Cape, Bismarck's last battle, Samar, Surigao), and the clocks are short, because the game's gunnery decides a battle within minutes. Midway is fought by the carriers alone, but the fleets start far closer than the ~200 nautical miles they were apart.
- **Close calls.** The Denmark Strait (53%) and Tassafaronga (56%) come out a little under the 60% aim: both were won in minutes by a few hits, and the losing side's ships could as easily have landed them.
- **Moved to make a battle of it:** at the North Cape, Duke of York starts further west and Scharnhorst's goal is the coast to the south-east; at Guadalcanal, Kondo's force starts rounding Savo; at Surigao, Nishimura makes for the mouth of Leyte Gulf rather than the gulf itself, and Newcomb and Richard P. Leary wait with the battle line; at Tassafaronga, Tanaka's two destroyers run for a drum-drop point further west; at Samar, Centre Force starts 2 km further off; at Ten-Go, Yamato starts 3 km further north.
- **The scripted hits are fixed.** They come at the same minute whatever you do, as they did on the day (U-505's depends on her depth). Canberra's (one torpedo here) and Minneapolis's and New Orleans's are as the sources describe them; the torpedo hits at Surigao are Melvin's on Fusō.
- **Sister ships share their class's figures.** Washington fights with North Carolina's data, Hiei and Kirishima with Kongō's (Kirishima as of 1942), Atago, Maya and Chōkai with Takao's, Hipper with Prinz Eugen's, Musashi with Yamato's, and Maryland with Colorado's (she wasn't rebuilt the way West Virginia was; see SHIPS.md). Takao herself is as rebuilt by 1942; Chōkai and Maya were not rebuilt the same way.
- **Real-world maps elsewhere:** NetCart can use every campaign map as well as the three open seas (the fleets start at the usual 45 km, moved off any land). Quick Play and split screen keep the open seas.

## The roster, faction by faction

**In the game now** (50 classes; 30 of them came with the campaign). Every class has its real sisters, each her own ship. A ship is for sale once a campaign win unlocks her.

| Faction | Battleships and battlecruisers | Cruisers | Destroyers | Carriers | Submarines |
| --- | --- | --- | --- | --- | --- |
| United States | Iowa (New Jersey, Missouri, Wisconsin), North Carolina (Washington), South Dakota, Tennessee (California) and West Virginia (Colorado class: Maryland), as rebuilt by 1944 | Baltimore (Boston, Canberra, Quincy), New Orleans class: Minneapolis (New Orleans, Astoria, Vincennes, Quincy) | Fletcher (Johnston, Hoel, Heermann, Newcomb, Richard P. Leary, Albert W. Grant…), Edsall class destroyer escorts: Pillsbury (Chatelain, Pope, Flaherty) | Essex, Yorktown (Enterprise, Hornet), Casablanca class: Gambier Bay (St. Lo, Guadalcanal…) | Gato; Liberty ships (John H. B. Latrobe, Ralph Waldo Emerson: merchantmen, in the campaign only) |
| United Kingdom and Commonwealth | King George V (Prince of Wales, Duke of York, Anson, Howe), Hood, Nelson class: Rodney, Revenge class: Royal Oak | Belfast, Jamaica (Fiji class), Sheffield (Southampton class), Exeter (York class), Norfolk (County class: Dorsetshire, HMAS Canberra), Ajax (Leander class: Achilles) | Tartar (Tribal class: Cossack, Eskimo), Saumarez and the S class (Scorpion, Stord), O class: Onslow (Obedient, Obdurate, Orwell) | Ark Royal | Upholder |
| Germany | Bismarck (Tirpitz), Scharnhorst, Admiral Graf Spee (Lützow) | Prinz Eugen (Admiral Hipper) | Z1 Leberecht Maass (Z6, Z16 Friedrich Eckoldt) | Graf Zeppelin, **Flugzeugträger B** (Graf Zeppelin's sister, laid down 1938 and broken up on the slip in 1940) | U-47 (U-48), Type IXC: U-505 |
| Japan | Yamato (Musashi), Kongō (Hiei, Haruna, Kirishima), Fusō (Yamashiro) | Mogami (Mikuma, Suzuya, Kumano), Takao (Atago, Maya, Chōkai), Aoba (Kinugasa), Furutaka (Kako) | Kagerō class: Yukikaze (Kagerō, Kuroshio, Oyashio, Isokaze, Hamakaze, Tanikaze…) | Akagi, Kaga, Sōryū, Hiryū | I-58 |

Neither Graf Zeppelin nor Flugzeugträger B was ever finished, so both sail with the design figures Graf Zeppelin was being built to. Flugzeugträger B was never named, and the game calls her by that designation.

**Planned for later battles** (each one arrives with the battle she fought in):

| Faction | Next ships | Battles they would bring |
| --- | --- | --- |
| United States | Atlanta and Cleveland class cruisers, Benson / Gleaves destroyers, Buckley destroyer escorts, Independence class light carriers | Cape Esperance 1942, the Atlantic convoys 1943–44, Normandy 1944 |
| United Kingdom | Renown, Warspite (Queen Elizabeth), Dido class AA cruisers, J/K/N class destroyers, Flower class corvettes, Illustrious class carriers | Matapan 1941, Narvik 1940, Taranto 1940, convoy battles |
| Germany | Gneisenau, Admiral Scheer, Narvik class (Z23) destroyers, Type VIIC U-boats | the Channel Dash 1942, Narvik 1940, the convoy battles |
| Japan | Nagato / Mutsu, Zuikaku / Shōkaku, Nagara class light cruisers, Fubuki class destroyers, Shinano | Coral Sea 1942, the Eastern Solomons 1942, Santa Cruz 1942, Sibuyan Sea 1944 |

The US also fought the German navy, in the U-boat war (Kearny and Reuben James in 1941, the convoys, the escort-carrier hunter-killer groups), and off Normandy and Cherbourg in 1944. Those battles fit the Atlantic chain later.
