# Saltwind wildlife

`lesser-black-backed-gull` is original Saltwind artwork from the Wildlife collection.
All four GLBs are unmodified catalog downloads, with the original vane texture,
linear vertex colours, skeleton and 22 animation clips. No external files are required.
The species reference is the [Cornell Lab identification guide](https://www.allaboutbirds.org/guide/Lesser_Black-backed_Gull/id/).
No reference photograph is included.

See `Library/birds.md` in Saltmarsh for the motion states and rig conventions.
Each GLB uses metres, Y up, Z forward and a base-centre pivot. The actor owns travel.
The Heading joint supplies turn rotation. Read the animation extras for source and
destination states, loop flags and yaw angles. Changing level preserves joint names
and normalized animation time.

To refresh from a sibling checkout, run the following in an empty staging directory.
Replace all four files together after reviewing the new export.

```sh
for lod in 0 1 2 3; do
  python3 "$SALTWIND/Library/serve.py" --export lesser-black-backed-gull --lod "$lod"
done
```
