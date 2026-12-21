# Ship data table

Naval Combat Operations has 4 nations with 5 ships each, one per type. Teams are **Allies** (United States, United Kingdom) against **Axis** (Germany, Japan).

The game reads every ship from `src/ships.c`, so adding or changing a ship needs no other code. The real figures below are as built, or as refitted during the war, from NavWeaps and Wikipedia. Turn radii and turret training rates are approximate.

**Playable now:** the 12 gun ships (battleships, cruisers, destroyers).

**In the table but locked:** carriers (they need aircraft) and submarines (they need diving). They show as "later" in the Playable column.

## Real figures

| Nation | Type | Ship | Hull | Length | Full load | Speed | Main battery | Range | Reload | Shell | Belt | Playable |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| United States | Battleship | USS Iowa | BB-61 | 270.4 m | 57,540 t | 33 kn | 9 x 16-in/50 Mark 7 | 38.7 km | 30 s | 1225 kg | 307 mm | yes |
| United States | Cruiser | USS Baltimore | CA-68 | 205.3 m | 17,030 t | 33 kn | 9 x 8-in/55 Mark 12 | 27.5 km | 17 s | 152 kg | 152 mm | yes |
| United States | Destroyer | USS Fletcher | DD-445 | 114.8 m | 2,924 t | 36.5 kn | 5 x 5-in/38 Mark 12 | 15.9 km | 4 s | 25 kg | 10 mm* | yes |
| United States | Carrier | USS Essex | CV-9 | 267.0 m | 36,380 t | 33 kn | 12 x 5-in/38 | 15.9 km | 4 s | 25 kg | 102 mm | later |
| United States | Submarine | USS Gato | SS-212 | 95.0 m | 2,463 t | 21 kn | 1 x 3-in/50 deck gun | 13.0 km | 4 s | 6 kg | - | later |
| United Kingdom | Battleship | HMS King George V | 41 | 227.1 m | 42,245 t | 28 kn | 10 x 14-in/45 Mark VII | 35.3 km | 30 s | 721 kg | 374 mm | yes |
| United Kingdom | Cruiser | HMS Belfast | C35 | 187.0 m | 11,550 t | 32 kn | 12 x 6-in/50 Mark XXIII | 23.3 km | 8 s | 51 kg | 114 mm | yes |
| United Kingdom | Destroyer | HMS Tartar | F43 | 115.1 m | 2,520 t | 36 kn | 6 x 4.7-in/45 QF Mark XII (A, B, Y) | 15.5 km | 5 s | 23 kg | 10 mm* | yes |
| United Kingdom | Carrier | HMS Ark Royal | 91 | 243.8 m | 27,720 t | 31 kn | 16 x 4.5-in | 19.0 km | 5 s | 25 kg | 114 mm | later |
| United Kingdom | Submarine | HMS Upholder | P37 | 58.2 m | 740 t | 11.25 kn | 1 x 12-pdr deck gun | 10.0 km | 4 s | 5.7 kg | - | later |
| Germany | Battleship | Bismarck | - | 251.0 m | 50,300 t | 30 kn | 8 x 38 cm SK C/34 | 36.5 km | 26 s | 800 kg | 320 mm | yes |
| Germany | Cruiser | Prinz Eugen | - | 212.5 m | 18,750 t | 32 kn | 8 x 20.3 cm SK C/34 | 33.5 km | 13 s | 122 kg | 80 mm | yes |
| Germany | Destroyer | Z1 Leberecht Maass | - | 119.0 m | 3,156 t | 38 kn | 5 x 12.7 cm SK C/34 | 17.4 km | 6 s | 28 kg | 10 mm* | yes |
| Germany | Carrier | Graf Zeppelin | - | 262.5 m | 33,550 t | 33.8 kn | 16 x 15 cm SK C/28 | 23.0 km | 7.5 s | 45.3 kg | 100 mm | later |
| Germany | Submarine | U-47 | - | 66.5 m | 1,040 t | 17.9 kn | 1 x 8.8 cm SK C/35 deck gun | 11.5 km | 4 s | 9 kg | - | later |
| Japan | Battleship | Yamato | - | 263.0 m | 72,800 t | 27 kn | 9 x 46 cm/45 Type 94 | 42.0 km | 40 s | 1460 kg | 410 mm | yes |
| Japan | Cruiser | Mogami | - | 200.6 m | 15,057 t | 35 kn | 10 x 20 cm/50 3rd Year Type No. 2 | 29.0 km | 15 s | 126 kg | 100 mm | yes |
| Japan | Destroyer | Yukikaze | - | 118.5 m | 2,490 t | 35 kn | 6 x 12.7 cm/50 Type 3 | 18.4 km | 7 s | 23 kg | 10 mm* | yes |
| Japan | Carrier | Akagi | - | 260.7 m | 41,300 t | 31.2 kn | 6 x 20 cm/50, 12 x 12 cm/45 | 29.0 km | 15 s | 110 kg | 152 mm | later |
| Japan | Submarine | I-58 | - | 108.7 m | 3,688 t | 17.7 kn | none in July 1945 (deck gun landed for kaiten) | - | - | - | - | later |

\* Destroyers had no belt, only splinter plating; 10 mm stands in for it.

Carriers and submarines:

- **USS Essex**: About 90 aircraft: fighters, dive bombers, torpedo bombers
- **USS Gato**: 10 x 21-in torpedo tubes, 24 torpedoes; 21 knots surfaced, 9 submerged
- **HMS Ark Royal**: About 50-60 aircraft: Swordfish torpedo bombers, Skua and Fulmar fighters
- **HMS Upholder**: 6 x 21-in torpedo tubes (4 internal, 2 external), 10 torpedoes; 11.25 knots surfaced, 10 submerged
- **Graf Zeppelin**: As if completed: 42 aircraft planned, Bf 109T fighters and Ju 87C dive bombers
- **U-47**: Type VIIB: 5 x 53.3 cm torpedo tubes, 14 torpedoes; 17.9 knots surfaced, 8 submerged
- **Akagi**: 66 operational aircraft plus 25 spare: Zero fighters, Val dive bombers, Kate torpedo bombers
- **I-58**: Type B3: 6 x 53.3 cm torpedo tubes, 19 torpedoes, 4-6 kaiten; 17.7 knots surfaced, 6.5 submerged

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

AA guns are in the table for when aircraft arrive; they don't fire yet.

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

### What armour means in battle

- **Battleships against each other:** they penetrate at middle and short range, but often not at long range. For example, Bismarck's 38 cm shells get through King George V's 374 mm belt only inside about 19 km.
- **Yamato:** her 410 mm belt stops King George V's shells beyond about 7 km.
- **Cruiser and destroyer guns:** they can't pierce a battleship's belt and do a quarter of their damage. Against each other they do full damage.

## Fleets

- **Picking:** players 1 and 3 pick Allied ships, and players 2 and 4 pick Axis ships, with the D-pad up and down in the setup screens. In NetCart games, each console picks for its own seat.
- **AI ships:** they fill the rest of each fleet.
  - An AI ship facing a human gets that ship's counterpart: the same type from the opposing navy, US against Japan and UK against Germany.
  - Other AI slots go battleship, cruiser, destroyer, cruiser, destroyer.
