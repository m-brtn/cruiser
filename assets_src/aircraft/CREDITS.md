# Cay 172

Original mesh, livery, instrument graphics and preview scene created for
Cruiser. The supplied Skyhawk photographs and float installation drawings
were visual references. No third-party model or photograph is embedded.
The design is a visual approximation with straight floats and a custom
N72CQ marking. The wings span 10.82 m (10.894 m across the strobes), with two
5.36 m floats spaced 2.16 m centre to centre.

Saltwind owns the editable scene, livery artwork and previews for
`cay-172` in `Detail/Aircraft/Cay172/`. The gauge faces and airframe
markings share one packed 4096 × 2048 PNG. Rebuild the saved scene
with the aircraft instructions in Saltwind's `Library/README.md`.
After publication, refresh both game exports from the Cruiser root.

```sh
cp ../saltmarsh/Detail/Aircraft/Cay172/Cay172.glb assets_src/aircraft/Cay172.glb
python3 tools/assets/rig_cay.py
```

The catalog export excludes preview cameras, lights and sea. Keep the
beacon and strobe material names in sync with `rig_cay.py` and their
positions with `updateAircraftLights`. The two yokes, throttle, needles
and attitude indicator use the original catalog meshes and pivots.
The propeller, control surfaces and water rudders
have separate pivots in Blender and glTF. The static Quench model cook
is for geometry and materials. The asset includes no flight simulation
or animation clips.
