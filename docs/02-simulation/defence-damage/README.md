# Defence and damage

A hit passes through shields, then armour, then the parts inside, and may break the hull apart. All of it is deterministic.

| Document | Covers |
| --- | --- |
| [Shields](shields/README.md) | Deflector facings and void layers |
| [Zones, components and parts](ship-structure.md) | How a ship is divided in 3D, and what each level is for |
| [Armour and penetration](armour-and-penetration.md) | Plates, angle, what gets through |
| [Hull materials, reinforced sides and marks](materials-and-marks.md) | Every multiplier in order, and what hits leave on a hull |
| [Component damage](component-damage.md) | Part states, internal ray, chain effects |
| [Hull break-up](hull-breakup.md) | Joints, splits in any direction, debris |

## Master strength table

All other documents and ship files take these values from here. Damage units as in [baselines](../../00-foundation/baselines.md#weapons).

| Ship | Shields | Recharge | Hull structure | Main armour | Key components (hit points) |
| --- | --- | --- | --- | --- | --- |
| TIE fighter | none | — | 140 | 3 mm | engine 30, cannon 15, reactor 40, cockpit 30 |
| T-65B X-wing | deflector 2 facings × 80 | 1/s, 10 s delay | 160 | 5 mm | engine 30, cannon 15, astromech 20, reactor 40 |
| CR90 | deflector 6 × 8,000 | 60/s per facing, 3 s delay | 53,000 | 20 mm | reactor 8,000, engine 1,500, bridge 2,000, turret 800 |
| Imperial I Star Destroyer | deflector 6 × 300,000 | 2,000/s total; shift 1,000/s | 940,000 | 500 mm | reactor 60,000, dome 15,000, main engine 20,000, bridge 8,000, heavy turret 6,000, battery 1,500 |
| Lunar cruiser | 4 void layers × 50,000, from 2 generators | dissipate 300/s; re-raise 30 s | 700,000 | 700 mm sides, 1,500 mm prow | reactor 70,000, void generator 20,000, bridge 10,000 |
| Millennium Falcon | deflector 2 facings × 600 | 6/s per facing, 5 s delay | 1,200 | 12 mm | engine 200, quad turret 100, cockpit 60, reactor 250 |
| Fury interceptor | none | — | 2,500 | 25 mm | engine 250, lascannon 60, cockpit 150, reactor 400 |
| Sword frigate | 2 void layers × 30,000, from 1 generator | dissipate 200/s; re-raise 30 s | 200,000 | 400 mm | reactor 25,000, void generator 10,000, bridge 5,000, turret 3,000 |

The Falcon, Fury and Sword rows are estimates. No model has tested them; each needs a duel scenario when the ship is added.

The hull structure number is the damage that loses the ship. Its [zones](ship-structure.md#zone-structure) together hold more, because a ship is lost long before every zone is wrecked. It can also be lost earlier, by a break that leaves no bridge or by a reactor explosion.

## How the values were derived

Method: damage per second = barrels × damage ÷ interval, then multiplied by the share bearing, hit chance, range falloff, and share that gets through armour. Strength = that rate × the target time. Then a throwaway Python model (1 s steps, random variation, shields, recharge and attrition) checked it.

### X-wing against TIE

X-wing: 4 barrels × 10 ÷ 0.25 = 160 per second. TIE: 80. Assume guns bear 10% of the time (a 1.2 s window every 12 s) and 15% of bolts hit: 2.4 and 1.2 per second. The TIE's 140 lasts 140 ÷ 2.4 = 58 s.

### 12 X-wings against CR90

Lasers: 12 × 160 × 0.25 duty × 0.7 hit = 336 per second, × 0.6 through 20 mm armour once shields fall. Torpedoes: 72 × 800 = 57,600, half hit = 28,800. Attackers lose ships to return fire. Over about 280 s: about 75,000 of laser fire before armour plus 29,000 of torpedoes, against two facings of 8,000 (plus recharge) and 53,000 hull.

### Star Destroyer against CR90, at 8 km

Heavy: 20 barrels × 375 = 7,500, 12 bear, hit chance 0.18 → 810 per second. Light: 60 XX-9 mounts × 100, plus 11 medium barrels × 100 = 7,100, 35 bear, 0.14 → 490. Hit chance: capital gun error at 8 km is about 40 to 48 m, plus evasion 43 to 60 m, against a 150 m ship. Heavy bolts go through the corvette and leave only 30 m ÷ 60 m depth ≈ 0.6 of their damage. Ion drains the facing. Total to remove one facing 8,000 plus hull 53,000 at about 1,000 per second ≈ 60 s.

### Star Destroyer against Star Destroyer, at 10 km

Heavy: 20 × 0.6 × 375 × 0.9 hit = 4,050. Light: 71 × 0.5 × 100 × 0.9 × 0.75 falloff = 2,400. Ion: 60 × 0.5 × 200 × 0.9 = 5,400, half against shields = 2,700. Shield phase: the struck facing gets 9,150 and regains 2,000 recharge plus 1,000 shift: 300,000 ÷ 6,150 = 49 s. Hull phase: heavy 4,050 × 0.7 + light 2,400 × 0.1 = 3,075 per second. 550,000 ÷ 3,075 = 179 s with all guns alive. Two things stretch this. Guns die as structure falls (output 0.4 + 0.6 × structure share, mean 0.7). Recharge plus shift keep the emptied facing absorbing up to 3,000 per second, so only about half of the fire reaches armour. The model gives about 660 s.

### Lunar against Star Destroyer

Lunar loadout from its [ship page](../../05-content/ships/warhammer-40k/lunar-cruiser.md) (counts not published, all estimates): 12 macrocannons per broadside (4,000 every 12 s = 333 per second each), 2 lances per side, 6 prow torpedo tubes, half of torpedoes intercepted. Against the ISD: macro 12 × 333 × 0.85 = 3,400, lance 2 × 480 × 0.9 = 860, torpedo 6 × 40,000 × 0.5 ÷ 90 = 1,330. Against the Lunar, ISD heavy bolts get 0.35 through 700 mm and light bolts none; voids absorb first.

A first version (14 slower macrocannons, hull 900,000) let the Star Destroyer win 98% of fights. A sweep of firing interval, hull and layers found this set, which is close to even.

## Results

| Fight | Target | Model median (10th to 90th percentile) | Winner in model |
| --- | --- | --- | --- |
| X-wing v TIE | 30 to 90 s | 61 s (30 to 106) | X-wing 99.9% |
| 12 X-wings v CR90 | 3 to 5 min | 4.6 min (3.9 to 5.4) | X-wings 99% |
| ISD v CR90 | 1 to 2 min | 62 s (60 to 63) | ISD |
| ISD v ISD | 8 to 12 min | 11.1 min (10.3 to 11.7) | either |
| Lunar v ISD | 8 to 15 min | 11.1 min (6.2 to 16.4) | Lunar 48%, ISD 52% |

## What the model leaves out, and how much it matters

The medians fit. The spread and the assumptions are weak in places:

- **Hit rates drive everything.** Scaling ISD hit chance by 0.6 or 1.6 moves ISD v CR90 from 105 s to 38 s. X-wing attack duty of 0.15 instead of 0.25 makes the CR90 win most fights; 0.35 kills it in under 3 minutes.
- **The X-wing v TIE target is met in the middle only.** The 90th percentile is 106 s, and the TIE almost never wins with equal pilots. The model gives the TIE no agility advantage, which real flight will.
- **Zones are not in the model.** It treats the hull as one pool. Concentrated fire wastes some damage on wrecked zones, so real fights may run a little longer.
- Not modelled: critical hits, reactor explosions, bleed-through, recharge delays, fighter shield recharge, manoeuvre, real geometry. Most of these shorten fights.
- The Star Destroyer fight relies on the reserve of the other facings lasting through the shift. A ship that rolls to show a fresh side will last longer.
- The Lunar fight is close to even but spreads widely, because one torpedo salvo more or less decides it. The longest tenth of fights runs past the target.

Re-run these as headless scenarios at M3, M4, M5 and M9 and retune here. Tests are in the topic documents.
