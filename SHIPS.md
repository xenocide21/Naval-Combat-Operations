# Ship data table

Naval Combat Operations has 4 nations with 5 ships each, one per type. Teams are **Allies** (United States, United Kingdom) against **Axis** (Germany, Japan).

The game reads every ship from `src/ships.c`, so adding or changing a ship needs no other code. The real figures below are as built, or as refitted during the war, from NavWeaps and Wikipedia. Turn radii and turret training rates are approximate.

**Playable now:** all 20: the 12 gun ships (battleships, cruisers, destroyers), the 4 carriers with their air groups, and the 4 submarines.

## Real figures

| Nation | Type | Ship | Hull | Length | Full load | Speed | Main battery | Range | Reload | Shell | Belt | Playable |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| United States | Battleship | USS Iowa | BB-61 | 270.4 m | 57,540 t | 33 kn | 9 x 16-in/50 Mark 7 | 38.7 km | 30 s | 1225 kg | 307 mm | yes |
| United States | Cruiser | USS Baltimore | CA-68 | 205.3 m | 17,030 t | 33 kn | 9 x 8-in/55 Mark 12 | 27.5 km | 17 s | 152 kg | 152 mm | yes |
| United States | Destroyer | USS Fletcher | DD-445 | 114.8 m | 2,924 t | 36.5 kn | 5 x 5-in/38 Mark 12 | 15.9 km | 4 s | 25 kg | 10 mm* | yes |
| United States | Carrier | USS Essex | CV-9 | 267.0 m | 36,380 t | 33 kn | 12 x 5-in/38 | 15.9 km | 4 s | 25 kg | 102 mm | yes |
| United States | Submarine | USS Gato | SS-212 | 95.0 m | 2,463 t | 21 kn | 1 x 3-in/50 deck gun | 13.0 km | 4 s | 6 kg | - | yes |
| United Kingdom | Battleship | HMS King George V | 41 | 227.1 m | 42,245 t | 28 kn | 10 x 14-in/45 Mark VII | 35.3 km | 30 s | 721 kg | 374 mm | yes |
| United Kingdom | Cruiser | HMS Belfast | C35 | 187.0 m | 11,550 t | 32 kn | 12 x 6-in/50 Mark XXIII | 23.3 km | 8 s | 51 kg | 114 mm | yes |
| United Kingdom | Destroyer | HMS Tartar | F43 | 115.1 m | 2,520 t | 36 kn | 6 x 4.7-in/45 QF Mark XII (A, B, Y) | 15.5 km | 5 s | 23 kg | 10 mm* | yes |
| United Kingdom | Carrier | HMS Ark Royal | 91 | 243.8 m | 27,720 t | 31 kn | 16 x 4.5-in | 19.0 km | 5 s | 25 kg | 114 mm | yes |
| United Kingdom | Submarine | HMS Upholder | P37 | 58.2 m | 740 t | 11.25 kn | 1 x 12-pdr deck gun | 10.0 km | 4 s | 5.7 kg | - | yes |
| Germany | Battleship | Bismarck | - | 251.0 m | 50,300 t | 30 kn | 8 x 38 cm SK C/34 | 36.5 km | 26 s | 800 kg | 320 mm | yes |
| Germany | Cruiser | Prinz Eugen | - | 212.5 m | 18,750 t | 32 kn | 8 x 20.3 cm SK C/34 | 33.5 km | 13 s | 122 kg | 80 mm | yes |
| Germany | Destroyer | Z1 Leberecht Maass | - | 119.0 m | 3,156 t | 38 kn | 5 x 12.7 cm SK C/34 | 17.4 km | 6 s | 28 kg | 10 mm* | yes |
| Germany | Carrier | Graf Zeppelin | - | 262.5 m | 33,550 t | 33.8 kn | 16 x 15 cm SK C/28 | 23.0 km | 7.5 s | 45.3 kg | 100 mm | yes |
| Germany | Submarine | U-47 | - | 66.5 m | 1,040 t | 17.9 kn | 1 x 8.8 cm SK C/35 deck gun | 11.5 km | 4 s | 9 kg | - | yes |
| Japan | Battleship | Yamato | - | 263.0 m | 72,800 t | 27 kn | 9 x 46 cm/45 Type 94 | 42.0 km | 40 s | 1460 kg | 410 mm | yes |
| Japan | Cruiser | Mogami | - | 200.6 m | 15,057 t | 35 kn | 10 x 20 cm/50 3rd Year Type No. 2 | 29.0 km | 15 s | 126 kg | 100 mm | yes |
| Japan | Destroyer | Yukikaze | - | 118.5 m | 2,490 t | 35 kn | 6 x 12.7 cm/50 Type 3 | 18.4 km | 7 s | 23 kg | 10 mm* | yes |
| Japan | Carrier | Akagi | - | 260.7 m | 41,300 t | 31.2 kn | 6 x 20 cm/50, 12 x 12 cm/45 | 29.0 km | 15 s | 110 kg | 152 mm | yes |
| Japan | Submarine | I-58 | - | 108.7 m | 3,688 t | 17.75 kn | none in July 1945 (deck gun landed for kaiten) | - | - | - | - | yes |

\* Destroyers had no belt, only splinter plating; 10 mm stands in for it.

Carriers and submarines:

- **USS Essex**: 36 F6F Hellcat, 36 SB2C Helldiver, 18 TBF Avenger (see Carriers and aircraft)
- **USS Gato**: 10 x 21-in torpedo tubes (6 bow, 4 stern), 24 torpedoes; 21 knots surfaced, 9 submerged
- **HMS Ark Royal**: 18 Fulmar, 36 Swordfish (May 1941)
- **HMS Upholder**: 6 x 21-in torpedo tubes (4 internal, 2 external), 10 torpedoes; 11.25 knots surfaced, 10 submerged
- **Graf Zeppelin**: As if completed, to the revised plan: 12 Bf 109T, 30 Ju 87C
- **U-47**: Type VIIB: 5 x 53.3 cm torpedo tubes (4 bow, 1 stern), 14 torpedoes; 17.9 knots surfaced, 8 submerged
- **Akagi**: 24 Zero, 18 Val, 18 Kate (Midway)
- **I-58**: Type B3: 6 x 53.3 cm bow torpedo tubes, 19 torpedoes, 4-6 kaiten; 17.75 knots surfaced, 6.5 submerged

## Game values

`ships_init()` derives these from the figures above. Time runs 4x: ships, shells, reloads and turret training are all 4 times faster than real life, while the HUD shows real knots and kilometres.

- **Hull points:** full-load tonnes / 340.
- **Damage per shell:** shell kg / 100.
- **Range:** real maximum range. Muzzle velocity is set from it, with game gravity 40 units/s².
- **Reload:** real seconds / 4.
- **Penetration:** caliber × 1.25 mm at point blank, falling to 60% at the gun's maximum range. A shell that can't pierce the target's belt does a quarter of its damage.
- **Secondary batteries:** worked out from each secondary gun's real figures the same way as the main battery (see "Secondary battery, AA and torpedoes" below). A ship has the secondaries it really carried, and none if it had none.

