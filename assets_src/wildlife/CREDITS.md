# Saltwind wildlife

`lesser-black-backed-gull` is original Saltwind artwork from the Wildlife collection.
All four GLBs are unmodified catalog downloads, with Saltwind's vane colour map,
linear vertex colours, skeleton and 27 animation clips. LODs 0 through 2 include
the matching normal map for feathers, bill and feet with tangent frames.
All levels include optional `_SCATTER` data for the Saltwind viewer. The standard
glTF materials work without that attribute. No external files are required.
The species reference is the [Cornell Lab identification guide](https://www.allaboutbirds.org/guide/Lesser_Black-backed_Gull/id/).
No reference photograph is included.

See `Library/birds.md` in Saltmarsh for the motion states and rig conventions.
Each GLB uses metres, Y up, Z forward and a base-centre pivot. The actor owns travel.
The Heading joint supplies turn rotation. Read the animation extras for source and
destination states, loop flags and yaw angles. Call, Chatter and Long call include
`callSeconds` for synchronizing sounds supplied by the host. Each clip keys all
animated properties on this rig. Changing level preserves joint names
and normalized animation time.

For Running takeoff, use the clip's `extras.runUp` parameters. Move forward
by `metres * (elapsed / seconds) ** exponent` from the starting point until
`seconds` elapse, then start climbing with the current forward speed.
The motion is in place. The travel curve keeps the supporting toes planted while
the thigh, knee and hock extend. Keep the final rise in the chest animation.
Start host lift only after the right foot pushes off.

To refresh from a sibling checkout, run the following in an empty staging directory.
Replace all four files together after reviewing the new export.

```sh
for lod in 0 1 2 3; do
  python3 "$SALTWIND/Library/serve.py" --export lesser-black-backed-gull --lod "$lod"
done
```
