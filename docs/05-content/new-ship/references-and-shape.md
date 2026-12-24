---
title: References and shape
area: 05-content/new-ship
milestones: [M2, M5]
depends_on: [05-content/asset-pipeline/blender-recipes.md, 00-foundation/decisions.md]
status: draft
---

## Summary

The shape is copied by measuring, not by feeling. View every reference picture, read places off straight views with one scale, build from large planes to small fittings, and hold our picture beside theirs from the same camera place. Two faults come back every time: things that stand out too far, and small boxes scattered where real structures belong.

## Design

### Looking

Pictures are looked at in the browser and never stored in the project. Do not download models, textures or meshes of others ([decisions](../../00-foundation/decisions.md)).

1. Open the page in the built-in browser. Read text and comments: artists often give gun counts, sizes and purposes there, and correct themselves.
2. List every picture of the page, and find the work-in-progress pages by the search of the site. They show the ship half built, from odd sides, and explain what a structure is.
3. View all of them, two or four at a time, with the first helper under [Data](#data). Then view the best ones alone at full size and move about in them.
4. Skip pictures of other ships, but note the ones where another ship gives the scale.
5. Write down for each picture what only it shows. Cover: above, below, both sides, front, stern, the three-quarter views, each turret close up, hangar, engines, tower, trench, bow.

Say in the answer to the user how many pictures there were and how many you viewed.

### Measuring

With straight views, one scale serves all. For the Victory a point of the picture is 0.394 m, so `K = .394` and `F = lambda q: (q - 1297) * K` turn a picture place into metres along the ship, `H` does it for heights. Keep the picture numbers in `model.py` through these functions; then anyone can check a number against the picture.

- Take length from the text, scale from the picture, and check with width and height.
- Read plans as lists of corners `(along, half width)`. Put them in [`model.py`](../../../data/ships/vsd_victory_1/model.py) as `OUTLINE`, `INNER` and so on.
- Read heights in the side and the stern view: hull edge, each deck, tower, tips.
- **Read how far things stand out** in a view that grazes the surface. A bulge that looks great from above may rise only 6 m from a hull of 1,400 m.
- Note numbers with the size at which the picture was shown. Points taken from a shrunken picture once cost a whole round.

Without straight views, mark the same six to ten points in several slanted pictures and let `tools/ship/solve_views.py` find the cameras and the places. For the Mon Calamari cruiser it brings eight pictures together with errors of 2 to 4 pixels, and it prints ready lines for `views.json`.

### Building order

Write `model.py` as functions of one part of the ship each, `hull(p, skin)`, `terraces(p, skin)`, `tower(p, skin)`, called in `build()`. `p` collects what is seen, `skin` the solid bodies that are hit.

1. **Planes of the hull** as formulas: height at `(x, f)`, half width at `f`. Everything that stands on the hull asks them, so nothing floats or sinks.
2. **Large bodies**: decks with leaning fronts, tower, head, stern frame, belly, engine bells.
3. **Hollows**: trench, hangar, notches, an open stern. Build real depth with walls, floor and light inside; never paint a hollow on.
4. **Structures one can name** in the pictures, each at its own place: a crane, tanks, louvres, buttresses, doors.
5. **Fine cover**: plates of three sizes with thin gaps, then small gear where the pictures show gear, and calm surfaces where they show calm.

### Which tools to use

| Shape | File |
| --- | --- |
| Ships of the Star Destroyer family: machinery walls, terraces, plates, rooms | `imperial.py` |
| Grown, round hulls with oval sections | `smooth.py` |
| Gothic hulls, buttresses, spires | `gothic.py` |
| Plates, windows, nozzles, lofts for any ship | `kit.py` |
| Boxes, rods, turned shapes, wedges | `shape.py` |

Read the function list at the top of each before writing something new. `imperial.py` draws from one source of chance: call `seed()` first. After a change to a shared file, rebuild every ship that uses it and compare its `shape.json`; it must not change unless you meant it.

### Detail that convinces

- Repeat less. Two walls side by side need different machinery; use the `kinds` and `lights` of the wall functions.
- Trenches carry the densest gear, decks the least. Too many bars and shelves look as wrong as too few.
- Plates differ a little in tone (`spread` .03 to .05) and roughness. Metal .1 to .4 for hull, .5 to .7 for bare steel.
- Windows are small, about .4 m, in rows with gaps, warm for quarters and cold for bridges. Give the front of a tower few of them.
- Engines: a pale rim, a coloured inside, ribs or blades, a toothed throat, a bright core. Look into them from behind, and check that nothing crosses the opening.
- Hangars: racks, crane, lamps, marked floor, control room, gates. The player sees them when the doors open.

### Light

`lamps` in `zones.py` are real light sources: colour, reach, size, strength, and the zone that kills them. A great ship has 15 to 50: hangar, stern works, bridge front, trench, under the tower. With `hangar` a lamp only shines as far as the doors are open. Keep `reach_m` short, 30 to 70 m, or light leaks through the hull and frame time rises ([lamps](../../01-engine/rendering/lighting/many-lights.md#lamps-on-ships)).

### The solid shape

Everything visible needs a body in `skin`, since shots, collisions and turret arcs use only those. Bodies are convex; a hollow or bent plan must be cut into convex pieces, or it is filled in or loses corners. Small gear gets bodies by itself. The build prints the fit; read it every time.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Triangles, great ship | 2 million | 1.5 to 3.5 million | measured on our four |
| Fit, 95% of the model within | 0.35% of the length | up to 0.6%, where the test fails | measured, Victory 3.0 m |
| Lamps, great ship | 40 | 15 to 51 | measured on our four |
| Plate gap | 0.1 to 0.3 m | | tuned |
| Solid bodies, great ship | 1,100 | 700 to 2,500 | measured, Victory 1,110 |

## Data

Browser helpers, for the JavaScript tool on the page of the pictures. The first lists the pictures as `L`. `await show(L.slice(0, 4))` shows four, `await part(L[0], 1200, 700)` one at full size. Take a screenshot after each returns.

```js
window.L = [...new Set([...document.querySelectorAll('article a[href]')].map(a => a.href).filter(h => /\.(jpe?g|png)$/i.test(h)))]; L

window.show = async (urls, cols = 2) => {
  document.documentElement.style.overflow = 'hidden';
  document.body.innerHTML = '<div id=S style="position:fixed;inset:0;background:#000;z-index:99999"></div>';
  const rows = Math.ceil(urls.length / cols), w = innerWidth / cols, h = innerHeight / rows;
  await Promise.all(urls.map(async (u, k) => {
    const i = new Image(); i.src = u;
    i.style.cssText = `position:absolute;left:${k % cols * w}px;top:${Math.floor(k / cols) * h}px;width:${w}px;height:${h}px;object-fit:contain`;
    S.append(i); await i.decode().catch(() => 0);
  }));
  await new Promise(r => setTimeout(r, 900));   // large pictures are painted late
};
// one picture at full size, with the place (x, y) of it in the top left corner:
window.part = (u, x, y) => { S.innerHTML = ''; const i = new Image(); i.src = u; i.style.cssText = `position:absolute;left:${-x}px;top:${-y}px;max-width:none`; S.append(i); return i.decode(); };
```

Set the browser window to 1280 × 720 first. Zooming in the browser tool shows no more detail than the window has; `part` does.

`views.json`, one entry for each reference picture: eye, target, angle of view (upright, at least 5°).

```json
{ "pic40": [[26, 150, 1150], [0, 60, 0], 40], "tubes": [[390, -6, -150], [290, -2, -200], 50] }
```

## Commands

None.

## Queries and events

None.

## Performance

Build time grows with turrets first: the arcs of 50 turrets take a third of the build of the Victory. Shading of hollows (`openness`) over a whole hull is the next; use a coarse `grain`, 4 m or more, on great ships.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Fit | Unit test over every ship | 95 of 100 looks at the model hit the solid shape within 0.6% of its length |
| Same recipe, same ship | Build twice | `shape.json` does not change in git |
| Beside the reference | Each view of `views.json` | No structure is missing, moved or too large to a person who compares them |

## Build steps

1. [x] M2: Method used on four great ships; helpers and `solve_views.py` in the project.
2. M5: Real textures for writing and markings, once the texture work is done.

## Sources

- [Fractalsponge, Victory](https://fractalsponge.net/victory-class-star-destroyer-4k/), [Venator](https://fractalsponge.net/venator-class-star-destroyer/), [Mon Calamari](https://fractalsponge.net/mon-calamari/): looked at, not stored.