| Ship | Hull points | Damage/shell | Reload (game s) | Penetration (mm, close / max range) |
|---|---|---|---|---|
| USS Iowa | 169 | 12.25 | 7.5 | 508 / 304 |
| USS Baltimore | 50 | 1.52 | 4.2 | 254 / 152 |
| USS Fletcher | 9 | 0.25 | 1.0 | 159 / 95 |
| HMS King George V | 124 | 7.21 | 7.5 | 445 / 267 |
| HMS Belfast | 34 | 0.51 | 2.0 | 190 / 114 |
| HMS Tartar | 7 | 0.23 | 1.2 | 150 / 90 |
| Bismarck | 148 | 8.00 | 6.5 | 475 / 285 |
| Prinz Eugen | 55 | 1.22 | 3.2 | 254 / 152 |
| Z1 Leberecht Maass | 9 | 0.28 | 1.5 | 159 / 95 |
| Yamato | 214 | 14.60 | 10.0 | 575 / 345 |
| Mogami | 44 | 1.26 | 3.8 | 254 / 152 |
| Yukikaze | 7 | 0.23 | 1.8 | 159 / 95 |
| USS Gato | 7 | 0.06 | 1.0 | 95 / 57 |
| HMS Upholder | 2 | 0.06 | 1.0 | 95 / 57 |
| U-47 | 3 | 0.09 | 1.0 | 110 / 66 |
| I-58 | 11 | - | - | - |

## Secondary battery, AA and torpedoes

Every ship carries the armament it had at its most famous battle (the "Fit" column), even where a game rule would give it something else: if the real ship had it, the game ship has it. Each mount sits where it did on the real ship. Pairs are one mount to port and one to starboard; side mounts fire only to their own side, from about 10 degrees off the bow to 10 degrees off the stern; centreline mounts train like turrets.

| Ship | Fit | Secondary battery | Light AA | Torpedo tubes |
|---|---|---|---|---|
| USS Iowa | Leyte Gulf, Oct 1944 | 20 x 5-in/38 in 10 twin mounts, 5 a side | 76 x 40 mm (19 quad), 52 x 20 mm | - |
| USS Baltimore | 1944 | 12 x 5-in/38 in 6 twin: 2 a side, 1 fore and 1 aft on the centreline | 48 x 40 mm (12 quad), 24 x 20 mm | - |
| USS Fletcher | Guadalcanal, 13 Nov 1942 | none (the 5-in guns are the main battery) | 2 x 40 mm (1 twin), 6 x 20 mm | 10 x 21-in (2 quintuple) |
| USS Essex | Philippine Sea, Jun 1944 | 12 x 5-in/38: 4 twin beside the island, 4 single on the port side | 32 x 40 mm (8 quad), 46 x 20 mm | - |
| USS Gato | 1942-43 | none (3-in deck gun is the main battery) | none listed | 10 x 21-in (6 bow, 4 stern) |
| HMS King George V | Sinking of Bismarck, 27 May 1941 | 16 x 5.25-in in 8 twin, 2 at each corner of the citadel | 32 x 2-pdr pom-pom (4 octuple), 4 UP rocket mounts | - |
| HMS Belfast | North Cape, 26 Dec 1943 | 12 x 4-in Mk XVI in 6 twin, 3 a side | 16 x 2-pdr (2 octuple), 18 x 20 mm (5 twin, 8 single) | 6 x 21-in (2 triple) |
| HMS Tartar | Pursuit of Bismarck, May 1941 | 2 x 4-in Mk XVI HA in X position (replaced the twin 4.7-in, late 1940) | 4 x 2-pdr (1 quad), 8 x 0.5-in MG (2 quad) | 4 x 21-in (1 quad) |
| HMS Ark Royal | Pursuit of Bismarck, May 1941 | 16 x 4.5-in in 8 twin, 4 a side | 48 x 2-pdr (6 octuple), 32 x 0.5-in MG (8 quad) | - |
| HMS Upholder | Malta, 1941 | none (12-pdr deck gun is the main battery) | none | 6 x 21-in (4 internal, 2 external) |
| Bismarck | Denmark Strait, 24 May 1941 | 12 x 15 cm in 6 twin, 3 a side; 16 x 10.5 cm in 8 twin, 4 a side | 16 x 3.7 cm (8 twin), 12 x 2 cm single, 8 x 2 cm (2 quad) | - |
| Prinz Eugen | Denmark Strait, 24 May 1941 | 12 x 10.5 cm in 6 twin, 3 a side | 12 x 3.7 cm (6 twin), 8 x 2 cm | 12 x 53.3 cm (4 triple) |
| Z1 Leberecht Maass | Operation Wikinger, Feb 1940 | none | 4 x 3.7 cm (2 twin), 6 x 2 cm | 8 x 53.3 cm (2 quad) |
| Graf Zeppelin | as planned | 16 x 15 cm in 8 twin casemates, 4 a side; 12 x 10.5 cm in 6 twin by the island | 22 x 3.7 cm, 28 x 2 cm (7 quad) | - |
| U-47 | Scapa Flow, 14 Oct 1939 | none (8.8 cm deck gun is the main battery) | 1 x 2 cm | 5 x 53.3 cm |
| Yamato | Battle off Samar, 25 Oct 1944 | 6 x 15.5 cm in 2 triple (fore and aft; the two wing turrets were removed in 1944); 24 x 12.7 cm in 12 twin, 6 a side | about 98 x 25 mm (see note) | - |
| Mogami | Midway, Jun 1942 | 8 x 12.7 cm in 4 twin, 2 a side | 8 x 25 mm (4 twin), 4 x 13.2 mm | 12 x 61 cm (4 triple) |
| Yukikaze | Guadalcanal, Nov 1942 | none | 4 x 25 mm (2 twin) | 8 x 61 cm (2 quad) |
| Akagi | Pearl Harbor and Midway, 1941-42 | 6 x 20 cm single casemates aft, 3 a side; 12 x 12 cm in 6 twin, 3 a side | 28 x 25 mm (14 twin) | - |
| I-58 | Sinking of USS Indianapolis, 30 Jul 1945 | none | 2 x 25 mm (1 twin) | 6 x 53.3 cm |

Secondary guns in game terms (same rules as the main battery: range at 45 degrees, reload = 60 / rpm / 4, damage = shell kg / 100, penetration = calibre x 1.25):

| Gun | Shell | Range | Rate (per gun) | Game reload | Damage |
|---|---|---|---|---|---|
| 5-in/38 Mk 12 (US) | 25 kg | 15.9 km | 15 rpm | 1.0 s | 0.25 |
| 5.25-in QF Mk I (UK) | 36.3 kg | 22.0 km | 7.5 rpm | 2.0 s | 0.36 |
| 4-in QF Mk XVI (UK) | 15.9 kg | 18.2 km | 15 rpm | 1.0 s | 0.16 |
| 4.5-in QF Mk I (UK) | 24.9 kg | 19.0 km | 12 rpm | 1.25 s | 0.25 |
| 15 cm SK C/28 (DE) | 45.3 kg | 23.0 km | 7.5 rpm | 2.0 s | 0.45 |
| 10.5 cm SK C/33 (DE) | 15.1 kg | 17.6 km | 15 rpm | 1.0 s | 0.15 |
| 15.5 cm/60 3rd Year Type (JP) | 55.9 kg | 27.4 km | 5 rpm | 3.0 s | 0.56 |
| 12.7 cm/40 Type 89 (JP) | 23 kg | 14.8 km | 12 rpm | 1.25 s | 0.23 |
| 12 cm/45 10th Year Type (JP) | 20.6 kg | 16.0 km | 11 rpm | 1.4 s | 0.21 |
| 20 cm/50 3rd Year Type No. 1 (JP, Akagi casemates) | 110 kg | 22.6 km | 4 rpm | 3.75 s | 1.10 |

