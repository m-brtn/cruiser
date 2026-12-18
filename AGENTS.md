# Cruiser

## Model sourcing

- Saltwind is the source of truth for reusable models, including foliage,
  trunks, individual leaves, textures, materials and every authored LOD.
  Check the catalog in `../saltmarsh/Library` before adding or updating an asset.
- Use the published asset ID and its matching LODs in Free cruise, Strategy,
  Drive and Fly. Keep game exports in `assets_src/` with their credits.
  Builds must work without the sibling checkout.
- Do not invent replacements, reconstruct parts, generate alternate LODs or
  add procedural fallbacks in the game or its import scripts. If a model or
  detail level is missing, report the gap. Create new geometry only when
  explicitly requested, in Saltwind first, then refresh the game export.
- Game code can place, instance, animate, tint and switch the supplied meshes.
  Existing procedural models are legacy code. When replacing one, check its
  pivot, scale, materials, wind and transitions in every affected mode.
- For vegetation, follow the catalog import and verification steps in README.md.
  Verify both close and distant views. Preserve unrelated catalog edits.
