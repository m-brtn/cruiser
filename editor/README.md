# Map editor of Great Bay

A program of its own for the shape of the bay and what grows on it. It draws the island with the modules, shaders and models of the
game, so what you see is what the game shows. The game only starts the editor and reads the finished map.

Start it on macOS with **Map Editor** in the main menu of the game. The game closes to make room for it. The menu starts the program that was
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

The folder `maps` is not in git. Each save keeps the three versions before it in `maps/backup`. Every two minutes and on quitting
the editor puts unsaved work into `maps/autosave` and offers it when you open that map again.

## Moving around

| Input | Action |
| --- | --- |
| W A S D, Q E | Fly, down and up. The higher, the faster. Shift flies four times as fast |
| Right button | Look around |
| Wheel | Towards the place under the pointer |
| Space or middle button | Take hold of the ground and pull it |
| Click on the overview map | Go there |
| [ and ] | Smaller and larger brush. With Shift the strength |
| T, M, Tab | Water, overview map, panels on and off |
| Cmd+Z, Shift+Cmd+Z, Cmd+S | Undo, redo, save |

## Tools

| Tool | What it does |
| --- | --- |
| Raise / lower | Lifts the ground while the button is down. With Option it sinks |
| Smooth | Takes edges and lumps off the ground and the sea bed |
| Mountain | Pulls up a mountain with ridges and valleys. A stroke makes a range |
| Plain | Levels the ground to the height where you press, or to a fixed one |
| Road or runway bed | An even strip from one end to the other, with banks. It stays 2.8 m above the sea and clears its plants |
| Rain wear | Gullies and fans of soil, so that a new slope looks old |
| Water depth | Digs or fills to a depth. It leaves the shoreline alone unless you allow it |
| Grass, sand, rock | Paints the cover, also seagrass. Grass ends above the waves |
| Flowers | Daisies, dune meadow, or a place that stays bare |
| Forest | Thirteen mixes of trees, palms, bushes and stones. They keep their distance from each other |
| Clear plants | Trees, bushes and stones, each on or off |
| Place one, Select and move | Single plants: drag, turn, resize, duplicate, delete |

Sand, rock, seagrass and plants follow the ground that a brush moves: land that comes out of the sea gets a beach and grass,
and trees that would stand in the sea go. **Edit** turns that off. All plants are the published Saltwind models.

## Files

| File | Contents |
| --- | --- |
| [IslandMap](src/IslandMap.h) | The map and every brush, undo and the file. It needs no window |
| [Stage](src/Stage.h) | The bay as the game draws it |
| [Editor](src/Editor.cpp) | Camera, tools, windows and files |

`IslandMap::keeps` holds the places that the brushes leave alone. The game puts buildings there at fixed coordinates.

The game shapes the ground of the [port](../README.md#port-of-great-bay) when it loads the map. The editor draws that ground too
(`shownSurvey`), so you see the port's land where the game has it. The map and the files for the game keep what you have drawn (`survey`).

## Checks

`ctest --preset release -R '^island_map$'` runs the brushes, undo and files on the game's map without a window.
The scenarios in [scenarios](scenarios) drive the whole program. They expect a map of the draft with the strait:

```sh
./build/release/cruiser_editor --script editor/scenarios/ground.txt --offscreen --frame-size 1600x960 --no-audio \
    --user-dir /tmp/editor --maps /tmp/editor/maps --map draft
```

`send.txt` replaces the map of the game. Copy `assets_src/strand/great-bay.*` first. `speed.txt` needs `--onscreen` in place of `--offscreen`
and the graphics card to itself. Look at the pictures too. After a change to `GreatBay`, `BayWoods`, `BayStands` or `BayGrass` run both the editor's
scenarios and `isles_yard`, `isles_bodies` and `isles_water_map` of the game.
