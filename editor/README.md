# Map editor of Great Bay

A program of its own for the shape of the bay and what grows on it. It draws the island with the modules, shaders and models of the
game, so what you see is what the game shows. The game only starts the editor and reads the finished map.

Start it on macOS or Windows with **Map Editor** in the main menu of the game. The game closes to make room for it. The menu starts the program that was
built last. A double click on [Map Editor.command](Map%20Editor.command) builds the editor first when the sources are newer.

```sh
cmake --build --preset release --target cruiser_editor
./build/release/cruiser_editor
```

## From the generator to the game

1. The generator in Saltwind writes `great-bay.survey` and `great-bay.plants`. **Map → New from the generator** makes a map of them
   under a name of its own. It never writes over an existing map, so a new run of the generator cannot touch what was drawn by hand.
2. Edit and save. A map is one file, `maps/<name>.baymap`, of about 40 MB.
3. **Map → Send to the game** writes the two files into `assets_src/strand` and beside the built game. The next start uses them.
   What the game had before goes to `maps/backup`.

The folder `maps` is not in git. Each save of a changed map keeps the three versions before it in `maps/backup`, and only after the new
file is written whole. Every two minutes and on quitting the editor puts unsaved work into `maps/autosave` and offers it when you open
that map again. If you leave it there, it moves to `maps/backup` as `<name> not saved <time>.baymap`. While the editor cannot write this copy, a red line
stands above the status bar. On quitting it then asks before it closes.

A damaged map opens as the newest of its autosave and its older versions, and without any of them the editor starts with another map. A window says
which one you see. The damaged file stays until you save, then it goes to `maps/backup` too.

## Moving around

| Input | Action |
| --- | --- |
| W A S D, Q E | Fly, down and up. The higher, the faster. Shift flies four times as fast |
| Right button | Look around |
| Wheel | Towards the place under the pointer |
| Space or middle button | Take hold of the ground and pull it |
| Click on the overview map | Go there |
| [ and ] | Smaller and larger brush. With Shift the strength |
| T, M, Tab | Water, overview map, panels on and off. In a low window the overview moves beside the panel |
| Cmd+Z, Shift+Cmd+Z, Cmd+S | Undo, redo, save |

## Tools

| Tool | What it does |
| --- | --- |
| Raise / lower | Lifts the ground until it rests, some 0.4 of the radius higher. Out of the sea comes an islet, some 0.3 of the radius high. With Option it sinks, land down to a bay of 4 m. **Allow cliffs** lets it grow on without slides |
| Smooth | Takes edges and lumps off the ground and the sea bed |
| Mountain | Pulls up a mountain with ridges and valleys. A stroke makes a range. It rests at about 0.3 of the radius, so a wider brush makes a higher one |
| Plain | Levels the ground to the height where you press, or to a fixed one. **Banks** is the slope that leads up or down to the old ground, past the ring where the hill is high |
| Road or runway bed | An even strip from one end to the other, with banks. It stays 2.8 m above the sea and clears its plants. The label at the pointer tells the deepest cut and the highest fill |
| Rain wear | Gullies where water collects and fans of soil at their feet. The ridges between them stay |
| Water depth | Digs or fills to a depth. **Uneven bed** gives it bars and hollows. It leaves the shoreline alone unless you allow it. Then the ring is the width of the water, and the land beside it falls to a new shore, with beaches here and rocky capes there |
| Grass, sand, rock | Paints the cover, also seagrass. Grass ends above the waves |
| Flowers | Daisies, dune meadow, or a place that stays bare |
| Forest | Thirteen mixes of trees, palms, bushes and stones. They keep their distance from each other, also when you hold the button |
| Clear plants | Trees, bushes and stones, each on or off |
| Place one | A single plant or stone from a list with pictures. The ring is red where it cannot stand: a tree in deep water, a sea stack on land |
| Select and move | The plant under the pointer has a ring and a name. Drag it by any part, turn, resize, duplicate, delete |

Sand, rock, seagrass and plants follow the ground that a brush moves. New land gets beaches, green hollows, dry spurs with rock and
the wild plants that grow in such places, trees that would stand in the sea go. **Edit** turns off the plants or all of it. All plants are the
published Saltwind models.

