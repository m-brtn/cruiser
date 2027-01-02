# Cay 172

Original mesh, livery, instrument graphics and preview scene created for
Cruiser: Saltbay. Photographs, a pilot's handbook and float installation drawings
were references. No third-party model or photograph is embedded. The design
is a visual approximation with straight floats, its own radios, names and
badges and a custom N72CQ marking. The wings span 10.82 m (10.894 m across
the strobes), with two 5.36 m floats spaced 2.16 m centre to centre.

Saltwind owns the editable scene, the artwork and the previews. See
[Detail/Aircraft](https://github.com/m-brtn/saltmarsh/tree/main/Detail/Aircraft)
for the dimensions, the sources and the scripts that build the parts.

The 13 maps are packed in each GLB and halve in both dimensions at every
further level. At the nearest:

| Map | Role | Size |
| --- | --- | --- |
| Cay172-Panel | sRGB dials, radios, legends, placards and the glyphs of the live readouts | 4096 × 2048 |
| Cay172-Panel-N | relief of the engraved board | 4096 × 2048 |
| Cay172-Crackle-N | wrinkle paint and pad vinyl | 1024 × 1024 |
| Cay172-Interior | sRGB webbing, fasteners, carpet and trim | 4096 × 2048 |
| Cay172-Wing, -Wing-N | wing skins with laps and rivets | 4096 × 2048 |
| Cay172-Livery | sRGB stripes, registration, float names and the locker placard | 4096 × 2048 |
| Cay172-Hide, -Hide-N, -Hide-MR | seat leather, its relief and its roughness | 4096 × 2048, 2048 × 1024, 1024 × 512 |
| Cay172-Wool, -Wool-N | ceiling and reveals | 1024 × 1024 |
| marine_grip_n | Saltwind's shared moulded grip | 512 × 512 |

The registration and the names are set in Arial Bold, the figures of the
readouts in DIN. The second livery is [cay-sky](../materials/CREDITS.md#fleet-liveries).

`Cay172-Shutter.glb` is a companion mesh for the moving blades. It uses
vertex colour for blade paint and half-angle, and UV for direction
relative to the swept blade. Keep it at the origin for the joint of the propeller.

After publication refresh all four levels, the shutter and the livery sheet
from the game repository root.

```sh
cp ../saltmarsh/Detail/Aircraft/Cay172/Cay172*.glb assets_src/aircraft/
cp ../saltmarsh/Detail/Surfaces/Cay172-Livery.png assets_src/aircraft/
python3 tools/assets/rig_cay.py
python3 -B tools/assets/cay_glass.py
```

`rig_cay.py` binds the control surfaces, propeller, water rudders with their
lines, wheels, pedals, levers, key, gyros and sixteen pointers to joints at
their pivots. All four levels take the same 57 joints.
Nine carry the spanwise bend. Outboard of the struts and flaps, from 3 m
off the centreline to the strobe at 5.43 m, three weights per vertex bend
the skin, tips, lamps and fittings. The same weights bend each aileron
after it turns on its hinge. The Saltwind meshes and their topology stay intact.
The two far levels have no geometry at the 29 joints of the panel and the
floor. `CayRig` repeats the order and checks the names. `CayDials` holds the
scales of the instruments.

The catalog export excludes preview cameras, lights and sea. Keep the
beacon and strobe material names in sync with `rig_cay.py` and their
positions with `updateAircraftLights`. The material `29 | Instrument print`
belongs to the shader `CayPanel.hlsli`, which writes the readouts. The asset
includes no flight simulation or animation clips.
