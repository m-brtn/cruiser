# Ships

The large ships of Great Bay come from Saltwind's Library by
[tools/assets/import_ships.py](../../tools/assets/import_ships.py). `ships.txt` lists
what each ship consists of. The same script with `--check` compares everything here
with the packs.

| Ship | Saltwind | In the game |
| --- | --- | --- |
| Daybreak | [`bay-sunreach`](https://github.com/m-brtn/saltmarsh/tree/a8c6dc039fac14c3f775e2a812d402b8917dc99a/Library/packs/bay-traffic), Bay 24, SB 2451 SR | at anchor off the yard |
| Evenstar | `bay-vesper`, Bay 24 | excursion stage of the port |
| Sound Runner | [`ro-ro-channel`](https://github.com/m-brtn/saltmarsh/tree/d20078d9eb724f1653ebc0609d32103961e88160/Library/packs/bay-traffic), Ro-Ro 67, SB 6310 CF | at anchor off the yard |
| Red Narrows | `ro-ro-crag`, Ro-Ro 67 | ferry slip of the port |
| North Shoal | `ro-ro-shoal`, Ro-Ro 67 | ferry slip of the port |
| Bay Tern, Windward Rose | pack `saltbay-ships-feeder`, container feeder of 160 m | container quay of the port |
| Ironwood, Greenheart | pack `saltbay-ships-feeder`, harbour tug of 29 m | tug berths of the port |
| Hesperine, Marisande | pack `saltbay-ships-liner`, cruise liner of 270 m | liner's pier of the port |
| Calabash Trader, Lady Ottoline | pack `saltbay-ships-coasters`, coaster of 80 m | general cargo quay of the port |
| Quarryman, Coral Mason | pack `saltbay-ships-coasters`, flat barge of 37 m | general cargo quay, when no coaster is in |
| Sea Almond, Turtle Grass | pack `saltbay-ships-coasters`, landing craft of 22 m | landing of the ferries |
| Leadsman, Daymark | pack `saltbay-ships-coasters`, pilot launch of 14 m | pilot berth of the port |
| Sweet Ivy, Patience, Blue Runner, Long Patience, five pirogues | pack `saltbay-ships-coasters`, fishing boats of 8 to 11 m | small pier, old jetty |

The importer takes the packs that Saltwind has published. A ship without her pack is not
in `ships.txt`, and her berth stays empty. Of two sisters at one berth one lies there.

The stone on the barge, and its heap on the quay in `assets_src/port`, is cut by Saltwind's `Library/quarry_stone.py` from
[Rock Face 03](https://polyhaven.com/a/rock_face_03) by Dario Barresi and Rico Cilliers, CC0.

Sisters share the hull (`bay-24`, `ro-ro-67`). What differs between them, the enamel
and the lettering, is a model of its own (`bay-vesper`, `ro-ro-crag`). All four authored
levels, maps and finishes are those of the pack. The importer merges the lenses of a model
into one finish and writes their circuits and sectors into the texture coordinates.

The [saloon light fields](../../tools/assets/traffic_irradiance.py) in
`materials/marine/traffic-*.png` store lighting calculated from the level-zero exports of
Sound Runner, Daybreak and Hesperine. Their sisters use the same fields at every level. The game tints the underside
of Daybreak's roof over the passenger seats light grey. Her exterior keeps its original enamel.

Hesperine and Marisande share the [Saltwind boat deck](https://github.com/m-brtn/saltmarsh/blob/main/docs/port/boat-deck.md).
The hulls, telescopic davits, railings, colour and normal maps of the hoods and the print sheet
are original Saltwind assets. The lifeboat numbers are set in Arial Bold.

The [upper decks](https://github.com/m-brtn/saltmarsh/blob/main/docs/port/upper-decks.md) include
the bridge, balcony fittings, lounge, roof, masts, pool courts, games and terraced dining areas.
Saltwind made the four levels, moving parts, surface maps, names, instruments, textiles and lights.
The [Blender sources](https://github.com/m-brtn/saltmarsh/tree/main/Detail/Boats/Liner) include
the pool house and terrace, chairs, tables, six sun bed positions and both striped towels.
Hesperine uses Optima Bold and Marisande Cochin Bold on the funnels. Reference drawings and
photographs are linked from the notes. None are used as model textures.

[Saltwind furnishings](https://github.com/m-brtn/saltmarsh/tree/main/Library/packs/saltwind-furnishings)
supplies the individual coffee machines, grinders, cups, trays and sink fittings. The two liners share
the same chairs, tables, six sunbed positions and cloth as the loose collection. Each pantry has a separate fixed part. Shared pressure scales and readouts
are original Saltwind prints in Avenir Next Demi Bold. The brushed cases use the pilot boat's metal maps.
The game places the repeating deck furniture from the same pack. The daylight and lamp fields for
the lounge, watch floor, pantry and pool bar come from the exported meshes and fixtures.

The watch seats are instances of Saltwind's `bridge-chair` in the assembled wheelhouse,
with the shared marine vinyl maps. The editable chair and its adjustable pivots are in
[Watch.blend](https://github.com/m-brtn/saltmarsh/blob/main/Detail/Boats/Liner/Watch.blend).

The [bridge electronics](https://github.com/m-brtn/saltmarsh/blob/main/Detail/Boats/Liner/Controls.blend)
and the desks use Saltwind's separate catalogue fittings and prints. The twin controls
use the catalogued Metal N relief with a separate moving chrome finish.
The helmsman's desk uses the standalone follow-up wheel. The under-glass
order band and fixed index share the backlit control print. The source of
the original labels and readouts is [port_more_liner_maps.py](https://github.com/m-brtn/saltmarsh/blob/main/Library/port_more_liner_maps.py).
The [working notes](../../devlog/2027-01-02-liner.md#navigation-and-manoeuvring-desks)
give the drawing and photograph references and the limits of the simulation.

The [anchor and four chain links](https://github.com/m-brtn/saltmarsh/blob/main/Detail/Boats/Liner/Bower.blend)
on each side use Saltwind's `bower-set` at all four levels. The original cast enamel maps are
`ship_liner_bower_a.jpg`, `ship_liner_bower_n.jpg` and `ship_liner_bower_mr.png`.
The [notes on the anchor pockets](../../devlog/2027-01-02-liner.md#anchor-pockets-and-ground-tackle)
list the reference photographs, drawings and estimated installation dimensions.

The [searchlights](https://github.com/m-brtn/saltmarsh/blob/main/Detail/Boats/Liner/Searchlight.blend)
on the bridge wings share Saltwind's `searchlight-463` with its `halogen-gy16` capsule.
The rolled-sleeve maps `ship_liner_beam_a.jpg`, `ship_liner_beam_n.jpg` and `ship_liner_beam_mr.png`
are original work in Saltwind. The [model notes](../../devlog/2027-01-02-liner.md#bridge-searchlights)
give the drawing and photograph references and the estimated dimensions.

The [wind sensor](https://github.com/m-brtn/saltmarsh/blob/main/Detail/Boats/Liner/Wind.blend)
uses `wind-sensor-base`, `cup-anemometer` and `wind-vane` from the Saltwind catalogue at all
four levels. See the [instrument notes](../../devlog/2027-01-02-liner.md#mast-instruments)
for the dimensions, photograph and estimated calibration.

Saltwind built both [radar units](https://github.com/m-brtn/saltmarsh/blob/main/Detail/Boats/Liner/Radar.blend)
and the original finishes. The fixed `radar-gearbox-x` and `radar-gearbox-s` sit under
`radar-array-x` and `radar-array-s`, which include `radar-carrier-x` and `radar-carrier-s`.
See [Radar drives](../../devlog/2027-01-02-liner.md#radar-drives) for the service manual,
photographs and estimated details.

Saltwind built the [adjustable chair and two tables](https://github.com/m-brtn/saltmarsh/blob/main/Detail/Boats/Liner/Balcony.blend).
The ships use `balcony-chair`, `balcony-chair-19`, `balcony-chair-26`, `balcony-chair-33`,
`balcony-table-slatted` and `balcony-table-pierced` with the original mats, woven seats
and anodised frames. The [balcony notes](../../devlog/2027-01-02-liner.md#balcony-furniture)
identify the reference views and estimated dimensions.

The three passenger tanks and fixed steps share Saltwind's pool and mosaic maps. The dry tilework
uses the same [original pressed glass colour, normals and roughness](https://github.com/m-brtn/saltmarsh/blob/main/docs/port/upper-decks.md#glass-mosaic).
The five- and
eight-step flights (`pool-ladder-5`, `pool-ladder-8`) use `pool-grating` and `pool-step`.
The original [Blender assembly](https://github.com/m-brtn/saltmarsh/blob/main/Detail/Boats/Liner/PoolAccess.blend)
uses `ship_liner_bright_{a,n}.jpg`, `ship_liner_bright_mr.png` and `ship_liner_tread_{a,n}.jpg`.
See [the pool entries](../../devlog/2027-01-02-liner.md#pool-entries-and-underwater-surfaces) for the ship views,
technical sheets, estimates and controls.
The same pack supplies `pool-return` and `pool-outlet`, with the plate sharing the handrail finish.
See the [editable fittings](https://github.com/m-brtn/saltmarsh/blob/main/Detail/Boats/Liner/PoolFittings.blend)
and [references](https://github.com/m-brtn/saltmarsh/blob/main/docs/port/upper-decks.md#inlets-and-outlets).

[PoolBar.blend](https://github.com/m-brtn/saltmarsh/blob/main/Detail/Boats/Liner/PoolBar.blend) places
the Saltwind `pool-stool`, `downlight-95` and `floodlight-44` on both ships, with the taps,
trays and bottles from the lounge and cups and sink fittings from the pantry. The `sea_glass`,
`cobalt` and `awning` maps are original Saltwind materials. See the [deck photographs and technical sheets](../../devlog/2027-01-02-liner.md#bar-between-the-two-rows-of-seats)
and the [furnishing catalogue](https://github.com/m-brtn/saltmarsh/blob/main/Library/packs/saltwind-furnishings/README.md#pool-bar).
