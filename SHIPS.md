# Ship data table

Naval Combat Operations has 4 nations with 5 ships each, one per type. Teams are **Allies** (United States, United Kingdom) against **Axis** (Germany, Japan).

The game reads every ship from `src/ships.c`, so adding or changing a ship needs no other code. The real figures below are as built, or as refitted during the war, from NavWeaps and Wikipedia. Turn radii and turret training rates are approximate.

**Playable now:** the 12 gun ships (battleships, cruisers, destroyers).

**In the table but locked:** carriers (they need aircraft) and submarines (they need diving and torpedoes). They show as "later" in the Playable column.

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
| United Kingdom | Destroyer | HMS Tartar | F43 | 115.1 m | 2,520 t | 36 kn | 8 x 4.7-in/45 QF Mark XII | 15.5 km | 5 s | 23 kg | 10 mm* | yes |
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
| Japan | Submarine | I-58 | - | 108.7 m | 3,688 t | 17.7 kn | 1 x 14 cm/40 deck gun | 15.0 km | 8 s | 38 kg | - | later |

\* Destroyers had no belt, only splinter plating; 10 mm stands in for it.

Carriers and submarines:

- **USS Essex**: About 90 aircraft: fighters, dive bombers, torpedo bombers
- **USS Gato**: 10 x 21-in torpedo tubes, 24 torpedoes; 21 knots surfaced, 9 submerged
- **HMS Ark Royal**: About 50-60 aircraft: Swordfish torpedo bombers, Skua and Fulmar fighters
- **HMS Upholder**: 4 x 21-in torpedo tubes, 8 torpedoes; 11.25 knots surfaced, 10 submerged
- **Graf Zeppelin**: As if completed: 42 aircraft planned, Bf 109T fighters and Ju 87C dive bombers
- **U-47**: Type VIIB: 5 x 53.3 cm torpedo tubes, 14 torpedoes; 17.9 knots surfaced, 8 submerged
- **Akagi**: 66 operational aircraft plus 25 spare: Zero fighters, Val dive bombers, Kate torpedo bombers
- **I-58**: Type B3: 6 x 53.3 cm torpedo tubes, 19 torpedoes; 17.7 knots surfaced, 6.5 submerged

## Game values

`ships_init()` derives these from the figures above. Time runs 4x: ships, shells, reloads and turret training are all 4 times faster than real life, while the HUD shows real knots and kilometres.

- **Hull points:** full-load tonnes / 340.
- **Damage per shell:** shell kg / 100.
- **Range:** real maximum range. Muzzle velocity is set from it, with game gravity 40 units/s².
- **Reload:** real seconds / 4.
- **Penetration:** caliber × 1.25 mm at point blank, falling to 60% at the gun's maximum range. A shell that can't pierce the target's belt does a quarter of its damage.
- **Secondary batteries:** battleships and cruisers have them, reaching about 2.2 km. Battleship secondaries do 0.35 per shell and cruiser secondaries 0.25. Destroyers have none, because their main guns are their only battery.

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

### What armour means in battle

- **Battleships against each other:** they penetrate at middle and short range, but often not at long range. For example, Bismarck's 38 cm shells get through King George V's 374 mm belt only inside about 19 km.
- **Yamato:** her 410 mm belt stops King George V's shells beyond about 7 km.
- **Cruiser and destroyer guns:** they can't pierce a battleship's belt and do a quarter of their damage. Against each other they do full damage.

## Fleets

- **Picking:** players 1 and 3 pick Allied ships, and players 2 and 4 pick Axis ships, with the D-pad up and down in the setup screens. In NetCart games, each console picks for its own seat.
- **AI ships:** they fill the rest of each fleet.
  - An AI ship facing a human gets that ship's counterpart: the same type from the opposing navy, US against Japan and UK against Germany.
  - Other AI slots go battleship, cruiser, destroyer, cruiser, destroyer.
