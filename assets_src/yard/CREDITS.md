# Saltwind yard

Saltwind Library, pack `saltwind-yard`. Original work for **Cruiser: Saltbay**.
The twin sails and wordmark come from the Saltwind page on the game's website.
The yard uses these published models from the Saltwind house, with the
original surfaces and all four levels of detail.

| Place | Catalog IDs |
| --- | --- |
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

Saltwind's `yard-stillage-lumber` includes the cantilevers, timber packs,
runners and strapping in Assembly. The boards share the sawn pine atlas and
Crosscut map. See the [construction references](https://github.com/m-brtn/saltmarsh/blob/main/devlog/2026-12-28.md#long-stock-in-assembly).

Saltwind also supplies the printed dispatch notes, signs, work surface
and shelf visibility, plate relief, cotton weave, canvas edges and
cardboard packaging. Artwork on the service kit uses a projection
of the Offshore 115 from the Angler pack. The instrument cartons use
Saltwind's bridge screens and radar housing. The [stock list](https://github.com/m-brtn/saltmarsh/blob/main/devlog/2026-12-27.md#a-shelf-for-instruments-and-spares)
gives the packaging references. The rack decking reuses the
same rough wood scan and normal map as the pier boards, with Crosscut
on the end grain. See the [catalog construction notes](https://github.com/m-brtn/saltmarsh/blob/main/devlog/2026-12-27.md#saltwind-yard).

The marine dispenser, brackets, pipework, storage tanks and six shore
service posts come from Saltwind's `yard-dispenser-high`,
`yard-float-service`, `yard-dispenser-mount`, `yard-dispenser-shelter`,
`yard-fuel-lines`,
`yard-fuel-pad`, `yard-tank-marine`, `yard-tank-diesel` and
`yard-shore-service`. Fenrow makes the equipment and Starling supplies
the fuel. Their wordmarks, the seventeen printed faces,
their normal map and their combined ambient visibility, roughness and
metallic map are original Saltwind artwork. The
[pier drawings](https://github.com/m-brtn/saltmarsh/blob/main/devlog/2026-12-27.md#one-frame-and-a-separate-pier-support)
and [pedestal notes](https://github.com/m-brtn/saltmarsh/blob/main/devlog/2026-12-27.md#water-and-shore-power-by-the-drawing)
identify the equipment references and estimated details. See also the
[outer berth](https://github.com/m-brtn/saltmarsh/blob/main/devlog/2026-12-28.md#the-outer-fuel-berth)
for the visor, guard hoops, fixed supports and ladder layout.

The four levels of `yard-dispenser` are the low-hose F2 from the same
pack. They use the overhead F2's finishes. Keep them here for comparison
photographs. Only the installed cabinet appears in `models.cmake`.

Run `python3 -B tools/assets/import_yard.py ../saltmarsh/Library` after
publishing. The GLBs share the maps in this folder. All four levels of
the pier use Tidewood colour, tangent normal and roughness maps. The
walking surface uses a clear cut and shallow relief. Pass `--check` to the
yard importer to compare all placements, four levels and maps against the
catalog.
