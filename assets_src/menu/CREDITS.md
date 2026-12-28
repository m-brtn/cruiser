# Cruiser: Saltbay studio

The cyclorama comes from the [Saltwind Squall 33 film stage](https://github.com/m-brtn/saltmarsh/blob/fbf5d53/docs/squall-33/film/stage.py).
Run `tools/assets/import_menu_stage.py` in Blender 5.3 to export just that object.
The camera tracks and lighting follow [the short film](https://github.com/m-brtn/saltmarsh/blob/fbf5d53/docs/squall-33/film/reel.py).
The boats use the [game's models](../vessels/CREDITS.md).

Optional local audio comes from Saltwind. Menu Buttons is © Epidemic Sound.
Still Current is the extended Suno edit for Cruiser: Saltbay. See the collections'
`sound.json` files for attribution and terms. The recordings are not included here.

The maker marks in `makers.png` use the [Saltwind, Bluefin and Cay Aircraft artwork](https://github.com/m-brtn/cruiser-site/tree/5451a1e/content/brands).
The dark lettering is lighter against the studio. The accent colours come from the originals.
Export them with `python3 tools/assets/import_menu_marks.py ../cruiser-site` and librsvg.
Pilot and Angler show the boat name and class without a separate maker mark.

The rounded samples in `swatches.png` come from the stock Saltwind surfaces and
[alternate fleet liveries](../materials/CREDITS.md#fleet-liveries). On macOS, with librsvg
and the original surfaces installed, run the following from the Saltwind catalog root.

```sh
sh Detail/Surfaces/Liveries/samples.sh ../cruiser/assets_src/materials/liveries Detail/Surfaces ../cruiser/assets_src/menu/swatches.png
```
