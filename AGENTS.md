# Cruiser: Saltbay

## Game title

Use **Cruiser: Saltbay** in the game, on the website, in documentation,
in release notes and in film credits. In a stacked logo, set CRUISER above
SALTBAY without the colon. Match their optical widths and align the
emblem with the top and bottom of the lettering.
Use `QUENCH_GAME_NAME` for the display title in game code.

Keep the `cruiser` executable, bundle ID, save paths and existing links stable.
Use `Cruiser-Saltbay` for new filenames that include the full title.
Sport Cruiser is a boat. Saltbay is also a location in the game.

## Before starting work

Read the [project plan](plan.md) first. Check the requested task and your
approach against related tasks, their dependencies and planned order.
If you find a conflict, flag it before making the affected changes and
explain how you propose to resolve it. Follow the user's latest instructions.

## Plans and devlogs

Do not write in the plan or the devlog whether work is committed or pushed.
We commit all the time, so such notes are out of date at once. Git has the
answer.

## No releases

The game is published as code only. Do not make GitHub releases, version
tags, release notes or Mac archives for it, also when Quench gets a new
release. Move the engine pin, check the game and leave it at that.

## Language

Write all new project materials in English from the first draft onward.
This applies to both temporary and permanent materials, including working
notes, plans, prompts, mockups, UI text, articles, documentation, code
comments, test fixtures, captions, and generated artifacts. Use English
for new additions to existing materials as well.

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

## Modeling references

- Before creating or modifying any model, always consult relevant guides
  and visual references online. Prefer manufacturer manuals, dimensioned
  drawings, field guides and photos or videos of the real subject.
- Check dimensions, proportions, materials and moving parts against these
  sources as you work. Before finishing, compare the result side by side
  with references from matching angles. Link the sources in the devlog
  and identify any details that remain estimates.

## Onboard cameras

- Give every new or updated boat two onboard views in Free cruise.
  From chase, V cycles through the driver's eyes, the cockpit overview
  and back to chase. C goes directly to chase. Keep the same cycle on
  the gamepad and the touch view button.
- Put the driver's resting eye behind the actual wheel or steering control,
  close enough to read the main instruments while looking ahead. Respect
  offset helms. Use the Jet 190's DeckCamera response to acceleration,
  waves and turns, sampling motion at the driver's own position.
- Every view through someone's eyes uses the Jet 190's field of view,
  `DeckCamera::eyeFov`, including the second seat of the sailboats, both
  Pilot stations and the Cay 172 pilot. Do not widen it to fit more
  instruments. It should feel like standing on deck.
- Use the Sport Cruiser's wide view as the reference for the overview.
  Move up and aft far enough to frame the controls and the course ahead.
  Keep the view steady relative to the deck, with no residual head sway.
- Check both views at idle, under power and in a turn. Look to either
  side, return to chase and switch boats. Check that the windscreen frame,
  seats and roof stay clear of the eye and the panel remains legible.
  Run water_dials, water_instruments and water_jet_helm.

## Multi-engine helms

- When updating a powered helm, preserve each drive's mounting position
  and the correspondence between its tachometer and sound source. Check
  the lever and wheel sweep against the seats and armrests at every LOD.
- In Free cruise, select Angler and press V once. Compare port, centre
  and starboard readings at idle and under power, then switch to Pilot
  and check that the extra voices stop. The scenarios are
  `water_instruments`, `water_audio` and `water_triple`.

## Coastal planting

- Include a ground layer on planted islands. Use the lush grass and flower
  patches of Strand Key and the home lagoon as references. Reuse Saltwind's
  Dune meadow (`strand-grass`) and Beach daisies (`strand-daisies`) with all
  four published LODs, their wind response and staggered transitions.
- Compose dense, overlapping drifts on dry dunes and sunny margins, changing
  their width and density with the site. Leave tidal channels, wet sand,
  exposed tips and paths clear. Seat the patches on the actual terrain slope.
- Inspect the planting at flower height, from the water and from the air.
  Check ground contact, transitions in motion and frame time near dense cover.

## Trees and palms

These rules come from the maintainer's reviews. The approved examples are the
broadleaf trees and coconut palms in Saltwind (`Library/hardwood.py`,
`boles.py`, `foliage.py` and `pinnate.py`).

- Look at photographs of the real species and at current games first. Compare
  every result with them side by side. A tree that only looks better than the
  previous one is not finished.
- Keep leaves whole and at their natural size. A crown must not look torn,
  a frond needs a full comb of narrow leaflets. Avoid oversized leaves and
  wide flat slats.
- Never build a crown from repeated clusters of branches or from large flat
  cards. The eye finds the pattern at once. Grow small twig ends into the
  outer shell of separate leaf masses, with sky between them.
- Give the skeleton natural forks, bends and taper in one continuous surface.
  Bark has no seams, bulges or knots at the joints.
- Seat the trunk. It widens into roots that run into the ground, with litter,
  grass and shade around the foot. A straight cut into the sand is a defect.
- Avoid perfect plants. Vary lean, bend, girth, height, yellowing, dry fronds
  under the crown and fruit. Ship several characters of a species and vary
  angle and size when planting them. Palm rings are faint and uneven.
- Colour is a muted olive that differs between trees and darkens inside the
  crown. Light comes through leaves against the sun without turning neon.
- Compose a closed canopy with undergrowth down to the sand. Single round
  trees on a lawn look dated.
- Mip levels keep the share of the cut-out that the leaves cover, so distant
  crowns do not thin out. The far level stays at hundreds of triangles with
  the same outline.
- Check each tree from its foot, across the water, from the air, against the
  sun and in motion while its levels change. Measure the frame in every mode,
  first at the town's dock (`set cruise saltbay`), the heaviest view.
