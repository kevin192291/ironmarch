# Map files

A map is one JSON file in the `maps` folder: `~/.local/share/ironmarch/maps/` (or
`$XDG_DATA_HOME/ironmarch/maps/`). New random maps are saved there unless "Keep a copy" is off. To
share a map, send the file; to play one you were sent, put it in that folder and pick **Saved** in
the New Game window. The file may have any name that ends in `.json`.

```json
{
  "format": "ironmarch-map",
  "version": 2,
  "name": "Kestmark",
  "width": 640,
  "height": 480,
  "cities": [
    {"name": "Dunhaven", "x": 31, "y": 40, "size": 2}
  ],
  "mines": [
    {"kind": "gold", "x": 36, "y": 44}
  ],
  "rows": [
    "wwwwwwww...",
    "wwppPPff..."
  ]
}
```

- `width` and `height`: 20 to 1500. (Random maps have sides of 48 to 252.)
- `rows`: one text per row from the top, one letter per tile: `w` water, `p` plains, `f` forest,
  `h` hills, `m` mountains, `d` sand, `s` swamp, `n` snow. A capital letter is the same ground with a
  road on it; `W` is a bridge.
- `cities`: the neutral cities, at least one, each on land that is not a mountain. `size` is 1
  (village), 2 (town) or 3 (city). `x` counts from the left and `y` from the top, both from 0.
- `mines`: what a Bulldozer can open and a Truck can work, each on land without a road or city. `kind`
  is `gold`, `coal` or `wood`. A file without this list gets mines in its hills and forests, always the
  same ones; an empty list means no mines. Files of version 1 still load.
- `legend` is there for people reading the file; the game ignores it, and anything else it does
  not know.

A map holds no bases, units or players: those are placed when a game starts. A base needs a road
to an existing road or city within 80 tiles, so join up all the parts of a map made by hand.

The game checks every file it opens and says what is wrong with one it cannot use. The code is in
`src/save/MapFile.cpp`.