The moist, dry and cloud forest are closed woods: bushes and young trees stand between the trunks and close the rim. Towards the sea
the trees get lower behind a hedge of sea grape, and the beach stays free. Boulders, outcrops and agaves come in loose groups. Only the ground around a new tree
turns into forest floor. When a stroke plants nothing, a note says why.

An orange line runs around each place that the brushes leave alone: the yard, the port, the gull islet, the lighthouse and the two stations. The label at the pointer says
whether the brush lies inside it or touches it. **Edit** lifts the protection. The yard, the port and the lighthouse stand in the view as in the game.

The brushes have to make land that passes for the land beside it. How steep a slope may be changes from place to place
(`holdAt` in [Ground.cpp](src/Ground.cpp)) and stays within what the first hills of the map have. Only what a stroke adds slides down: old cliffs stay.

## Files

| File | Contents |
| --- | --- |
| [IslandMap](src/IslandMap.h) | The map, the brush for cover, undo and the file. It needs no window |
| [Plants](src/Plants.cpp) | The mixes of the forest brush, clearing, and single plants |
| [Ground](src/Ground.cpp) | The brushes that move the ground |
| [Wild](src/Wild.cpp) | What the ground wears after a stroke: cover, wild plants, and the plants that drown |
| [Relief](src/Relief.h) | A piece of ground under a brush: which way water runs, how much of it, and noise |
| [Stage](src/Stage.h) | The bay as the game draws it |
| [Folder](src/Folder.h) | The folder of maps: names, versions, the autosave and damaged files |
| [Pictures](src/Pictures.h) | The small pictures in the list of plants, cut out of the game's own `great-bay-plants.ktx2` |
| [Editor](src/Editor.cpp) | Camera, tools and windows |

`IslandMap::keeps` holds the places that the brushes leave alone. The game puts buildings there at fixed coordinates.

The game shapes the ground of the [port](../README.md#port-of-great-bay) when it loads the map. The editor draws that ground too
(`shownSurvey`), so you see the port's land where the game has it. The map and the files for the game keep what you have drawn (`survey`).

## Checks

`ctest --preset release -R '^island_map$'` runs the brushes, undo and files on the game's map without a window. It also measures the shapes:
slopes, the height at rest, rock and green, plants in the water and what changes past the ring. For the plants it counts what grows in a hectare of wood and how
many stones a brush sets, and it looks for trees on the beach. The folder of maps goes through a failed write and damaged files.

The scenarios in [scenarios](scenarios) drive the whole program on the map of the game. In an empty folder of maps the editor makes a copy of it first:

```sh
./build/release/cruiser_editor --script editor/scenarios/ground.txt --offscreen --window 1600x960 --frame-size 1600x960 --no-audio \
    --user-dir /tmp/editor --maps /tmp/editor/maps
```

| Scenario | What to look at |
| --- | --- |
| `first`, `looks` | The bay, the sea bed without water, the evening |
| `ground`, `shapes`, `strip` | What the brushes make of the ground, from the air and from a boat. Look at the new land beside the old hills |
| `settles` | The view comes to rest after two strokes far apart |
| `woods` | Woods, stones and a beach beside the wild plants. Compare the rim, the inside and the density |
| `plants`, `single` | Clearing, flowers and sand. A tree that is dragged by its crown stays under the pointer and keeps its shape |
| `places` | The yard from the quay, the port from the air, the lighthouse by day and night, and the brushes at protected places |
| `files`, `names` | Saving, the autosave, the question about it after a click in the list, names that are taken |
| `windows`, `small` | The windows with a real pointer. Run `small` with `--window 1280x800 --frame-size 1280x800` |
| `lee` | An island raised in a fresh wind, and the height of the [waves behind it](../README.md#sheltered-water) |

`send.txt` replaces the map of the game. Copy `assets_src/strand/great-bay.*` first. `speed.txt` needs `--onscreen` in place of `--offscreen`
and the graphics card to itself. Look at the pictures too. After a change to `GreatBay`, `BayWoods`, `BayStands` or `BayGrass` run both the editor's
scenarios and `isles_yard`, `isles_bodies` and `isles_water_map` of the game.
