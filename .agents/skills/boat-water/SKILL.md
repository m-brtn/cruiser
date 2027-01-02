---
name: boat-water
description: >-
  Make a boat of Cruiser: Saltbay work with the shared water: drops, wet finishes, seas that run over the hull,
  water on the windscreen and side windows, and wipers. Use when building, importing or refining a boat, when
  naming her finishes or panes, when fitting wipers, and when water looks wrong or gets inside. The sound of
  water and the wake have paths of their own.
---

# Water on a boat

Read [the plan](../../../plan.md) and the rules on [water on the boats](../../../AGENTS.md#water-on-the-boats),
[water on a windscreen](../../../AGENTS.md#water-on-a-windscreen) and
[the preparation of a model](../../../AGENTS.md#preparing-boats-for-rain-and-wipers). They hold what the maintainer
rejected. This guide has the order of work, what to measure and where the code still knows only one boat.
Work from the game root. Squall 33 is the reference for all of it, Angler for an open boat with a console under a hardtop, Sport Cruiser
for a curved windscreen and for a boat drawn as `BoatModule` parts, Jet 190 and Bowrider for an open cockpit behind a windscreen with a gate.

## Decide how far she goes

Each stage stands on the one before and can ship without the next.

| Stage | What one sees | Which boats |
| --- | --- | --- |
| 1. Drops and wet finishes | Beads, dark teak, a film on vinyl, in rain and spray | Every boat |
| 2. Water thrown up | Bursts beside the hull and over the bow, none of it on board | Every powered or sailing boat |
| 3. Seas that run off | A clear sheet over the deck, the sides and the roof | A boat that takes seas over the bow |
| 4. Water on the glass | Streams that bend the view, and wipers where the real boat has them | A boat with a windscreen or a house |

A change of an existing boat needs the stages she already has checked again. A new stage on another boat is a task
of its own: ask first.

## In Saltwind, before the export

The model is made there and only there. Besides [the common preparation](../../../AGENTS.md#preparing-boats-for-rain-and-wipers)
the game needs:

- **Names that tell what water does.** `boatwater::kind` in [BoatWater.h](../../../src/sections/BoatWater.h) sorts a finish by
  words in its name, and case counts. It asks for Dry first, then Soaks, then Film. *Every other name beads.* So a new
  finish of the interior gets rain on it unless its name says `cabin`, `Lining`, `Joinery`, `display`, `dials` or another word of that list.
  Judge the thing and not the word: `Rivaro / Sail` is the label on an outboard and beads rightly.
- **Separate finishes outdoors and indoors**, also where both are the same white. One finish cannot be wet and dry.
- **Each pane a member of its own**, frame and latch included if you like, with its glass in an alpha-blended material. The
  blend tells a pane, an opaque material never becomes one. Two panes in one member cannot be handled apart.
- **The black print as a line in metres**: what it leaves clear, four corners for each front pane.
- **Arm, link and blade of each wiper as members**, and their table in the `index.json` of the pack. The keys of Squall 33 are
  `arm`, `link`, `blade`, `axis`, `along`, `across`, `reach`, `spread`, `park`, `end`, `turn` and `rubber`.
- Outlines, joints and names equal at all four levels.

If a part or a level is missing, report the gap. Never build it in the game.

## Frames

Most mistakes here are a number in the wrong frame. Everything is in metres, the bow points to -z, y is up.

| Where | Frame |
| --- | --- |
| `boatwater::hull` | The model as exported. `waterline` and `middle` are places in it |
| `boatwater::cabin` | z in the model as exported, heights from the waterline |
| `slamBeam`, `shelter` | The boat's body, heights from the waterline |
| `BoatGlass`, the units in `ScreenWipers` | The boat's body. Squall 33 is shifted by `Rib::aft` (0.74 m) on the way there |
| Finishes that `sand.hlsl` draws | The boat's body, so `boatwater::reach` gets a hull without a waterline |

Members of one boat can have origins of their own: the engines of Angler lie 4.4 m from the origin of her deck.

Saltwind's (x, y, z) is (x, z, -y) in the game. Measure on level 0 with a script over the export, not by eye.

## Stage 1: drops and wet finishes

1. Enter her half length, waterline and middle in `boatwater::hull`. A name that is not listed there gets the figures of Sport Cruiser.
2. Add her finishes to [the unit test](../../../tests/BoatWaterTests.cpp), one line for each kind and each name that is close to a wrong word.
3. Send her materials through `boatwater::finish`. It leaves a material alone that has a surface shader or an alpha cutoff. Such a shader
   needs `QUENCH_SURFACE_LOCAL` and calls `boatWater`, or `glassWater` for a pane.
4. Pass on her state: `FleetBoat::drench` reaches every member of the level on show, `Finishes::pour` the parts drawn as a `BoatModule`.
5. Check that nothing else lives in `custom.y`, `custom.z` and `params[2]` of these finishes.
6. A material made in code, past the import, gets no water by itself. Outside use `wetFinish`, inside `boatwater::sheltered`. Look for them:
   the wheel, the levers and the pad at an open helm, a radar antenna, rails and the housings of lamps had been forgotten.
7. One finish on both sides of a roof, as the pads of the two consoles of Gale 38, takes `Coat::rainOnly`. The rain knows the roof, the spray does not
   and would come through the walls. Give the open helm materials of its own (`WorkHelm::Open`, `BridgeDisplay::openGrip`).
8. Rain asks for the roof over a place now (`rainOpen`). The map has a texel of 25 cm, so nothing thinner than a hand shelters anything.

## Stage 2: water thrown up

1. Measure half her greatest beam for `WaterSection::slamBeam`. The burst starts outside it.
2. Measure stem, deck at the bow, width, foot, front, rake, top and end of the house for `WaterSection::shelter`.
3. Fit the dry cut in [CockpitWater.h](../../../src/sections/CockpitWater.h) for soles under the waterline. In an open boat let it go on
   over the coaming (`brim`), and give the seats and pads outside the soles a `shelf`. With a cut that ended at the coaming the sea stood on the
   seats of Jet 190 in a storm. Look into the cockpit from astern while the bow is buried. See [the rules](../../../AGENTS.md#gear-that-moves-with-the-boat) and run `cockpit_clearance`.
4. Watch a blow from the driver's eyes frame by frame. No drop may be inside, and none may start away from the hull.
5. Drive her through a storm and watch the sheet along her shoulders as the bow dives: no water may come out through her side or her deck, and none
   may rise under her while she flies. See [the rules](../../../AGENTS.md#water-off-the-bow-under-way).

## Stage 3: seas that run off

`boatwater::Seas` keeps the last two seas, `boatSea` in [BoatWater.hlsli](../../../shaders/BoatWater.hlsli) draws them.

1. Give her wheelhouse to `boatwater::cabin`, a hand's breadth inside the glass. Without it the sheet runs through the house. The
   console of an open boat is one too, down to the backs of the seats, or the sea runs over the dash and the wheel. A cockpit behind a
   windscreen has its lee in the shape of that glass: `Cabin::open` picks a curve fitted to the ribs (`openIndoors` in the shader), with a lane
   through the walkway that opens with the gate (`Seas::gate`). A house whose windows lean forward or with a helm on its roof needs a shape
   of its own as well (`galeIndoors` for Gale 38). Then look into it from the bow aft: one steel serves the rails outside and the one
   over her dash, so the spray stood on that until `boatWater` asked for the same shape.
2. Look at what her shader does with `custom.x` and `custom.w`. The seas ride there on top of the heading, which stays below 1, and the lamp
   switches, which stay below 2048. The boats drawn by `sand.hlsl` carry the packed colour of the sea in `custom.x`. There
   the seas ride as one number (`Seas::single`, `seasOf` in the shader) in a free place of `params`, in a material that belongs to the
   player's boat alone (`wetAngler`, `wetSport`, `wetPilot` in `WaterSection.cpp`). A moored sister keeps the shared one. `params[3]` is not free on a
   finish with `waterLight`: the renderer writes over it within 105 m, and the paint stays dry without any error.
   That light itself belongs on the outside of her. Give her a row in [WaveLight.hlsli](../../../shaders/WaveLight.hlsli), which finds a boat
   by the half length in `boatwater::hull`, so keep that number different from those of the others.
3. Her shader calls `boatSea` with the whole of `custom`, ahead of `boatWater`. The house arrives in `params[1].yzw`, and only a shader
   that defines `BOAT_CABIN` reads it. Check that these three numbers are free in her materials.
4. Pass `Seas::over` to each member that `hull.hlsl` draws: `FleetBoat::drench` for Squall 33, `floatFleet` for Angler, `Cruiser::spray`
   for Sport Cruiser.
5. Add her to `WaterSection::takesSeas`, which gates the seas and the water on the glass. `hasWipers` is only for the switch and the blades.
6. List all her finishes with the shader that draws each, and look for running water on every one. The white gelcoat of `sand.hlsl` (code -11) had none
   on Jet 190 and Bowrider for a while, and on white it does not strike the eye.
7. Look at a strong colour in the sun, as the red sides of Gale 38. The sky in folds that lean up gave pale spots like paint that peels off.
   `boatSea` calms these folds by the colour of the paint.
8. Send a sea of 1.6 and one of 2.5 mm. How high a sea gets follows its size, and a hardtop 2.6 m up takes only the largest.

## Stage 4: water on the glass

`WetPane` follows the water in metres of a pane and knows no boat. `WetGlass` draws it after the temporal filter. What a boat
brings is geometry.

1. **Look at the shape first.** A flat pane is four corners. A curved one gets a chart in metres over the outer face
   ([`BentGlass.h`](../../../src/sections/BentGlass.h)) and a sheet of nodes that `WetGlass` draws. The pull of the water and the wind turn along
   it (`Pane::along`, `Pane::turns`). Sport Cruiser's screen is [`ExpressScreen.h`](../../../src/sections/ExpressScreen.h), checked by `express_screen`.
   Never flatten the glass. Keep the nodes within a millimetre or two of the exported face, or the water floats beside its frame.
2. **Outlines.** Four corners on the outer face, against the clock seen from outside, with axes across to the right, up along the glass and off it.
   Let `wet_pane` compare them with the exported panes at every level, as it does for `SideGlass`.
3. **The front.** Find where the air parts (`still`) and how far it is from there to the edge of the whole front, pillars
   included (`half`). They decide which way the drops run at speed.
   A window that leans forward has its axis off the glass pointing down. Rain misses it at rest, and the air parts high on it (Gale 38).
4. **The sides and the roof.** Side windows get a share of wind and spray (`lee`, `takes`). A roof that ends flush sheds onto them (`runoff`).
   One that stands out keeps the rain off (`eave`) and sheds nothing.
5. **A pane that moves.** Multiply its pose into `Pane::frame` and turn the axes of `pull` and `wind` with it. The water stays on the pane.
   The gates do it (`BoatGlass::swung`). Such a pane can turn its face down or lie over another one: `Pane::folded` picks the order in which
   `WetGlass` draws them. Rain meets either face. Squall's hatch has no simulated water yet.
   Glass open to the sky (`Pane::exposes`), as before the upper helm of Gale 38, takes rain on both faces too.
   Where the exposure differs from place to place on a pane, as round a corner or under a folding top, fill an `Air::Field` (`BoatGlass::exposed`).
6. **Hand the pane over.** Its member gets a negative `custom.z` in `drench`, or the water is drawn twice.
7. **Wipers.** Read the maker's manual for travel, speeds, interval and parking. One function gives the edge of the rubber for a
   phase, and both the picture and the clearing call it. Squall 33 has pantographs, described in
   [her pack's guide](https://github.com/m-brtn/saltmarsh/blob/main/Library/packs/squall-33/README.md#wipers), and Saltwind's `Library/squall_check.py -- wipers`
   measures their gaps. A single arm turns its blade, so it needs its own `edge` and `pose`. `WetPane::step` takes any edge. The shader draws the rim of the wiped field from `Pane::sweep`: check it.
8. **The switch.** Give it to boats that have wipers, on the same key and pad as Squall 33 (`O`, D-pad up). Show it in the HUD and the help.

### An aircraft

The Cay 172 uses the same panes without a boat around them: `wetAircraft` in `WaterSection.cpp`, [`CayGlass.h`](../../../src/sections/CayGlass.h) and
[`airframe.hlsl`](../../../shaders/airframe.hlsl). What differs: the frame is that of her cabin and turns with her, a moulded screen is laid out by relaxing its edges
(`BentGlass::laid`), the wind is the slipstream and the flight, and the rain at her height ends at the base of the clouds. `Air::flies` lets the wind turn her
streams round, `Air::draws` lengthens the tracks and `Air::thins` spreads the drops into a film the faster she flies. A finish reads her state with `cayWet`. Set `rainAloft` ahead of `boatWater`, or the engine's map of
the rain on the ground dries her in the air.

### One table for each boat

[`BoatGlass.h`](../../../src/sections/BoatGlass.h) describes the glass of a boat and nothing else needs to know her: panes, wipers, front, sides and
roof. `WetGlass::fit` lays out its maps for it when the player changes boats. Up to twelve panes fit (`BoatGlass::most`). Curved corners between flat
panes keep the standing drops: her glass shader draws water only where no live pane lies (`harbourPane` in `sand.hlsl`).

Still to be done for another boat, outside the table: `WaterSection::takesSeas` and the choice of the table in `wetScreen`, the members of the
wiper wherever her model is loaded (in the bay and in `BoatShow.cpp`), and the way that a sea flies from the bow to the glass (`BoatGlass::bow`).
Pose the blade from `m_craft.wipers.shown`, the same number that clears the glass.

### A blow across the windscreen

[GlassSurge](../../../src/sections/GlassSurge.h) gathers the leading part of each measured bow impact once on
Sport Cruiser, Squall 33, Angler, Gale 38, Jet 190 and Bowrider. The tail keeps feeding the roof. Follow the spray
across the middle line of the windscreen, around each post and down both sides. The windward side takes more and
each light farther aft should see it later.

- Use the outside face and the same chart as the drops. Give all forward panes a `still` point, including Angler's
  vent. A wiper is optional. On flat glass one fan extends over the whole front, including across mullions and rails.
  On Sport Cruiser check the lap between the two charts. Keep the low screen of Gale 38 above the house separate.
- List a side's panes from bow to stern. Set `side` to -1 for port or +1 for starboard. With a walk-through gate
  use the swung pane when the crest arrives. The bend of a wing is one rib, `corner`, on a continuous sheet.
  Keep a clear view through the opening. The stowed gate lies outside the port wing.
- Check the launch point, the charts and outward normals for the flight trial in
  [GlassFlight](../../../src/sections/GlassFlight.h). It tests the two triangles of each flat pane or the
  triangles of the curved sheet. In [water_glass_lagoon](../../../scenarios/water_glass_lagoon.txt) watch a
  burst arrive in free flight with the wipers parked.

Feed each footprint to `WetPane::splash` in metres. Only what reaches the pane joins the film and the drops. Keep the
steps at 120 Hz while spray is arriving, even out of sight. A gap between fast footprints looks like a row of scallops.
Check the view just behind the blade and wait for the second blow with the wipers parked. Inspect the refraction at
the moving edge on a railing and on the horizon. Keep the print and instruments dry.

Use [water_glass_fleet](../../../scenarios/water_glass_fleet.txt) to check one controlled blow on every boat,
and [isles_glass_surge](../../../scenarios/isles_glass_surge.txt) to see the default fan in real waves.
[Film the approach](../../../tools/film_glass.py) with `B ahead --boat squall --light` or choose another
[boat and pattern](../../../README.md#windscreen-spray-trials). Take each through the
[storm crossing](../../../scenarios/isles_glass_storm.txt) with `B storm --boat squall --light`, substituting
the boat under test. Compare the windward view and both wiper speeds where fitted. Check the game log
for the storm wind and swell and the CSV for the actual impact times.

`glass_cover` and `glass_sides` report the area
fraction above 0.08 mm on the front at the active helm and on the side windows respectively. On a continuous wing
the two readings part at the bend. `glass_gate` follows the centre pane. A thin wet track may remain after the
readings reach zero. In [water_glass_crosswind](../../../scenarios/water_glass_crosswind.txt) compare `glass_port`
and `glass_starboard` on either side of a wind reversal. An average can hide a reversed chart.

## Look for the usual faults

- **A pane that looks dry from the wheel.** The temporal filter wipes drops of 2 to 4 mm that a surface shader paints on a pane, all of them under
  way. Give such a pane to `WetGlass`, and keep its texel at .65 mm or finer: with 1 mm the drops blur. The low glass of Gale 38 had both faults.

- **A layer in the wrong place or of the wrong size.** The frame of `boatwater::hull` does not fit the member.
- **Water inside.** Find out which water it is. Drops on a ceiling: the name of the finish (stage 1). Gloss, drops or snow under way
  only: a finish that still goes by the engine's memory of the rain (`boatwater::sheltered`, `boatRain`). Flying drops: `shelter` (stage 2). The sea itself:
  the dry cut. A running sheet: `cabin` (stage 3).
- **Flat ribbons on glass.** Running water painted by a surface shader and smeared by the temporal filter. Draw it with `WetGlass`.
- **Frost or black and white lines seen along a surface.** Small folds at a shallow angle. `foldsSeen` and its twin in `wetglass.hlsl` flatten them.
- **White.** Running water has none. Look for a line brighter than the dry finish, or a mirrored sun under closed clouds.
- **Torn splinters in the drops on glass seen from outside.** A drop bends the view to a point far behind the near seat. `wetLook` follows the
  line of sight to the depth it finds there.
- **A wiper that takes nothing away.** The strip fills up again at once (`WetPane::closes`), or blade and clearing do not share the phase.
- **A track on dry glass.** In `WetPane::sweep` take the smear from the water carried at that point along the rubber.
  Try a single drop after the rain. In [water_wiper_sound](../../../scenarios/water_wiper_sound.txt) check `glass_bare`
  on all four boats during a dry stroke. A smear alone can show even when `glass_water` reads zero.
- **Wires that stand still, nets of streams, chains of beads.** See [the rules](../../../AGENTS.md#water-on-a-windscreen).
- **Water that jumps when boats change.** The panes start with what her coat holds. Each boat keeps her own `Coat`.

## Look at her

Write a short scenario from [water_drops](../../../scenarios/water_drops.txt) or [water_wipers](../../../scenarios/water_wipers.txt).
`boat_wet` wets the boat, `sea_over 1.6` sends a sea over the bow, `glass_wet .4` floods the glass, `wipers 0` to `3` sets the pace and
`wiper_placed .5` holds the blades. `boat_drops`, `glass_drops`, `glass_water` and `wiper_way` can be read.

1. Every finish from half a metre: over an edge, on steel, on teak, on cushions, on glass from both sides. Dials and cabin dry. The drops are
   2 to 5 mm wide and show up to about 1.5 m, from further away a wet finish only shines.
2. Into the cabin from both helm views at 20 knots in rain, then in snow. At a berth it can look dry and still be wrong.
3. From the driver's eyes: rain at rest, a storm under way, through a blow, between two strokes and right behind the blade, day and night.
4. Around her from ahead, abeam and astern, on both sides, at 6, 12, 18 and 22 m, half a second and a good second after a sea.
5. At 5, 20, 30 and 45 knots as far as she goes, and in a turn. Through a shower and two minutes after it.
6. At all four levels and moored beside another boat of the same model.
7. In motion. A film shows ribbons, flicker and wires that a still hides. Send it to the maintainer.

Measure the frame dry and wet at 1080p in the same session, from astern and from the wheel, in a storm. The water on Squall 33 costs up to
2 ms of GPU time for the glass and about 1 ms of the main thread on an M4 Pro. Three things keep it there:

- A surface shader for a boat that never discards includes `SolidEntries.hlsli` in place of the engine's `SurfaceEntries.hlsli`. Otherwise the prepass
  works out the water behind her own walls, 4 ms from the wheel of Squall 33.
- The panes are stepped beside the frame (`m_glassWork` in `WaterSection.cpp`). Call its `wait()` before anything else reads or changes a pane.
- A boat pane out of sight runs at a quarter of the time (`WetGlass::seen`) unless a sea is arriving or still on it.

## Verify

```sh
ctest --preset release -j1 -R '^(boat_water|wet_pane|express_screen|open_screen|cockpit_clearance)$'
ctest --preset release -j1 -R '^(water_drops|water_wipers|water_wiper_sound|water_squall|water_squall_touch|water_angler_wiper|water_angler_touch|water_pilot_wiper|water_pilot_touch|water_express_wiper|water_express_touch|water_open_screens|isles_squall|isles_glass_surge|isles_glass_storm|water_glass_crosswind|water_glass_lagoon|water_glass_fleet)$'
```

The second line starts the game. Run one at a time and add the scenarios of the boat at hand. After stage 2 add `isles_slam`.

Then write down what she has: the [README](../../../README.md#water-on-the-boats) with its list of estimates, the rules in `AGENTS.md` where something new was
learned, the item in the plan, and the sources in the devlog.
