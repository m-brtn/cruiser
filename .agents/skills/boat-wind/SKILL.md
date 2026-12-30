---
name: boat-wind
description: >-
  Let the wind act on the hull of a boat in Cruiser: Saltbay: it carries her off when she stops, turns her, heels her
  and makes her sheer at her anchor. Use when adding or importing a boat, when the outline of a boat above the water
  changes (wheelhouse, hardtop, flybridge, engines), when a boat gets an anchor, and when a boat ignores the wind,
  drifts too fast, spins, or lies dead still at anchor. The wind on sails, spray, rain, flags and aerials has paths of
  its own.
---

# The wind on a hull

Read the rules on [wind on the hulls](../../../AGENTS.md#wind-on-the-hulls). Work from the game root.

## How it works

[HullWind.h](../../../src/sections/HullWind.h) has one load for the whole fleet and a row of five numbers per boat: side area,
front area, length, and how far aft and how high the middle of the side area lies. The coefficients are Blendermann's for
a speed boat. The load knows neither the anchor nor the sails.

| Part | Where |
| --- | --- |
| The load, its sources and the rows | `HullWind` |
| Which row a boat has | `FleetBoat::windage`, and `WaterSection::windage` for Bowrider, Sport Cruiser and the yacht |
| When it acts | `WaterSection::windCarries`: at anchor always, otherwise with **Boat drift** |
| The force on the body, once per tick | `WaterSection::catchWind` |
| A boat that the player has left at anchor | `AtAnchor`, and `WaterSection::leaveAtAnchor` and `swingAtAnchor` |
| Letting go of the keel at rest | `WaterSection::keelHolds`, for the three boats that do not run on `BoatDynamics` |

Nothing animates the swing at anchor. The centre of pressure moves along her side towards the wind as she turns, and that
blows the bow off. The chain pulls it back. The two together make her sheer. If a boat lies still or spins, look for a wrong
number before you add a force.

## Give a boat her row

1. Add her members and the origin of each to `boats` in [windage.py](../../../tools/assets/windage.py). Take the origins from
   the game code, not from the file. Leave the sails out, they have their own wind.
2. Measure her. The script needs numpy, the Python inside Blender has it:

   ```sh
   python3 -B tools/assets/windage.py
   ```

   Compare the result with length times freeboard plus the house. A number that is far off is nearly always a wrong origin,
   which puts the waterline in the wrong place.
3. Put the row into `HullWind.h` and the type into `FleetBoat::windage`. The switch has no default, so the compiler asks.
4. Check the rows of all boats against the exported models:

   ```sh
   python3 -B tools/assets/windage.py --check
   ```

The hull of the motor yacht is built in `HarbourBoat.cpp`. The script does not reach it, her row was measured once from that mesh.

## Try it without graphics

```sh
cmake --build --preset release --target hull_wind_tests
build/release/hull_wind_tests squall      # drift in 6.5 and 11 m/s, engines off
build/release/hull_wind_tests anchor 17   # at anchor, any wind in m/s
build/release/hull_wind_tests left 17     # left at anchor, Squall 33 beside the full model
```

What to look for in calm water:

- **Adrift** she makes 2 to 4.5% of the wind 10 m up. An open skiff of 4 m was measured at 4%. She lies about across the wind,
  the bow a little off it, and heels by a degree or so.
- **At anchor** she comes round within one to four minutes, sooner in more wind, and then sheers. From end to end 50 to 75
  degrees are usual, up to 100 in a gale. The anchor holds.
- **Under way in still air** nothing changes. Her top speed was fitted with the resistance of still air in it, so the
  load counts only what the wind adds. Keep it that way.

A new boat goes into `fleet` in [HullWindTests.cpp](../../../tests/HullWindTests.cpp). If her drift is outside the limits, check the
areas first, then her drag across in `BoatDynamics`. Do not scale the wind.

## See it in the game

Run [water_wind](../../../scenarios/water_wind.txt), and [water_anchor](../../../scenarios/water_anchor.txt) for a boat with an anchor.
A change of boat brings its own weather, so a scenario has to set the wind again after `set cruise`.
Then look at her for some minutes at anchor in a breeze from above and from the wheel: the chain, the bow and the waves
have to agree. Anchor in open water with 60 m clear downwind, in the great bay at x -2170, z -2790 with the wind from 270. By the yard she ends up
against the quay, and her heading there says nothing about the wind. Leave her at anchor for another boat, look back at her and return: [isles_left_at_anchor](../../../scenarios/isles_left_at_anchor.txt) does this.
Stop her with **Boat drift** on, then take the wheel again: she must answer without a jerk.

Tell the maintainer the drift in m/s and percent, the sheer in degrees, and which numbers are estimates.