The light AA guns and the dual-purpose secondaries fire at aircraft: see Carriers and aircraft.

### Torpedoes

Ships with tubes in the table above fire their real torpedoes from launchers where the real ones were. Centreline launchers train to either beam; Belfast's, Prinz Eugen's and Mogami's are one a side and fire only to their own side. A launcher fires from 30 to 150 degrees off the bow.

| Torpedo | Ships | Speed settings: knots / range | Warhead | Game damage | Wake |
|---|---|---|---|---|---|
| Mark 15 Mod 0 (21-in) | Fletcher | 45 / 5.5 km, 33.5 / 9.15 km, 26.5 / 13.7 km | 224 kg TNT | 12.4 | yes |
| Mark IX (21-in) | Tartar (1941) | 36 / 9.6 km, 30 / 12.35 km | 340 kg | 18.9 | yes |
| Mark IX** (21-in) | Belfast (1943) | 41 / 10.05 km, 35 / 13.7 km | 327 kg | 18.2 | yes |
| G7a (T1) (53.3 cm) | Prinz Eugen, Z1 | 40 / 8 km, 30 / 14 km | 280 kg | 15.6 | yes |
| Type 93 Mod 1 (61 cm) | Mogami, Yukikaze | 49 / 20 km, 41 / 32 km, 37 / 40 km | 490 kg | 27.2 | almost none (oxygen) |

| Ship | Launchers | Reloads |
|---|---|---|
| USS Fletcher | 2 quintuple, centreline | none |
| HMS Belfast | 2 triple, one a side | none |
| HMS Tartar | 1 quadruple, centreline | none |
| Prinz Eugen | 4 triple, two a side | none |
| Z1 Leberecht Maass | 2 quadruple, centreline | 4 (one pair per launcher); 18 min to reload (assumed, see below) |
| Mogami | 4 triple, two a side | 12; 18 min to reload (assumed, see below) |
| Yukikaze | 2 quadruple, centreline | 8 (one per tube); 18 min to reload |

How they work in the game:

- **Run:** a torpedo runs straight at its setting's real speed (times 4, like everything else) until it has gone its real range. It arms after 250 m; a hit closer than that is a dud.
- **Damage:** warhead kg / 18 (a game figure: a Fletcher, 9 hull points, is sunk by one hit of any type; a cruiser loses a quarter to most of her hull points to one hit). Battleships take 75% of it for their torpedo protection (a game figure). A torpedo hit always floods, and can damage the engines (amidships or aft) or jam the steering (at the stern).
- **Spread:** one launch fires every loaded launcher that bears, as a fan around the aim bearing wide enough to cover the target's possible change of course during the run, at least 1 degree between torpedoes.
- **Seeing them coming:** a wake is seen 250 m off; a Type 93's almost invisible track only at 80 m (game figures). Computer ships turn to comb the tracks they see.
- **Computer ships** launch only at a target that has held its course for 8 s, 30-150 degrees off its bow, inside 85% of the setting's range, and only if the run is under a minute (game time) and no friendly ship is in the way. Real wartime hit rates were low; in AI battles it is about 1%.

Notes on the torpedo sources (NavWeaps and Wikipedia, read 21 December 2026):

- **Mark 15:** the Mod 0 warhead (224 kg) is used for November 1942; the 363 kg warhead is the later Mod 3.
- **Mark IX / IX\*\*:** Tartar (May 1941) gets the Mark IX, Belfast (December 1943) the faster Mark IX\*\*. Which mark each ship actually carried on that date isn't stated in the sources read; they are chosen by year.
- **G7a:** its 44-knot setting is left out, as it wasn't used early in the war; the 40 and 30 knot settings are used. Ranges early in the war were about 20% less than the figures above, which are used as given.
- **Type 93:** the ranges are for 48-50, 40-42 and 36-38 knots; the middle of each band is used.
- **Reloads:** "In just 18 minutes, the torpedo tubes on all four destroyers were fully reloaded" (Japanese destroyers at Guadalcanal). The same 18 minutes is assumed for Z1's and Mogami's reloads, which have no figure in the sources read.

Notes on the sources (Wikipedia and NavWeaps, read 21 December 2026). Most pages give class or undated figures, so where no figure exists for the battle date the nearest dated one is used:

- **Iowa:** the USS Iowa infobox (1943) gives 76 x 40 mm and 52 x 20 mm; the class page gives 80 and 49 for the class at commissioning. Iowa's own 1943 figure is used.
- **Fletcher:** a quad 1.1-in was replaced by one twin 40 mm in June 1942; the November 1942 20 mm count isn't given, so the 6 from commissioning is used.
- **Gato:** the class page says most boats began the war with a 3-in/50; the USS Gato infobox says 4-in/50. The class page's 3-in is used.
- **King George V:** the 27 May 1941 pom-pom count isn't given anywhere read; the class infobox says 4 to 6 octuple mounts, and the lower figure is used. The 4 UP mounts were fitted in 1940 and removed in December 1941.
- **Belfast:** the AA is the fit after her 1940-42 repair; she flew off her Walrus aircraft in June 1943.
- **Ark Royal:** the article's text gives six octuple pom-poms, its infobox four quadruple; the text is used.
- **Upholder:** the U-class page and Upholder's own page disagree on external tubes and on a 12-pdr or 3-in gun; her own page is used for the tubes, the class text for the gun.
- **Yamato:** her 25 mm count on 25 October 1944 isn't stated in the sources read (24 in 1941, 162 in 1945). About 98 is the commonly given figure after her mid-1944 refit; it is unconfirmed.
- **Akagi:** the casemate 20 cm range is for their 25-degree maximum elevation.

## Submarines and anti-submarine warfare

The four submarines are playable. They have the real torpedoes, tubes and reloads they carried, their real surfaced and submerged speeds, diving times, test depths and battery endurance. The escorts (Fletcher, Tartar, Z1, Yukikaze and Belfast) have their real sonar, depth-charge racks, throwers and loads.

### The submarines

| Ship | Torpedo | Tubes | Torpedoes (in tubes + reloads) | Submerged | Dives (to periscope depth) | Test depth | Battery |
|---|---|---|---|---|---|---|---|
| USS Gato | Mark 14 Mod 0: 46 kn / 4.1 km, 31 kn / 8.2 km, 230 kg, wake | 6 bow, 4 stern | 24 (10 + 14) | 9 kn | 45 s | 90 m | 48 h at 2 kn |
| HMS Upholder | Mark VIII\*\*: 45.5 kn / 4.57 km, 41 kn / 6.4 km, 327 kg, wake | 6 bow (4 internal, 2 external) | 10 (6 + 4) | 10 kn | 30 s (assumed) | 61 m | 20 h at 4 kn (assumed) |
| U-47 | G7e (T2): 30 kn / 5 km, 280 kg, no wake (electric) | 4 bow, 1 stern | 12 of her 14 (5 + 7; 2 were in canisters outside the hull) | 8 kn | 30 s | 150 m | 22.5 h at 4 kn |
| I-58 | Type 95 Mod 2: 50 kn / 5.5 km, 46 kn / 7.5 km, 550 kg, almost no wake (oxygen) | 6 bow | 19 (6 + 13) | 6.5 kn | 60 s (assumed) | 100 m | 35 h at 3 kn |

