# Port of Great Bay

Saltwind Library, packs `saltbay-port-*`. Original work for **Cruiser: Saltbay**. The port, its operator and the
container lines are invented. No real company or port appears.

`port.txt` is the plan: the ground, the solids, the berths, the lamps and the place of every model. Saltwind's
`Library/port_plan.py` writes it from `Library/port_site.py`. The format stands in Saltwind's `docs/port/README.md`,
[SitePlan](../../src/sections/SitePlan.h) reads it here. Each family of models keeps its references and its list of
estimates in Saltwind's `docs/port`.

`port-far-*` are the last levels of the same models, put together zone by zone for the view from the sea. `port-glow`
holds the glare of all lenses. Both come from the plan.

The concrete, asphalt, gravel, paint, zinc and rubber maps are original Saltwind materials
(`Library/port_materials.py`). The old masonry and the armour stones take relief and shade from
[Rock Face 03](https://polyhaven.com/a/rock_face_03) by Dario Barresi and Rico Cilliers, CC0. The signs are set in real typefaces, named in `Library/port_print.py`. The mooring lines
are those of the [Saltwind yard](../yard/CREDITS.md).

Refresh everything here with `python3 -B tools/assets/import_port.py ../saltmarsh/Library` and compare it with `--check`.
The GLBs share their maps. Do not edit a file of this folder by hand, except this one.
