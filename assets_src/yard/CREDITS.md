# Saltwind yard

Saltwind Library, pack `saltwind-yard`. Original work for **Cruiser: Saltbay**.
The twin sails and wordmark come from the Saltwind page on the game's website.
The yard uses these published models from the Saltwind house, with the
original surfaces and all four levels of detail.

| Place | Catalog IDs |
| --- | --- |
| Loft and porch | `chair`, `dish`, `mounted`, `paper`, `porch-seat`, `potted` |
| Shops and apron | `bucket`, `dustbin`, `hose`, `ladder`, `paint-table` |
| Paint and bench | `brush`, `paint-tin`, `tin` |
| Entrances and services | `lock`, `panel`, `porch-light`, `side-box`, `junction`, `flood` |
| Life rings | `buoy`, `line` |

See [House credits](../saltmarsh/House-Credits.md) for the house and
[material credits](../materials/CREDITS.md) for shared surfaces. The yard
uses the house maps of concrete, Tidewood, end grain, ash, canvas,
hemp, aged enamel, iron, graphite and steel. Marine braid and stainless
steel relief come from Bowrider and Sport Cruiser. The laid nylon and
wire rope maps are original Saltwind materials. The service road shares
the game's aggregate and fracture shading. Angler 28 and Sport Cruiser
use the [fleet exports](../vessels/CREDITS.md) already in the game.

Saltwind also supplies the printed dispatch notes, signs, work surface
and shelf visibility, plate relief, cotton weave, canvas edges and
cardboard packaging. Artwork on the service kit uses a projection
of the Offshore 115 from the Angler pack. The rack decking reuses the
same rough wood scan and normal map as the pier boards, with Crosscut
on the end grain. See the [catalog construction notes](https://github.com/m-brtn/saltmarsh/blob/main/devlog/2026-12-27.md#saltwind-yard).

The marine dispensers, brackets, pipework and storage tanks come from
Saltwind's `yard-dispenser`, `yard-fuel-lines`, `yard-fuel-pad`,
`yard-tank-marine` and `yard-tank-diesel`. The sixteen printed surfaces,
their normal map and their combined ambient visibility, roughness and
metallic map are original Saltwind artwork. The
[mounting and finish notes](https://github.com/m-brtn/saltmarsh/blob/main/devlog/2026-12-27.md#cabinet-light-and-mounting)
identify the equipment references and estimated details.

Run `python3 -B tools/assets/import_yard.py ../saltmarsh/Library` after
publishing. The GLBs use shared maps in this folder and the uncut
[marine timber](../materials/CREDITS.md) from Saltwind for the pier boards.
The planks share the fleet's colour and tangent normal maps at all four
levels. Run `python3 -B tools/assets/import_finishes.py ../saltmarsh/Library`
after a change to the material slots. Pass `--check` to the yard importer
to compare all placements, four levels and maps against the catalog.