How they work in the game:

- **Three depths,** on the D-pad (up shallower, down deeper):
  - **Surfaced:** full surface speed on the diesels, the deck gun, seen like any ship.
  - **Periscope depth (15 m):** the slow submerged speed on the battery. Torpedoes can be fired; only the periscope shows. Shells and torpedoes pass over her and ships over her.
  - **Deep (her test depth):** hidden, and below the reach of depth charges set shallower. No torpedoes, no periscope view.
- **Diving** to periscope depth takes her real diving time; going deeper or coming up from deep is about 1 m a second (a game figure).
- **Fixed tubes:** a submarine's bow tubes fire at targets up to 90 degrees either side of the bow, her stern tubes up to 90 degrees either side of the stern; the torpedoes' gyros turned them onto the bearing after launch. The 90 degrees is a game figure.
- **Battery:** it lasts her real endurance at her economical speed submerged, and less the faster she goes (the power needed rises with the cube of the speed: at full submerged speed it lasts about half an hour). It recharges on the surface in about an hour (a game figure). With it flat she can't move submerged. Air is not modelled: a battle is far shorter than the hours a submerged boat's air lasted.
- **Deck gun shells** hitting a surfaced submarine that get through hole her pressure hull half the time: she can no longer dive.
- **Reloads:** 10 minutes per tube group (a game figure, in game time 2.5 minutes).
- **Seen:** a submarine at periscope depth is seen (and marked) when a surfaced enemy ship comes within 1.5 km of her periscope while she is under way, 500 m when she is nearly stopped (game figures). Her own side sees her as a dark shape under the water.
- **Starting position:** a submarine starts the battle on patrol ahead of her fleet, off to one side, as fleet submarines were sent out ahead of the battle line.

### Sonar and depth charges

| Depth charge | Ships | Charge | Sink rate | Depth settings | Lethal distance |
|---|---|---|---|---|---|
| Mark 6 | Fletcher | 136 kg TNT | 2.4 m/s | 15, 30, 60, 91 m | 6 m (assumed, as the Mark VII) |
| Mark VII | Tartar, Belfast | 132 kg TNT | 3.0 m/s | 15, 30, 60, 91 m | 6 m |
| WBD | Z1 | 125 kg | 3.5 m/s | 20, 40, 80, 120 m (four steps of its range) | 8 m |
| Type 95 | Yukikaze | 100 kg | 1.9 m/s | 30, 60 m | 5 m (assumed) |

| Ship | Depth charges | Stern racks | Throwers |
|---|---|---|---|
| USS Fletcher | 28 | 2 | 6 K-guns, about 100 m |
| HMS Tartar | 20 | 1 | 2, 61 m |
| HMS Belfast | 15 | 1 | none |
| Z1 Leberecht Maass | 32 | 6 | 4, about 60 m (assumed) |
| Yukikaze | 36 | 2 | none |

How they work in the game:

