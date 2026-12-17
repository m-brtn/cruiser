# Cay 172

Original mesh, livery, instrument graphics and preview scene created for
Cruiser. The supplied Skyhawk photographs and float installation drawings
were visual references. No third-party model or photograph is embedded.
The design is a visual approximation with straight floats and a custom
N72CQ marking. The wings span 10.82 m (10.894 m across the strobes), with two
5.36 m floats spaced 2.16 m centre to centre.

The editable scene is in `art/Cay172.blend`. The livery, registration on
each side and instrument faces share one 4096 × 2048 PNG, packed in the
scene and embedded in `Cay172.glb`. Edit `art/Cay172-Livery.svg` and install
`rsvg-convert` to regenerate the PNG. The generator reuses the existing
PNG when the converter is unavailable.

From the project root, rebuild the model and optional Cycles previews
in a fresh Blender background session. This overwrites the generated
scene and GLB, so save manual Blender edits separately.

```sh
blender -b --factory-startup --python-exit-code 1 -P tools/assets/floatplane.py -- final Stern Floats Port Interior Panel Elevation Front
```

The ocean, studio lighting and cameras belong to the preview collection and are
excluded from the GLB. The aircraft lights are modelled in the Exterior lights
collection. Add `PortLight StarboardLight AftLight BeaconDetail LandingDetail`
to the command for close views. Keep the beacon and strobe material names
in sync with `rig_cay.py` and their positions with `updateAircraftLights`.
The propeller, control surfaces and water rudders
have separate pivots in Blender and glTF. The static Quench model cook
is for geometry and materials. The asset includes no flight simulation
or animation clips.
