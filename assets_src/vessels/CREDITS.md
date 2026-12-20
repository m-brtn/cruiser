# Saltwind small craft

These are original Saltwind Blender models with four authored levels of detail.
Each member GLB keeps the common origin of its pack, including the fittings,
control surfaces, rig or jet parts that move independently. Re-export from
the catalog with `python3 tools/assets/import_vessels.py`.

| Pack | Name | Registration | Blender source | Dimensional reference supplied for the project |
| --- | --- | --- | --- | --- |
| jet-190 | Bluefin | L3 872P A2 | Jet 190.blend | Yamaha Technical Review, AR190/SX190 |
| sloop-22 | Mistral | L3 873P A2 | Sloop 22.blend | Catalina Yachts, Catalina 22 Sport |
| tiki-26 | Moana | L3 874P A2 | Tiki 26.blend | James Wharram Designs, Tiki 26 study plans |
| spark | Skipper | L3 880P A2 | Skipper.blend | 2023 Sea-Doo Spark 2up 90 |
| thunder | Thunder | L3 881P A2 | Thunder.blend | [Scarab 43 photo profile](https://www.boatjournal.ru/boats/fiberglass/thunder) |

Thunder uses the Saltwind `thunder` pack, including its painted port and
starboard atlas, twin steerable nozzles and hinged reversing buckets.
Its hull stations and deck layout are reconstructed from photographs.
The jet propulsion and turbo are gameplay choices. The [production
article](https://manuals.plus/m/b62af86d6bffd957f01c5c4a9d574a4d1810d449b18e9e43750cd06c32cabb48.pdf#page=78)
describes three V8 engines. Reference photos are excluded. Names and marks
belong to their respective owners.

Sources live in Saltwind under `Library/blender`. The hulls use Saltwind
marine materials, wood and original markings. The canvas uses the shared
polyester weave with UV-mapped seams, reinforcement and emblems.
During export, `tools/assets/rig_sails.py` binds each mainsail and jib to
37 animation joints at all four levels. The binding bakes the catalog
node translation into the skinned mesh and keeps the original faces,
UVs and materials. Joint zero anchors the luff. The remaining joints
drive changes in camber and movement of the trailing edge in `SailRig.h`.
See `Detail/Surfaces/Jetcraft.md`, `Detail/Surfaces/Sailcloth`,
`Detail/Surfaces/Tiki26` and `Library/packs/sloop-22` in the catalog.
The reference drawings, manuals and brand artwork are not distributed here.
These interpretations are for the game and unsuitable for construction.

## Skipper

The two-seat craft measures 2.79 × 1.18 × 1.045 m overall. Saltwind's
`Library/spark.py` joins 19 transverse sections into one hull mesh. The
editable **Skipper • hull cage** in `Skipper.blend` uses Catmull–Clark
subdivision with weighted creases along the keel, chines and footwells.
The [side](https://library.rvusa.com/owners-manual/ps/2020-Sea-Doo-Spark-om.pdf#page=62)
and [top](https://library.rvusa.com/owners-manual/ps/2020-Sea-Doo-Spark-om.pdf#page=104)
views in the 2020 operator's guide informed the silhouette. The styling also draws on
the [GTI saddle](https://www.bike-parts-sea-doo.com/diagram/14229-07-body-seat?machine_id=1244),
[hatch](https://www.bike-parts-sea-doo.com/diagram/14239-07-body-front-cover?machine_id=1244)
and [steering assembly](https://www.bike-parts-sea-doo.com/diagram/14227-03-mechanic-steering?machine_id=1244).

The [Spark 90 steering assembly](https://www.flamingomotorsports.com/Parts/Parts-Diagrams/sea-doo/watercraft/2023/002-spark-90-2up/03-mechanic-steering/345d79dc-ff48-4a10-b6e2-d46922a43aba)
and [2023 operator's guide, pp. 115–116](https://library.rvusa.com/owners-manual/ps/2023-Sea-Doo-Spark-om.pdf#page=117)
informed the deck support, wear ring and cable attachment. The steering arm
moves a pinned rod through a fixed cable guide. The model includes only
the column end of the steering cable.
The 17° column tilt and 62 mm arm radius are estimates for Skipper.
The short right throttle trigger and longer left brake and reverse lever
each pivot independently on the turning handlebar assembly.

## Lettering and instruments

Saltwind's `Library/spark_livery.py` sets **SKIPPER 90** in Avenir Next
Bold Italic and the switch and LCD legends in DIN Alternate Bold. The
deck-mounted LCD uses the same atlas for live speed and drive glyphs.
The game sets the RPM bar from the simulated pump speed.

Skipper's registration and the [shared stern markings](../materials/registrations.png)
use Arial Bold. Saltwind's `Library/registrations.py` bakes the shared
texture into `Detail/Surfaces/Registrations.png`. Copy it to
`assets_src/materials/registrations.png` separately from the GLB import.
The boat material selects three digits for each hull and orients the mark
on each side. The game ships rasterized lettering only.