- **Sonar** (ASDIC to the Royal Navy) pings once a game second and finds a submerged submarine out to 2.3 km (2,500 yards, the US sonar's typical greatest range, used for all navies). It loses her inside 150 m, where the beam passed over her, and hears nothing when its own ship is going faster than 20 knots. Those two limits are game figures from the war's experience. A fix is good to about 1.5% of the range, and sonar gives no depth.
- **Contacts** are shared with the whole side and marked as an orange diamond, dimmer as the contact ages. They are kept 30 s after the last echo.
- **A pattern:** every loaded thrower fires one charge, half to each side, and the racks roll their charges from the stern one after another (one every 3 s real; a game figure). The throwers reload in 30 s real (a game figure). D-pad down drops a pattern; D-pad left and right choose the depth setting.
- **Damage:** a charge that bursts within its lethal distance of the boat splits her hull (full damage: enough to sink most submarines). Up to twice that, about a third of it, and half the time her pressure hull is holed and she must surface: the Mark VII forced a submarine to the surface at 12 m. Out to five times the lethal distance, some damage (leaks, broken gear; a game figure). The distance is measured in three dimensions, so the depth setting matters as much as where the charge goes in.
- **Reach:** a charge set shallower than a boat's depth does nothing to her. The Japanese Type 95 (60 m at most) can't reach a Gato at 90 m, and the 91 m settings of the Mark 6 and Mark VII can't reach U-47 at 150 m, as happened in the war.
- **Computer ships:** an escort hunts a contact within 6 km that no nearer friend is hunting. It slows to 19 knots so its sonar can hear, runs in to where the boat will be when the charges reach the setting, drops a pattern there, runs on and comes round again, trying a different depth setting each time (the second deepest first: a hunted boat goes deep). With no enemy ship in sight, escorts search where a submerged boat was last reported (as signals and sightings gave it, give or take about 1 km). Ships without depth charges keep 3 km clear of a contact, and shoot at a surfaced submarine.
- **The computer submarine captain** transits on the surface, dives when an enemy is within 25 km, works ahead of the target she has chosen (the biggest within reach), and fires when her tubes bear from within 2.5 km. She goes deep for about a minute when an escort holds her on sonar within 2.5 km or charges go in near her, and surfaces to recharge when no enemy is within 15 km.

Notes on the submarine and depth-charge sources (Wikipedia and NavWeaps, read 21 December 2026):

- **Gato:** 21 kn surfaced, 9 submerged; 48 hours at 2 knots submerged; test depth 300 ft (90 m). Diving times were 45-50 s early in the war and 30-35 s mid-war; 45 s is used.
- **Upholder (U class):** test depth 200 ft (61 m). Her diving time and battery endurance aren't given in the sources read; 30 s and 20 h at 4 kn are assumed.
- **U-47 (Type VIIB):** "a diving time of 30 seconds"; 90 nautical miles at 4 knots submerged (22.5 h). The Type VII class table gives a test depth of 150 m (Möller & Brack); U-47's own article gives 230 m. The class table is used. She fired G7e torpedoes at Scapa Flow: fragments were recovered after Royal Oak sank.
- **I-58 (Type B3):** her 14 cm gun was removed during construction to carry kaiten. She "fired a spread of six torpedoes at 2-second intervals" at Indianapolis. Her diving time isn't given; 60 s is assumed for a boat her size.
- **Depth charges:** Mark VII: 290 lb (132 kg) TNT, 9.9 ft/s, settings to 300 ft (91 m) at first; it split a hull at 20 ft (6 m) and forced a boat to the surface at 40 ft. Mark 6: 300 lb (136 kg) TNT, 8 ft/s, settings 50-300 ft. German WBD: destructive radius 8 m. Japanese Type 95: the Japanese "had no means of determining the depth" and set charges shallow; destroyers usually had only stern racks.
- **Loads:** Fletcher: 2 racks and 6 K-guns; 28 charges is the class's design requirement. Tartar (Tribal class): 1 rack, 2 throwers, 20 charges. Z1: 4 throwers, 6 racks, 32-64 charges (the lower figure is used). Yukikaze: 36 charges by June 1942. Belfast: 15 Mark VII. Belfast's and Yukikaze's number of racks aren't given; one and two are assumed.
- **Effectiveness:** in early 1942 a single US pattern sank a submarine about 3% of the time. Escorts in the game do somewhat better than that.

### What armour means in battle

- **Battleships against each other:** they penetrate at middle and short range, but often not at long range. For example, Bismarck's 38 cm shells get through King George V's 374 mm belt only inside about 19 km.
- **Yamato:** her 410 mm belt stops King George V's shells beyond about 7 km.
- **Cruiser and destroyer guns:** they can't pierce a battleship's belt and do a quarter of their damage. Against each other they do full damage.

## Radar

Each ship has the radar she carried on her "Fit" date, and none if she had none. In battle it drives the radar scope on the HUD (see the README). The full map shows every surface ship no matter what radar she has.

| Ship | Fit | Surface radar | Range in game (vs battleship or cruiser) | Source |
|---|---|---|---|---|
| USS Iowa | Oct 1944 | SG (also SK air search) | 28 km | Iowa-class article: "SK air-search radar and SG surface-search radar"; SG article: range 15 nmi (28 km) |
| USS Baltimore | 1944 | SG (also SK-2 air search) | 28 km | Baltimore-class article: "Initially, the Baltimores were equipped with SG radar" |
| USS Fletcher | Nov 1942 | SG (also SC air search) | 28 km | Fletcher-class article (SC and SG); her own article's "first radar contact with the enemy", 30 Nov 1942 |
| USS Essex | Jun 1944 | 2 x SG (also SK, SC) | 28 km | Essex-class article |
| USS Gato | 1942-43 | SJ | 20 km* | Gato-class article (SJ mast); her "submerged radar attack approach", 4 Apr 1943 |
| HMS King George V | 27 May 1941 | Type 284 (gunnery) | 20 km* | KGV-class article: "when the Type 284 radar broke down" in the Bismarck action |
| HMS Belfast | 26 Dec 1943 | Type 273 (also 281, 284, 285) | 41.6 km | Belfast article (her sets); Type 271/273 article: a 273Q found Scharnhorst at 45,500 yd |
| HMS Tartar | May 1941 | none (Type 285 fitted Sep-Oct 1941) | lookouts | Tartar article |
| HMS Ark Royal | May 1941 | none named | lookouts | Ark Royal article names no set; the radar on 8 May 1941 was Sheffield's |
| HMS Upholder | 1941 | none | lookouts | U-class and Upholder articles mention none |
| Bismarck | 24 May 1941 | FuMO 23 Seetakt | 19 km | Bismarck article: "a FuMO 23 Seetakt radar set was installed by March 1941"; Seetakt article: range 6-10 nmi (11-19 km) |
| Prinz Eugen | 24 May 1941 | FuMO (type not named) | 19 km | Prinz Eugen article: "both ships activated their FuMO radar detection equipment sets"; the Seetakt figure is used |
| Z1 Leberecht Maass | Feb 1940 | none | lookouts | Type 1934 sisters got FuMO 24 only after mid-1941; Z1 was sunk on 22 Feb 1940 |
| Graf Zeppelin | as planned | none for ships (air-search sets planned in 1942) | lookouts | Graf Zeppelin article |
| U-47 | Oct 1939 | none | lookouts | U-47 and Type VII articles |
| Yamato | 25 Oct 1944 | Type 22 (also Type 21, Type 13) | 25 km* | Yamato article: "type 21 search radar in the fall of 1942, type 22 surface radar in early 1943, and type 13 search radar in 1944" |
| Mogami | Jun 1942 | none (Type 21 fitted from Aug 1942) | lookouts | Mogami (1934) article |
| Yukikaze | Nov 1942 | none (Type 22 in 1943; Hamakaze was the first Japanese destroyer with radar, late 1942) | lookouts | Kagero-class and Yukikaze articles |
| Akagi | 1941-42 | none | lookouts | Akagi article: "lack of radar" |
| I-58 | Jul 1945 | Type 3 (the set her article names) | 20 km* | I-58 article: on 28 July 1945 she "detected no ships on radar"; "her Type 3 radar" on 12 Aug 1945 |

\* Game figure: no range for this set was found in the sources read. They are set close to the sourced sets of the same period.

How the game uses the figures:

- **Range by target:** the range in the table is against a battleship or cruiser. Radar range goes as the fourth root of the target's radar cross-section, so the game sees a destroyer at 70% of it and a surfaced submarine at 45%. These two factors are game figures. A submarine with even her conning tower under water gives no echo, and a submarine's own radar works only on the surface.
- **Lookouts:** every ship's lookouts see surface ships within 15 km, and a sighted periscope. This is a game figure: the real distance depended on the weather and the light (Denmark Strait opened at about 26 km in good visibility).
- **Sweep:** the scope's trace turns once every 6 seconds of real time (1.5 s in game), about 10 rpm. This is a game figure.
- **Sources:** all from Wikipedia. NavWeaps' radar pages could not be read. Several articles were long and only partly read, so "none" means none was named in what was read. Dates conflict for King George V's Type 271 ("Early 1941" in her refit table, "by September 1941" in the Type 271 article), so she gets only the Type 284 named in the battle.

## Refits

A ship can be given her real later wartime refit in the Shipyard (see the README). Each refit changes only what the sources say changed from her "Fit"; nothing is added that she never had. A ship with no refit listed had none in the sources read, or her fit is already her last wartime one (Iowa, Baltimore, Essex, Ark Royal, Upholder, Bismarck, Z1, Graf Zeppelin, U-47, Akagi, I-58), or the change was a rebuild the game can't show (Mogami's 1943 conversion to an aircraft cruiser). Gato's later fits were not examined.

| Ship | Refit fit | What changes | Source |
|---|---|---|---|
| USS Fletcher | After her overhaul, Sep 1943 | Light AA: 10 x 40 mm Bofors (5 twin), 7 x 20 mm Oerlikon | Fletcher-class article: the class standard from mid-1943; her own article: Stateside overhaul 19 Jun - 27 Sep 1943. The 1945 anti-kamikaze refit (14 x 40 mm) was on "some ships" only, so not used |
| HMS King George V | British Pacific Fleet, 1945 | Type 277 surface radar (20.4 km), Type 274 for the main battery; 64 x 2-pdr pom-pom, 10 x 40 mm Bofors, 24 x 20 mm single and 6 twin Oerlikon; the UP rocket mounts gone | KGV-class article, refit table (Chesneau): Dec 1941, late 1943, Feb-Jul 1944 and 1945 changes, added up; the infobox gives 64 pom-poms. Type 277 article: 1-11 nmi |
| HMS Belfast | Refitted for the Pacific, May 1945 | Type 277 and Type 274; 36 x 2-pdr pom-pom (2 eight-gun, 4 quad, 4 single), 14 x 20 mm; the two aftmost 4-inch mounts removed | Belfast article, refit of Jul 1944 - Apr 1945 (Watton, Wingate). The 5 Bofors added at Sydney in Aug 1945 came after the war's end and are not used |
| HMS Tartar | Home Fleet, autumn 1941 | Type 285 gunnery radar on her director | Tartar article: fitted Sep-Oct 1941. Her Nov 1944 - Feb 1945 refit's details were not found |
| Prinz Eugen | Baltic, 1945 | 20 x 4 cm Flak 28 (Bofors), 18 x 2 cm, in place of her 3.7 cm guns | Admiral Hipper-class article (Gröner): 3.7 cm replaced by 4 cm in 1944, 20 x 4 cm and 18 x 2 cm by 1945. No radar change found |
| Yamato | Operation Ten-Go, 7 Apr 1945 | 162 x 25 mm, 4 x 13.2 mm | Yamato article's infobox (1945). Its text gives 162 already after the 1944 refits; the game's Oct 1944 figure (about 98) stays flagged as unconfirmed above |
| Yukikaze | Operation Ten-Go, Apr 1945 | X turret (the superfiring aft mount) landed for 25 mm mounts: 4 x 12.7 cm; 28 x 25 mm (4 triple, 1 twin, 14 single), 4 x 13.2 mm; Type 22 radar | Kagero-class article (Stille): X turret removed 1943-44, late-1944 additions; her infobox: up to 28 x 25 mm; radar by 1943 (she led by radar in July 1943) |

