# Saltwind wildlife

`lesser-black-backed-gull` is original Saltwind artwork from the Wildlife collection.
All four GLBs are unmodified catalog downloads, with Saltwind's vane colour map,
linear vertex colours, skeleton and 27 animation clips. LODs 0 through 2 include
the matching normal map for feathers, bill and feet with tangent frames.
The embedded vane map carries the overlapping contour feathers. Keep vertex
colours enabled for the grey hindneck and warm breast at every level.
All levels include optional `_SCATTER` data for the Saltwind viewer. The standard
glTF materials work without that attribute. No external files are required.
The species reference is the [Cornell Lab identification guide](https://www.allaboutbirds.org/guide/Lesser_Black-backed_Gull/id/).
No reference photograph is included.

See `Library/birds.md` in Saltwind for the motion states and rig conventions.
Each GLB uses metres, Y up, Z forward and a base-centre pivot. The actor owns travel.
The Heading joint supplies turn rotation. Read the animation extras for source and
destination states, loop flags and yaw angles. Call, Chatter and Long call include
`callSeconds` for synchronizing sounds supplied by the host. Each clip keys all
animated properties on this rig. Changing level preserves joint names
and normalized animation time.

For Running takeoff, use the clip's `extras.runUp` parameters. Move forward
by `metres * (elapsed / seconds) ** exponent` from the starting point until
`seconds` elapse, then start climbing with the current forward speed.
The six pushes cover 1.84 m in 1.10 s. Keep the chest translation in the
animation. It adds the impulse of each supporting leg to the continuous travel
curve and holds the toes in place. Start a shallow climb after the final right
toe lifts. Preserve subframe keys when resampling the 120 Hz run.

The four levels use 62,300, 31,552, 7,484 and 3,008 triangles. During Paddle
and its two turns, advance along the current heading. Keep the chest motion
and alternating strokes intact. The outer foot drives the turn.

For Skim touchdown and Deep touchdown, descend to the waterline at
`extras.waterContactSeconds` (1.50 s and 1.10 s respectively). Keep the pivot
there and carry the approach speed into the slide. Reduce speed to zero
over the remaining 1.50 s and 1.30 s using the curve in `Library/birds.md`.
The 60 Hz clips supply the staggered web strikes, dip and recovery.
They connect Glide to Float.
Use the contact cue for host water effects.

The [current pack](https://github.com/m-brtn/saltmarsh/tree/94bcd67503d0b83a5c6ddaf9e0e538ce9a57e15f/Library/packs/lesser-black-backed-gull)
and [approved calls](../sounds/CREDITS.md#lesser-black-backed-gull) travel together.
Check the four meshes, clip metadata, animation graph, recording starts and
all 60 WAVs from the game root with

```sh
python3 -B tools/assets/import_gulls.py ../saltmarsh/Library --check
```

Omit `--check` to refresh the export after reviewing the pack and obtaining
approval for any new or changed sound. The game builds from this checkout.
