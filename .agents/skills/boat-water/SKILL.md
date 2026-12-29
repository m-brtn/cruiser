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
Work from the game root. Squall 33 is the reference for all of it.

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
| `ScreenWipers::units`, `SideGlass::outlines` | The boat's body. Squall 33 is shifted by `Rib::aft` (0.74 m) on the way there |

Saltwind's (x, y, z) is (x, z, -y) in the game. Measure on level 0 with a script over the export, not by eye.

## Stage 1: drops and wet finishes

1. Enter her half length, waterline and middle in `boatwater::hull`. A name that is not listed there gets the figures of Sport Cruiser.
2. Add her finishes to [the unit test](../../../tests/BoatWaterTests.cpp), one line for each kind and each name that is close to a wrong word.
3. Send her materials through `boatwater::finish`. It leaves a material alone that has a surface shader or an alpha cutoff. Such a shader
   needs `QUENCH_SURFACE_LOCAL` and calls `boatWater`, or `glassWater` for a pane.
4. Pass on her state: `FleetBoat::drench` reaches every member of the level on show, `Finishes::pour` the parts drawn as a `BoatModule`.
5. Check that nothing else lives in `custom.y`, `custom.z` and `params[2]` of these finishes.

## Stage 2: water thrown up

1. Measure half her greatest beam for `WaterSection::slamBeam`. The burst starts outside it.
2. Measure stem, deck at the bow, width, foot, front, rake, top and end of the house for `WaterSection::shelter`.
3. Fit the dry cut in [CockpitWater.h](../../../src/sections/CockpitWater.h) for soles under the waterline. See
   [the rules](../../../AGENTS.md#gear-that-moves-with-the-boat) and run `cockpit_clearance`.
4. Watch a blow from the driver's eyes frame by frame. No drop may be inside, and none may start away from the hull.

## Stage 3: seas that run off

`boatwater::Seas` keeps the last two seas, `boatSea` in [BoatWater.hlsli](../../../shaders/BoatWater.hlsli) draws them.

1. Give her wheelhouse to `boatwater::cabin`, a hand's breadth inside the glass. Without it the sheet runs through the house. An open
   boat has none.
2. Look at what her shader does with `custom.x` and `custom.w`. The seas ride there on top of the heading, which stays below 1, and the lamp
   switches, which stay below 2048. The launches drawn by `sand.hlsl` carry the packed colour of the sea in `custom.x`. For them
   the seas need another place first.
3. Her shader calls `boatSea` with the whole of `custom`, ahead of `boatWater`. The house arrives in `params[1].yzw`, and only a shader
   that defines `BOAT_CABIN` reads it. Check that these three numbers are free in her materials.
4. Let `FleetBoat::drench` and `WaterSection::seaOver` serve her. Both ask for `Squall` today.
5. `wetScreen` sets the air for the seas and returns before that for a boat without a wheelhouse. Take the seas out of that condition.

## Stage 4: water on the glass

`WetPane` follows the water in metres of a pane and knows no boat. `WetGlass` draws it after the temporal filter. What a boat
brings is geometry.

1. **Look at the shape first.** A pane is flat. `WetPane` takes any outline, `WetGlass` draws four corners. Bowrider and Jet 190
   have curved wings and a gate between them. Those need work on both files. Say so before starting, and never flatten the glass.
2. **Outlines.** Four corners on the outer face, against the clock seen from outside, with axes across to the right, up along the glass and off it.
   Let `wet_pane` compare them with the exported panes at every level, as it does for `SideGlass`.
3. **The front.** Find where the air parts (`ScreenWipers::parts`) and how far it is from there to the edge of the whole front, pillars
   included (`front`). They decide which way the drops run at speed.
4. **The sides and the roof.** Side windows get a share of wind and spray, and `Air::runoff` from the roof above. Without a roof there is none.
5. **A pane that moves.** Multiply its pose into `Pane::frame` and turn the axes of `pull` and `wind` with it. The water stays on the pane.
   No boat does that yet: Squall's hatch and the gates have no simulated water.
6. **Hand the pane over.** Its member gets a negative `custom.z` in `drench`, or the water is drawn twice.
7. **Wipers.** Read the maker's manual for travel, speeds, interval and parking. One function gives the edge of the rubber for a
   phase, and both the picture and the clearing call it. Squall 33 has pantographs, described in
   [her pack's guide](https://github.com/m-brtn/saltmarsh/blob/main/Library/packs/squall-33/README.md#wipers), and Saltwind's `Library/squall_check.py -- wipers`
   measures their gaps. A single arm turns its blade, so it needs its own `edge` and `pose`. `WetPane::step` takes any edge. The shader draws the rim of the wiped field from `Pane::sweep`: check it.
8. **The switch.** Give it to boats that have wipers, on the same key and pad as Squall 33 (`O`, D-pad up). Show it in the HUD and the help.

### One table instead of a second branch

The glass is written for one boat. These places name her or carry her figures:

- `hasWheelhouse()`, which gates `wetScreen`, the switch and the hatch alike;
- `WetGlass::front` and `panes`, `SideGlass::members`, the loop over `PortSash` to `StarboardScreen` in `drench`;
- in `wetScreen` the point on the front (0, 1.5, -2.4) for the distance and the air, the 3.4 m that a sea flies from the bow to the glass in
  `seaOver`, the shares `lee` and `takes`, and what the roof sheds.

With the second boat put these into one description for each boat and let all of them read it. Keep the estimates marked as such.

## Look for the usual faults

- **Water inside.** Find out which water it is. Drops on a ceiling: the name of the finish (stage 1). Flying drops: `shelter` (stage 2). The sea itself:
  the dry cut. A running sheet: `cabin` (stage 3).
- **Flat ribbons on glass.** Running water painted by a surface shader and smeared by the temporal filter. Draw it with `WetGlass`.
- **Frost or black and white lines seen along a surface.** Small folds at a shallow angle. `foldsSeen` and its twin in `wetglass.hlsl` flatten them.
- **White.** Running water has none. Look for a line brighter than the dry finish, or a mirrored sun under closed clouds.
- **A wiper that takes nothing away.** The strip fills up again at once (`WetPane::closes`), or blade and clearing do not share the phase.
- **Wires that stand still, nets of streams, chains of beads.** See [the rules](../../../AGENTS.md#water-on-a-windscreen).
- **Water that jumps when boats change.** The panes start with what her coat holds. Each boat keeps her own `Coat`.

## Look at her

Write a short scenario from [water_drops](../../../scenarios/water_drops.txt) or [water_wipers](../../../scenarios/water_wipers.txt).
`boat_wet` wets the boat, `sea_over 1.6` sends a sea over the bow, `glass_wet .4` floods the glass, `wipers 0` to `3` sets the pace and
`wiper_placed .5` holds the blades. `boat_drops`, `glass_drops`, `glass_water` and `wiper_way` can be read.

1. Every finish from half a metre: over an edge, on steel, on teak, on cushions, on glass from both sides. Dials and cabin dry.
2. From the driver's eyes: rain at rest, a storm under way, through a blow, between two strokes and right behind the blade, day and night.
3. Around her from ahead, abeam and astern, on both sides, at 6, 12, 18 and 22 m, half a second and a good second after a sea.
4. At 5, 20, 30 and 45 knots as far as she goes, and in a turn. Through a shower and two minutes after it.
5. At all four levels and moored beside another boat of the same model.
6. In motion. A film shows ribbons, flicker and wires that a still hides. Send it to the maintainer.

Measure the frame dry and wet at 1080p in the same session, from astern and from the wheel, in a storm. The water on Squall 33 costs up to
2 ms of GPU time for the glass and about 1 ms of the main thread on an M4 Pro. Three things keep it there:

- A surface shader for a boat that never discards includes `SolidEntries.hlsli` in place of the engine's `SurfaceEntries.hlsli`. Otherwise the prepass
  works out the water behind her own walls, 4 ms from the wheel of Squall 33.
- The panes are stepped beside the frame (`m_glassWork` in `WaterSection.cpp`). Call its `wait()` before anything else reads or changes a pane.
- A pane that is out of sight runs at a quarter of the time (`WetGlass::seen`).

## Verify

```sh
ctest --preset release -j1 -R '^(boat_water|wet_pane|cockpit_clearance)$'
ctest --preset release -j1 -R '^(water_drops|water_wipers|water_squall|water_squall_touch|isles_squall)$'
```

The second line starts the game. Run one at a time and add the scenarios of the boat at hand. After stage 2 add `isles_slam`.

Then write down what she has: the [README](../../../README.md#water-on-the-boats) with its list of estimates, the rules in `AGENTS.md` where something new was
learned, the item in the plan, and the sources in the devlog.
