---
name: running-trim
description: >-
  Make a powered boat of Cruiser: Saltbay get onto the plane believably: the bow climbs over the hump, comes down at
  speed, the hull rises, and trimming the engines lifts the bow. Use when adding or importing a powered boat, when
  changing her mass, hull, engines or top speed, and when a boat runs flat, does not lift her bow under throttle,
  jumps, porpoises, goes over backwards or does not answer the engine trim. Wake, spray, engine sound and the wind on
  the hull have paths of their own.
---

# How a boat runs

Read the rules on [propulsion and running trim](../../../AGENTS.md#propulsion-and-running-trim-on-a-new-boat).
Work from the game root.

## Why this goes wrong

`quench::BoatDynamics` gives a planing hull lift, the drag of the hump and *one running angle for all speeds*. A new boat
therefore gets onto the plane and reaches her speed, so everything looks finished, and she still runs flat. Angler, Jet 190
and Spark 90 shipped that way: 1.7, 1.6 and 0.2 degrees where the hull should show 3 to 6. Nobody noticed, because
the checks looked at speed only. The bow needs a curve of its own.

| Boat | Where her angle comes from | Her check |
| --- | --- | --- |
| Squall 33, Angler, Jet 190, Spark 90 | a row in [RunningTrim.h](../../../src/sections/RunningTrim.h) | `running_trim` |
| Gale 38 | [PilotDrive.h](../../../src/sections/PilotDrive.h), fixed shafts | `pilot_trial` |
| Bowrider, Sport Cruiser | `WaterSection::runningLoads` | `water_planing` |
| Thunder | none: the maintainer keeps her flat | none for the angle |
| Motor yacht, Sloop 22, Tiki 26 | displacement hulls, no climb | `water_planing` for the yacht |

## See it before changing anything

The trial floats the real boat with the game's own forces, without graphics, in under a second:

```sh
cmake --build --preset release --target running_trim_tests
build/release/running_trim_tests angler   # or jet, spark, squall, thunder, all
```

It prints the start from rest second by second, the angle at a held throttle, a turn at full lock and the run with the
engines right out. Keep the output of the old code: every later step is compared with it.

What to look for in calm water:

- **From rest at full throttle** the bow climbs within 2 to 4 seconds, peaks at a beam Froude number of 1.2 to 1.8 and
  comes down by at least 1.5 degrees while she gathers speed.
- **At a held throttle on the hump** the bow stays up. If it is high only while she accelerates, the angle comes from the
  thrust below the centre of mass and the curve is missing.
- **At full speed** she keeps about 2 to 4 degrees. Near 0 looks nailed to the water.
- **The hull rises.** Compare the height of the middle, not of the bow.
- **Engine trim** lifts the bow by at least a degree on a boat of the size of Angler. A fast light hull such as Squall 33
  gains speed instead. Fixed shafts and waterjets have no trim.

## Give her a curve

1. Take her loaded mass, the beam *between the chines* (not the greatest beam), the deadrise and the distance of the centre
   of gravity from the transom. Measure the model in Saltwind and check the prototype. Say which of them are estimates.
2. Ask the [calculator](scripts/savitsky.py) what a bare hull does:

   ```sh
   python3 .agents/skills/running-trim/scripts/savitsky.py 1410 1.95 18 1.98 5.35
   ```

   Aim at its shape, and at or a little under its angles. The method leaves out the engines, the air and strakes.
3. Add a row to `RunningTrim` and the type to `FleetBoat::runningCurve`. `climb` and `up` make the hump, `settle` and
   `down` the way down. The numbers are the angles of a hull afloat. The planing load stiffens her, so read the
   result from the trial and correct the row, not the other way round.
4. Add her to `limits()` in [RunningTrimTests.cpp](../../../tests/RunningTrimTests.cpp). The test fails for a type without
   limits. A boat without a curve needs a reason there in words.
5. Keep her top speed. The drag of the climb ends on the plane, so it should move by less than a knot. If it moves more,
   `resistance` counts an angle that she keeps.

For engines that tilt, `FleetBoat::tiltThrust` turns the thrust and `PlaningTrim` shifts the support. If the trim is too weak to
see, use `RunningTrim::shaftGain` rather than more thrust.

## Go to the edges

A curve that is right in calm water can still throw the boat. Before it ships, compare old and new code:

- **Engines at the end of their range, full throttle, from rest.** 20 degrees, not a round number below it. With too
  much gain at the hump Angler stood on her stern after 4 seconds and went over, and at 16 degrees nothing showed.
- **Head, bow, beam and following seas** of 0.4, 0.8 and 1.5 m with the engines in and out. Watch the highest bow, the
  lowest bow and the load when she lands. The gain has to fade as the hull leaves the water.
- **Full lock.** More lift takes heel away: Jet 190 leaned 13 degrees before and 10 after. Weigh one against the other.
- **Throttle off at speed** and every held throttle from 20 to 100%. In calm water the angle may not swing by itself.
- **Jets**: the intake stays under water, or the pump runs dry on the hump.

## See it in the game

Record [the start](../../../scenarios/water_craft.txt) from abeam, camera low over the water: at rest, on the hump and on the plane.
The bow, the spray and the wake have to agree. Check the view from the helm: a higher bow may hide the water ahead.
Run `running_trim`, `planing_trim`, `water_trim`, `water_craft`, `water_planing` and the boat's own scenarios. After a change
of the running height add `water_transom` and `water_drives`.

A new boat also needs her areas for the [wind](../boat-wind/SKILL.md).

Tell the maintainer the angle at the hump, the angle and speed on the plane and the rise in centimetres, before and after.
