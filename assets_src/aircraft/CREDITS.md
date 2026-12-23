# Cay 172

Original mesh, livery, instrument graphics and preview scene created for
Cruiser. The supplied Skyhawk photographs and float installation drawings
were visual references. No third-party model or photograph is embedded.
The design is a visual approximation with straight floats and a custom
N72CQ marking. The wings span 10.82 m (10.894 m across the strobes), with two
5.36 m floats spaced 2.16 m centre to centre.

Saltwind owns the editable scene, livery artwork and previews for
[`cay-172`](https://github.com/m-brtn/saltmarsh/tree/702309c81cb96f55351ccc5d2387369d46f80d05/Detail/Aircraft/Cay172).
Saltwind revision `7797c99680a258585c78a9d3f83d1cf606d1f93d` supplies the
original Cay Aircraft tern on the fin and the two control wheels.
Its master is `Detail/Aircraft/Cay172/Cay-Aircraft.svg`.
The windscreen, door fittings and two water rudders use the published
geometry at all four levels. Seven extra joints in `rig_cay.py` turn the
upper posts, follow the tie bar and carry the steering and lifting lines.
The lower blades fold while their upper posts stay upright.

The gauge faces and airframe
markings share one packed 4096 × 2048 PNG. The second 4096 × 2048 sRGB atlas,
`Cay172-Interior.png`, combines two original Saltwind vector sheets. It
carries the compass scale, panel lettering, wing fasteners, yoke badges,
restraint weave, metal buckles, door trim and carpet. Saltwind's
`Detail/Surfaces/cay_fabrics.py` combines the shared marine grain with
original fluting, piping and punched inserts on a separate 4096 × 2048
leather sheet. The sheet has a tangent normal and a linear roughness map.
The ceiling and reveals share a 1024 × 1024 wool colour and tangent normal
pair. Both control wheels use the normal of Saltwind's shared moulded grip,
`marine_grip_n.png`. All eight maps halve in both dimensions at each detail step. The
fixed return follows the painted surround, glass and shelf. The contact
colour on the leather is present in the two closest cuts only.
Rebuild the saved scene
with the aircraft instructions in Saltwind's `Library/README.md`.
After publication, refresh all four levels and the matching
`Cay172-Shutter.glb` from the Cruiser root. The latter is a companion
mesh for the moving blades, stored in the same Blender source. It uses
vertex colour for blade paint and half-angle, and UV for direction
relative to the swept blade. Keep it at the origin for joint 7.

```sh
cp ../saltmarsh/Detail/Aircraft/Cay172/Cay172*.glb assets_src/aircraft/
cp ../saltmarsh/Detail/Surfaces/Cay172-Livery.png assets_src/aircraft/
python3 tools/assets/rig_cay.py
```

The catalog export excludes preview cameras, lights and sea. Keep the
beacon and strobe material names in sync with `rig_cay.py` and their
positions with `updateAircraftLights`. The two yokes, throttle, needles
and attitude indicator use the original catalog meshes. Joint 32 turns
the separate compass card about its published pivot. The fixed index
reads the in-game heading without a magnetic deviation model.
The propeller, control surfaces and water rudders
have separate pivots in Blender and glTF. The static Quench model cook
is for geometry and materials. The asset includes no flight simulation
or animation clips.
