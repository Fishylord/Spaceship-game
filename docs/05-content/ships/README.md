# Ships

One folder of data per ship (`data/ships/<id>/`: `ship.json`, `hull.py`, `reference.json`) and one page here.

| Ship | Length | Turning gun mounts | Fixed guns and launchers | Page | First needed |
| --- | --- | --- | --- | --- | --- |
| T-65B X-wing | 12.5 m | 0 | 4 guns, 2 launchers | [x-wing](star-wars/x-wing.md) | M1 |
| TIE/ln | 7.2 m | 0 | 2 guns | [tie-fighter](star-wars/tie-fighter.md) | M3 |
| CR90 corvette | 150 m | 6 | 0 | [cr90-corvette](star-wars/cr90-corvette.md) | M4 |
| Imperial I Star Destroyer | 1,600 m | 135 (+10 tractors) | 0 | [star-destroyer](star-wars/star-destroyer.md) | M2 hull, M5 |
| Mon Calamari star cruiser | 1,400 m | 147 | 0 | [mon-calamari-cruiser](star-wars/mon-calamari-cruiser.md) | M2 hull, M5 |
| Victory I Star Destroyer | 900 m | 50 | 80 tubes | [victory-star-destroyer](star-wars/victory-star-destroyer.md) | M2 hull, M3 |
| Venator Star Destroyer | 1,137 m | 68 | 4 tubes | [venator](star-wars/venator.md) | M2 hull, M3 |
| Millennium Falcon | 34.75 m | 2 (+1 blaster) | 2 launchers | [millennium-falcon](star-wars/millennium-falcon.md) | M5 |
| Fury interceptor | 65 m | 0 | 4 guns, 2 bays | [fury-interceptor](warhammer-40k/fury-interceptor.md) | M9 |
| Sword frigate | 1,600 m | 36 | 0 | [sword-frigate](warhammer-40k/sword-frigate.md) | M9 |
| Lunar cruiser | 5,000 m | 100 | 6 tubes | [lunar-cruiser](warhammer-40k/lunar-cruiser.md) | M9 |

## Build order

1. **X-wing** proves engines, mass and control.
2. **Grey Star Destroyer hull** proves the renderer (M2), before its systems exist.
3. **TIE** gives the X-wing an opponent.
4. **CR90** proves turrets and loading a new ship without code.
5. **Full Star Destroyer**, then the **Falcon** for multi-station play.
6. **Fury, Sword, Lunar** prove the second setting.

## How to add a ship, from nothing to flying

1. **Research.** Write the page: facts with sources and confidence, layout in `right_m/up_m/fwd_m`, shape recipe, combat character. Mark guesses `estimate`.
2. **Pick rules.** Choose existing classes and weapon ids. A new weapon or shield kind is a rules entry, or a rule module in code if it behaves differently.
3. **Ship file.** Write `ship.json` as in the [format](../ship-file-format.md), starting from the nearest ship with `extends` if useful. Run `asset.expand_ship` until it validates.
4. **Handling.** Add a handling profile ([profiles](../../02-simulation/flight/handling-profiles.md)).
5. **Fly the box.** Spawn with `ship.spawn`; a box hull is generated from its zones. Check mass, turn times and engine-out behaviour headless.
6. **Hull recipe.** Write `hull.py`, run `asset.build_ship`, look at the previews, run `asset.check_proportions`, repeat.
7. **Turrets.** Bake occlusion and view the firing-arc debug overlay.
8. **Look and sound.** Assign materials, decals, engine and weapon sounds.
9. **Balance.** Run the matching time-to-kill scenarios and tune rules, not the published facts.

A ship is done when the file validates with no warnings, every part can be destroyed, previews match the reference ratios, and its scene holds the [frame rate](../../00-foundation/vision.md#quality-bar).