Game figures for the refits: a gunnery radar (Type 274, Type 285) tightens the main battery's fall of shot by 10%; light AA is counted with the same rates and ranges as every other ship's (see "Secondary battery, AA and torpedoes"). The radar range of Type 22 is the game's 25 km, as for Yamato.

### Game upgrades (not historical)

Crew training and the dockyard tiers are game inventions, for building up a ship over a career; they are marked as game upgrades in the Shipyard. Their figures:

| Upgrade | Effect, each level or fit |
|---|---|
| Crew gunnery (3 levels) | Main and secondary dispersion -8% a level |
| Crew loading | Main and secondary reload -5% a level |
| Crew damage control | Turret repairs, fire fighting, pumping and steering repairs 20% faster a level |
| Crew engineering | Speed lost to an engine hit -20% a level |
| I Turbine overhaul / Steering gear / Balanced refit | Top speed +6% / turning circle -15% / +3% and -7% |
| II Turret drives / Rangefinders / Secondary director | Turret training +30% / main dispersion -10% / secondary reload -15% |
| III Added plating / Subdivision | All damage taken -8% / flooding damage -35% |
| IV Heavy shells / Capped AP / Ready racks | Main battery damage +10% / penetration +12% / main reload -8% |

Rating: 100 stock, +15 for the refit, +4 a crew level, +8, +12, +16 and +20 for tiers I to IV (at most 219).

## Carriers and aircraft

Each carrier has her real air group on the date in her Fit column, in squadrons of fighters, dive bombers and torpedo bombers. A squadron flies in flights of up to 12 planes (a game figure); each flight is one unit in the simulation that loses its planes one at a time.

| Carrier | Fit | Fighters | Dive bombers | Torpedo bombers | Source |
|---|---|---|---|---|---|
| USS Essex | Philippine Sea, Jun 1944 | 36 F6F Hellcat | 36 SB2C Helldiver | 18 TBF Avenger | The class's design air group (36/36/18). Her own June 1944 numbers were not found; the types are those she flew in 1944 |
| HMS Ark Royal | Pursuit of Bismarck, May 1941 | 18 Fulmar | - | 36 Swordfish | Wikipedia, Ark Royal in 1941. Her strike on Bismarck was 15 Swordfish |
| Graf Zeppelin | as planned | 12 Bf 109T | 30 Ju 87C | - | The revised plan, Fi 167s dropped (the first plan was 12 Bf 109, 10 Ju 87, 20 Fi 167) |
| Akagi | Midway, Jun 1942 | 24 Zero | 18 Val | 18 Kate | Midway (in December 1941 she had 21/18/27) |

Aircraft (speeds in knots; firepower in rifle-calibre gun equivalents: a 7.7 mm or .303 = 1, a .50 or 13 mm = 2.5, a 20 mm cannon = 5, a game figure for air combat):

| Aircraft | Role | Cruise | Top | Weapon | Guns | Rear guns |
|---|---|---|---|---|---|---|
| F6F Hellcat | fighter | 205* | 340 | - | 15 | - |
| SB2C Helldiver | dive bomber | 137 | 256 | 454 kg bomb | 10 | 2 |
| TBF Avenger | torpedo bomber | 187 | 242 | Mark 13 torpedo | 6 | 3.5 |
| Fairey Fulmar | fighter | 204 | 236 | - | 8 | - |
| Fairey Swordfish | torpedo bomber | 93* | 124 | Mark XII torpedo | 1 | 1 |
| Bf 109T | fighter | 180* | 300* | - | 12 | - |
| Ju 87C | dive bomber | 150* | 210* | 500 kg bomb | 2 | 1 |
| A6M2 Zero | fighter | 180 | 288 | - | 12 | - |
| D3A1 Val | dive bomber | 160 | 235 | 250 kg bomb | 2 | 1 |
| B5N2 Kate | torpedo bomber | 140 | 204 | Type 91 torpedo | - | 1 |

Aerial torpedoes:

| Torpedo | Speed | Range | Warhead |
|---|---|---|---|
| US Mark 13 | 33.5 kn | 5,760 m | 181 kg |
| British Mark XII | 40 / 37 kn | 1,372 / 3,200 m | 176 kg |
| Japanese Type 91 | 42 kn | 2,000 m | 235 kg |

\* Game figure: not found in the sources read; set from the aircraft's top speed and its contemporaries.

**Flying:**

