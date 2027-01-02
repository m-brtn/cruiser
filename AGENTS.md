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

Close what you have finished. Once the work is done and checked, set its item in
[plan.md](plan.md) to `[x]` in the same change and say in a line or two what there is
now, with a link to the code, scenario or devlog that shows it. Look for other items that
the work settles as well. If only a part is done, close that part as a sub-item and
leave the rest open. Close a parent once nothing under it is open. Leave an item open
while it still needs a check on a device, by ear or by the maintainer, and name what is missing.

Do not write in the plan or the devlog whether work is committed or pushed.
We commit all the time, so such notes are out of date at once. Git has the
answer.

## Commits and pushing

Commit and push finished work without being asked, once it is validated: the
checks for this kind of change passed and the result was looked at. Say in the
commit message what was checked.

Keep no work on the disk alone. What is not finished or not validated yet goes
to a branch of its own, not to `main`, and its commit message says what is
missing.

Once a branch is merged into `main`, delete it here and on GitHub, together
with its worktree. Check first that `main` contains every commit of it. If a
branch was brought in as one commit, compare the files instead. Leave the
branches of work that is still going on alone.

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
- For a boat the maintainer wants as thorough as Squall 33, follow Saltwind's optional
  [flagship-boat skill](https://github.com/m-brtn/saltmarsh/blob/main/.agents/skills/flagship-boat/SKILL.md),
  locally `../saltmarsh/.agents/skills/flagship-boat/`. Most boats do not need that depth.
- Game code can place, instance, animate, tint and switch the supplied meshes.
  Existing procedural models are legacy code. When replacing one, check its
  pivot, scale, materials, wind and transitions in every affected mode.
- For vegetation, follow the catalog import and verification steps in README.md.
  Verify both close and distant views. Preserve unrelated catalog edits.

## Sound approval

Let the maintainer listen to each new or revised sound in chat first. Keep previews
outside the Saltwind catalog and the game until the maintainer explicitly approves
that version. Only then add it to the catalog.

## Engine sound on a new boat

- For every new powered boat, repower or RPM bench change, follow Saltwind's
  [outboard-sound skill](https://github.com/m-brtn/saltmarsh/blob/main/.agents/skills/outboard-sound/SKILL.md)
  and [engine checklist](https://github.com/m-brtn/saltmarsh/blob/main/.agents/skills/outboard-sound/references/new-engine.md).
  Find them locally in `../saltmarsh/.agents/skills/outboard-sound/` or the installed
  `outboard-sound` skill. Keep the checklist current in Saltwind when the workflow changes.
- Match the installed engines, shafts or pumps and the listening position at each helm.
  Reuse an approved voice where it fits. For a new sound, follow the [approval rule](#sound-approval)
  for each take and position, publish the clips and working Bench link in Saltwind, then import.
  Keep the game build independent of Saltwind. Use the [hull water skill](.agents/skills/hull-water-sound/SKILL.md)
  for running water and impacts.
- For outboards follow [Ignition and water at idle](#ignition-and-water-at-idle).
  For fixed installations, waterjets and Cay 172 use `tools/assets/import_inboard_sound.py`.
  Verify with `python3 -B tools/assets/import_inboard_sound.py ../saltmarsh/Library --check`.
  Check `InboardSound.h`, `WaterSection::updateVehicleAudio`, the exported WAVs and headers,
  and `assets_src/sounds/CREDITS.md`. Run `water_audio`, `strategy_audio` and the craft's sound checks.
- Gale 38 is the only boat in the Pilot slot. Keep the old single-engine boat out of the fleet.
  Preserve the `pilot` identifiers. Use one emitter per D8 and a separate shaft at
  760–2200 rpm. Keep Take 01 for Wheelhouse and Outside and Take 03 for Flybridge.
  Both cycles share one cursor per engine. Keep matching clip lengths and texture phases.
  Run `water_pilot_sound` and `water_pilot_diesel`. For Cay 172 check parked starts and
  airborne restarts with `cay172_ignition` and `cay172_cabin`.

## Modeling references

- Follow [Realism lies in imperfection](https://github.com/m-brtn/saltmarsh/blob/main/.agents/skills/saltwind-objects/SKILL.md#realism-lies-in-imperfection)
  when working on Saltwind models. Keep manufactured fits precise. Check where water collects,
  hands touch, paint fades or repairs interrupt a repeated finish. Leave quieter surfaces between
  those marks. Compare the same game camera in grazing light and shade with the normal lighting
  settings. A scripted quality preset can turn indirect light off. Verify the active mode.
- Before creating or modifying any model, always consult relevant guides
  and visual references online. Prefer manufacturer manuals, dimensioned
  drawings, field guides and photos or videos of the real subject.
- Check dimensions, proportions, materials and moving parts against these
  sources as you work. Before finishing, compare the result side by side
  with references from matching angles. Link the sources in the devlog
  and identify any details that remain estimates.

## Lettering

- Put lettering on models in textures. Never build letters, numbers, dial scales,
  printed marks or logos from geometry. This includes paper labels, signs, tool
  stamps and small markings. Model the sheet, folds, plate or casting itself.
  Bake any visible stamping or embossing into its normal and roughness maps.
- Share the print across copies, keep the full mip chain and check that the text
  stays upright and legible nearby without shimmering or bleeding at a distance.
- Consider SDF or MSDF for signs viewed at widely different scales. Use a shared
  font atlas for dynamic text and the interface.
- Every name, number, scale and label on a model is set in a real typeface, never drawn by hand from strokes or a grid.
  Saltwind's `AGENTS.md` has the rules for it and for registrations.
- After importing a model, read each text on it from half a metre on both sides.
- Check the last letter, ascenders and descenders against nearby stripes, curves, folds,
  fasteners and label borders. Keep daylight between ink and decoration on the mapped faces,
  both square on and at an angle. Recheck the smaller mips and every size of packaging.
- Inspect the gap between each pair of stacked lines at the same time. Allow room above the tall
  digits of a model number and below the wordmark. Check the remaining gap to the stripe below.
- Use one fixed typeface, weight, size, spacing and baseline for the same line across a series.
  Centre shorter names with the remaining space. Never resize each name to fill its panel.
  Compare MARINE 90 and DIESEL side by side on tanks, dispensers and catalog photographs.

## HDR output

- Keep the studio and game on the same display curve through `HdrSettings::output`.
  Scale only the range above paper white. Leave the HUD at paper white and SDR unchanged.
  Draw the calibration suns in `shaders/menu.hlsl` because the UI compositor clips at white.
- Run `menu_hdr`, `menu_settings`, `menu_touch` and `menu_conditions`. Check `capture_peak`
  before PNG clipping at both ends of the slider and in the middle. On an HDR display,
  compare the suns, reflections and HUD, then move the window to an SDR screen in Auto.

## Lamps

- A boat brings her own lamps: they are built with her model, never by a level.
- The lens of the model glows, in its own colour. The light stands in the lens. Do not hang a glowing sphere beside it.
- Lamps follow the rules of the road. Under way: side lamps and the white lights. At a berth: the all-round white light
  of them. At night the lamps under water and in the cabin burn at a berth and under way, the docking lights under way, at every
  speed. The maintainer wants them so until there are switches for them.
- One system switches them on every boat: `src/sections/BoatLamps.h` and `shaders/BoatLamps.hlsli`. The colour of a lens
  tells its circuit, so a new lens needs the hue of the others of its kind. Run boat_lamps, water_lamps and
  water_lamps_bowrider.
- From afar a lens is smaller than a pixel. `src/sections/LampGlares.h` stands for it, from 20 m on. A boat with lamps needs
  their places there. Look at her from 170 m too, from ahead, abeam and astern.
- Look at each lamp from close by at night, from ahead, abeam and astern, and at the change of levels.
- Every face of a lens needs the hue of its circuit, also the diodes and the reflector that only the first level shows. A
  floodlight with yellowish diodes burned with the white light.
- A boat at anchor shows what a boat at a berth shows (`Motion::manned` is false).
- In Select Boat, use the same night circuits and light positions as at a berth. Fit the lights and the dry
  hull to the moving pose in `BoatShow.cpp`. Run `menu_boats`, check `show_lamps` against the fitted circuits,
  then inspect the waterline, the stern lights and the cabin as the camera passes through.

### Distant lights on buildings and ships

- For every new or revised building and vessel, use the Saltwind yard, Daybreak and Sound Runner
  as the night references. From across the bay a player should be able to pick out a lit building
  or ship by its lights before the shape is clear. Keep distinct points of light and dark gaps.
  Warm windows and passage lights should let the white anchor lights stand out.
- Keep each light at its actual fixture or opening, with the same colour, switch, sector and flash
  timing at every detail level. On a ship the lights move with the hull. At anchor keep the
  all-round whites and cabin lights on and the running sidelights off. Fast to a quay a large ship shows neither: her decks,
  gangway and cargo lights and the quay itself are lit.
- Close up, show the illuminated lens and the light it casts. As the lens shrinks below a pixel,
  fade in a soft screen-facing glow with a small bright core. Use the angular and pixel size
  limits in [shoreLight](shaders/yard.hlsl) for buildings and passenger lights and
  [LampGlares](src/sections/LampGlares.h) for navigation lights. Keep the glow at the source
  as its image grows. Respect walls, decks, the hull, terrain, fog and the horizon.
- Keep distant lights visible when local light pools fade. Batch the glows by building or hull
  and reuse the baked room lighting where available, as in [Ships](#large-ships).
  Leave the local light budget for nearby surfaces. Keep unlit windows and opaque walls dark.
- Compare the same camera by day and at night, alongside, at 170 m and across 0.8–1.2 km of water.
  Check low and high resolutions, a slow pan, zoom and detail transitions for flicker, jumps or
  lights shining through structures. For shore lights inspect `isles_yard_horizon`. For ships
  inspect `isles_traffic` from ahead, abeam and astern and run
  `python3 -B tools/check_traffic_lights.py build/release/checks/isles_traffic` on its 960 × 540 captures.

## Water on the boats

- Every new boat and every rework of an old one goes through the [boat-water skill](.agents/skills/boat-water/SKILL.md): from the names
  of the finishes and the panes in Saltwind to the last look at her in a storm. It says how far a boat has to go, what to measure and in
  which frame, and what in the code still knows only Squall 33. A boat is not finished while water runs through her, stands in her cabin or
  stays away from a finish that lies in the rain.
- When the water learns something new, or a boat gets a stage she did not have, bring that skill up to date in the same change.
- Drops, wet teak and damp vinyl come from one place: `src/sections/BoatWater.h` and `shaders/BoatWater.hlsli`. Never draw drops
  on texture coordinates and never give a boat drops of her own.
- A new or updated boat needs:
  - finishes with names that `boatwater::kind` sorts correctly. Add the new names to the unit test `boat_water`;
  - her half length, middle and waterline in `boatwater::hull`, in metres in the frame of the model;
  - her materials passed through `boatwater::finish`, and her state through `FleetBoat::drench` or `Finishes::pour`;
  - for a surface shader of her own: `QUENCH_SURFACE_LOCAL` and a call of `boatWater`, or `glassWater` for a pane.
- `InstanceDesc::custom` of a boat's finishes and `MaterialDesc::params[2]` belong to the water. Keep readings of instruments
  out of a material that the hull shares.
- Under [passing showers](README.md#passing-showers) each boat carries rain of her own (`Coat::soaked`), packed into the same
  number as the spray. A shader reads both with `boatWet` and never takes `custom.y` as it is. A new route needs her place
  in `wetBoats`. Take her through a shower and look at her before it, in it and two minutes after it.
- Water that runs over a boat is `boatwater::Seas` and `boatSea` in the shader. Squall 33, Angler, Sport Cruiser, Gale 38, Jet 190 and Bowrider have it. The seas ride on the
  heading and the lamp switches in `custom.x` and `custom.w`: read the heading with `sin` and `cos` or `frac`, the switches by bits.
  Another boat needs her wheelhouse or console in `boatwater::cabin` and a call of `boatSea` ahead of `boatWater`. Where a finish
  uses `custom.x` for something else, as the paint and glass that `sand.hlsl` draws do, the seas ride in a free number of `MaterialDesc::params`
  (`Seas::single`) of a material that only the player's boat has. Never `params[3]` of a finish with `waterLight`: the renderer
  writes the light of the waves over it, and Angler's paint stayed dry within 105 m for that reason.
  The white gelcoat (`boatwater::gelcoatCode`) belongs to `sand.hlsl` too, takes the seas from `custom` and learns the house from `finish`.
  Look at each finish of a boat after a sea: that of Jet 190 and Bowrider had been left out and nobody saw it on white.
- The maintainer's rules for that water: clear, with no white in it at all. No line of light is brighter than the dry finish. She
  stays wet for minutes after it. It is thin and quick: thick folds that crawl looked like syrup. The way it runs turns gently round a tube or an edge. The first draft had one fixed direction for each side of the boat, and the break
  between them was rejected, as were long streaks like a stretched texture. So its pattern lives in space, not on faces.
  Judge it at two scales: close by at rest with `sea_over`, and from six metres in a storm. What looked right close by was
  invisible from there.
- Rain on a boat goes by the roof that is over her now (`rainOpen` in the shader, in place of the engine's memory of a place in the
  world). With that memory a boat under way got drops, gloss and snow in her wheelhouse, which no picture at a berth shows. So look into
  every cabin under way in rain, from both helm views. A finish inside that the engine's own shader draws goes through `boatwater::sheltered`.
- Look at her wet from half a metre: on the side, over a rounded edge, on steel, on glass from both sides, on teak and cushions.
  Then in rain, under her roof, at night and heeled. The dials stay dry.
- Look at running water from ahead, abeam, astern and along the tubes, from both sides. Seen at a shallow angle its small folds glittered
  on the black collar like frost, so `foldsSeen` flattens them there. `wetglass.hlsl` does the same on glass seen from outside, which
  broke up into black and white lines. Look at the glass from 6, 12, 18 and 22 m too.
- Run boat_water and water_drops.

## Water on a windscreen

- Water that runs, and the wipers that clear it, come from `src/sections/WetPane.h`, `ScreenWipers.h`, `WetGlass.h` and
  `shaders/wetglass.hlsl`. Squall 33, Angler, Sport Cruiser and Gale 38 have them, Jet 190 and Bowrider the water without wipers. Another boat needs a table of her own in `src/sections/BoatGlass.h`,
  in the frame of the boat and in metres:
  - the outline of each pane on its outer face, and the part that its black print leaves clear;
  - per wiper the shaft, the pin of the link, the reach of the arms, both ends of the sweep and the rubber along the blade;
  - each arm, link and blade as a member of its own.
- A curved screen keeps its curve. `BentGlass.h` lays a chart in metres over it, `ExpressScreen.h` has the glass and the wipers of Sport
  Cruiser and repeats Saltwind's `Library/express_motion.py`. Change both together, `express_screen` compares them. Panes seen from
  their inner side are drawn first, or the far windows show through the near glass as pale patches.
- A screen with a gate is three panes (`BoatGlass::open`): the gate, and a wing to each side that `BentGlass::strip` rolls out from the ribs in
  `OpenScreen.h`. The ribs repeat the exported glass, `open_screen` compares them at every level. The water on the gate stays on it through the
  swing, and an open gate lets seas and flying drops through (`Seas::gate`, `Shelter::gate`). Look at such a boat closed, half way and open, from the
  wheel, from above and from ahead, with a sea at each, and at Jet 190 under her top.
- Side windows without wipers belong to the same water (`SideGlass.h`): the outline of each pane, and `Air::runoff` for what the roof
  sheds. Never paint running water on a pane in a surface shader. The temporal filter does not know that it moves and smears it into
  flat ribbons, which the maintainer rejected. `WetGlass` draws after that filter.
- A roof that stands out over a pane keeps the rain off it (`BoatGlass::Pane::eave`). Then it sheds nothing onto the glass either. Look at
  Angler at rest, at 8 and at 30 knots: the edge of the wet glass climbs with her speed.
- Let the runoff come in portions at changing places. From fixed places it stood on the glass like wires.
- A blow sends one broken fan across the front of all six boats (`GlassSurge.h`). Give each forward pane its
  `still` point, including an unwiped vent. List the side panes on each side from bow to stern and set
  `Pane::side` to -1 for port or +1 for starboard. A wing with a turn keeps one chart. Its `corner` rib divides
  the two readings. Pass the gate in its actual pose. The fan starts at the sill only once, even across a rail.
  Run `water_glass_fleet`, `water_glass_crosswind`, `water_glass_lagoon`, `isles_glass_surge` and `isles_glass_storm`. Check the
  approach of the crest, the gaps between its tongues and how the side windows clear in both beam winds.
- A member whose pane `WetGlass` draws gets a negative `custom.z`. Its frame and latch then stay wet and its pane stays bare.
- The wipers of Gale 38 repeat Saltwind's `Library/pilot_wiper_motion.py`. `wet_pane` compares them with `pilot-boat-wipers.json` and her windows
  with the model. Look at her from both helms: the glass of the flybridge is open to the sky (`Pane::exposes`).
- The Cay 172 has no wipers, and none are to be fitted. The slipstream clears her glass (`CayGlass.h`). Her panes are cut out of the exported model by
  `tools/assets/cay_glass.py`: run it after every new export, `cay_glass` compares them at each level. The state of her water rides under the
  readings of her panel (`CayDials::wet`, `CayWet.hlsli`), so a shader that reads `custom` of an `aircraft/` material goes through `cayKnots` and `cayMinutes`.
- The maintainer's rules for rain in flight: it smears at speed, it ends as she comes out of the clouds, most drops slide off and a few stay for a good
  while before they dry. Streams from the mooring that stood in the wind of the flight looked like short sticks: they break up (`Air::flies`).
  The faster she flies the more the drops spread over the glass, the fewer they are and the less one sees of them (`Air::thins`, `CayGlass::thins`): clear drops at
  60 knots, faint traces from 100 on. Judge it in level flight, since she loses speed as soon as the nose comes up.
  What belongs to the flight sits behind `flies`, `draws`, `thins` and `fastest`, so the water of the boats stays the same to the last drop.
  Look at her at the mooring, just after the start, at 60, 80 and 100 knots, through the side window, in a cloud and above it. Run `cay_glass` and `isles_cay_rain`.
- All boats share one drive with its speeds and its rest, so one set of wiper sounds serves them. Keep it so.
  Use one moving source at the middle of the blades (`WiperSound.h`). Follow `ScreenWipers::phase` and take the water from
  the wiped panes after their job finishes. Check both speeds, interval, parking, pause, a change of helm and distance
  with `wiper_sound` and `water_wiper_sound`. Listen from behind the glass and outside, wet and dry.
- One motion moves the blades and clears the glass. Never clear it by a mask or a timer.
- A dry blade on dry glass leaves no track. Only the water carried by each part of the blade can leave one, even after
  the rain stops. Check `glass_bare` during the stroke and at park in `water_wiper_sound`.
- The blade leaves a clear strip also while a sea still pours over the glass (`WetPane::closes`). When the strip filled up at once,
  the maintainer saw wipers that pass and take nothing away.
- A sea leaves the glass by itself, wipers or not (`WetPane::drain`). The maintainer rejected a pane that stayed flooded until the
  blade came. Keep each share that moves on bounded: an open one made a grid of full and empty cells.
- Every kind of water on the glass has a place on it, a sea over the bow too (`Cell::film`), so that the blade takes it. One level
  for the whole pane closed again behind the blade, and the maintainer saw a wiper that did not wipe.
- The maintainer's rules for the picture: water runs in streams, not in drops only. Along each side of the wiped field stands
  a rivulet in one piece that stays from stroke to stroke. A chain of beads there was rejected.
  The streams run side by side and seldom meet. A net of them, like the arms of a delta, was rejected too.
- The speed decides where the water goes. Slow ahead it runs down. Fast ahead the larger drops run up and out from the middle of the
  front with short tails, the faster the nearer to its edge, and the finest stay. Another boat needs the place where the air parts and
  the size of her front (`ScreenWipers::parts`, `front`). Look at 5, 20, 30 and 45 knots.
- The water adds up: what lands is on the glass, has run off or has dried. `wet_pane` checks that, and that no stream runs in a circle.
- A stream hands on no more than a third of its water in a tick. With more, full and empty pieces take turns and it looks like a spring.
- Run wet_pane, water_wipers, water_squall, water_squall_touch, water_angler_wiper, water_angler_touch, water_pilot_wiper, water_pilot_touch, water_express_wiper, water_express_touch and
  water_open_screens, with the unit tests express_screen and open_screen.
- What cannot be seen may not cost anything. Surfaces that never discard take `shaders/SolidEntries.hlsli`, or the prepass shades the
  water behind the boat's own walls. After a change compare the frame time in a storm from the wheel and from astern.
- Look at it from the driver's eyes in rain at rest, in a storm under way, through a blow, at night and from chase, also between
  two strokes and right behind the blade. Nothing of it may show on the black print, the dash or the pillars.

## Preparing boats for rain and wipers

Prepare new and updated boats in Saltwind before export. A boat can ship with
[the shared water system](#water-on-the-boats) ahead of the [runoff and wiper work](plan.md#later).

- Identify the exposed finishes, the dry interior, roofs and overhangs from photographs. Preserve the edges
  that steer or shed water, including seals, gutters and drip rails where fitted. Keep glass, trim and
  instrument covers distinguishable in the export. Leave drops, streaks and wiped areas out of the textures.
- Give each pane a stable name, a separate glass surface and a known outside face. Keep its outline at the
  seal, curvature, outward normals and local frame in metres consistent across all four detail levels.
  Record which parts shelter it and where water can leave its lower edge. Use the same pane identity
  from the cockpit and from outside.
- Give opening panes and sliding roofs their own moving members. Preserve the hinge or rail and the
  transform from the pane to the boat through export. The water follows the pane as it moves. Check
  [windscreen gates](#windscreen-gates) and roof openings through their full travel.
- **Where wipers are fitted**, use the maker's drawings and manual. Record which pane each blade serves,
  spindle positions and axes, link lengths, blade length, park position and sweep limits. Keep the arms,
  links and blades independently movable, with the rubber contact edge located in the blade's frame.
  Include the faces hidden at park that become visible during a stroke. Keep the mount fixed to its support.
- Where fitted, describe the linkage once in Saltwind for the generator, inspection and game. Preserve
  the pane names, joints and motion data in the game export. Use the same blade path for animation and
  clearing. Inspect the exported pivots and contact edge at park, mid-stroke and both
  limits at every level. Through the whole sweep the rubber must follow the curved glass and the arms must
  clear the frame, fittings and one another. Mark estimated dimensions in the devlog beside the references.
- **Before accepting the model**, follow the [boat-water skill](.agents/skills/boat-water/SKILL.md) and run `boat_water` and `water_drops`. Check the wet glass from both helm
  views and outside, with openings closed, partly open and fully open where fitted. Check shelter, scale
  and alignment through level changes. Check the sweep in Saltwind first, then compare the cleared track with
  the moving rubber edge in the game.

## Free cruise HUD

- Use the [same console](src/sections/HelmConsole.cpp) for boats, Cay 172 and Fastback GT in Free cruise.
  Keep Strategy and Last Light separate. Use the menu's `MenuGlass` for panels and its Off/On controls for
  HUD view and map layers. Share the full-screen `MenuChart` with Select Scene. At sea a click sets a waypoint.
  It must leave the craft and departure point in place.
- Fit **Full**, **Compact** and **Minimal** to the safe area in both orientations. F2 cycles them.
  The lower instruments open **HUD view** even with touch controls hidden. Keep **Boat labels**
  (name, line and distance), **Waypoint**, **Radar** and **Chart** independent. The small displays run
  with the game. Stop time and camera input in the enlarged views and HUD view. Back returns to the helm.
- Supply the actual [readings](src/sections/HelmMeters.h) for each craft. Match the RPM bars to the
  installed engines in port, centre and starboard order. Use depth and helm position. Fuel use is not modelled.
  Keep warnings visible as space shrinks. On Cay 172 keep RPM and flaps to the left of the
  flight instruments and power to the right in one row. Check the horizon in a bank, tap
  the side readings to open HUD view and check clearance from Systems and the touch controls.
- Add fitted equipment to `WaterSection::equipment`. M or the sliders icon opens **Systems**.
  Start folded and keep the desktop button just above the chart, aligned with its right edge.
  In a scenario open it with `click @hud_systems` or `touch @hud_systems` before using its rows.
  Keep the wheel or flight stick and the throttle handle independent. A grab near the edge
  of the handle must preserve the power setting until the finger moves.
  Check Fleet at the top left in the home lagoon. At the top right, open Quick actions before
  switching cameras or opening the pause menu. Use `@hud_quick` in touch scenarios.
- Use the site's UI Kit catalogue for interface icons. Use [kit::draw](src/sections/KitIcons.h)
  and check the [export](tools/assets/import_ui_kit.py) with
  `python3 -B tools/assets/import_ui_kit.py ../cruiser-site --check`. Keep the game build independent
  of the site checkout. Keep Fleet's individual craft profiles separate from interface symbols.
- Inspect `water_hud`, `water_hud_portrait`, `water_hud_navigation`, `water_hud_labels`, `water_hud_touch`
  and `water_hud_touch_portrait`. Try chart pan, zoom, layers, setting and clearing a waypoint,
  and closing each overlay without opening pause. After a shared map control changes, also run
  `menu_map`, `menu_layers`, `menu_touch` and `menu_touch_landscape`.
- Run `isles_helm_chart` for the live Great Bay chart. Keep the shoreline in view from the middle
  of the bay and recover the harbour scale alongside. Check the marks, the scale bar and a waypoint
  on the way in. The radar uses the same soundings and keeps its 300 m range at every chart scale.

## Boat horns

- Free cruise uses Saltwind's [marine horns](assets_src/sounds/CREDITS.md#marine-horns) for ten boats.
  Spark 90 has none. Keep the live generator, profiles and noise seeds in step with Saltwind.
  Refresh with `tools/assets/import_marine_horns.py` and compare with
  `python3 -B tools/assets/import_marine_horns.py ../saltmarsh/Library --check`.
  New or revised sounds still need [approval](#sound-approval).
- Match the route in [MarineHorn.h](src/sections/MarineHorn.h). Keep one voice through a quick repeat
  so the horn can still be ringing. Stop it on pause and on a change of craft. Volume, audible range
  and cabin attenuation are estimates.
- The generator stays dry. All that the scene does to the sound is in [HornField.h](src/sections/HornField.h): one arrival per way,
  with its own travel time, side and loss of brilliance. The maintainer found the horn flat and apart from the game when it stood in
  the driver's eye without a distance or an echo, and approved this one. Never put a finished reverb or a recorded echo over it.
- A new boat needs her row in `MarineHorn::mount`: the mouth of the trumpet and half her width at the helm, measured on her model in the
  frame of `m_boat.transform`. Six rows are estimates until Saltwind builds a horn there. Check the switch at each helm too.
- A ship at anchor or a building with a tall upright face near the water goes into `Yard::soundWalls`. New land needs its height
  and the share that it returns in `WaterSection::hornGround`, which may not ask the sea floor for new sectors.
- Hold J, D-pad down or **Systems → Horn**. On a boat with a horn, hold the right stick button
  with D-pad up or down for chase zoom. Releasing either button first must leave horn and wipers alone.
  Run `marine_horn`, `water_horn` and both `water_hud_touch` orientations. Listen to a tap, a long blast
  and quick repeats at each helm, from chase and at a distance. Compare Gale 38's two helms, a wooded shore,
  the side of the anchored ferry and the open sea. `--audio-capture` records a run without playing it.

## Cay 172 wings and turbulence

- Keep all four Saltwind exports on the same 57 joints. After a refresh, run
  `python3 -B tools/assets/rig_cay.py` and `python3 -B tools/assets/cay_glass.py --check`.
  Match the span and fittings in `rig_cay.py` to `CayWings.h`. Keep the lift struts and flaps fixed
  as the wing bends. Rotate each aileron on its own hinge before bending it with the skin.
  Fit the lights, water contact points and vapour to the loaded wing.
- After changes to Quench's clouds compare `FlightCloud.h` with `cloudFoot`, `cloudStood` and `heapsAt`.
  Check clear gaps between moving clouds, shower towers and the top of a closed deck. Gusts affect
  the flight model. The pilot feels that same motion through the seat.
- Use the local gust on each wing for the brief motion of its tip. Keep the averaged lift for roll.
  Start each trail at `CayWings::tip` and take its strength from `loaded` so it stays steady as the
  wing springs back. Check the tips from chase in cloud and after a pull in clear air.
- Use both wing gusts for [Cay 172 airframe sound](src/sections/CayAirframeSound.h).
  Keep the approved `cay-172-airframe/Light.wav` at its original level and overlap the
  passages during sustained turbulence. Listen from chase and both cockpit views,
  through a pause and above cloud. Check `plane_rattle_playing` in `isles_cay_wings`.
- Keep condensation in two thin ribbons at the wingtips. A firm pull can leave them in clear air.
  Check both sides in a roll, their fade after unloading, pause and reset. Leave the exhaust clear.
  Run `cay_float_rig`, `cay_flight_physics`, `flight_cloud`, `isles_cay_wings`, `water_skim`,
  `water_cabin` and `strategy_cay_lod`. Inspect the aircraft from behind, abeam and from the cockpit.

## Onboard cameras

- Each helm has two onboard views in Free cruise. From chase, V cycles
  through the driver's eyes and the overview at each helm, then back to chase.
  Use `HelmViews` for the sequence. Gale 38 goes through the wheelhouse pair
  before the flybridge pair. C goes directly to chase. Keep the same cycle
  on the gamepad and in **Quick actions → Change camera** on a phone.
- The first view is the driver's eyes, always behind the actual wheel, bars
  or tiller, never on the centreline of a boat with an offset helm. Sit close
  enough to read the main instruments while looking ahead. It moves with the
  deck: use `DeckCamera` with its response to acceleration, waves and turns,
  sampling motion at the driver's own position (`riderMount`).
- Every view through someone's eyes uses the same field of view,
  `DeckCamera::eyeFov`, including the Cay 172 pilot. Do not widen it to fit
  more instruments. It should feel like standing on deck.
- The second view is the overview, always on the centreline, further aft and
  a little higher, with the controls and the course ahead in the frame
  (`riderOverview`). Keep it steady relative to the deck, with no residual
  head sway.
- Cay 172 follows the same cycle. `PilotHead.h` carries the pilot on the springs of `DeckCamera`, and the overview stands
  between the front seats. A pull or a steep turn may not sink the head so far that the glare shield hides the horizon.
  Check the take-off run, a climb and a steep turn each way with `water_cabin`.
- Thunder has no cabin in its model. It keeps one camera on the roof.
- Check both views at idle, under power and in a turn. Look to either
  side, return to chase and switch boats. Check that the windscreen frame,
  seats and roof stay clear of the eye and the panel remains legible.
  Run water_seats, water_dials, water_instruments and water_jet_helm.
  At multiple stations also check the switch under way, the enclosed and
  open sound mixes, and dry soles from both pairs of views. For Gale 38 run
  water_pilot_views, water_pilot_console, water_pilot_sound, water_pilot_surfaces,
  isles_pilot and isles_pilot_rain. Look back through the side windows at
  the soles during the immersion test. At the landing, look for spray through
  the glass and keep the panel and soles clear. Compare the matched frames with
  `python3 -B tools/check_pilot_water.py build/release/checks/water_pilot_surfaces --landing build/release/checks/isles_pilot`.

## Folding tops

- A top that folds needs its bows, props and canvas as separate members of
  the Saltwind model, with a pin for each hinge, and one motion file that
  the generator, the inspection and the game share. Jet 190's is
  `Library/bimini_motion.py`, `src/sections/BiminiTop.h` repeats it.
  Change both together, `bimini_top` compares them.
- Bind each vertex of the canvas to one row. Blending two rows cuts
  across the roll.
- Look at it furled, on the way and set up, from outside and through both
  helm views, at rest, under power and in a turn. The bows, the roll and
  the canvas stay clear of the tower, the glass and the driver's eyes.
- The sound is one recording for each way, cut to the seven seconds of the
  motion (`BiminiSound.h`, Saltwind's `Library/sounds/jet-190-top`). When
  the motion changes, cut the recordings again. Synthesised cloth was tried
  and rejected.
- Model the cloth from photographs of sewn marine acrylic: panels with
  double-stitched seams, turned hems in its own colour, folds from the bows.
  No dark webbing along the edges.
- Run bimini_top, water_bimini, water_bimini_touch and water_bimini_fleet.

## Squall 33 roof hatch

- Keep the lid and bar in `RoofHatch` in step with Saltwind's `Library/hatch_motion.py`. The two approved clips in
  `squall-33-hatch` cover 3.2 s of motion and 0.2 s of decay. If the motion changes, retime both clips and get approval.
- `RoofHatchSound` follows the moving lid. Listen for the open stops at 2.47 s, the firmer landing at 2.32 s on closing
  and the final clicks. Reverse on the rails, pause and change boats. Resuming must not replay the release.
  Run `rib`, `water_hatch_sound`, `water_squall` and `water_squall_touch`.

## Windscreen gates

- A centre pane that opens needs in Saltwind: the pane as a member of its own with its frame, gasket, keepers and hinge
  leaves, each latch on a joint of its own, and buffers and a catch where the pane comes to rest. Bowrider's is
  `bowrider-gate`, Jet 190's `jet-190-gate`. One motion file serves the generator, the inspection and the game: Saltwind's
  `Library/gate_motion.py`, which `src/sections/ScreenGate.h` repeats. The motion is common, the ends of the posts belong
  to each boat. Change both together, `screen_gate` compares them.
- A boat with one thing to open has it on G, gamepad X and its row in **Systems**. On Jet 190 those
  controls open **Bimini top**, so her **Windscreen gate** has H, RB and a separate row.
- After any change to the screen, the consoles or the helm run Saltwind's `Library/gate_check.py`. It swings the gate
  through its way at every level, lists each contact and measures the distance to a folding top. Export with `tools/assets/import_vessels.py`, whose
  `bind_gate` ties the pane and the latches to their joints.
- The manuals want the gate secured under way. Show it in the HUD and do not enforce it: nothing on a real boat does.
- Look at it closed, half way and open from the bow, from the cockpit, through both helm views, under power, wet and at
  night. The parked boats that share the model stay closed.
- The sound is one recording for each way, cut to the four seconds and the marks of the motion (`ScreenGateSound.h`, Saltwind's
  `Library/sounds/bowrider-gate`). When the motion changes, cut the recordings again: `screen_gate` compares the clicks.
- Run screen_gate, water_gate, water_gate_touch, water_gate_fleet and water_gate_sound, for the Jet 190 also water_jet_gate,
  water_jet_gate_touch, water_jet_gate_sound and the runs of her top.

## Behaviour of real equipment

- How an engine, a drive, a sail or an instrument behaves comes from the manufacturers' manuals, as its shape does: its
  limits, cut-outs, alarms and what it does by itself. Read them before writing the rule. Link the pages in the devlog.
- Do not invent a limit to suit the game. The outboards once switched off at 40° of tilt, which no manual describes.
- Where the game has to simplify, say so to the maintainer at once, and mark it as a simplification or an estimate in
  the code and in README.md.
- A change of behaviour goes to the boats that have the function already. A new mechanism for another boat is a task of
  its own. Ask first.

## Outboard tilt

- The outboards of Angler, Bowrider and Squall 33 trim and tilt. The motion of the first two is one file that the generators, the
  inspection and the game share: Saltwind's `Library/tilt_motion.py`, which `src/sections/OutboardTilt.h` repeats.
  Change both together. The unit test `outboard_tilt` checks the game's side.
- A boat whose engines tilt needs in Saltwind:
  - a tilt tube, clamp brackets that stay on the transom, and a swivel bracket, an upright ram and trim rods, each on a
    joint of its own (`*-tilt`). Follow the drawings of an owner's manual;
  - a rigging sleeve with its place along the hose in the UVs (`*-harness`). It bends and keeps its length;
  - a transom low enough and a splash well long enough for the cowl to come down into. The hull sets the upper limit:
    64° on Angler, 62° on Bowrider;
  - all of it at four levels, posed on the lower stop.
- After any change to a stern, cowl, bracket or sleeve run Saltwind's `Library/tilt_check.py` for both boats. It turns
  the engines through the whole range with the wheel amidships and hard over and lists every contact with the hull and
  between the engines. Squall 33 has `Library/saltwind400_motion.py` and `Library/squall_check.py`, which `src/sections/Rib.h`
  repeats.
- Export with `tools/assets/import_vessels.py`. `rig_vessels.py` binds the brackets and the sleeves to their joints.
- No angle switches an engine off. Up to 20° it gives full power, beyond that it runs slowly (a fifth from 25°). A lever
  held ahead or astern stops the way up at 20°, and the thrust of a propeller in the water brings raised engines back
  down to it, as on a Mercury.
- Above the trim range a running outboard with its propeller completely clear stays at idle in both directions.
  This is a game simplification. Check immersion per propeller, preserve the lever input through lowering and keep
  the raised idle and the transition at the surface. In running trim keep the rise in revs on a wave.
  Run `water_raised_throttle`, `water_bowrider_sound` and `water_dry_prop`.
- At idle a propeller in the air turns slowly along with the gears (`IdleWater::drag`), on every boat whose engines come out
  of the water. A new one gets it with `hasOutboards`. Keep it out of the thrust, the sound and the wash. Run `water_raised_idle`.
- An intake in the air means no cooling water: the alarm after 15 seconds, and 20 seconds later the engine stops, as on a
  Honda (`OutboardCooling.h`). It starts again in the water, or in the air with the key, where a hot engine has only the
  20 seconds. Each engine of Angler has its own state.
- Thrust, the jet, the foam and the spray end as soon as a propeller is out of the water, whatever the angle.
- Look at both boats from astern, from the side and from the cockpit, on the way up and down, with the wheel hard over,
  and at a mooring. The engines stay as they were left when the player changes boats.
- Run outboard_tilt, water_tilt, water_tilt_shallows, water_tilt_bowrider, water_tilt_fleet and water_tilt_touch, then
  water_outboard and water_planing for the engines left down.
- Keep each pump at the fixed pin of its ram and its water sound at the moving propeller. A new installation needs
  the matching Saltwind clips in `assets_src/sounds/outboard-tilt`, their credits, the engine positions and the
  pickup and relief timings in `OutboardSound.h`. Share the speed change with `OutboardTilt` and the immersion
  with `driveImmersion`. The middle engine of Angler sits deeper than the other two.
- Keep the tilt splash audible at rest and at very low speed, then fade it as hull flow builds ahead or astern.
  Keep the pump audible. Check that slowing down mid-stroke never replays a crossing.
- The pumps lie some 7 dB below a lowered Bowrider at idle at her wheel. The maintainer set that level by ear, lifting with
  the engines off and comparing with the starter. The splash follows the pumps. Compare the loudness in a capture
  (`--audio-capture`) after a change to any of them.
- Run `outboard_sound` and `water_tilt_sound`. Listen through a release, a reversal at the surface and both stops.
  Check for silence on pause and after changing boats. The cooling water alarm is still visual only.

### Sport Cruiser trim pumps

- Keep one pump per stern drive inside the transom, fixed to the hull under the aft platform.
  Check `TwinDrive::trimPump` against the hull at all four levels after a stern change. The height
  and setback are estimates until Saltwind supplies the pump mounts.
- Import the eight approved mono parts from [Saltwind](assets_src/sounds/CREDITS.md#sport-cruiser-trim-pumps).
  Select by direction, with contact 210 ms into each End clip. Use Stop on early release.
  The running range has no fast tilt or propeller splash. Keep Squall 33 on her outboard clips
  even though she also has two pumps.
- Use `TrimPump.h` for the sound through the deck at both helm views and through the hull outside.
  Run `outboard_sound`, `water_tilt_sound` and `water_trim`. Listen with the diesels off and at idle.
  Switch cameras mid-stroke without restarting the pumps and check both stops and a short press.
- The pumps are shut in with the diesels and stay well under them: at the wheel some 9 dB below both engines at idle.
  The maintainer approved that level by ear. Compare the loudness in a capture after a change to either.

## Propulsion and running trim on a new boat

- Before importing a powered boat, identify the installation in Saltwind and check the maker's manual.
  Record the number of drives, their gear and steering, the datum for zero degrees, the running range and
  any separate beach and transport ranges. Keep fixed shafts fixed. A waterjet needs its own nozzle and
  reversing gate behaviour. Never give it outboard trim by default.
- In every LOD locate each pivot, steering axis, shaft centre, blade radius, water intake and exhaust outlet.
  On a stern drive the shield stays on the transom. Both counter-rotating propellers travel with the leg.
  Use the same transform for rendering, immersion, thrust, sound and wash. Convert the waterline datum to
  the rigid body origin after the rotation. Keep the port, centre and starboard indices in the same order.
- Apply the immersed thrust at each hub with its vertical component and moment about the centre of mass.
  Resolve steering once. One drive clearing the water must leave the others working. In a planing hull
  couple the change of pitch to support, wetted area and drag through water. See `PlaningTrim.h` and the
  two paths in `WaterSection::drive` and `FleetBoat::tiltThrust`. Retain the hull's level-shaft calibration.
  Never add planing lift while stopped, backing or airborne. Mark estimates in the code and README.
- Every powered boat that planes gets a running curve of her own before she ships. `BoatDynamics` alone gives her one angle for
  all speeds: she reaches her speed and lies flat, as Angler, Jet 190 and Spark 90 did. The bow has to climb over the hump, also
  at a held throttle, come down at speed and stay some 2 to 4 degrees up. Add a row to `RunningTrim.h` and her limits to
  `tests/RunningTrimTests.cpp`, which fails for a boat without them. Thunder stays flat by the maintainer's decision.
  The [running-trim skill](.agents/skills/running-trim/SKILL.md) has the order of work, a calculator of the angle to aim at and the edges to try.
- After any change of mass, hull, thrust or running angle run `running_trim` and compare with the old code at full throttle from rest
  with the engines at the very end of their range, in head and following seas, at full lock and with the throttle cut. A boat
  that is right in calm water with the engines down can still go over backwards with them out.
- Use E/Q, RB/LB and the up/down arrows in **Systems → Trim** or **Tilt** for a powered trim switch in Free cruise.
  Show each make as its own instrument does.
  The stern drives of Sport Cruiser show the signed angle from level in degrees, as Volvo Penta's. Outboards read
  `OutboardTilt::gauge`, the scale of Mercury's gauges: 0 right down, 10 at the end of the trim range, 25 at the upper
  stop, on screen and on the displays at the helm. No degrees and nothing below zero.
  Preserve the setting at the mooring and keep roof, ignition and camera controls clear of the trim arrows.
- Waves cost a hull on `BoatDynamics` no speed. At full throttle into a storm she then leaps from crest to crest, which the maintainer rejected on
  Gale 38. `PilotDrive::seaway` takes the way off her that Savitsky and Brown measured, against the waves only. `pilot_trial` checks the speed
  against and with three wind seas. Give another boat this only when the maintainer asks, with her own fit and the same check.
- Extend `water_trim` for each new trim installation. Compare identical throttle runs in calm water, from rest
  through the hump to steady planing. Check speed, pitch, lift and drag at different angles, the stops,
  neutral and restart. Inspect the legs and wash from the side, astern and below while steering.
  Run `running_trim`, `planing_trim`, `water_planing`, `water_drives` and the applicable tilt, helm and touch scenarios.
  For Sport Cruiser include `water_express` and `water_roof_touch`.

## Wind on the hulls

- The wind on the hull of every boat is `src/sections/HullWind.h`: one load for the fleet and a row of measured areas per boat. Follow
  the [boat-wind skill](.agents/skills/boat-wind/SKILL.md). Never give a boat a wind force of her own, and never animate the swing at anchor.
- A new boat needs her row, also when she has no anchor yet. So does an old one whose outline above the water changes: a new
  wheelhouse, hardtop, flybridge or engines. Measure her with `tools/assets/windage.py`. `--check` compares the rows with the models.
- At anchor the wind always acts. Otherwise it follows **Boat drift**, which is off at first by the maintainer's choice. Strategy and the
  rescue stay without it. `WaterSection::windCarries` decides, nothing else does.
- The load counts only what the wind adds to still air. In calm weather no speed, running angle or heel may change.
- A boat that the player leaves out on the water swings on `src/sections/AtAnchor.h`: the plane of the water only, with the same `BoatDynamics` and
  `HullWind`. Never give her a second drag or wind model, `hull_wind_left` compares her with the full one. Her mooring in `m_moorings` follows her, so ask it
  for her place. She lies still at her home berth, alongside and where there is no room.
- Look at a boat that was left: from the next boat, at the change of helm both ways, beside a quay and with another boat close by. She may not jump.
- Bowrider, Sport Cruiser and the yacht hang on a rail across, which `keelHolds` loosens as they lose their way. A new boat goes on `BoatDynamics`.
- Take the wind through `windAt` 10 m above the water and let `HullWind::reaching` bring it down to her side. The profile of Quench is
  that of a meadow and leaves too little wind down there.
- Look at a boat with an anchor for some minutes in a breeze and in a gale: she comes round, sheers, and the anchor holds. Look at the others adrift, then
  take the wheel again without a jerk. Run `hull_wind`, `hull_wind_anchor`, `hull_wind_left`, `water_wind`,
  `isles_left_at_anchor` and, with an anchor, `anchor_gear` and `water_anchor`.

## Stern waves and wash

- On a new or updated planing hull, locate the lower edge where the water leaves the running bottom in
  every exported level. Use that point in `FleetBoat::transomEdge`. On Jet 190 it is the aft edge of the
  ride plate. Check water contact at both sides in a turn and at the intake from below.
- In `DriveWash`, `WashPlume` and `WashStreams`, follow the moving nozzle centre, its bore and direction
  or each immersed propeller hub and its axis. Look along the stream at both steering stops. The jet fills
  the opening and meets the water downstream. A dry propeller stops adding wash. Look from above at an angle too:
  the wash starts at the propeller, not on the surface over it.
- Give the wake the real depth of the keel (`WakeDesc::draft`): the hull presses that much water aside. Quench brings
  in the wake of a boat on the plane by the speed for her length.
- Compare photographs and moving views from astern, abeam and overhead. Behind the hollow the sides meet in one ridge
  that parts into two crests. Watch them spread, the pattern from hull impacts and the bubbles left on the old
  course after a turn and a throttle cut. Look again at 8 to 10 knots: no ditch may run along behind a slow boat.
  Run `drive_wash`, `water_wash`, `water_transom`, `water_drives` and `water_planing`.

## Water off the bow under way

- The sheet along her shoulders is `BowFan.h` and `shaders/bowfan.hlsl`, for every boat that the player drives. Its foot follows the
  waterline of the moment through `BowShelter::stemAt` and `breadth`, which repeat the shapes in `shaders/bowwater.hlsl`. Change them together.
  With a foot fitted for the plane alone the water came out through the belting and the side deck of Gale 38 whenever her bow dived.
- A new boat needs her measures in `WaterSection::shelter()`, and `shoulder` and `crest` where the sheet stands off her side or too high.
- The maintainer saw at once where water passed through the hull or left it in the wrong place. Do not bring back a closed white dome
  beside her, a hard shadow of the boat across it or a white bar over the pit that a blow leaves.
- What is in the air presses nothing. `bowPress` takes the wave off a bow that has left the sea. Without a dry transom Quench takes a hull
  for one that floats and presses her whole draught aside, so `setTransom` hands it a sliver of an edge while the stern flies.
  Without that a hill of water a metre high grew under the leaping boat.
  Nor may it change its mind within one length of the boat: a stern that dug into a wave for half a second let a hill of water come up
  through the foredeck of Gale 38. `DryTransom.h` lets a dry transom fill over seconds. Look down on the foredeck through a whole ride
  into a storm, with `set stand`.
- Film a run in a storm and in the sun: from both bows, from above and from abeam, through two dives and a leap. Then look at the other
  boats, and read `bow_press` on each in calm water: it stays as it was on the plane. The switches `bow_fan`, `slam_burst` and
  `bow_water` take one layer away, but only after `set freeze 1`. Run `cockpit_clearance`, `isles_slam`, `water_planing` and `water_wash`.

## Hard landings

- The burst of a landing is `SlamBurst.h` and `shaders/slam.hlsl`, driven by Quench's `HullSlam`. Speed and volume come from
  the blow. Never start it from a timer, the throttle or the state of the sea.
- A new boat needs half her greatest beam in `WaterSection::slamBeam()`, measured on the model. The water starts outside it.
  With a beam too small it flies through the cockpit.
- She also needs her stem, the height of her bow, her glass and her cabin in `WaterSection::shelter()`, measured on the model in the
  frame of the waterline. The box that floats a boat is shorter than she is: with it the water stood in the air ahead of the bow.
  A pack may lie aft of her body, that of Squall 33 by 0.74 m (`RibFrame::aft`). Look for drops under the ceiling after a blow.
- The water over the bow is `BowWater.h` and `shaders/bowwater.hlsl`. It consists of single drops on true paths and starts at the hull.
  Rejected: smooth white bands and domes, water that begins away from the boat, round balls of mist, drops like snowflakes, grey balls
  in front of white water, drops painted white in the sun and grey in a storm. A drop is clear and shows what is behind it. Only
  the finest froth that has just torn off the bow is white, as white as the foam on the waves beside it. Judge it on Spark 90 and,
  with the bow some metres away, on Jet 190 in the great bay.
  A blow that throws tens of litres at a time has a body (`Puff::heavy`): denser froth that lasts longer. Large clear lumps looked like glass beads.
  Look at a blow from the driver's eyes frame by frame, from abeam and from ahead, and into the cabin for drops inside.
- What wets the boat has to be seen in the air first. The maintainer asked where the wave was that flooded her: half a tonne of
  water had come over the bow as a thin scatter of drops. The glass, the house and the spray get wet at the same moment. Film a
  blow with the bow in the picture.
- The blow runs from the bow aft and weakens on the way. The two sides differ.
- Judge it beside the photographs in the [devlog](devlog/2026-12-29.md). Rejected so far: a dark grey root, milk without
  edges, combed strands, a dotted pattern in the late veil. Water in one piece is turquoise at the foot, thrown water is white.
- Look at a drop from ahead, abeam and astern in the first tenth of a second, at its height and as it falls back, then from both
  onboard views, at noon, at dusk and by moonlight, and in medium quality at 960 x 540, where the pattern shows first.
- Measure the frame during a blow with nothing else on the graphics card. Run isles_slam.

## Water against the hull

- For new and updated boats and floatplanes, use the [hull-water-sound skill](.agents/skills/hull-water-sound/SKILL.md)
  and the [sound approval rule](#sound-approval). Fit the contact points on both sides. Choose the hull response from
  mass and construction separately. Compare a heavy hull, a light one and a hollow shell on the same blow.
- In still water listen for faint taps. In chop let local immersion set the rhythm. Fade the entire lapping sound
  as speed through water builds ahead or astern. Keep the steady rush, spray and separate tilt effects.
  Check for pitched bubbles in the stream itself.
- Change boats through Fleet with the engines off in flat water and on waves. Follow the new hull down
  to its waterline without triggering spray or a crest. Keep quiet taps on the mixer clock. Listen at
  selection and as the camera arrives. Rocking in place can wash the sides. Only a boat making
  way has continuous running spray. Check an immediate departure and a real blow during settling.
- A moving hull also takes waves while it stays supported. Use rising water and increasing contact on each
  side for a short knock independent of the lap. Give a landing priority during the onset. Compare a run over
  small waves with the same run in flat water. Check the knocks with the motors running in a closed cabin.
  Increase the transmitted hull sound separately from the airborne spray and the idle taps.
- Use one strike per side per `HullSlam` blow. Keep the hull resonance, breaking spray and falling water distinct.
  Share the return times with the visible sheet through `SlamFlight.h`. On floats use the descent at each wet point
  before the plane settles. Check a single float, a wingtip, takeoff and both gentle and hard landings.
- Listen from chase and both onboard views. An open helm stays outdoors. In a cabin take the hiss off
  the spray and let the blow through the hull stand out from the motors. Follow the actual opening of the roof or hatch. Check mid-travel and a change of craft.
- Listen to a sequence of blows without the engine. Avoid adjacent repeats in each layer. Keep the attack on
  contact. If a hollow hull rings like plastic, compare at matched loudness and change the resonance and decay.
  Turning down the whole strike can hide the problem and lose the weight of the blow.
- Run `wave_contact`, `hull_water_sound`, `water_wave_sound`, `water_running_sound`, `water_audio`, `strategy_audio`
  and `isles_slam`. Listen with engines off, at idle, under way and coasting. Check silence on pause and no repeated impact on resume.

## Ignition and water at idle

- Parked boats start with the engines off in Free cruise. Check the first start in neutral.
  Reserve `set warm_engines 1` for scripted measurements that begin at idle or under way.
- At a boat helm I, the left stick button and the touch switch operate the whole bank. Keep Thunder out of this
  feature. Starting needs neutral only. Raised outboards start too: only their throttle is limited, and without cooling
  water they stop by themselves. The maintainer rejected a key that refused in the air. A manual stop survives a change of boat.
  Leave electric trim, steering, the hull's momentum and any sail forces available with the key off.
- Give each multi-engine boat one `engineStartIntervalMs` in `assets/boats.json`.
  Use `[ms]` for fixed spacing or `[min, max]` for an inclusive range. Start the first
  engine immediately and draw each following gap independently from the same range.
  Use `EngineStartDelay::schedule` once per successful key-on. Check the cranks, audio,
  thrust and idle outlets before and after each press. Cancel pending starts on key-off.
  Keep loop phases separate from starter timing. Run `pilot_drive`, `water_ignition`,
  `water_ignition_touch`, `water_bank_sound`, `water_pilot_sound` and `water_pilot_diesel`.
- In Free cruise use the engine row in [Systems](#free-cruise-hud). Keep `EngineMenu` for Strategy and Last Light.
  Both work the same bank as I. Expose tilt or running trim through `hasTilt` and `tiltReadout` only when fitted.
  Keep the reading, stops and warnings in sync with the drive. Check the folded and open panel at the helm
  and in chase view with `water_engine_menu`, `water_engine_menu_touch` and `water_engine_menu_touch_portrait`.
- Use one spatial generator per motor in `OutboardMotorSound.h`. Bowrider carries one 200 hp inline four,
  Angler three 115 hp inline fours and Squall 33 two 400 hp V8s. Match each new drive to an approved
  Saltwind profile by layout and power. Keep the starter, idle and shutdown at recorded speed.
  Use the individual tachometer crank, load, shaft speed and immersion for the running sound.
  Keep the cranks and idle loops independent after a throttle cut. Leave the 200 hp V6 in Saltwind.
  Verify the export with `python3 -B tools/assets/import_bowrider_sound.py ../saltmarsh/Library --check`.
  Run `bowrider_sound`, `water_bowrider_sound`, `water_bank_sound`, `water_raised_throttle`,
  `water_audio` and `strategy_audio`. Listen from the
  [helm](README.md#listen-to-bowrider) and at the transom through a lift. Boarding or resuming
  a running boat must skip the starter. On shutdown the crank stops at once. Allow 773 ms on Bowrider, 820 ms
  on Angler and 844 ms on Squall 33 for the sound to end. Switch helms in the middle of a shutdown.
  Check full throttle on the water against the manufacturer's range and compare the gauge and firing
  frequency. In `scenarios/bowrider_helm.txt` the 200 reaches about 5500 rpm and 183 Hz after 15 seconds.
  For an interactive test in the great bay use `--isles` with `--bowrider`, `--angler` or `--squall`.
  Leave off `--script` and give the game keyboard focus. A plain launch opens the main menu.
- Use the running crank and the actual submerged outlet for each boil in `IdleWater.h`. Check the exhaust path
  of a new engine against its manual. On a jet use the intake and the nozzle instead. Neutral circulation and
  free propeller rotation must never feed the throttle or the thrust streams.
- At idle the water itself should move a little. Feed short, uneven pulses into the wake solver at
  the wet outlets and let their ripples spread. Leave a short, translucent trail of bubbles from
  each hub to the surface. Quench can show four submerged columns, so use one per drive.
  Ramp up when the engine starts. Keep froth faint and confined to the stronger pulses. At shutdown,
  stop adding bubbles and let the last ones fade. Compare a stopped engine, startup, a long idle and
  shutdown in calm water at the same camera angle. Check that the trails stay separate and that
  no solid patch appears or disappears with the key.
- Size per-drive state and effect sources for the full bank before adding a boat with more engines.
  In particular check `EngineRevs::most`, `OutboardSound` voices, `IdleWater::sources`, propeller phases,
  cooling, wash streams, tachometers and positional sound emitters. Test all engines at once and one dry
  drive among wet ones. Check each hub separately with the others still running. With the key off check for zero torque, RPM
  and new bubbles, then silence after any shutdown clip. Foam already in the water can drift away. Check a restart in neutral,
  an attempted start in gear and a return from another helm.
- Run `water_idle`, `water_ignition`, `water_ignition_touch` and `water_drives`. Inspect the water from above
  and below, the lifted legs, the dead engines, the gauges, a restart and the change to the powered wake.

## Gear that moves with the boat

- **Soles under the waterline** need a dry cut in `CockpitWater.h`, checked against the model by `cockpit_clearance`.
  Squall 33 has a vee outside and a wider cut for an eye in the cabin. Fit both to the model. The wake exists on the
  graphics card alone, so the sampled sea height cannot tell how high it rises. Check the soles and the low corners
  from both onboard views and through the open wheelhouse from close astern, at rest and in a sea.
- **The cut of an open boat goes on over her coaming** (`Cut::brim`), inside its inner face. In a storm the bow of Angler buries itself,
  and with a cut that ended at the sheer the sea stood at her seats. Look at her from astern as she comes down on a wave.
- **Decks wider than the vee and steps past the transom** use `Cut::shelves` in the same frame as the soles. Measure
  the outer edges of the treads at all four levels. Follow the slant of the inner lips and leave water between and
  below the steps. After changing Squall 33 run `isles_squall`. Look at the low step in the turn, both aisles beside
  the bar from above as she speeds up and the forefoot from abeam on the plane. No hole may show beside the vee.
- **The net of light from the waves** (`MaterialDesc::waterLight`) stays outside. The probes of the screen are too coarse for
  thin walls: they let it onto a ceiling, and the maintainer found it on the console of Bowrider. `shaders/WaveLight.hlsli` keeps it off
  whatever lies inside the gunwale or behind the walls of a house. A new boat needs a row there, measured on her model at eight stations,
  and a surface shader of her own includes that file ahead of `quench/Surface.hlsli` and sets `seaLit`. The finishes of a closed cabin go
  into `gloss::indoors` as well, so give them names of their own. Look at her in the sun with small waves: from both helm views, down into
  the cockpit from both quarters, and from abeam, where the net has to stay on her side.
- The waves and the boat share one clock. A frame adds at most `Section::longestFrame` to both. When the waves alone took the
  whole of a long frame, the sea rose 2.8 m over the collar of Squall 33 and stood in her cabin.
- What depends on the eye is fitted after the camera has moved with the boat (`refitDryHull`). A scenario runs at small, even
  steps and does not show an eye that lags by a frame. Look at it in real time: `perf_begin`, a large `--frame-size`, 30 knots.
- **An inflated collar** may not run under the sea in a turn. `collar_sea` gives the height of the sea over its crest.
- **Aerials** are `src/sections/Whips.h`: a tapered rod on its foot, computed from its size and stiffness.
  `rig_vessels.py` binds the model's rods to the joints. A new boat adds her pair there. Tips move by centimetres. Run `whips`.
- **Displays at a helm**: the importer puts the finish of the live displays first (`lead_with`), and `BridgeDisplay` finds it
  there. Keep the readings out of any finish that the rain uses.
  Fixed displays draw power while the crew is aboard, even by day, with the engines stopped or in chase.
  In `shaders/bridge.hlsl` light the LCD inside its bezel or just the luminous pixels of a dark screen.
  Check the same unit before boarding and after leaving, at dawn, in shade and at night with `water_displays`.
  Compare the captures with `python3 -B tools/check_displays.py build/release/checks/water_displays` (Pillow).
- **Coiled microphone leads** use the Saltwind pack's `radio_cord` joints, `bind_cord` and `RadioCord.h`.
  Keep both ends fixed and check the loop against the fittings as the boat pitches and turns.
  Run `rib`, `water_displays` and `water_pilot_console`.
- **The searchlight** is `SearchBeam.h`. The beam in the air shows only in haze. A new one needs its bulb in pure white and the
  place, size and shape of its glass (the `glass` of its fixture and `Head` in `FleetLights.h`), which shines from ahead and abeam. Gale 38 has a pair on
  one switch, `hasSearchlight` says who has any. Run `water_pilot_lamps`.
- **Lamps without shadows shine through walls.** Look at a new lamp from inside and outside. End its range at the wall, or start its light at the
  edge that would shade it. The first floodlights of Gale 38 lit the posts inside her windscreen, and her cabin lamps the side decks.
- **The anchor** falls, lies and digs in by forces, never by a recorded motion. `GroundTackle.h` moves the anchor as a rigid
  body and the chain as rods, `AnchorGear.h` has the chute, the windlass and its crew. Neither knows the renderer. The game
  lays runs of 20 links along the chain, each link on a joint (`bind_rode`). Its places repeat the table `anchor` of the
  pack. The chain may not pass through the bed, the links may not part, and nothing may jump at the lip.
- What it does to the water and the sand follows from those forces (`AnchorWater.h`, `SandCloud.h`). Sand off the bed is one
  marched volume with the light of the water (`shaders/silt.hlsl`). Round sprites were rejected. Look at it from two metres,
  from the side and against the light, from the blow until it has settled. Run `anchor_gear` and `water_anchor`.
- Light and haze for anything marched under water are in `shaders/SeaLight.hlsli`.
- Its sound is the approved Saltwind recordings at the shaft of the windlass, at their recorded speed. After a change to the
  gear check `WindlassSound.h` against the motion and run `windlass_sound` and `water_anchor_sound`.

## Multi-engine helms

- When updating a powered helm, preserve each drive's mounting position
  and the correspondence between its tachometer and sound source. Check
  the lever and wheel sweep against the seats and armrests at every LOD.
- In Free cruise, select Angler and press V once. Compare port, centre
  and starboard readings at idle and under power, then switch to Gale 38
  and check that the extra voices stop. The scenarios are
  `water_instruments`, `water_audio` and `water_triple`.

## Water colour in the great bay

- Keep absorption and scattering in world coordinates. Set the offshore water in
  `WaterSection::applyWaterColour` and the sheltered regions in `waterPatches` (`BayWater.h`). Read
  `WaterLook::at` at the source for underwater effects such as propeller wash.
  A new preset needs its `LookPreset::clears`, how far it turns blue over the deep (`SeaLight::waterColour`). In the shallows
  a preset keeps its own colour. The maintainer liked the bay seen whole on Strait: turquoise rings, dark blue channels, a green
  west arm, a pale east arm. For effects take the water from `WaterSection::waterMedium`, which knows the depth.
  Keep the home lagoon independent. Never drive the water preset or its coefficients
  from the camera height, position or view mode.
- Run `isles_water_map`, `isles_yard_bed` and `water_wash`. Look at the same berth
  from deck height, below the surface and from the air. Check the transition to
  the channel in one frame, then compare night, another water preset and murkiness.
  Reflections change with the eye. Check the local coefficients at the stationary boat.
  Compare all seven presets from the air before and after a change.

## Saltwind yard

- Apply [Distant lights on buildings and ships](#distant-lights-on-buildings-and-ships) to the waterfront and roadstead.
- Two [large ships](#large-ships) lie at anchor off the yard (`Ships::roadstead`), separate from selectable craft.
  Check the menu departure clearance and the two helm chart contacts. Run `isles_traffic` and inspect both sides,
  the waterline and the white anchor lights from the yard and close up. At night check both saloons
  from a passing helm. With Pillow run
  `python3 -B tools/check_traffic_lights.py build/release/checks/isles_traffic`.
  The ceiling should catch light from the fitted rows, leaving the upper deck and bridge dark.
  After geometry, finish or lamp changes, rebuild the saloon fields with the command in
  `tools/assets/traffic_irradiance.py` and repeat it with `--check`. Keep the room bounds
  and the inboard ceiling tint in `ships.hlsl` in step with the bake. The rooms stand in `import_ships.py`.
- On the traffic ships keep the clear alpha of Saltwind's `bay-glass` texture in
  `Ships::finish` as `MaterialDesc::paneOpacity`. Check the clear part and
  the printed edge together. Run `isles_daybreak` at 3840 × 2160 for the two handles
  over the windscreen, the view through the side windows, seat backs and the gap
  between the hulls. Compare the same camera at a wider angle as well. The four
  supplied levels follow projected size, so fine shadows can disappear with distance.
- Inspect the yard in Free cruise with the [free camera](README.md#free-camera). Press U, then Y in the great bay.
  Check the approach, close detail and the waterline in the game. Keep visibility and streaming tied to the eye
  even when the boat is across the bay. Esc and P open the menu. Resume keeps the flying eye in place.
  U returns to the vehicle. Run `isles_free_flight` after changing the camera or its controls.
  For interactive launches on macOS, keep the desktop app in the foreground and omit `--script`.
  Scripted runs take their input from the scenario.
- Keep the quay, slip, pier faces, bitts and contact bodies together in
  Saltwind's site plan. Check the installed export with
  `python3 -B tools/assets/import_yard.py ../saltmarsh/Library --check`.
  Match the far waterfront to the near models. Keep the distant points
  at the lamps and the flags on their halyards through each level change.
- Every fender of the piers and the quay needs a hull that bears on it and a frame that holds it. The maintainer rejected
  white yacht fenders that hung in every empty bay, smaller than the piles. They hang only at a boat, pinched by her side.
  Uprights, pile planks and tyres of a pier end in one plane. Keep the two piers different: timber, heads of the piles and repairs.
- A new visitor to the great bay needs a route in `WaterSection::yardHull`.
  Measure her full beam, overhangs, drives and cleats in the frame used by
  `SaltwindYard.cpp`. Check the rubbing faces on both sides, an approach to
  the pier head, all three lines and the space to cast off. Switch boats
  and check that occupied berths stay occupied. Keep boats on stands off
  the local chart.
- Compare the seabed with the planted shallows by town in Free cruise. Look under the
  pier and across the waterline in the game. Catalog renders omit the water and the
  shader that gives the piles wet concrete, shell and algae. Check both sides in sun and shade.
  Use the four Saltwind `eelgrass-*` forms at all four levels. Watch a fixed view
  from above and one at leaf height. Check that the middle bends before the tip
  and the roots stay on the bed. Swim away and back to check coverage.
  Keep large rocks on the submerged slopes and the sandy flat open.
  After changing the survey run Saltwind's `Library/yard_survey.py` and check the
  main basin, small slips and fuel approach separately. Verify rock contacts in `isles_bodies`.
- Run `ctest --preset release -R '^(isles_yard|isles_yard_bed|water_eelgrass|berth_clearance)$'` and check the
  [day crossing and night approach](README.md#saltwind-yard) under power.
  Inspect the waterline, depth, fenders and signs from the helm and from
  the air. Compare the lights across open water, behind the ridge and
  in mist with `tools/check_yard_lights.py`. Measure the `yard` and
  `approach` routes in `tools/bench_fleet.py` after changing the scene.

### Gulls in Great Bay

- Keep perches on the actual boards, concrete landings, jib tips, roof caps and rocks at every level.
  After a yard or survey change check the webbing on the surface, wing clearance from stays and piles,
  room for the run on the landing and a clear approach past neighbouring birds. Check both islet circuits
  and the shallow water used by visiting pairs and trios. Magnify the skerry from 27 m and check
  the feet against the rock. Keep the supports in `Flora::modelOnly` through the zoom.
  The birds find their homes on the map (`BayHabitat`). Give them no coordinates. `gull_stones` names each bird that hangs in the air.
- Keep the Saltwind rig, four levels, `Library/birds.md` motion contract and approved call cues together.
  Run `python3 -B tools/assets/import_gulls.py ../saltmarsh/Library --check`. The heading joint
  turns once, the feet leave and touch at the clip contacts and the sound follows the bird's head.
- The pairs and trios follow the shore of the survey, and a home on a small island has a lookout that circles it. The scenarios
  find the birds with `gull_home`, `gull_shore`, `gull_islet`, `gull_view` and `gull_boat` (see `flyToGulls` in `WaterSection.cpp`).
  Never aim them by coordinates or count a flock exactly. After a new survey run `isles_gulls` and look at its pictures.
- Run `gull_flock`, `gull_habitat`, `gull_stones`, `gull_sound`, `isles_gulls`, `isles_gulls_mobile`, `isles_gull_weather`,
  `isles_gull_watch` and `isles_gull_watch_mobile`.
  Above the islet check the held glide when the wings still show but the body is under one pixel long. Start with `--yard` at the pier.
  Look from the waterline and the air. Let the group rest, then bring a boat alongside.
  A camera move alone must never scare the birds. Zoom from the same eye. Off camera the behaviour
  and nearby voices continue without animation jobs. Follow an open-water crossing with the free
  camera until the same bird settles on the water. Listen close by, through the glass and outside
  the yard. Check that a call and reply come from different birds. Try the same approach after dark.
  Check the ridge caps between roof lights in a storm. Watch the flock leave the low perches as seas rise.
  After changing the paths run `gull_flock_tests --stress` for close approaches by boat and
  `gull_flock_tests --sweep` for overlapping runs, final approaches and squalls at different wind speeds.
  Use the `gulls` route of `tools/bench_fleet.py` for the two resting views, departure and distance.

## Port of Great Bay

- [README](README.md#port-of-great-bay) explains how the port reaches the game. Positions, levels, solids and lamps come from Saltwind's
  `Library/port_site.py` and `Library/port_plan.py`. Never edit `assets_src/port/port.txt` or put a place of the port into the code.
- The yard and the port share [Site](src/sections/Site.h). After a change there compare the yard with the state before it, on captures
  of the same frame, and run `isles_yard`, `isles_yard_contacts`, `isles_yard_mooring` and the `isles_port` scenarios.
- Both share 35 lamps and four local shadow maps. A lamp of the port follows from the lens on its model.
- At night the steady lamps of the port are one baked field ([PortNight.h](src/sections/PortNight.h)). Never light a yard with more lights of
  the renderer. After a change of the plan, the lamps or a model run `import_port.py`, which bakes again.
- A new finish gets the field in `Port::finish`: in texture 3, or in texture 1 where the waves throw their light at it. One that needs all four
  textures stays black at night. Look at it in rain too.
- What moves cannot read the field. The bake hands it lights that look out over the edge of the quay (`PortNight::lamps`). A small lamp burns as such a light
  near the eye and leaves the field there. Nothing may count twice: walk up to a lantern and watch its pool.
- Judge the night from the quay, a boat, the air and 1.5 km, beside photographs of ports and beside the old yard. The hills stay black, the verge
  beside lit paving does not. Change the brightness only through `PortNight::gain`. By day no pixel may change. Look at the departures Dawn
  and Sunset too: their lamps are on, and the sun outshines them (`PortNight::dusk`). Look at a night in the rain too: its picture is exposed longer,
  and the lamps give way by as much (`PortNight::eye`). Run `port_night` and `isles_port_night`.
- The ground is shaped only in memory (`SiteGround`). Run `port_site` after a change of the plan or the map. It names the place of each fault.
- Check a finish at the port at 1 m, 30 m and 300 m. Stains, patches and tyre marks may not repeat, and shells at the waterline must not
  look like white leaves or eggs.
- A vehicle is a body in the colour of its lot with parts that only some have: covers, a plain bumper, a rack, a load. Every second one the same looks like a toy.
  A part that covers another one is cut from the same triangles, or the lower one comes through in black shards. Look at each pair at all four levels.
- The names of the finishes in Saltwind and the table in `Port.cpp` belong together. After an import look for names that the table does not know.

## Large ships

- A ship is a vessel, never a piece of a quay. Everything about her comes from her pose of this frame: members, lamps, contact
  boxes, echo, radar, chart, labels and lines. Put no ship, box or lamp of a ship into the plan of a port, and nothing in the code may
  assume that she stands still. Prove it with `set ship_speed <id>=<knots>`: she has to leave her berth as one piece.
- [Ships](src/sections/Ships.h) holds them all, [ShipPlan](src/sections/ShipPlan.h) reads what `tools/assets/import_ships.py` writes. Never edit
  `assets_src/ships/ships.txt`. What does not move may not cost anything: no transform, body or light is written for a ship that lies
  still or that nobody can see stir (`ships_written` is 0 in calm water).
- Her lamps burn by circuit and state (`ShipLamps.h`). A new lens needs a circuit, and a light to be seen by needs its sector.
  Check the running lights with `set ship_state <id>=sea` from ahead, abeam and astern, though no ship sails yet.
- She has hundreds of lamps and the renderer a few. Every lamp has its lens and its card, the cards of a ship are one draw. Real light comes only
  from the lamps that matter to the eye and from the same 35 slots as the quay. Lit windows are panes or a picture, in rows with dark gaps.
- She floats on `ShipMotion`, by the natural periods of her size from the stability rules, not by a wave drawn on her. A liner may hardly stir
  in the swell that rocks the catamaran. Take the sea through the function that the boats use.
- Who lies where follows from the kind, draught and size of ship that a berth takes (`ShipBerths.h`). What stands on the quay for her, or makes way for her,
  is a call in the plan and comes and goes with her. Look at each berth empty too. A ship never takes the place of a boat that is there.
  Look at a call from beside it too: cars stood in the slope behind the landing up to their axles, and a ramp lay inside the concrete.
- An open boat that lies afloat is a part of the plan which `Site::launch` lets float, so the sea rocks it. One that is hauled up on the beach stays fixed.
- Mooring lines go from her fairleads to bollards of the plan by the rules of `ShipLines.h`, with the sources named there. Look along each line: none
  through the hull, a fender, a crane or people, none across the paving, and no head line from amidships.
- The engine loses the strength of a normal map, so the importer writes it as rows `relief`: one finish has one strength in all packs. Behind a lit pane without
  a map `ships.hlsl` draws a cabin or a curtain. Look at both from half a metre, in low sun and at night. Flat pale panes and quilted plates were wrong.
- After a change run `ships`, `port_site`, `isles_traffic`, `isles_port_ships` and `isles_ship_contacts`. Look at every ship from a boat below her side, from the quay,
  from the air, at 170 m and across the bay, by day, in low sun and at night, and in a storm. `set ships all`, `none`, `<berth>` or `<berth>=<ship>` fills the berths.

## Sheltered water

- [README](README.md#sheltered-water) explains how the sea of Great Bay gets its lee. A mole, a quay or a pier stops waves only by a `barrier` row in the plan of
  its place. Never put a wall into the code, and never read it from the shape of a model. After a change of a plan compare the rows with the models.
- For the sea at a place ask `waterAt`, `seaAt` or `seaHeightAt`. `Waves::significantHeight` is that of the open bay. A new use of the waves needs one of the
  three, or boats and decks there meet waves that nobody sees.
- The middle of the bay and its entrance keep at least nine tenths of the weather's waves: the open bay has to stay as the maintainer liked it. Tune
  `BayShelter::Room` on the whole map, never for one harbour.
- Give the field the wind of the weather and never that of a shower. The water may not jump at the start, at another departure, in a shower or under the brush
  of the editor.
- Do not give it to Strategy, the home lagoon, Tern Spit, the rescue or the archipelago without a reason on their own shores.
- Where a wave stands on a deck, find out where it comes from before you cut the water: a gap in the barriers, a deck that is too low, or the cut of a boat.
- Run `bay_shelter`, `isles_lee` and `menu_lee`, print `bay_shelter_tests table` and `winds`, and look from the piers of the yard and the quays of the port at a storm
  in motion, with `set lee 0` beside it.

## Surf on rocks and walls

- [README](README.md#surf) explains it. Blows, bursts, foam and wet stone belong to Quench. The game says what the coast is, in [BaySurf](src/sections/BaySurf.h).
  Never name a place, a model or a stone there. A rule asks the map, the plan or the model.
- A new wall, slope or mole of a plan is found by its model: stone by the words in the names of its finishes (`Footing::of`), solid by its faces. A finish with
  another name is missed, and a deck that is modelled without its underside looks solid. Print `bay_surf_tests table` after each export and read every row: solid stone
  in the sea is bed. Decks on piles, walks, rails, lamps, fenders and all that floats never are. From above a deck that is bed would turn the water under it into land.
- A wall throws water only with a `barrier` row, or where the ground itself is steep. Ask for the row in Saltwind, never add it here.
- Each change of level of a bed part draws the map of the bed anew. Read `water_bed_draws` from a moving boat, a still eye shows 0. Quench takes the
  level that is seen, so a part cannot keep one level for this map yet.
- The maintainer rejected these:
  - streaks and smear in the burst, as if it were combed or dragged;
  - a burst that is flat and grainy, without a lit and a shaded side;
  - white dots for drops;
  - pieces scattered evenly that appear and vanish in the air: the eye takes them for noise. Each drop has one path until it lands;
  - a burst that slides aside in one piece as it ends;
  - a burst that is too tall for the wave that makes it. Its height belongs to Quench and is fitted to field measurements: never raise it for effect;
  - white threads drawn into it;
  - soft round puffs, which look like blurred balls from nearby and from afar;
  - drops that grow as the burst does. A texture drawn larger has no more detail to give and becomes a blurred cloud. Quench gives a drop a width in metres
    that stays;
  - bursts that are massive and stand in single heaps. Most of the water is low and flies along the whole stone;
  - foam on the sea made of small soft clouds. Its net has hard rims and real windows;
  - water that comes up through a deck or a quay;
  - foam in a net of lines on steep rock, and white water that stays on the stone. It is clear as soon as the wave drops away.
  - armour stones like triangles, and a texture drawn out on one side of a stone.
- What the maintainer accepted earlier: a smooth white body without grain, clumps and single drops only at its rim, all of it falling straight down. A film for
  the maintainer is close, slow enough and holds one whole wave. Look at it frame by frame first.
- Stone that is not bed stays dry and throws no foam. If a mole looks like that, check that the export and the code fit together (`bay_surf_tests table`).
- Judge it beside photographs of the same kind of shore: a cliff in deep water, a mound of stones and a wall each look different. Link the photographs, never copy them.
- Look from 10, 30, 100 and 200 m, from a boat, from the top of a mole and from the air, with the sun behind you and against it. Judge at least ten seconds in
  motion, because a still hides streaks, flicker and bursts that all look alike. Take wind and swell from 100 degrees for the breakwaters of the yard.
- Look at the calm too: inside the harbours and on a still night nothing flies. Turn it off with `set surf 0` and compare.
- [README](README.md#sound-of-the-surf) explains its sound, which the maintainer approved in a film of the mole and of a cliff in a storm. Their rule for it: above all it may not sound monotonous. The recordings of
  Saltwind's Surf and Open sea are allowed, another mix on each shore. Nothing is synthesized, and a new take or a new mix needs [approval](#sound-approval).
  - Each sound starts from a wave of the sea that arrives there. Never add a loop, a timer, a generator of sets, a slow random level or a compressor:
    they take away the lulls and sets that the sea already has.
  - Variety comes from rest, from rare layers and from room between the waves. Giving every loud wave all layers made them alike, and so did a voice for every small wave under a loud one.
    After a change of the takes, the weights or the layers compare the loud moments with `surf_sound`, which sets them against a mix of two takes, and count the takes of five minutes at one place (`set surf_log 1`): none twice in a row, also not between the murmur and a single wave, no `surf_repeats`.
  - It belongs to the scene: distance, side, travel time, air, cabin and water over the ear. Keep it under a running engine, and the far shore a murmur without hiss.
  - Name no place. A shore is known by its slope, its `barrier` rows and the waves (`Director::kindAt`, `Beaches`). What the picture shows as the wash of sand comes from
    `waterWashTurns` in Quench, which `Beaches::turns` repeats. Change both together.
  - Nothing may allocate, lock or log in `Breakers::generate`. Everything reaches it through its ring.
  - Listen from a boat with the engines off at a mole, a cliff, a beach and a cove, then at idle, in a cabin, under way along the shore and 300 m off it. Record with `--audio-capture`, never aloud.
  - Run `surf_sound` and `isles_surf_sound`. `marine_horn` too after a change of `CabinWalls.h`. Refresh the takes with `tools/assets/import_surf_sound.py` and compare with `--check`.
- Run `bay_surf` and `isles_surf`, and after a change of what is bed also `isles_yard`, `isles_yard_bed` and `isles_port_ships`.

## Map editor

- The ground and the plants of Great Bay are edited by hand in the [map editor](editor/README.md). Never write over a map in `maps`,
  and never send a map to the game or run the generator over `assets_src/strand/great-bay.*` unless the maintainer asks.
- The editor stays a module of its own in `editor`. The game gets no code of it and only starts it from the main menu. Share the modules that draw the bay
  (`GreatBay`, `BayWoods`, `BayStands`, `BayGrass`) and keep `refresh` working: it redraws only the part that a brush has changed.
- Do not tie wildlife, props or effects to coordinates, also not relative to a building. Write rules that search the map and the models.
- After a change run `island_map` and the scenarios in `editor/scenarios`, and look at their pictures.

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

## Rocks

These rules come from the maintainer's reviews. The approved examples are the sea stacks and crags of the great bay
(Saltwind's `Library/searock.py`).

- Look at photographs of the real coast first. A rock is one solid mass that weather and waves have broken. Never
  assemble it from blocks, slabs or lobes: it then looks like bricks or a toy.
- A rock off a shore is the rock of that shore. Match its colour, grain and structure to the cliffs behind it.
- Take the relief from a scan that the library already has. Ask before downloading another.
- Check it from a boat, from the air and from a few metres, next to its shore, in low and in high sun.
- A new rock or tree needs a body in `BayBodies`. Run `isles_bodies`.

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
- From the air a wood must not look like peas, near or far: no equal round
  domes in rows. Crowns press together, break into several masses, and differ
  in width, height and green. No bare or blue ground between them.
- Mip levels keep the share of the cut-out that the leaves cover, so distant
  crowns do not thin out. The far level stays at hundreds of triangles with
  the same outline.
- Check each tree from its foot, across the water, from the air, against the
  sun and in motion while its levels change. Measure the frame on the island
  first (`--isles`: a valley from the air, in flight, under the trees). It is
  the main scene of the game.

## Clouds and weather

These rules come from the maintainer's reviews. Shapes and light of the clouds belong to Quench
([weather guide](https://github.com/m-brtn/Quench/blob/main/docs/weather.md#clouds)). The game chooses the weather, lights
the scene under and above it, and draws what stands in the vapour.

- Keep the departure profiles, wave spectrum and light shared between Free cruise and Conditions
  in `DepartureWeather.h`, `DepartureSea.h` and `SeaLight.h`. The menu renders open water at the
  departure point. Keep the preset symbols legible in daylight and at night, with controls at the
  bottom. Check rain, snow, storm waves and the return to studio lighting. Run `menu_conditions`,
  `menu_touch`, `menu_touch_landscape`, `isles_water_map` and `water_distance`.
  Keep the low morning layer visible from the aircraft and only a trace in clear daylight.
- The South Keys belong to Great Bay's survey. They stand on the ridge between the arms of the bay (`Spine` in Saltwind's
  `Library/greatbay.cpp`), or they look strewn there without a reason. Archipelago has its own shelf and Strand Key. After changing either shore run `menu_map` and `menu_archipelago`.
  Inspect [the islands and the gaps between them](scenarios/isles_keys.txt) from the air and at helm height.
  Changes to a summit station need all four Saltwind levels. Keep the two fence lines in
  `SummitSites.h` aligned with Saltwind's `Library/summit_sites.py` for grading, vegetation and contact.
  Match foundations, gallery, dishes and lens centres in `BaySummits.h`. A beacon has one lens and one
  signed-UV glare card driven by the same pulse. Run `summit_stations` and `isles_summits`. Inspect
  the gates, foundations and both phases of the flash from [ridge and sea](scenarios/isles_summits.txt).
  On hardware with ray queries, compare [maps and traced shadows](scenarios/isles_summit_light.txt)
  with Full indirect light and look at the gallery reflections and the feet of both towers.
- A cloud is vapour: soft lobes in one whole mass, edges that thin out into the colour behind them, a loose base from
  every height, pale shade. Rejected so far: a round cap over a mirror-flat base, dark lumps like stones, a mass of small
  noises and particles, prickly little balls on a storm from above, a liquid upper tier, flying styrofoam, and towers
  like mountains under snow.
- Judge every frame beside a photograph of the same sky from the same place, and beside current games. The softness of the
  clouds in the [official pictures of GTA VI](https://www.rockstargames.com/VI/media/screenshots) is the yardstick. Link such
  pictures, never copy them. Show the maintainer only what stands beside a photograph.
- Nothing of the island may show through a thick cloud. Blended marks that lie on the ground or on the water, such as
  baked shade, foam and prints, set `MaterialDesc::onSurface`. Without it they are drawn over the clouds, as a
  pale outline of the land.
- Blended materials and particles take the fog and the clouds before them by themselves. A pass of the game's own takes
  the haze by `fogAt`, as in `shaders/plume.hlsl`. Make smoke or light that can stand in or behind a cloud a blended
  material or particles: in an opaque pass the clouds are not there yet. Lit air that meets the land fades out by
  `quenchClearance` (`shaders/sand.hlsl`), with `MaterialDesc::softness` set on its material.
- Over every weather there is a sun and a blue sky, and a sunset or a moon at their hours. `aboveWeather()` says how far the
  camera has come out of it, and `lightOf()` gives the light at both ends. A new preset in `kSkies` needs its
  own distances over `cloudBase` in `aboveWeather()` when its clouds do not end some 500 m over it. `cloudTop` shapes the
  clouds and does not move the light.
- Rain darkens a meadow without making a mirror of it. A ground of blades and leaves keeps its roughness (`bayInRain`), or
  dry hills stand there as if under snow.
- Look at a change from the sea, at the height of the base, on the way into a cloud and out of it, from above and straight
  down. Do so in every weather, by day, at sunset, in dusk and by moonlight, then in flight and on a change of weather
  from the menu. Compare a fair sky with the released game too: a rule made for storms must not touch it.
- Showers pass over the great bay in the weathers that have both a sun and heaps of cloud (`showery()`,
  `src/sections/BayShowers.h`). Decide for a new preset whether they belong in it. Their number of weather cells never changes, and a cell
  grows and shrinks over minutes: a cell that appears, vanishes or leaps makes Quench lay all of its clouds anew, which shows as a flicker and
  a long frame.
- Rain falls out of a cloud. In the trade winds Quench draws none between its cloud streets, and `CloudStreets.h` repeats its noise to find them.
  After an engine change to `cloudColumn` or the cloud noise compare the two, and look at the showers from 3,500 m over twenty minutes.
- Each shower has a tower of its own (`weather::Cell::shape`) and rains from nearly its whole dark base. The curtain is soft and even,
  widest and darkest under the middle, with a ragged base that runs into it. Rejected so far: a dark slab with a flat top, a narrow
  stripe under a wide cloud, "feathers" of light strands, a hatch or a grain in the veil, a flat cut across the sky at the height of the base.
- A rainbow stands in the rain in front of its cloud, unbroken, opposite the sun and only while the sun is lower than 42 degrees.
- One bolt at a time. Half of the flashes reach the ground, which is more than in nature, and the others light their cloud from within. The cloud
  glows, clear sky does not.
- Storm foam is torn crests in groups with strands and rows down the wind between them, from 13.5 m/s on. An even scatter of white spots was rejected. Look at
  it from the helm, from 30 m and from the air, and compare two frames that follow each other: it must not flicker.
- Layer draws the marched clouds in relief (`render::Clouds::Relief`), with body and shade, for less than Volumetric. The website keeps the flat sheet.
  Look at a change of the clouds in both modes.
- What reads the wind at a place asks `WaterSection::windAt`, which knows the showers, and not the engine's weather. Modules
  that take the engine's weather get the freshening beside it (`Yard::update`). What reads the rain at a boat asks `rainAt`.
- Showers stay rare, one at a time (`BayShowers::usual`): the maintainer's choice. Their row in the pause menu (`BayShowers::inMenu`)
  still waits for the maintainer's word. Change neither without it.
- Look at a shower from a boat, from the height of its base and from above, on the way in, inside and on the way out, by day, at sunset and
  by moonlight. Its cloud stands over the rain and shades the water and the land, with sun around it. Run `bay_showers` and `isles_showers`.
- `isles_clouds` takes these skies and checks the light above them. Run it with `water_aerial` and `strategy_weather`.
  Measure the engine's `clouds` range before and after, from the sea, among the clouds and above a storm. Look at the
  longest frame on a change of weather as well.