- **Orders:** on the full map (L), the D-pad picks TORPEDO, DIVE, ESCORT, CAP or RECALL, and Z gives it at the cursor. A strike sent at a ship goes after her; one sent at empty sea searches 6 km round that point for 2 minutes (both game figures). ESCORT sends fighters with the last strike launched; CAP patrols the point, or stays over a friendly ship if sent onto one. RECALL brings every flight home.
- **Launch and landing:** one plane takes off every 30 s and one lands every 45 s (real time), and the deck does one at a time: no launch while a flight is landing and the other way round. Back on board, a squadron's planes are refuelled and rearmed in 20 minutes. All three are game figures: no source for them was found.
- **Torpedo bombers** come down to 30 m and drop inside 1 km (or 60% of the torpedo's range if that is less), on a lead for the target's course and speed. Each pilot's aim is off by up to 5 degrees (a game figure).
- **Dive bombers** find the target from 1,200 m, then dive one at a time and release about 450 m up; the bomb falls as a shell does, aimed at where the ship will be, most within 40 m of the aim and none beyond 90 m (a game figure). A bomb does its weight / 40 in damage and comes through the deck: deck armour is not modelled yet, so a bomb is never stopped by armour (a game simplification).
- **Fighters** on patrol go after enemy flights their side can see, bombers first: 30 km away if a ship on their side has radar, 7.5 km if not (game figures). Escorts take on the fighters that come at their strike.
- **Air combat** (game figures): a fighter flight shoots down 0.016 planes a second per fighter with 10 guns, times the ratio of the two types' top speeds (between 0.6 and 1.6), half as much again against bombers. Bombers' rear gunners shoot back.
- **Carriers hit:** a bomb that hits a carrier wrecks 1 to 4 planes on board and puts her flight deck out of action for 60 s; a heavy shell through her deck, a quarter of the time, wrecks one and closes the deck for 20 s (game figures).
- **Endurance:** a flight stays up 100 minutes at most, fighter patrols 40 minutes; a flight whose carrier has sunk lands on another carrier of its side, or ditches (game figures).
- **The AI air officer** keeps a fighter patrol over the middle of the fleet, sends torpedo or dive bombers (whichever has more ready) at the best target within 70 km (carriers first, then battleships), and sends fighters with each strike. An AI carrier stays 25 km from the enemy, 8 km behind her own fleet.

**Anti-aircraft fire:** every ship's light AA and dual-purpose guns fire at each enemy flight in their reach, shared among the flights. Planes brought down a second = guns x rounds a second / rounds per plane, times 0.3 for the guns that bear and keep firing (a game figure).

| Gun | Rate (per barrel) | Effective reach | Rounds per plane |
|---|---|---|---|
| 40 mm Bofors | 90 rpm (80-100) | 3.8 km | 1,500* |
| 2-pdr pom-pom | 115 rpm | 3.5 km | 1,500* |
| 3.7 cm SK C/30 | 30 rpm (semi-automatic) | 2 km | 1,500* |
| 25 mm Type 96 | 110 rpm | 3 km | 1,500 |
| 20 mm Oerlikon | 285 rpm (250-320) | 0.9 km | 2,500* |
| 2 cm C/30 | 120 rpm | 2.2 km | 2,500* |
| 2 cm Flakvierling | 200 rpm | 2.2 km | 2,500* |
| 13.2 mm Type 93 | 450 rpm | 1 km | 2,500* |
| 0.5-in Vickers MG | 525 rpm (450-600) | 0.7 km* | 2,500* |
| Dual-purpose guns (5-in/38, 5.25-in, 4.5-in, 4-in, 10.5 cm, 12.7 cm, 12 cm; Fletcher's main battery) | their rate above | 8 km* | 1,000; 140 with the proximity fuze |

\* Game figure. The 5-in/38's 1,000 rounds per plane without the proximity (VT) fuze is from Wikipedia, as are the Type 96's 1,500 and the VT fuze's sevenfold improvement; US ships fitted in 1944 or later have VT fuzes (first used in action in January 1943; Fletcher's November 1942 fit has none). The 15 cm, 15.5 cm and 20 cm secondaries were not anti-aircraft guns. King George V's UP rocket mounts are not modelled (they proved nearly useless).

## Fleets

- **Picking:** players 1 and 3 pick Allied ships, and players 2 and 4 pick Axis ships, with the D-pad up and down in the setup screens. In NetCart games, each console picks for its own seat.
- **AI ships:** they fill the rest of each fleet.
  - An AI ship facing a human gets that ship's counterpart: the same type from the opposing navy, US against Japan and UK against Germany.
  - Other AI slots go battleship, carrier, destroyer, cruiser, submarine. A carrier starts 4 km behind her fleet.

## Campaign ships

These 30 classes came with the campaign ([CAMPAIGN.md](CAMPAIGN.md)), 17 with the first six battles and 13 with the next eight. Each one is armed as she was in the battle she fights in, shown as "as fought" below. Figures are from each ship's and gun's Wikipedia article. Rates of fire come from NavWeaps where Wikipedia gives none. Displacements are full load unless marked otherwise.

| Ship | As fought | Main guns | Gun range | Shell | Reload | Belt | Speed | Displacement |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Admiral Graf Spee | River Plate, Dec 1939 | 6 x 28 cm SK C/28 | 36.5 km | 300 kg | 24 s | 100 mm | 28.5 kn | 16,277 t |
| Scharnhorst | North Cape, Dec 1943 | 9 x 28 cm SK C/34 | 40.9 km | 330 kg | 17 s (NavWeaps 3.5 rpm) | 320 mm | 31 kn | 38,712 t |
| HMS Hood | Denmark Strait, May 1941 | 8 x 15-in/42 Mk I | 30.7 km | 871 kg | 30 s | 305 mm | 30 kn (as worn in 1941) | 47,430 t |
| HMS Exeter (York class) | River Plate | 6 x 8-in/50 Mk VIII | 28 km | 116 kg | 15 s (NavWeaps 3-6 rpm) | 76 mm | 32 kn | 10,790 t |
| HMS Ajax (Leander class; Achilles) | River Plate | 8 x 6-in/50 Mk XXIII | 23.3 km | 51 kg | 8 s | 102 mm | 32.5 kn | 9,896 t |
| HMS Jamaica (Fiji class) | North Cape | 12 x 6-in/50 Mk XXIII | 23.3 km | 51 kg | 8 s | 83 mm | 32.25 kn | 10,618 t |
| HMS Norfolk (County class) | North Cape | 8 x 8-in/50 Mk VIII | 28 km | 116 kg | 15 s | 25 mm | 32.25 kn | 13,666 t |
| HMS Saumarez (S class; Scorpion, Stord) | North Cape | 4 x 4.7-in/45 QF Mk IX | 15.5 km | 22.7 kg | 4 s | - | 36.75 kn | 2,571 t |
| USS North Carolina (Washington) | Guadalcanal, Nov 1942 | 9 x 16-in/45 Mk 6 | 33.7 km | 1,225 kg | 30 s | 305 mm | 28 kn | 45,518 t |
| USS South Dakota | Guadalcanal | 9 x 16-in/45 Mk 6 | 33.7 km | 1,225 kg | 30 s | 310 mm | 27.5 kn | 45,233 t |
| USS Yorktown (Enterprise, Hornet) | Midway, Jun 1942 | 8 x 5-in/38 | - | - | - | 102 mm | 32.5 kn | 25,909 t |
| USS Gambier Bay (Casablanca class; St. Lo and others) | Samar, Oct 1944 | 1 x 5-in/38 | - | - | - | - | 19 kn | 11,077 t |
| Kongō (Hiei, Haruna, Kirishima) | Guadalcanal | 8 x 36 cm/45 41st Year Type | 35.45 km | 673.5 kg | 30 s | 203 mm | 29.8 kn | 32,156 t (standard) |
| Takao (Atago, Maya, Chōkai) | Guadalcanal | 10 x 20 cm/50 3rd Year Type No. 2 | 29 km | 126 kg | 15 s | 127 mm | 34.25 kn | 14,851 t |
| Kaga | Midway | 10 x 20 cm/50 casemates | 29 km | 110 kg | 15 s | 152 mm | 28 kn | 38,813 t (standard) |
| Sōryū | Midway | 12 x 12.7 cm/40 Type 89 | 14.8 km | 23 kg | 5 s | 25 mm | 34 kn | 19,100 t (normal) |
| Hiryū | Midway | 12 x 12.7 cm/40 Type 89 | 14.8 km | 23 kg | 5 s | 90 mm | 34 kn | 20,575 t (normal) |
| HMS Royal Oak (Revenge class) | Scapa Flow, Oct 1939 | 8 x 15-in/42 Mk I | 21.7 km (20° elevation, never modified) | 871 kg | 36 s | 330 mm | 22 kn (as worn) | 31,630 t |
| HMS Rodney (Nelson class) | Bismarck's last battle, May 1941 | 9 x 16-in/45 Mk I, all forward | 34.7 km | 929 kg | 35 s | 356 mm | 23 kn | 38,000 t |
| HMS Onslow (O class; Obedient, Obdurate, Orwell) | Barents Sea, Dec 1942 | 4 x 4.7-in/45 QF Mk IX | 15.5 km | 22.7 kg | 4 s | - | 37 kn | 2,270 t |
| HMS Sheffield (Southampton class) | Barents Sea | 12 x 6-in/50 Mk XXIII | 23.3 km | 51 kg | 8 s | 114 mm | 32 kn | 11,532 t |
| SS John H. B. Latrobe (Liberty ship; Ralph Waldo Emerson) | Convoy JW 51B, Dec 1942 | 1 x 4-in/50 stern gun | 14.5 km | 15 kg | 7 s | - | 11 kn | 14,474 t |
| USS Pillsbury (Edsall class; Chatelain, Pope, Flaherty) | U-505, Jun 1944 | 3 x 3-in/50 | 13.3 km | 5.9 kg | 3 s | - | 21 kn | 1,615 t |
| U-505 (Type IXC) | U-505, Jun 1944 | none: her deck gun was removed in 1943 | - | - | - | - | 18.2 kn | 1,232 t (surfaced) |
| Aoba (Kinugasa) | Savo Island, Aug 1942 | 6 x 20.3 cm/50 3rd Year Type No. 2 | 29 km | 126 kg | 15 s | 76 mm | 33.4 kn | 9,000 t |
| Furutaka (Kako) | Savo Island | 6 x 20.3 cm/50 3rd Year Type No. 2 | 29 km | 126 kg | 15 s | 76 mm | 33 kn | 9,297 t |
| USS Minneapolis (New Orleans class; New Orleans, Astoria, Vincennes, Quincy) | Tassafaronga, Nov 1942, and Surigao | 9 x 8-in/55 | 29.1 km | 118 kg | 18 s | 127 mm | 32.7 kn | 12,663 t |
| Fusō (Yamashiro) | Surigao Strait, Oct 1944 | 12 x 35.6 cm/45 41st Year Type, six turrets | 35.45 km | 673.5 kg | 30 s | 305 mm | 24.7 kn | 39,154 t |
| USS Tennessee (California) | Surigao Strait, after her 1942–43 rebuild | 12 x 14-in/50 Mk 11 | 31.4 km | 680 kg | 40 s | 343 mm | 20.6 kn | 41,000 t |
| USS West Virginia (Colorado class; Maryland) | Surigao Strait, after her 1943–44 rebuild | 8 x 16-in/45 Mk 5 | 31.4 km | 1,016 kg | 40 s | 343 mm | 21 kn | 41,000 t |

Sisters added with these battles: Z6 Theodor Riedel and Z16 Friedrich Eckoldt (Z1 class), Admiral Hipper (Prinz Eugen's figures), Lützow (Graf Spee's), Tirpitz (Bismarck's), Musashi (Yamato's), U-48 (U-47's), HMAS Canberra and HMS Dorsetshire (County class, Norfolk's figures), Cossack and Eskimo (Tribal class), Guadalcanal (Casablanca class), Kagerō, Kuroshio and Oyashio (Kagerō class), and Newcomb, Richard P. Leary and Albert W. Grant (Fletcher class).

Torpedoes: Rodney's two 24.5-inch bow tubes fire the 24.5-in Mark I. The Japanese cruisers and the Kagerōs carry the Type 93 (Long Lance); U-505 the G7e; the Edsalls the Mark 15.

Air groups at Midway, as each carrier's article gives them: Yorktown had 25 F4F-4 Wildcats, 37 SBD-3 Dauntlesses and 13 TBD-1 Devastators. Kaga had 18 Zeros, 18 Vals and 27 Kates, Sōryū 18, 16 and 18, and Hiryū 18 each. At Samar, Gambier Bay carried 13 FM-2 Wildcats and 13 TBM Avengers; the battle's article gives "12 to 14" of each. The new aircraft (F4F, FM-2, SBD with its 454 kg bomb, TBD with the Mark 13) use the figures from their articles, as the earlier ones do.

Other guns: Exeter and Ajax have the 4-in QF Mark V (14.06 kg shell, 14.9 km, 12 rpm, anti-aircraft). Kongō has the 15 cm/50 41st Year Type casemate guns (45.36 kg, 18 km, 6 rpm, surface only).

Radar on the day: Hood and Duke of York had the Type 284, Jamaica and Norfolk the Type 273, the American battleships the SG, Graf Spee the FMG 39 G (Seetakt), and Scharnhorst the FuMO 27. The Japanese ships had none in 1942, and Exeter, Ajax and Saumarez none that the game models.

### Gaps and approximations

- **Torpedoes:** Exeter, Ajax, Jamaica and Sheffield carried the 21-inch Mark VII. NavWeaps' torpedo page couldn't be read (it serves a script check), so the Mark VII is an **estimate, two grades below the Mark IX**: 4 knots slower at each setting (32 and 26 kn), 20% less range (7,680 and 9,880 m) and a 272 kg warhead (80% of the Mark IX's 340 kg). Rodney's 24.5-in Mark I (337 kg, 35/30 kn, 13,700/18,300 m) is unverified against a second source. Hood's and Norfolk's torpedo tubes are not modelled.
- **Royal Oak:** her beam (27.0 m, before her bulges) and her 22 knots as worn in 1939 (21 as built, less with fouling) are as her article gives them; her guns' range is the unmodified turrets' 23,734 yards at 20°.
- **Rodney:** her light AA as of May 1941 and her Type 279 radar's range against a ship (13 km here) are uncertain; the sources disagree on when her pom-poms were added.
- **Onslow:** her displacement is the O class's deep load; the Type 286/290 radar some of the class carried isn't modelled.
- **Maryland** sails with West Virginia's 1944 figures, but she wasn't rebuilt the same way (she kept her cage mainmast and older secondaries). Likewise California shares Tennessee's.
- **HMAS Canberra** was a Kent-group County class cruiser; she sails with Norfolk's (London group) figures, which differ a little in armour and AA.
- **Z6 and Z16** were Type 1934A ships, which the game treats as Z1's Type 1934 figures.
- **Liberty ships** are merchantmen: they never close an enemy, and they aren't playable outside the campaign or offered for sale.
- **Radar ranges:** the FMG 39 G (14 km) and FuMO 27 (19 km) ranges are approximate; no source gave a firm figure against a ship.
- **Displacements:** Kongō and Kaga are standard and Sōryū and Hiryū normal, not full load, because those are the figures their articles give. Their hit points are a little low as a result.
- **Light AA:** South Dakota carries her November 1942 fit (28 x 1.1-in and 34 x 20 mm). Washington (North Carolina class) carries her as-built fit.
- **Sisters:** each sister shares her class's figures. Chōkai and Maya were not rebuilt like Takao and Atago; Hiei kept her 1940 fit; St. Lo and the other Casablancas match Gambier Bay. The S class list leaves out Savage, which carried 4.5-in guns.
- **Turret traverse rates** for the new classes are estimates, in line with ships of the same period.
- **Flugzeugträger B**, Graf Zeppelin's never-finished sister, sails with Graf Zeppelin's design figures.
