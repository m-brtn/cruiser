# Cruiser: Saltbay

Cruiser: Saltbay is a coastal boating game built on [Quench 0.47.2](https://github.com/m-brtn/Quench/releases/tag/v0.47.2).
Cruise a [great bay](#great-bay) under wooded mountains, fly the Cay 172 over the ridges or direct the fleet from the chart.

[Try the WebGPU boating demo](https://m-brtn.github.io/Quench/?--helm) ·
[Play on macOS](#play-on-macos) · [Free cruise HUD](#free-cruise-hud) · [Lifeline](#lifeline) · [Last Light](#last-light) · [Controller](#controller) · [What's new in 0.34.1](docs/releases/v0.34.1.md)

In the Quench web demo, hold **W** to accelerate and use **A/D** to turn.
Watch the spray on the outside of the turn, then press **B** to compare the
three boats. Launch the full game for the [harbour fleet](#harbour-fleet),
[Strategy](#open-sea-strategy), Strand Key and the [floatplane](#fly-the-cay-172).

## Open Sea strategy

Run `./build/release/cruiser --strategy` or choose **Esc → Debug → Strategy** in the home lagoon.
From Strategy, choose **Esc → Debug → Free cruise** to return. The home lagoon (`--helm`) also
accepts **2** for Strategy and **1** for Free cruise. Switching keeps each scene's state in memory.

The Sport Cruiser starts selected. Left-click a boat or use the vessel names at the bottom left.
Right-click the sea or mini-map to send it to a point on the 1.2 km square chart.
Each boat turns, accelerates and brakes independently. A new order replaces that boat's route.

Hold **Shift** and right-click to append a stop. Queue up to eight stops per boat,
including the current one. **Backspace** removes the last stop. On the full map use
**+ Waypoint** to add stops by clicking or tapping, **Finish route** to leave that mode
and **Undo** to remove a stop. Each leg can include several bends around shoals.
The chart numbers the selected boat's stops and shows the remaining distance.
On the water, dots trace the current leg. The selection marks fade as the camera
settles on the boat and return when you zoom out or pan away.

A coral marker shows the destination on the water and on the mini-map. The autopilot uses the
same throttle, steering, buoyancy and drag as Free cruise. The wheel needs forward or reverse
motion to turn the hull. The pilot can reverse to a nearby point astern or back up for room
to approach a close target off the beam. Allow room for the turn and for braking.

The home chart shows seven small islands and Strand Key. Find its long beach
290 m east and 365 m south of the origin. Approach from the south to see
the driftwood, gravel banks and flowering dunes. All three boats can cross the eight submerged
reefs visible through the water. The pale sand around each island rises to a beach where you can run
aground in **Drive**. The autopilot checks depth across the hull's path, slows near
shoals and looks for a detour when a crossing is too shallow. Click on an island to stop
in open water on the approach side. If no safe route exists the pilot brakes.
See the [seabed design rules](#seabed-design-rules) when editing the chart.

Select **Cay 172** in the fleet list or left-click the floatplane. Right-click the water
or the mini-map to send it to a point. On a touchscreen, tap the unit and then the water.
It takes off and circles roughly 120 m from the point at about 40 m altitude. At speed the
pilot banks about 56° in the orbit and can command up to 65° in a turn. Occasionally the
Cay makes a **Low pass**, skims the water with the inside wing and climbs back into the turn.
A new order moves the centre of the orbit, even during a low pass or landing approach.
With the plane selected, choose **Land** or press **L**. The pilot leaves the circle,
lines up for a straight approach and slows on the water near the last point. If the floats
skim past the touchdown area, the pilot goes around. On the water, **Abort** or
**L** cuts power and lets the plane slow down. Give another order to take off again.

Choose **Fly** or press **M** with Cay 172 selected to take the controls on the water
or in the air. The camera moves behind the same plane. Press **Space** for full power,
**A/D** to bank, **Down/Up** to raise or lower the nose and **V** for the cockpit.
The radio shows the bearing and range to the cruiser. **R** resets just the plane on the
water. After a crash the flight controls offer **Retry**. See [flight controls](#fly-the-cay-172).

Choose **Strategy** or press **M** to hand the controls back. In flight the pilot resumes
circling the last destination, or the handover point inside the chart if no order was active.
Taking over cancels a landing. On the water the pilot cuts power and slows to a stop.

Each unit keeps its orders while you select, drive or fly another unit.
During a crossing the smaller boat usually slows to pass astern. On reciprocal
courses the pilots check for room to pass on separate tracks. **Giving way**
marks a speed or course adjustment. The original stops remain in the queue.
Drive leaves the helm with you. Allow space for braking, especially when
retasking a boat in a narrow channel.
**Space** pauses the whole scene on the chart.

Select a boat and choose **Drive** or press **M** to take the wheel in Open Sea.
This resumes a paused chart and clears the selected boat's route. The camera moves behind the
same boat over 1.25 seconds. You can steer immediately. Speed, heading, wake and weather
carry through the transition. Use **W/S** for thrust and reverse, **A/D** to steer,
drag to look around, scroll to zoom and press **C** to restore the chase view. On touch
screens, steer on the left and use the throttle on the right.

Choose **Strategy** above the boat or press **M** again to return. The chart follows the
boat at the previous zoom and angle. The autopilot brakes until you give a new order.
**Esc** opens the [pause menu](#pause-menu) in either view. **Free cruise** remains a separate scene.

Both modes share the settings in **Esc → Graphics**. Open **Esc → Debug** to change
**Time of day** and **Weather** for the current scene. **H** shows the advanced panels for wind,
swell, water colour and sun direction. Press **H** again to return to the chart controls.

**Thunderstorm** and **Moonlit storm** use the Storm cruise sea in Strategy, Drive, Fly
and Free cruise. Both set a 19 m/s wind and 2.5 m swell with a 7 s period. Changing
weather keeps the clock and current. Leaving either storm restores the previous sea
settings. For moonlight choose a night hour and enable **Graphics → Clouds → Volumetric**
to see the illuminated storm clouds.

The two storm presets share a 680 m cloud base. Daytime storms use a weak
directional light, cool diffuse fill and a layer of spray near the sea.
In Free cruise the spray thins above the channel, so the upper floors and
lit rooms remain visible while the waterfront disappears into the haze.
The Sea mist preset keeps its own low fog layer.
The storm sea shortens the view through deep water while leaving shoals visible.
The 19 m/s wind falls in [Beaufort force 8](https://www.weather.gov/media/marine/ObservingHandbook1_2010_508_compliant.pdf#page=44).
The wave spectrum and the water used for navigation stay independent of these lighting choices.

The tactical camera sees through the cloud layer and distant curtains of rain or snow.
Drive and Fly restore the full cloud view. Rain, snow, wet surfaces and lightning
still follow the selected weather in each view.

Every weather has a top. A plane that climbs through the clouds comes out into the sun, with a blue sky, a sunset or
the moon over them. With **Graphics → Clouds → Volumetric** a storm lies there as a closed white bank with a few towers
standing out of it. **Layer** shows the same clouds with less detail for about two thirds of the price. On the
website, and where a device cannot hold their shapes in memory, that level is a flat sheet, which costs next to nothing.

On the great bay single [showers](#passing-showers) drift by in **Fair**, **Cloudy** and **Trade winds**.
In steady **Rain** the cloud base comes down in patches. The [morning view from the pier](scenarios/isles_yard_rain.txt)
shows soft folds overhead and finer wisps in the distance. Compare `deck.png` and `drift.png` a quarter second apart,
then look up in both cloud modes. The [flight check](scenarios/isles_clouds.txt) crosses the base and climbs above it.

With Quench's `WaterCurrent` API, **Esc → Debug → Current** sets speed (0–3 m/s), direction of flow
(0° north, 90° east) and turbulence independently of the wind. The default is 0.5 m/s north
with 25% turbulence. **Wake foam & waves** carries the existing wake and **Propeller wash**
carries the froth and submerged jets. Each switch controls drift only. Set speed to zero to
stop all current. **Boat drift** is optional in Free cruise and always off in Strategy. It lets the
[wind](#wind-on-the-boats) carry the boat too, also with the current at zero.
Each mode keeps its settings for the session. Older engine pins omit the current controls.
Run `ctest --preset release -R water_current --output-on-failure` to check both modes.

| Input | Action |
| --- | --- |
| Drive / Fly / Strategy or M | Switch between the chart and the selected unit’s controls |
| Left-click a model or use the fleet list | Select and follow that unit |
| Right-click on water or tap the touchscreen | Set the boat destination or the centre of the plane’s orbit |
| Shift + right-click / + Waypoint | Append a stop to the selected boat’s route |
| Backspace / Undo | Remove the last stop |
| Lifeline / J | Open the rescue briefing or resume the active operation |
| F3 | Toggle additional readings, including FPS during live play |
| L or Land | Land the selected plane or cancel takeoff |
| Left-click on water | Leave the current order unchanged |
| X or Stop | Clear the selected boat’s route and brake |
| WASD, arrows, left drag or finger drag | Pan and release follow mode |
| Wheel, + / -, pinch or zoom buttons | Zoom between 24 and 250 m from the camera target |
| Middle drag or Alt (Option) + left drag | Rotate horizontally and tilt vertically |
| Q / E | Rotate the view |
| Z / C | Lower the camera angle / look more directly down |
| Click compass / R | Face north / restore camera and follow the selection |
| F or click Follow | Follow the selection |
| Click Following | Release the camera |
| Left / right click on the mini-map | Move the camera / send the selected unit |
| Map or N | Open the world map. Return with N, Esc or Back to strategy |
| Space | Pause movement while keeping navigation and orders available |
| Esc or P | Open the pause menu, go back one page or resume from the first page |

Manual tilt holds through zoom changes until R resets the view. The mini-map stays north-up. The scale above it measures distances at the centre of the main view.

Strategy, Drive, Fly and Free cruise use Saltwind models for all trees.
The island set includes twelve coconut palms, three fan palms, two date palms,
seven broadleaf trees and four mangroves. Free cruise also uses three street
trees and two compact rosette palms. The game places, colours and animates
instances. Saltwind supplies the resting meshes, materials and detail levels.
The home islands have distinct plant groups and each outer island keeps
its mix when its sector reloads. Horizon palms use the same coconut family
at LOD 3 and fade with the distant bank.

Each stand of mangroves and each island's upland grove use all available
variants of a family before repeating one. Further plantings favour the
model whose closest copy is farthest away. In Strategy, trees on low
ground and younger neighbours sit below the dominant crowns.

Mangroves follow the waterline in both directions from a sheltered site.
The stand fills out on wet sand, tapering towards the ends and shallows.
Each patch has at most 30 trees. Roots follow the rendered shelf from
26 cm below sea level to 42 cm above it. Crowded stretches can support
smaller groups, with a minimum of seven trees.

Island groves blend from LOD 1 to LOD 3 by 36–96 m depending on height.
Both levels share a ground pivot and wind response. The strategy wind
fades between 140 and 360 m. Free cruise follows the distance settings.
Between 9 and 20 m/s at ten metres, the stems gradually take a stronger
load from gusts at crown height. Palms lean most, broadleaf trees less
and mangroves least. The outer branches respond faster than the trunk.
The game builds from the checked-in GLBs without the catalog.
Saltwind owns reusable models and their LODs. See [model sourcing](AGENTS.md).
Update the catalog first. Import the published meshes and verify the resulting
GLBs and credits byte for byte from the game checkout.

```sh
python3 -B tools/assets/import_groves.py ../saltmarsh/Library
python3 -B tools/assets/import_groves.py ../saltmarsh/Library --check
python3 -B tools/assets/import_strand.py
python3 -B tools/assets/import_strand.py --check
```

The check uses the sibling checkout only during asset updates. The
Saltwind offline exporter still reads the historical plant definitions
in the game repository. Keep these available for catalog builds. Neither game mode
calls the tree generators, including while a detailed model loads.

The low vegetation uses Saltwind's Coastal Shrub and Sea Oats models from
[`assets_src/vegetation`](assets_src/vegetation/). The three variants of
each come from the Vegetation catalog. Sea oats blend from LOD 0 to LOD 3
between 7 and 15 m and fade between 42 and 75 m. Shrubs switch between
24 and 42 m and fade by 125 m. The dry banks carry clumps of grass, while
the shoal material shows patches of gravel through the water.

Strand Key uses Saltwind's Coast collection. The island bed doubles as the
one-metre depth grid for navigation. The Blender placement list aligns each
stand of grass and daisies with the local slope. Each stand switches between
four Saltwind models, with staggered distances and 5% hysteresis. Grass
changes near 6, 12 and 29 m, daisies near 9, 18 and 39 m. The two far
levels use silhouettes baked from the near plants. The grass thins out
between 65 and 96 m and the flowers between 85 and 115 m. Branches
follow the water at both ends. Run the strategy_strand and strategy_roof
scenarios for close and distant views of the island and night lighting.

The home lagoon also uses Dune meadow and Beach daisies on the two natural
banks. Both modes share the four Saltwind levels for Cleft limestone,
Undercut reef ledge and Limestone spur. Rock Face 03 supplies the colour,
normal and packed surface maps. Small flakes disappear before the larger
ledges as the projected area shrinks. The lagoon has additional turtle grass
beds between outcrops and broken stretches of gravel on the exposed bottom.
Run `scenarios/water_lagoon.txt` for views from below the surface, from
above the reef and from the sand out to the full spit.

In Free cruise the outer keys and the home island's two ends, shores and
northern tip carry closed woods. [KeyWoods.h](src/sections/KeyWoods.h) plans
each wood from its own shoreline: trees on the high ground, sea grape down
to the beach, leaning coconuts at the edge, mangroves on still shores, and
oats, grass and daisies on the open sand. The home woods keep clear of
buildings, paths, boulders and the keeper's yard.

Corals grow on the outcrops of the home lagoon and its shelf. `reefCover` in
[CoastGeometry.h](src/sections/CoastGeometry.h) draws their outline and also
colours the bed, so a reef keeps its shape from the air after its single
heads have left the picture. The six forms and their four levels are the
ones of the coral gardens below. Nothing grows higher than 1.3 m under the
surface.

Cay 172 has a complete cabin with two skylights and a wraparound window above the lined baggage bay.
The livery, wing skins, instrument panel, trim and seat leather each have a 4096 × 2048
base colour map at LOD 0. The [four aircraft exports](assets_src/aircraft/CREDITS.md) share the same
48 joints for flight, water steering, the controls and every pointer on the panel.
The cockpit always uses LOD 0. External views use the
half-height of the camera view at the aircraft, with transitions near
5.5, 18 and 48 m and 10% hysteresis. The game warms all four levels on
load to avoid reading the models when zooming. Run `strategy_cay_lod`
to check the selected levels and `scenarios/strategy_cay_cost.txt` to
profile each view and a sweep on the 16 km chart.

At 500 rpm and above, the Cay switches from solid blades to the
[Saltwind shutter profile](assets_src/aircraft/Cay172-Shutter.glb).
The spinner remains opaque. The shader broadens two arcs with rpm and
frame duration. At a half-turn per frame the profile loses all angular
contrast to avoid a stationary silhouette. The minimum exposure is 1/48 s.
The spinning blades let most of the view through. The scenery behind them keeps
its own motion during temporal smoothing, including the trees below the nose in chase.
The aircraft simulation and engine audio retain the actual shaft speed.

The hulls, floats and skimming wingtips leave a foam
trail for up to 16 seconds. The foam spreads across the course, breaks into
patches and thins even in still water. This layer follows the wake current beyond
the wave solver’s 128 m square. It fades at grazing angles and between 420
and 600 m from the camera. Pausing stops its clock. Disabling wakes clears it.
Run the `strategy_effects` check for close and distant captures.

The **World map** shows the entire 1.2 × 1.2 km play area. Each labelled square
is 200 m across. The outline shows the current camera view. Choose a fleet row
to follow that unit and see its destination. Left-click or tap the map to move
the camera there and close the map. Right-click to issue an order while keeping
the map open. On touchscreens choose **Set course** before tapping a destination.
This leaves **+ Waypoint** mode and arms a single order. **Cancel** keeps
the current route. A valid tap replaces it. Choose **Finish route** to stop
adding waypoints and return to browsing the map.
Opening the map keeps the current pause state. Use **Pause** or **Space** to
plan orders while time stands still.

### Lifeline

In Strategy, choose **Lifeline** or press **J**. Confirm with **Start planning** or
**Enter**. This resets the fleet and opens a paused chart. Six people are waiting
on three vessels. Deliver everyone to **Motor Yacht** within three minutes of
simulation time. You can pause to change orders. Pick a launch and click or tap
a call sign, then use **+ Waypoint** to queue the return to **Base**.

- Bowrider has two seats. Sport Cruiser has three. A full launch skips pickups
  until it has room again. The rescue count only increases on handover to the yacht.
- Sloop 22 (A) needs two seats and Jet 190 (B) needs three. Search the last reported
  area around C for the sixth survivor. A pass by Cay 172 or a nearby boat reveals
  the Tiki 26. A launch assigned to search C will adjust course when spotted.
- Stay alongside for 2.5 seconds at 3 knots or less. The receiver also has to slow
  down. The yacht can move to a new rendezvous while the launches are away.
  Return orders follow the receiver. Take over in **Drive** for a manual pickup.
- Losing the receiver, both launches or a launch with passengers ends the operation.
  **J** opens the briefing again. Use **End operation** to return to a fresh fleet.

For a first run, send Cay to C and Bowrider to A then Base. Queue B, Base, C, Base
on Sport Cruiser. Resume and watch the approaches. On a second run try moving
the yacht south to shorten the last leg. The game saves your fastest completed
time to tenths of a second in `lifeline-best-v1.txt`. Scripted runs keep a separate
record in memory. Run `ctest --preset release -R 'lifeline|strategy_(route|rendezvous)' --output-on-failure`
to exercise departures, search, transfers, moving the yacht, restart and touch controls.

Run `ctest --preset release -R strategy --output-on-failure` for the navigation and scene checks.

### Large chart experiments

Run `./build/release/cruiser --strategy-km 16` to explore a 16 × 16 km chart.
The other test sizes are 4 and 8 km. They have 20, 68 and 260 islands at
4, 8 and 16 km respectively. Plain `--strategy` retains the 1.2 km chart.
Use **N** to issue a long-distance order or jump to an island, then **F**
to follow the selected unit again.

The central 2 × 2 km of terrain stays loaded on the test maps. Outside it,
the game builds kilometre-square sectors near the camera. The loading radius
is 650 m overhead and 1,450 m in Drive, Fly and low-angle views. The nearest
350 m loads immediately on a jump. The remaining buffer fills one sector per
frame. Sectors unload 240 m beyond the loading radius. The fleet keeps moving
and querying depths independently of which sectors have been drawn. The world
map uses the island descriptions directly.

Outside the detailed sectors, seven shared meshes show the island profiles
and palm silhouettes out to the edge of the chart. Quench Cluster LOD selects
geometry at a 1.5 pixel error budget. On approach in Fly and Drive, the
shore and individual plants gradually replace the silhouette between 1,400
and 850 m of horizontal distance from the island centre. Both versions use
complementary screen coverage, so reversing course retraces the transition.
Distant meshes have no collision or wave interaction. In Fly and Free cruise
the view transitions from sea-level haze to the aerial profile between 12
and 72 m. Cloud cover, precipitation and daylight control visibility.
Sea mist stays close to the water. Run `water_aerial` to compare the same
shoreline in daylight, moonlit storm, rain and mist.

Run `strategy_stream`, `strategy_crossing` and `strategy_horizon` with CTest
to check a remote order, revisiting an island, crossing the home boundary
by boat and plane, and cluster selection in Fly and cockpit views.
For timing on macOS, repeat this command with each size or with `--strategy`.

```sh
./build/release/cruiser --strategy-km 16 --window 1440x810 --offscreen --no-settings \
  --script "$PWD/scenarios/strategy_scale.txt" --user-dir "$PWD/build/scale16"
```

The log separates the two stationary views from the camera jump.
`nav_order_ms` measures synchronous planning time. `nav_sectors` excludes
the home group. `nav_depth_tiles` counts cached channel grids.

## Shape the island

The [map editor](editor/README.md) changes the ground, the sea bed, woods, flowers and single trees of Great Bay by hand and sends the map to the game.

## Film the current game

[Studio](studio/README.md) holds the repeatable Sea Trials demo and Saltwater Rush promo.
Run `./studio/studio list` for the shot timings or `./studio/studio preview promo --take eyes`
to see the Jet 190 turn from the helm.

## Play on macOS

Download the [Mac release](https://github.com/m-brtn/cruiser/releases/tag/v0.34.1)
for Apple silicon on macOS 14 or later. Extract the ZIP and launch `Cruiser Saltbay.app`.
It keeps the settings and records of earlier versions.
The local ad-hoc signature is not notarized.

### Build from source

Install Xcode with the Metal toolchain, CMake 3.28 or newer, Ninja, Python 3 and Git LFS.
Run the following from the checkout. The first configure downloads the pinned engine and its dependencies.

```sh
git lfs install
git lfs pull
cmake --preset release
cmake --build --preset release
./build/release/cruiser
```

To update recordings and credits next to an existing desktop executable, run
`cmake --build --preset release --target cruiser_update_sounds`. This target skips the game and model packing.
New playback code still needs a new executable.

For code work with assets already present, configure with `cmake --preset release -DQUENCH_STAGE_DESKTOP_ASSETS=OFF`
and build `cmake --build --preset release --target cruiser`. The setting persists. Set it back to `ON` to stage assets
with the executable again. The default build still includes assets. To force a fresh cook of all groups, change
`QUENCH_COOK_GENERATION` to a new value at configure time and run the default build.

The game opens on its [main menu](#main-menu). **Start** takes the Jet 190 to the [great bay](#great-bay) by default
on desktop. Use **Select Boat** and **Select Scene** to change the departure. The complete home lagoon fleet remains
available with `--helm`.

To open directly in the Jet 190 with audio and the live readout, run
`./build/release/cruiser --jet --fps --window 1440x810`. The window dimensions
are in points. At 100% render scale the game uses the drawable pixel size
on a Retina display. Leave `--frame-size` out of a normal launch. It sets
a fixed capture resolution. **F3** toggles the readout during play.

### Main menu

The arrow keys, Tab or the D-pad move focus. Enter, Space or **A** choose. The same controls take a
click or a tap. Focus brightens the button background while the label and icons stay still.
Focus turns **Start** mint and **Quit** pink. A press briefly compresses the button. The hit areas stay in place.
**Start** has focus when the menu opens. On desktop, **Settings** and **Quit** sit at the bottom left.
Escape quits from the first page. Phones leave **Quit** to the system.
On a phone, the boat and scene selectors sit together. **Start** and **Settings** are at the bottom
of the home page. In either picker, browse with the bottom arrows and tap **Customize** at the top
right to make changes. The chevron at the top left takes you back with your choices.
Home and **Select Boat** share the same water, lights and camera. Home holds
the camera still while the water moves. Open **Select Boat** and the craft
appears in place. **Back** removes it and holds the last view until you return.
The camera travels across the pool to **Settings**. You can turn back partway.
**Select Scene** opens the full-screen chart.

The arrows switch craft directly. The camera eases to the new
craft's opening pitch and distance around a fixed point before its normal
shots play. The chart uses a short moving dissolve.

- **Start** loads the chosen scene behind a mint glass progress bar on a graphite track. At 100% the bar springs shut.
  The squares then turn to reveal the scene. The first run without the Metal toolchain can spend a minute
  compiling shaders. The driver caches them for later runs. In Free cruise, leave the throttle in neutral
  and press **I** to [start the boat’s engines](#stop-and-start-the-engines) before getting under way.
- **Select Boat** opens the [real-time studio](src/BoatShow.cpp). Use Left and Right or the two arrows to browse
  Sport Cruiser, Cay 172, Jet 190, Bowrider, Squall 33, Gale 38 and Angler. **Back**, Escape or **B** keeps the displayed craft.
  On desktop both pickers have **Back** at the top left and **Customize** below it. **Start** is on the home page.
  The maker's mark, where known, sits above the model name. On a phone these appear below
  the back button, with dimensions and propulsion along the bottom.
  In the studio each craft floats on a clear, gently rippled surface. The motion is an approximation.
  Fifteen samples of the rendered waves give the height and slope under the hull, with less roll than
  the wave slope. The boats show their night lights at berth. Jet 190, Bowrider, Squall 33, Sport Cruiser
  and Angler light the water through their transom lenses. Gale 38 shows the white anchor light.
  Angler carries the paired Saltwind lenses in the rings on the teal band, above the water between the
  outboards. Their size, beam angle and output are visual estimates. Her cockpit uses the same lamp as at sea.
  In Free cruise, **B** opens this fleet and **F** cycles through it. Each change starts the new craft at the
  chosen point, or at the default point for the scene. The other six stay out of the water.
- **Customize** in Select Boat moves the camera to a steady three-quarter view. Click or tap a swatch,
  or use Left and Right on the keyboard or D-pad. On phones the maker, name and type stay under
  the back button as the camera turns. Only the finish name appears above the swatches at bottom left.
  Wide desktop windows show larger samples of the artwork. **Back**, Escape or **B** returns to the flyby.
  Return to the home page to take the displayed finish to sea. Each craft keeps its own choice for the session, including
  when you change helms in Free cruise. A fresh launch restores the factory colours.
  Gale 38 offers Signal Red, Carbon, Marigold, Breakwater and Sea Green. The flybridge coaming and
  roof take the hull colour. Her wheelhouse stays white.
  Squall 33 offers Ivory, Sprint, Apex and Mint. Sprint has two blue stripes on white, with the blue
  name centred in the lighter stripe. Apex pairs the dark window pillar colour with
  turquoise lettering. Mint uses the factory stripe colour with the original dark lettering.
  Only the rigid sides below the windows change. The inflatable collar keeps its factory rubber and registration.
- **Select Scene** offers three maps. **Great Bay** includes the high island and the South Keys.
  **Archipelago** opens on the small keys around Strand Key. **City** starts in the home lagoon.
  Use the same arrows as in Select Boat, the Left and Right keys or the D-pad
  to cycle through the [maps](src/MenuChart.cpp). Hovering leaves the map, zoom and marker in place.
  The map opens with the departure in the centre. The arrow in the white disc shows the heading.
  **Back**, Escape or **B** keeps the displayed scene. Each scene has a default point on open water.
  Drag to pan. Pinch to zoom around the point between your fingers, from 1× to 12×.
  Lift either finger to keep panning with the other. The wheel and the plus and minus on the right
  also zoom. The folded map switches
  between **Relief** and **Chart**. Hover over the lighthouse or a buoy for its name.
  **Layers** or **L** opens a panel for points of interest, buoys and depth labels. Choose **Off** or **On**
  directly or tap the row to switch. The button stays highlighted until you close the panel.
  Hiding a buoy leaves its clearance in force.
  A rejected point shows a warning for 2.5 seconds and leaves the last valid departure in place.
  Click or tap open water to move the marker. Return to the home page to press **Start**.
  **Back** keeps the scene and point while you choose a craft or change settings.
  On a controller the tools give way to a guide along the bottom. Pan with the left stick and zoom with
  **L2/R2** or **LT/RT**. Triangle or **Y** changes the view. Cross or **A** puts the marker under the crosshair.
  Square or **X** opens **Layers**. Move with the D-pad, toggle with Cross or **A** and close with Circle or **B**.
  Press Circle or **B** to return home. Move up to **Start** and press Cross or **A** to launch.
  The preview checks for two metres of surveyed water up to 18 metres either side of the centre and leaves a buffer
  around the pier, bridge, yard, anchored ships, rocks and buoys. These margins are estimates for the entire fleet. The floatplane
  still needs a clear takeoff run in the chosen direction.
- **Customize** in Select Scene opens **Conditions**. Choose Day, Dawn, Sunset, Night or Storm.
  The five symbols select presets. The live sea behind the controls shows the light, sky and waves
  for the departure without loading the shore. The camera faces west in Great Bay and
  east elsewhere. The sun and moon can pass out of view. The horizon stays level
  as the weather changes. Drag the clock or use the arrows
  for 15-minute steps. Choose among ten skies and five sea states. Both thunderstorm skies bring
  a storm sea. Leaving them restores the previous sea state. **Back** returns to the chart with the
  marker and zoom intact. Changing craft keeps the conditions until departure.
- **Settings** or **F2** opens the settings page. On desktop, select a section on the left and change its values on the right.
  On mobile, switch sections along the bottom and swipe through the list above.
  The back button stays at the top left.
  Point at a value or an arrow to highlight it. Click to apply the change.
  **Graphics** shares the pause menu's options. **Controls** sets map pan speed on the left stick, trigger and wheel
  zoom speed, wheel direction and the mouse hover sound for this session.
  **HDR** lets you [set the brightness of highlights](#hdr-output).
  Enter or **A** advances a value, Shift and Enter or **X** goes back. **Back**, Escape or **B** returns to the first page.

Starting with an option that names a scene, such as `--jet` or `--strategy`, skips the menu. So do scripted runs and
captures, unless `--menu` asks for it. The website keeps its own cover.

Native builds include [Still Current and the three menu sounds](assets_src/sounds/CREDITS.md#main-menu)
from Git LFS. The music starts on Home and fades out over 350 ms when you start a game.
The browser build skips these files.

Moving the focus with keys or a controller plays the low pop from Select Positive 03. The mouse plays
its opening quietly by default, at most once every 85 ms. Map tools sound once per press, including a held trigger.
Home buttons play the full Select Positive 03. Inside Select Boat, Customize, Select Scene and Settings,
buttons and selectors play Pop from Close 14. This includes **Back** and clicks on the map.
**Start** uses the sound of the page where you press it.

[menu.hlsl](shaders/menu.hlsl) draws the background, progress bar and transition.
In the studio, on the map, in the [Free cruise HUD](#free-cruise-hud) and during pause,
[MenuGlass](src/MenuGlass.cpp) blurs a copy of the current frame once for all the controls.
The menu, map tools, controller guide and specifications let the filtered scene show through.
The fill and thin outline pick up the local colours of the map and the studio.
The rounded edges bend the blurred image and catch light at opposing corners. The labels stay sharp.
The arrows show their backgrounds on hover, press or keyboard focus. During loading the capsule bends the mint boundary and catches light along its rim.
[MainMenu.cpp](src/MainMenu.cpp) and [PauseMenu.cpp](src/sections/PauseMenu.cpp) share the
[buttons and selectors](src/MenuButtons.cpp). [Slices.h](src/Slices.h) runs the
loading in short steps between frames, while the pipelines compile on a worker (`gpu::Device::setCompileRunner`). A new
graphics option goes into [CruiserMenu.h](src/sections/CruiserMenu.h) (`optionNames`, `optionValues`, `choices`, `chosen`
and `choose`). Both menus then show it. The settings page has room for 14 (`MainMenu::kOptions`).
Run `ctest --test-dir build/release -R "^(menu|water_pause|water_hud)"` after a change.

To package a release build, run `tools/package_macos.sh` from the repository
root. It writes the app and ZIP to `dist/`, verifies the signature after
extraction and runs the harbour and aerial checks offscreen. Two optional
arguments select a build directory and an output directory. `--no-flight` before
them leaves out the aerial check.

#### HDR output

Open **Settings → HDR**. **Off** keeps the default SDR output. **Auto** follows the screen
as you move the window between displays. **On** requests HDR even when the screen reports
no extra brightness. The top right shows the current output. On an SDR screen the two
suns match, even if the game can send HDR to the display.

On an HDR display, compare the right sun with the fixed paper white on the left.
Drag **Peak brightness** or use Left and Right on the keyboard or D-pad. At 0% the suns
match. At 100% the right sun uses all the extra brightness the screen currently offers.
For example, on a screen that can reach four times paper white, 50% gives a peak of
2.5 times white. The setting controls bright reflections and other highlights in the
studio and at sea. Text and instruments in the HUD stay at their usual brightness.

The game saves both choices in `cruiser-hdr-v1.txt` alongside the graphics preferences.
The launch option `--hdr off|auto|on` overrides the saved mode for that run.

### Pause menu

Press **Esc** or **P**. In Free cruise, tap the three lines at the top right and choose
**Pause menu** in **Quick actions**. The clock stops while you browse.

- **Resume** continues from the same view. It has focus when the menu opens.
- **Graphics** previews changes at the normal brightness of the scene.
- **Debug** lets you change **Time of day**, **Weather** and **Current**, or restart.
  After starting from the studio, **Next craft** changes boats and **Select Scene**
  ends the trip and opens the studio chart. Choose **Next cruise** in the home
  lagoon with `--helm` or **Reset camera** in Strategy. Direct desktop launches can also offer
  **Home lagoon** or **Great Bay** to restart in the other level. During a Last Light
  call, Debug offers only **Restart rescue** and **Free cruise**.
- **Main Menu** ends the session and returns to the studio in the native game.
  The studio remembers your graphics changes and the boat, finish, scene, departure
  point and conditions you selected before starting. **Start** begins a new trip.
  The browser demo has no studio.

Click or tap a row, or use Up and Down to move, Enter to choose and Left and Right
to change a value. Swipe or use the mouse wheel to scroll long lists. The list
follows the selection when you use the keyboard or [gamepad](#controller).
**Back** or **Esc** returns one page at a time. On the first page **Esc** resumes play.

### Play on Windows

There is no download for Windows yet. On a PC with Visual Studio 2022's C++ tools, CMake, Ninja, Python 3, Git LFS
and a sibling checkout of Quench in `C:\src\Quench`, run from an ordinary prompt:

```powershell
powershell -ExecutionPolicy Bypass -File tools\windows\rtx.ps1 play
```

It builds the game, copies it to `C:\src\Cruiser-Saltbay` and puts a shortcut on the desktop. The first start on an
RTX card traces the sun's shadows and the light under the trees. **Graphics** in the pause menu changes that and adds
traced reflections (RT + SSR). The folder also holds launchers for Vulkan and for a start without ray tracing.
The script brings both checkouts to `main` and refuses to touch one with local changes or unpushed commits.

### Last Light

Take the Sport Cruiser out on a rescue call. A launch has lost power with
two people aboard. The boat drifts while you search and the daylight fades
on the way back. Run `./build/release/cruiser --rescue`. In the home lagoon,
press **L** in Free cruise or choose **Esc → Debug → Last Light**.
For a dedicated demo build, configure with `-DCRUISER_START=rescue`.
Opening that build without arguments goes straight to dispatch.
An explicit `--helm` still starts Free cruise.

| Watch | Conditions | Time | First decision |
| --- | --- | --- | --- |
| Beacon Cut | Dusk | 3:00 | Leave room alongside the launch to turn back. |
| West Passage | Rain | 2:55 | Watch the depth as the bank comes into view. |
| East Crossing | Squall | 3:10 | Pick a span. Red lights mark the piers and green lights mark the passage. |
| Dead Reckoning | Night mist | 3:05 | Find the unlit launch with the searchlight and the sound of its horn. |
| Eyes Above | Late sun | 3:35 | Spot the distress light from the Cay 172 and send its position to the boat. |

1. Choose a call with **← / →** or the arrows on the card. Press **Enter** or
   tap the start button. At the helm use **W/S** for thrust and reverse and **A/D** to steer.
2. With the radio working, keep the receiver centred as you leave the pier. Faster pings mean a
   stronger bearing. You can ask the crew for **one** flare with **Q** or
   **Call flare**. Point the bow at it to get a fix faster. Watch for two
   short flashes from the launch. In **Dead Reckoning** you only have the
   last reported position. Approach the orange ring and listen for the horn.
   The searchlight sweeps 32° to either side. Use **Q** or tap **Focus**
   to lock it ahead and extend the range from 102 to 145 m. Hold the boat
   in the beam briefly to confirm the sighting. The lamp then tracks it.
   **Eyes Above** starts in orbit on board the Cay 172. Pan with **WASD**
   or click or tap the water. Use **Q** for 3× magnification. Keep the
   right boat in the finder for a pair of flashes. The pilot sends the
   fix and keeps circling while the camera returns to the Sport Cruiser.
3. Ease alongside on either side. Match the launch's drift and hold below
   3 knots of relative speed for three seconds. The transfer gauge recedes
   when you move out of reach or come in too fast.
4. Follow the green return bearing. Hard impacts and sharp turns with
   passengers cost points. Enter the 21 m circle at the pier and stay
   below 5 knots until both passengers are ashore.

**V** puts you behind the wheel. **C** restores the chase view. Use **Esc**
to pause, **R** to restart the call or **F** to return to Free cruise.
Each watch keeps a local best score. Care is worth 700 points and the
fraction of time left is worth up to 300. Scripted runs leave scores alone.

On the result card, open **Voyage log** with **M** or the west face button.
The map uses the same depths as the boat's sounder. Amber follows the search
and mint traces the return. Red marks losses of care. The speed graph has a
tick for the first fix and another for the transfer. Drag across it to scrub
the route, or use **← / →** to step five seconds. **Space** pauses or replays
the track. **Esc** returns to the card. Only the current trip is held in
memory and a new call clears it.

To replay a full trip with ordinary control inputs, run the command below.
The [five passages](scenarios/passages) include the outbound and return
legs, braking, transfer and docking. The short `last_light`, `last_light_touch`,
`last_light_signal`, `last_light_blackout`, `last_light_survey`,
`last_light_survey_touch`, `last_light_chart`, `last_light_chart_touch`, `last_light_pad` and
`last_light_rules` checks run in the regular test suite.

```sh
./build/release/cruiser --offscreen --window 1280x720 --no-audio --no-settings \
    --user-dir "$PWD/build/passage" --script "$PWD/scenarios/passages/beacon_cut.txt"
```

### Tern Spit

Run `build/release/cruiser --section spit --no-settings` to survey a separate
bank. Its four dry crests share a single continuous seabed. The western
hook shelters a mangrove creek, a tidal cut separates it from the long
wooded ridge, and the eastern tip is bare sand. The published Saltwind
surface and planting plan supply the heights, meadow, beach daisies and
staggered groves. This section has no town, bridge or legacy islands.

Drag to orbit and scroll to zoom. **C** cycles through twelve views and
**R** returns to the overview. **T** advances the time of day. **F** cycles
through trade winds, a local shower and mist. **M** opens a chart sampled
from the ground triangles. Pan, zoom or click to move the camera. The grid
spacing is 25 metres. The arrow shows the camera heading.

The western seabed includes the original Sea Trials outcrops. The new
coral gardens occupy the outer lip on Tern Spit and an independent shelf
in the eastern home lagoon. The original Jet 190 run remains clear.
In a `water` scenario use `set view garden` or `set view tubes` to inspect
the second shelf. With `set coral_detail 0` both the local shelf and its
colonies are hidden for comparison. The four levels of each shelf and
colony come from Saltwind. Use `python3 tools/assets/import_strand.py --check`
with that checkout available to verify the game copies. The build uses
the exported assets in this repository.

For a reproducible survey run `scenarios/tern_spit.txt` in the spit section
and `scenarios/water_coral_garden.txt` in water. The optional
`set spit_stage 0` through `4` settings measure, in order, the base scene,
marine haze and light, limited screen-space effects, distant cover and
shadows, and cloud rendering. On hardware with ray queries the spit is lit by rays from probes on
the screen out to 50 m (`set spit_gather off` switches back to the sky's light, `set spit_reach N`
changes the distance in metres). `set spit_bounce 1` enables the screen-space pass in its place.

### Great bay

The game starts here (`build/release/cruiser`, or `--isles` with other options). The high island forms a horseshoe of 9 by
7 km with its summit at 759 m. It holds a bay up to 5 km wide that opens to sea through a mouth of
3.3 km. The bed falls from the beaches to 30 m in the middle and 65 m at the mouth. [Saltwind yard](#saltwind-yard) lies on the west shore. A lighthouse
stands on the western point of the mouth, and buoys mark the way in with green to port and red to starboard. All six
craft start just inside the mouth, off its eastern headland and some 200 m from the woods. Take the Cay 172 for the
mountains, the Jet 190 or the Bowrider for the beaches and the Squall 33 to cross the bay in three minutes.

The **South Keys** close the ring on its open side: five islands and two rocks on the curve between the two arms. The largest is
690 m long and 101 m high. They are what the sea has left of the southern rim. The buoyed way in passes the lighthouse in 13 m of water. A second one,
23 m deep, lies in the middle, where the river of the valley ran out. Pick the water at the name on the chart to start in the lee of the
islands. See the [views from the water and above](scenarios/isles_keys.txt).

The shores differ with the rock, the slope behind them and the waves. Cliffs go down into 10 to 14 m of water. In the shelter the
forest reaches the water. Broad beaches with open wood and small plains lie in the coves. The relief and planting come from Saltwind's Highland survey.

Look north from the middle of Great Bay for the [two mountain stations](scenarios/isles_summits.txt).
Two white radar domes and a relay tower stand on the 744 m summit on the seaward side of the
highest ridge. The red and white mast stands on the eastern crest at 468 m.
Each summit has a level gravel bed, a welded fence and a closed double gate. Both entrances on the
weather radar use the same steel door. Rain marks follow the triangular joints of the shell and the
wall below the gallery. The glazing is an opaque reflective finish. The doors and gates are fixed.
On a desktop with ray queries the [lighting comparison](scenarios/isles_summit_light.txt) keeps
Full indirect light while switching between mapped and traced sun shadows, then moves the sun
across the gravel. The normal view follows the player's graphics settings.

At dusk the two red beacons start flashing together for 0.2 seconds every two seconds.
The [timing](https://www.flashtechnology.com/wp-content/uploads/2019/12/Vanguard-Red-FTS-371-red-tower-light-system.pdf#page=1)
uses the 30 flashes per minute setting. Apparent brightness, dimensions and wear are estimates. The
aircraft uses simplified contact shapes for the foundations, fences, domes, towers and projecting dishes.

On fair days, low fog builds from 05:00, is thickest from 06:00 to 06:30 and thins by 07:30.
A trace remains over the water. In a climb you can still see the layer below. The **Sea mist** sky
in **Dawn** can also bring a thicker bank at any hour.

The water of the bay follows its depth and the place. Up to 4 m deep each water preset has its own colour. From there to 26 m
the suspended matter settles, so the channels turn blue and the shallows stand out around the islands. How far a preset turns is
`LookPreset::clears`: Strait changes most, Silty and Clear least. Streams stain the head of the west arm green and
bring pale silt into that of the east arm. The yard stirs its basin. The South Keys have the clearest water. Fly up with **U**
to see it all at once. The six regions are in `waterPatches` (`src/sections/BayWater.h`). Their extent and strength and the change with the depth are
visual estimates. They stay in place as the camera moves. Light, reflections and
the length of the view through water still change with the angle. The murkiness control scales the whole map.
The regions are static and have no effect on salinity, currents or buoyancy.

Saltwind works out the relief as rivers do and decides where each of the 1.87 million plants and stones stands, by height, slope,
wind and moisture. The guide of its Highland pack (`Library/packs/highland/README.md`) names the species and their
sources and says what is an estimate. In the game

- `GreatBay` draws the ground from the survey in tiles as fine as the view needs,
- `BayWoods` shows every plant as a picture of its model, broadleaf crowns each with a width and boughs of its own.
  `BayStands` puts the models in place of the pictures near
  the eye, out to 28 to 177 m by size and by chance unless the menu asks for more. The roots of a large tree follow the slope
  under them, its trunk stands upright,
- `BayGrass` lays hill grass and the dune meadow around the eye, ferns and seedlings under closed crowns.

**Pause → Graphics → Tree distance** sets how far off a tree is still a model: around 120, 240, 360, 480 or 720 m or
1 km for the largest ones, less for smaller plants in proportion. Bushes go no further than at 480 m. Beyond that a plant
is a flat picture. So that no border shows, each changes at a distance of its own, the largest between 118 and 177 m at
the first step and between 738 and 1,229 m at the last, and its picture comes in over the last fifth of the way. Each step costs frame time, the header of the page has
the FPS. The view follows the choice while the game is paused. The choice does not depend on the quality preset, and the
row is only there where the island is. Scenarios use `set helm_trees 1` to `6`.

From the air, a picture turns about the middle of its crown. Its depth stays close to that point so that temporal
smoothing follows the tree across the screen. The outer leaves still receive the light. The foot of a low bush
keeps enough clearance to show on a steep slope. [The flight check](scenarios/isles_wood_motion.txt) crosses
the same clearing in both directions and holds the camera still between passes.

Under the crowns the exposure rises by day as an eye gets used to the shade (`set shade_exposure 1` turns that off).

The ground stops a boat and a plane. So do trees and rocks (`BayBodies`): trunks, the roots of mangroves and stones stop
a hull, crowns, trunks and stones an aircraft, which then falls to the ground or the water until **R** resets it. Shrubs, grass and the outermost twigs give
way. `scenarios/isles_bodies.txt` checks both. Ten sea stacks stand off the rocky capes. They are models at any distance.

After a change in the catalog refresh the game's models, survey, list of plants and pictures:

```sh
python3 -B tools/assets/import_highland.py ../saltmarsh/Library
```

`scenarios/isles_bay.txt` captures nine views. In a scenario `set drone x,y,z,heading,pitch[,fov]` places the camera
(metres, y over the water, heading 0 north and 90 east, `off` gives it back) and `set plane_at
x,z,altitude,heading[,speed[,bank]]` the plane (bank in degrees, positive to the right). Wait with `until bay_ready == 1 30`. `set bay_models 0` leaves only the
pictures, for a comparison. `set stand x,y,z,heading,down[,fov]` puts the eyes of someone on the deck of the player's boat instead, thrown about with
her (metres from the middle of her waterline, the bow towards negative z, heading 0 over the bow and positive to starboard).

#### Passing showers

In Fair, Cloudy and Trade winds a wide, soft curtain of rain stands over the sea under a towering cloud of its own, with sun around it.
The cloud grows first, then the rain falls out of nearly all of its dark base, thins out and ends, and at last the cloud frays away. It drifts with the
air at the height of its base, across the bay, past its mouth or far out. Go round it, fly round it, or go through:
the light turns grey, the wind freshens, the horizon is lost, rain falls on the water and the boat, and a few minutes later all of it ends on the
far side. With the sun behind you a rainbow stands in the curtain. The boat stays wet at first and dries within some six minutes. The weathers that
rain everywhere and those with a closed or an empty sky have no showers, nor do Strategy and the other waters.

[`BayShowers.h`](src/sections/BayShowers.h) places them. A shower lives 11 to 17 minutes. How often they come is one constant there, `BayShowers::usual`.
Counted over two days of game time:

| `usual` | Rain in sight | A boat that stays in one place |
| --- | --- | --- |
| `Rare` (the game) | One shower at a time, for 40% of the time. One an hour crosses the bay. | Rain about once an hour, for some four minutes and six at most |
| `Often` | One or two at nearly any time | Rain three to four times an hour, for some four minutes and ten at most |
| `Never` | None | None |

The optional **Esc → Debug → Showers** row in Great Bay is hidden by default (`BayShowers::inMenu`).
The choice is not saved. The showers follow from the time of the
weather and its wind, so the same moment always has the same ones.

Each shower is a weather cell of Quench, which draws the cloud and the curtain, the rain, its rings on the water and the rainbow. The trade wind sky
lines its clouds up in streets and leaves no cloud in the gaps between them, so there a shower looks for a street first
([`CloudStreets.h`](src/sections/CloudStreets.h)) and stays away when none is near. The cloud shades the water and the hills under it, and the curtain too.

These are estimates and simplifications:

- A cloud is 4 to 5.5 km across. The rain is nearly as wide as its dark base, thins out over the outer part and never falls from a gap.
  That is at the small end of the 3 to 20 km that radar shows for showers in the trade winds. How often they come is chosen for the game.
- Every shower gets its tower placed over it (`weather::Cell::shape`). Left to the chances of the cloud field, now and then only scraps hung over the rain.
- The rainbow shines on through most of the shade of its own cloud. In nature shaded drops send no bow back, and the arc would seem cut by the cloud.
- The wind rises by up to 45% at the edge of the rain and gusts more. The cool air under a real shower does this too, but the amount is an estimate, and the direction
  stays. The waves do not grow, the time is too short for them.
- The grey light inside is mixed from that of the Rain weather, by the rain at the camera.
- There is no sound of rain. The game has none in any weather.

What the frames are compared with: a shower [from a ship](https://www.divediscover.whoi.edu/archives/expedition3/daily/ss000331/7.html) and
[from an aircraft](https://www.eurekalert.org/multimedia/1136959), one [at sunset](https://commons.wikimedia.org/wiki/File:Rain_over_the_ocean_(51760228395).jpg),
the sea [inside a tropical squall](https://commons.wikimedia.org/wiki/File:Grain_tropical_(Ifremer_00554-66552).jpg) and a
[rainbow](https://commons.wikimedia.org/wiki/File:Heavy_Subtropical_Showers_(172489069).jpeg) before the rain.

[`isles_showers`](scenarios/isles_showers.txt) takes a boat under a shower and out of it. In a scenario `set shower x,z,age` puts one over a place at an age in seconds
(450 is the height of its rain). In the trade winds the weather first goes on until a street of clouds has come over the place. `set shower off`, `rare` and `often` choose how many come,
`set shower_menu on` shows the row in **Debug**, and `set weather_ahead 200` lets the weather
and the water on the boats go on for so many seconds. `showers`, `shower_distance`, `shower_clouded`, `shower_wind`, `boat_rain` and `boat_rained` read what they do.

#### Free camera

Press **U** in Free cruise to fly from the current viewpoint. Press **Y** in the great bay to jump to a view
34 m above the water facing [Saltwind yard](#saltwind-yard). The vehicle stays where you left it. Waves, wind and
weather continue. The camera can pass through surfaces and dive below the water. It hides the driving HUD
and keeps distant objects in focus for inspection.

| Keys | Camera movement |
| --- | --- |
| W / S | Forward / back along the line of sight |
| A / D | Left / right |
| E / Q | Rise / descend vertically |
| Left drag or arrows | Look around |
| Mouse wheel in Great Bay | Zoom between 3.5° and 75° vertically. **Y** restores the 50° view of the yard, then of the [port](#port-of-great-bay). |
| Shift / Ctrl | Fast crossing (120 m/s) / fine placement (1 m/s). Normal speed is 8 m/s. |
| Esc or P | Open the pause menu and settings. Resume at the same camera position and angle. |
| U | Return to the previous view and resume driving |

The camera also works in the home lagoon (`--helm`). The yard shortcut is available only in the great bay.

#### Saltwind yard

From the starting anchorage, clear the other boats and the floatplane first.
Head west across the bay on about 275° for 4.7 km. Look for three sheds
and the yellow cranes up the coast from the western light. The quay faces east
at X −2310, Z −2750. The gates at the back open onto a short service road.
The coastal street and the town remain unbuilt.

To start just outside the south pier, run `build/release/cruiser --yard`.
Press **I** to start the Jet 190 and **W** to give her way. In daylight,
look left along the inside edge of the pier. The nearest gulls look up,
then leave in small groups as the bow closes. They can come down on
the water, on another part of the pier, on a jib or on a shed. To watch
without disturbing them, press **U** and use the mouse wheel.

From the Jet 190's starting position, look back out to sea on about **065°**.
The blue and yellow **Sound Runner** (Ro-Ro 67) lies to the left of the
white excursion catamaran **Daybreak** (Bay 24). Both are about 500 m from
the quay. They ride the waves at fixed positions and appear on the nearby
helm chart. At night look for two white anchor lights on the ferry and one
on the catamaran. Across the bay the warm saloon and passage lights
stand out below the white lights. Come alongside to see the individual
lamps and the stair lights. From a low helm, look up through the windows at
the light on the ceilings. A [three-dimensional light field](tools/assets/traffic_irradiance.py)
in each ship carries two diffuse bounces from her ceiling lamps. Only the
lamps emit light. Neither ship is selectable. The [traffic check](scenarios/isles_traffic.txt)
visits both sides and takes Sport Cruiser alongside the ferry.

Run `build/release/cruiser --view-daybreak --window 1440x810` to start in free flight off
Daybreak's port bow. At 16:9 this matches the 65 mm Saltwind portrait and its sun direction.
The ship stays at anchor in a light breeze. Drag with the left mouse button to look around,
zoom with the wheel and press **U** to return to the Jet 190 beside the yard.

For a lighting comparison, [isles_daybreak](scenarios/isles_daybreak.txt) isolates the sun,
the sky and both together, checks the unlit frame, then looks down the aisle and between the hulls.
To repeat at 3840 × 2160 on desktop, run

```sh
build/release/cruiser --isles --frame-size 3840x2160 --offscreen --no-settings --no-audio \
  --script scenarios/isles_daybreak.txt --user-dir "$PWD/build/release/checks/daybreak-4k"
```

In the matching Cycles scene use one Sun with energy 6.1, linear colour (1, .861, .702),
angle .018 radians and rays along (.89, .12, −.697) in the ship's starboard, forward and up axes.
Use a uniform World with linear colour (.1351764, .24856257, .4448768) and strength 1.
Set exposure to −.33 EV. Disable any driver on the Background colour before setting it.
The [lighting setup](devlog/2026-12-30.md#daybreak-in-controlled-light) and
[shadow comparison](devlog/2026-12-30.md#daybreak-shadows-and-glazing) give the measurements.
Look at the two handles over the windscreen, the seats through the side windows and the water
between the bows. The [distance check](scenarios/isles_daybreak_distance.txt) uses the same
command with `--frame-size 1920x1080` and `--script scenarios/isles_daybreak_distance.txt`
on native Metal with ray queries. It changes the lens in place, then moves out to 174 m
and 500 m. Compare the four model levels on the way out with traced shadows and on the
way back with shadow maps.

The [lesser black-backed gulls](devlog/2026-12-30-yard-gulls.md) live in
Free cruise in Great Bay. They choose their homes on the map, on stones,
piers, cranes and roofs near the water, and the flock at the yard is one
of the largest. Elsewhere, pairs and trios gather off suitable shores.
Look for a bird circling a small island. Out on open water a gull
sometimes crosses ahead of a moving boat. Follow it with the free camera
to see it land on the water.

At dusk, in heavy rain and in strong winds the birds settle and go quiet.
When seas break over the piers, the birds move to the roofs or float on
the water. A boat can still wake them. A cry comes from a particular bird, including
one behind the camera. It carries across water, reflects off the quay and
sounds softer through a cabin window. Birds too small to see clearly
hold a pose. Zooming in brings the motion back. Outside the view their
behaviour and calls continue while their skeletons stop.

Group size, spacing, flight paths, responses to boats and weather, body
proportions and sound propagation are estimates. Run `gull_flock` and
`gull_sound` for motion and acoustics, `isles_gulls` and `isles_gull_watch`
for the views, zoom, call cues and approach. `isles_gulls_mobile` and
`isles_gull_watch_mobile` repeat the island and yard views at 844 × 390.
`isles_gull_weather` checks the view from the cabin and the change from
a breeze to a storm.

Slow down before the pier heads. Both inside faces are free. The piers
are 84 m long and there is 93.8 m between them. The four boats outside
are Angler 28s and Sport Cruisers. Keep clear of the launch ramp and
the hoist well at the quay. In the trial, a Sport Cruiser entered at
about four knots, turned to port and came alongside the south pier
facing back out to sea.

The two piers differ. The south one serves customers and fuel: capped
piles cut to a line and uprights faced with black strips. The north one
belongs to the yard, with silver timber, bare heads at uneven heights,
repairs and a few car tyres. On both a boat lies against planks on the
piles and pairs of uprights that run from under the deck into the water.
White fenders hang only at the four boats afloat. Three piles bound with
wire stand off the outer corner of each pier. Along the quay hang tyres,
rubber rollers on chains and hardwood faces. Sections, wear and spacing
are estimates.

Behind crane 02 the concrete apron runs through to the sheds. The
road gates and the raised barrier stay open. The booth looks out over
the two approaches.

Both pier heads widen outwards into concrete landings. Outside the south
pier a ramp and steps lead to the deck, then a gangway runs down to three
small slips with 3.62 m clear between rub rails. The gangway seats on two
anchored shoes. Concrete piles and caps support the slabs from below.
Each slip has a ladder at its head. A fourth faces the shore, two more
stand at the main pier heads and five on the quay. The existing tie-up
points remain on the main piers.

Follow the gangway down to the four fingers. The leftmost one extends
8.08 m from the landing. It widens outwards to 2.52 m and carries the
only Fenrow F2. Both hoses face open water. Starling supplies Marine 90
gasoline through the yellow nozzle and diesel through the green one.
Two short steel hoops stand either side of the cabinet. A small visor
sheds rain to the back. The channel under the centre cover carries the
two lines to the sump. The tanks stand on the quay.

Each of the three narrow fingers has a pair of blue-lit posts, one by
each end of a parked boat. All six have shore power and a water tap.
There are no posts on the wooden piers. The fuel and service fittings
are scenery. The normal mooring controls still use the main piers.

On the picking shelves Saltwind's Offshore 115 kits share space with
instruments, chartplotters and two types of multi-fit filters. The
wide scanner cases and long VHF cartons sit on pallets in the high racks.
Inside Assembly (02), look left towards the back of the shop for the lumber
racks. Seven packs of 5.1 to 6 m boards rest on crosspieces above the arms.
The open side faces the forklift aisle.
On the apron outside joinery a pneumatic forklift faces the last skid
in the receiving lane. Its forks are down. Follow the routing numbers
from the apron to joinery and assembly. Both ends of a shipping case
carry the same number. The truck, the loads and the instruments on
the dash are static.

You can tie up and cast off in either direction. The equipment is scenery
for now. The nozzles stay in their boots, the meters read zero and the
power and water connections stay closed. Fittings, spacing, light output
and spread are visual estimates.

Approach parallel, take the way off and press **K** or **A** on the
gamepad. In Free cruise you can also open **Systems** and choose
**Mooring → Make fast**. Three lines go to the bitts.
Press the same button again or choose **Cast off** to leave. Changing
boats leaves the lines on. **R** returns the selected boat to her
original anchorage.

The shallowest Saltwind survey sample in the main basin and approaches
is 4.81 m at rest. On the separate grid at the small berths and their
fairway it is 4.09 m. The outer fuel berth and its approach have at least
2.17 m on the survey grid. The grids stop short of the piles, slipway and
hoist. The sounder sees the top of the ramp. Depth is measured from the
water surface before subtracting draft. The local patches of silt and
scour are part of the survey and bottom material. Sediment stays in
place when a boat passes.

The home lagoon and the yard share the four Saltwind turtle grass
models and their four levels. On the yard's shoulders and between
the piles, patches of grass break around limestone and sand channels.
Short runners fill gaps below the canopy. A vertex shader moves the bend
along each leaf, with a delay between the middle and tip. The surge
is an estimate for appearance and does not simulate changes in current
from passing boats. The larger rocks belong to the collision survey.
Small fragments of the bed are visual detail.
On the north beach the meadow edges are part of the survey. Look for
the gaps between the grass banks from above. The large rocks are on
the submerged slopes in 4.21 to 5.90 m of water on the survey grid. The small
pier piles carry the cast concrete finish below the waterline with a band
of growth around the wet edge.
Run `isles_yard_bed` for the underwater views and the whole basin.

At the helm, the local chart distinguishes the quay, both piers and
the hoist rails from the depth shading. The four boats afloat show
as contacts. The chart widens narrow structures to one cell (6 m
at this scale). The chart symbols leave the collision widths and
the depth sounder unchanged.

The mooring prompt uses game tolerances. The centre of the boat must
be within 1.85 m of the intended position across the berth, heading
within about 14° of the pier, moving below 0.95 m/s. The boat must fit
between the ends and clear other boats. A damped spring resists surge,
sway and yaw while leaving the boat free to roll, pitch and heave.
For ease of play the controls stay in neutral with the helm amidships
until you cast off. An engine left running continues to idle.
Each eye bears on a post. The span to the moving cleat can bend over
the board edge and the uprights. The bend is a visual approximation.
The line does not apply an extra force where it meets the timber.
Line stretch, fender compression and drive clearance with the helm
or trim off centre are approximations. A visiting boat at the piers
reserves its full length and beam, with an estimated half metre on
each side and one metre at each end. Boats can lie opposite each
other on either side of the same pier. The cranes are parked and
the boats on stands and slings stay ashore.

Each flag follows the local wind at its halyard. The two hoist rings
hold the cloth as the fly falls into folds in a lull. The amount of
lift, the folds and the time to swing round are visual estimates.

At night, selected windows, the quay, the pier edges and the masts give a fix from the
water. Close lights fade as their pools shrink on screen. The far view
keeps 193 luminous points in a single draw, at the same positions as
the fittings. Terrain and fog can hide them. The sea horizon depends
on both the height of the eye and that of each lamp. The response to
distance is a visual estimate and excludes atmospheric refraction.
Up to 35 of the yard's 121 lamps cast light on surfaces at once, leaving
at least 29 light slots for the rest of the scene. The extra lighting
that a boat casts on nearby surfaces fades between 200 and 420 m in
the great bay. Those distances are estimates. The luminous lenses
and their distant glints use independent ranges.
The white light at a berth follows the game's mooring convention.

On approach, the single distant view of the yard stays visible while
the buildings load behind it. At 550 m from the quay, start up to two
new static models per frame. Inside 510 m, show the buildings together
as soon as they are ready. Beyond 575 m the single view takes over
again. The four flags and the lights remain independent throughout.
If a fast approach reaches 510 m early, request all remaining parts at once.
These distances are estimates for streaming. The [yard
scenario](scenarios/isles_yard_works.txt) turns away during loading
and approaches a second time. It checks the count of hidden models
(`yard_staged`) separately from the visible ones (`yard_visible`).

Behind the sheds the survey found about 67.6 ha of connected low ground
with a smoothed slope below 5%. An 18 m strip fits round the foothills
for about 3,435 m with room to link up to the service lane. This is a terrain
study. Drainage, creeks, trees, ground work and flood levels still have
to be considered when laying out the town.

The [asset list](assets_src/yard/CREDITS.md) and [site plan](assets_src/yard/yard.txt)
ship with the game. With Saltwind alongside the checkout, verify the exported
yard with `python3 -B tools/assets/import_yard.py ../saltmarsh/Library --check`.
The site and its [terrain](#great-bay) use the same coordinates.
The pier boards use clear sections of Saltwind's Tidewood scan. The two
nearest views keep each of the 420 boards and its eased edges or seams.
At foot level the flush fixings follow four rows over the stringers.
At a distance the grain still runs across the pier. The piles show the
full relief of the sawn wood. On the dispenser a single task light
picks out the rolled corners and the satin finish on the dark side panels.
Run `ctest --preset release -R '^(isles_yard|berth_clearance)'` for the short checks.
The [fuel berth run](scenarios/isles_yard_fuel.txt) checks that Sport
Cruiser and Angler 28 can still moor in opposite directions on the
south pier. The cameras move to the outer finger to check the mount,
all six blue pools and the light on the registers. The dispenser's short
cone can show in the water up to 34 m from the eye. Keep the lamp in
the shadow selection over that distance.
The 113 directional yard lamps share up to four local shadow maps. They
are ranked by the pool of light visible from the boat, including light
from behind the camera. The high and medium wave settings use maps of
2048 and 1024 pixels per side. Low uses one 512-pixel map and Off uses
none. The eight small diffusers use point lights. At every detail level
the solid yard models still cast into the sun and lamp maps.
These passes can use the positions of the rigid parts directly. The
flags and mooring lines repeat the same bends used for the visible
cloth and ropes. Check the moving shadows as the wind changes in
[the yard run](scenarios/isles_yard.txt).
Run `python3 tools/check_yard_shadows.py build/release/checks/isles_yard_shadows`
with Pillow to measure the shadows of the cylinder cart, bin and tool
cabinet by day, the lift truck under a mast at night and the light
falling on the steps and the small-boat gangway from the handrails.
With Pillow installed, run
`python3 tools/check_yard_fuel.py build/release/checks/isles_yard_fuel`
after the fuel run. It checks the shaded seal, the pool of light on
the concrete finger, the shaded nozzle holder and both illuminated counters.
On the amber handle, it samples the upper shoulder and the shaded side
independently so the median stays clear of the shadow edge at different
resolutions. Check for two blue pools per
narrow finger and only warm task lighting under the F2 visor.
The [workshop run](scenarios/isles_yard_hall.txt) checks the light across the doors.
The [north apron run](scenarios/isles_yard_apron.txt) crosses the former
workshop site by crane 02. Look for an uninterrupted slab, sealed joints
and clear sight lines by day and night. Run
`python3 tools/check_yard_apron.py build/release/checks/isles_yard_apron`
with Pillow to compare the surface across the former property line.
The [full crossing](scenarios/isles_yard_voyage.txt) starts from the normal
anchorage and uses the helm all the way to the south berth. The
[night approach](scenarios/isles_yard_night.txt) starts 28 m outside the
pier heads, turns to starboard and ties up at the north pier in a light
swell. It also checks the lights when casting off. For the
[night visibility study](scenarios/isles_yard_horizon.txt), compare the
same bearing from the water and from a height of 140 m. At 23.2 km
the lamps should be visible only in the higher view. Compare the views
below and above the ridge, then in mist and clear air.

```sh
build/release/cruiser --isles --offscreen --frame-size 1440x810 --no-settings --no-audio \
    --user-dir build/yard-lights --script scenarios/isles_yard_horizon.txt
```

With Pillow installed, run `python3 tools/check_yard_lights.py build/yard-lights`.
The same tool can read `build/release/checks/isles_yard_horizon` after
CTest. It compares the contrast at the centre of the frame to both
sides of the sight line. Look at the images as well, especially the
faint masthead near 20 km.

#### Port of Great Bay

The port lies on the west foot of the headland between the two arms of the bay: a cargo quay, a berth for a liner, two ferry slips,
a small pier and the first streets behind them. Start off the small pier with `build/release/cruiser --port`.

Its plan is [port.txt](assets_src/port/port.txt). Saltwind writes it, together with the models, and `docs/port/README.md` there explains
the format. [SitePlan](src/sections/SitePlan.h) reads it. The yard and the port share their core in [Site](src/sections/Site.h): parts and
their levels, distant views, lamps, contact boxes, fenders and mooring lines.

[SiteGround](src/sections/SiteGround.h) shapes the ground of the port when the map is loaded. The map files stay untouched. The charts,
the depth sounder, the plants, the gulls and the [map editor](editor/README.md) all see the shaped ground. Under the open deck of the
cargo quay the bed falls as a slope of rock.

At a berth of the small pier press **K** to make fast, as at the yard. In the free camera **Y** looks at the yard and at the port in
turn. All places together use the same 35 lamps and four local shadow maps that the yard had, the nearest place first.

At night all lamps of the port that burn steadily light it through one baked field, so the yards lie in even light and cost a few texture
reads. The lamps stand in `port-lights.txt` beside the plan, one `flood` row for each head: place, beam, half angles, lumens and colour.
[port_night.py](tools/assets/port_night.py) traces them over the models and writes `port.light`, which [PortNight.h](src/sections/PortNight.h)
describes and [PortNight.hlsli](shaders/PortNight.hlsli) reads. `import_port.py` calls it after every change, which takes half a minute and needs
[uv](https://docs.astral.sh/uv). `--check` tells whether the field belongs to the installed plan, lamps and models.

- The ground, the trees and the grass around the port get their share through the third channel of the survey's map of the plants.
- Masts and cranes light boats, ships and the sea as lights of the renderer that look out over the edge of the quay, and leave streaks in the water.
  The bake chooses them. Small lamps near the eye are lights of the renderer too, with highlights and shadows, and the field gives way to them there.
- Each part carries the light on its five sides for the rays of reflections, which cannot read the field.
- The lamps give way to the daylight (`PortNight::dusk`): at sunset they light next to nothing, though their lenses glow, and from six degrees of sun
  under the horizon on they count in full.
- Under clouds the game exposes a night longer, in rain up to four times as long as a clear one. The lamps give way by as much (`PortNight::eye`), so
  the port is as bright there as under the stars.
- `PortNight::gain` is the one factor between lux and the night of the game. It is set by eye: 20 lx are a well-lit yard, 200 lx under the crane stay
  short of white.
- A place without such a file is lit by its `lamp` rows. With it the game leaves those rows out, and the bake stops if one of them has no `flood` row.

Seven more rows of the plan:

- `barrier <x0> <z0> <x1> <z1> <width> <lets> <reflects>` is a wall, a mole or a pier that the waves meet, as a line along its middle.
  [Sheltered water](#sheltered-water) says how to choose the numbers.
- `flash <x> <y> <z> <tone> <strength> <period> <start> <on> [<off> <on>]...` makes the lens at that point flash. The times are seconds:
  `8 0 .5 1 .5` is Fl(2) 8s on a chart. Tone 4 is red and 5 is green, as the buoys have them (IALA region B, red to starboard for a boat that comes
  in). The lens, its glare and a `lamp` row within half a metre follow the rhythm. A part holds up to two flashing lenses. A lens without a row
  burns steadily, as the red aviation lights of the cranes do. Each mark of the bay needs a rhythm of its own, and none may flash once in 4 s like
  the buoys.
- `screen <from> <to>` hides the light in the row before it over these degrees, seen from the light and counted from the X of the plan towards its Z. The green light of the yard's
  harbour is dark over the main arm, or a stranger would steer between the two lights and onto the stones.
- `plant <id> <x> <z> <angle> <scale> [<foot>]` sets a plant of [the map's own list](src/sections/BayWoods.h), after the clearings. It has the
  levels, the wind, the shadow and the contact body of the other plants. `foot` is the height over the water of the earth in a planter. Without it
  the plant stands on the ground. An id that the map does not know is logged and left out.
- `relief <scale> <finish>` carries the strength of a normal map.
- `path <half> <x> <z> ...` is a way that feet have worn, `half` metres to each side of a line. The ground sinks a little along it, [bay.hlsl](shaders/bay.hlsl) draws
  trodden earth with a ragged edge, and grass keeps half a metre off. Ground and path are one mesh, so no border can show.
- `paved <margin> <outline>` is a `clear` row for slabs and decks: no plant grows there, but the ground around them keeps its grass.

One looks through the finishes `Front glass`, `Front glass, tinted`, `Clear pane` and `Vehicle glass`. The alpha of their colour says how much the pane
darkens. The last two close with the distance, because the coarse levels of their models have a closed sheet instead: `Closed pane`, `Vehicle pane`
or `Front pane`. `Window` stays the opaque one that is lit from behind at night.

A finish gets its look by its name: the table in [Port.cpp](src/sections/Port.cpp) gives each name a number that [port.hlsl](shaders/port.hlsl) reads. A name
that is not in the table is drawn plainly. The models bring what may repeat, grain, folds and lettering. The shaders add what may not, each thing in its own place:

- [PortGround.hlsli](shaders/PortGround.hlsli): stones, cracks, joints, tyre marks, oil and worn road paint. It lays the maps by the place on the ground in sheets of
  1.28 m, which Saltwind's `port_materials.py` has to keep.
- [PortSteel.hlsli](shaders/PortSteel.hlsli): the age, chalk and rust of boxes, scuffs on posts, dull zinc and the foot of the sheds.
- [VehicleFinish.hlsli](shaders/VehicleFinish.hlsli): lacquer, panes, lamps, tyres, road dust and chips.

Saltwind's `docs/port/ground-look.md`, `steel-look.md` and `vehicles.md` say who draws what and which photographs it follows.

Another place needs a row in `SitePlan::places` and a folder with its plan and models. The harbour of the yard is the second one: its breakwaters come
from Saltwind's `Library/yard_harbour_plan.py` and go to `assets_src/harbour`. The ground, the charts, the radar, the depth, the contacts, the lamps and the
small berths take any number of places. Scenarios read each of them by its folder: `port_marks`, `harbour_marks`.

Import a new export with `python3 -B tools/assets/import_port.py ../saltmarsh/Library` and compare it with `--check`. Add `--place harbour` for the
harbour. To try one without installing it, write it to another folder with `--dest <folder>/port` and configure with `-DCRUISER_PORT=<folder>`.
A build without models has the ground alone. A folder without `port/port.txt` leaves the port out and keeps the map as it was drawn.

Run `ctest --preset release -R '^(port_site|port_night|isles_port)'`. `port_site` checks the depths of the berths, the slopes, the plants that made
room or came with the plan, and the rhythms of the marks over all places. `port_night` compares the field with a lamp worked out by hand. The scenarios look at the port [by day](scenarios/isles_port.txt), [under water](scenarios/isles_port_bed.txt),
[at night](scenarios/isles_port_night.txt), [from across the bay](scenarios/isles_port_horizon.txt) and [on the charts](scenarios/isles_port_chart.txt).
Two more drive a boat [into the quays](scenarios/isles_port_contacts.txt) and [moor her at the pier](scenarios/isles_port_mooring.txt).

#### Large ships

Every large ship of the bay is a vessel of her own, also the two at anchor off the yard. [Ships](src/sections/Ships.h) holds them. A ship
has a place, a heading, a speed and a state: at sea, in port or at anchor. Her model, lamps, contact boxes, echo, radar contact, chart
outline, name and lines all follow from her pose of the frame. Their movement is scripted for checks. They have no scheduled service yet.

Her models and [ships.txt](assets_src/ships/ships.txt) come from Saltwind's packs:

```sh
python3 -B tools/assets/import_ships.py                 # bay-traffic and every pack saltbay-ships-*, compare with --check
python3 -B tools/assets/import_ships.py ../saltmarsh/Library/packs/bay-traffic --packs <folder> --dest <trial>/ships
```

The second line takes any number of packs into a folder of its own. Configure with `-DCRUISER_SHIPS=<trial>` to see them in the game. Sisters
share their hull and their maps. After a change of a hull, a lamp or a finish of a saloon bake her [light field](tools/assets/traffic_irradiance.py) again.

At the passenger pier either **Hesperine** or **Marisande** lies alongside. The two 270 m liners share
[the upper decks](devlog/2027-01-02-liner.md), including 426 furnished balconies, three pools and the bar on the open deck.
Look through the bridge windows for the radar, wheel and engine orders. The arrays coast to a stop alongside.
A four-panel roof closes over the middle pool in rain or at sea. After twelve dry seconds at rest it starts to open again.

Both liners share the lighting of the observation lounge, wheelhouse, pantry and pool bar. After importing the finished
[Saltwind pack](https://github.com/m-brtn/saltmarsh/blob/main/docs/port/ship-liner.md), bake these rooms together.
The second command checks all six traffic fields, including those of the ferry and the excursion boat.

```sh
uv run --python 3.12 --with embreex --with numpy --with pillow python -B tools/assets/traffic_irradiance.py --ship ship-hesperine
uv run --python 3.12 --with embreex --with numpy --with pillow python -B tools/assets/traffic_irradiance.py --check
```

The plan of the port, by Saltwind's `Library/port_place_ships.py`, says which kind of ship fits a berth, where the faces are and how deep the water is. [ShipBerths](src/sections/ShipBerths.h) puts a ship there by
her own length and beam. Rows between `call <berth>` and `call -` are there as long as she is: cars, gangways, hatch covers. Rows after `call !<berth>`
are there without her. At the face of the excursion boats, at the small pier and at the old jetty lies whoever comes first, a ship or a boat of the player.

The small craft are ships like the others: coaster, crane barge with her tug, landing craft, pilot launch, and nine boats of the fishermen. Two day boats and two
longliners lie at the shore end of the small pier, an open pirogue outside each of the day boats and three abreast at the head of the old jetty. A boat without a face of
her own is fast to her host (`pirogue-1` at `fishing-1`) and stays away when the host does. Boats under 16 m have cleats in place of chocks, and lines start and end at
those. The coaster and the barge use the same quay, so `set ships all` brings the coaster alone. See the barge with `set ships cargo-free,barge-tug`.

[ShipMotion](src/sections/ShipMotion.h) lets her heave, pitch and roll in the sea at her place. The period of roll follows from beam, draught and metacentric height
by the formula of the [2008 IS Code](https://wwwcdn.imo.org/localresources/en/KnowledgeCentre/IndexofIMOResolutions/MSCResolutions/MSC.267(85).pdf): 18 s for the liner, 14 s for the container ship, 6 s for a
harbour tug. Waves shorter than she is long cancel along her hull. The damping at a berth is an estimate. The open boats that lie afloat off the village are parts of the plan and rock
by the same rule (`Site::launch`), each on the heading that the plan gives her, also at a buoy. The bow ramp of a landing craft stays on the landing while she stirs.

[ShipLines](src/sections/ShipLines.h) makes her fast: head and stern lines at some 45 degrees, breast lines nearly square to the quay, springs nearly along it, as level as the
quay allows. Each size of ship has her own number of lines. They bend over the edge of the quay, tighten as she moves off and hang as she comes
back. A ship that lies at another one is fast to her chocks. `LIST=1 build/release/port_site_tests` prints every rope. Weight and stretch of the ropes are estimates from the tables of makers.

For scenarios: `set ships all`, `none`, or berths with commas, where `liner=ship-marisande` names one of two sisters. `set ship_state sea`, `port` or `anchor` switches
lamps and gear of all ships at the berths, `<ship>=sea` those of one. `set ship_speed <ship>=4` casts her off and lets her run straight ahead at four knots: the proof
that she is no part of the quay. Scenarios read `ships_present`, `ships_written`, `ships_lights`, `ships_clearance` and `ship_<id>_lod`, `_roll`, `_lines`, `_steepest` and more.

Run `ctest --preset release -R '^(ships|port_site|isles_traffic|isles_port_ships|isles_ship_contacts|isles_liner_decks)$'` with the full port installed.
[The upper deck scenario](scenarios/isles_liner_decks.txt) uses ray queries. It follows Marisande out of the berth and checks the change
to the distant hull and back. [The promenade views](devlog/2027-01-01-liner.md) cover the lifeboats and lettering.

#### Sheltered water

The weather raises the sea of the open bay. Behind land, islands and moles it is calmer. In a fresh wind the waves are 3.0 m high in the middle of the
bay, 2.8 m in its entrance, 1.3 m at the cargo quay of the port, 0.9 m at the ferry slips and 5 cm at the piers of the yard behind their moles
(significant height). Boats, ships, buoys, gulls, the spray and the sound of the waves meet the sea of their own place.

[BayShelter](src/sections/BayShelter.h) describes the coast to the [shelter of Quench](https://github.com/m-brtn/Quench/blob/main/docs/water.md#shelter):
the ground as the sites have shaped it, and the walls, moles and piers of the plans. One square with cells of 20 m covers the map. Each place
with a quay, a berth or a barrier has a finer one around all that stands there. There is room for three places.

Moles and piers reach the waves only through the rows of the plan, never through their models. In the frame of the place and in metres:

`barrier <x0> <z0> <x1> <z1> <width> <lets> <reflects>`

- The line runs along the middle of the wall. A bent mole is a chain of rows that share their ends. Any gap is an entrance. A mole that joins the shore
  starts on dry land.
- `width` is that at the waterline.
- `lets` is the share of the wave height that gets through or over: 0 for a quay wall, 0.05 to 0.2 for a mound of rubble that stands 2 to 3 m out of the
  water, 0.85 to 0.95 for a pier on piles, 0.6 for a pier head with many piles. Up to 0.5 it counts as a mound.
- `reflects` is the share that the face sends back: 0.9 for a wall, 0.3 to 0.5 for a mound, 0.05 for piles.
- Ground that the plan itself raises to less than 0.3 m under the water needs no row. Dolphins and single piles need none either.

The field follows the wind and the swell of the weather and not the gusts of a shower. When one of them changes by more than some 8 % or 4 degrees, worker
threads work it out anew, and the sea goes over to it within four seconds. In the [map editor](editor/README.md) this happens when a stroke of the brush ends.

Two things are simplified. **The sea comes back sooner than in nature:** behind an obstacle it is whole again after 400 m in the open bay and after 12 km in its arms and
harbours, where a real wind needs tens of kilometres. With the real figures an offshore wind would leave the whole bay flat. How enclosed a place is follows from
the land around it (`BayShelter::Room`). **Waves in a lee keep the direction of the open sea.** They do not fan out behind the head of a mole.

Strategy, the home lagoon, Tern Spit, the rescue and the archipelago have no such field. Their sea is the same everywhere, as before.

Run `ctest --preset release -R '^(bay_shelter|isles_lee|menu_lee)$'`. The [first scenario](scenarios/isles_lee.txt) takes a boat from a fresh wind through the
entrance of the yard's harbour into the calm. The [second](scenarios/menu_lee.txt) starts in a storm from the menu with the lee in place. `build/release/bay_shelter_tests table` prints the height of the waves at twelve places in six seas, `winds` turns a fresh wind once
round the compass, and `map lee.ppm 1 -2248 -2764 435` draws the shares around a point. In a scenario `set lee 0` takes the field away, `set lee_live 1` works
it out beside the frames as in play, `set lee_paint 1` to `5` colours the water by it, and `lee` reads the share at the player's boat.

In the lee of the yard the short chop can be all that shows. Quench varies the slopes that reflect the sky across
the harbour without changing the waves under a boat. After `isles_lee` and `isles_wood_motion`, run
`python3 -B tools/check_bay_detail.py build/release/checks` with Pillow. It measures how closely the ripples
repeat every 5.41 m in a breeze and how much the dark edges of the trees shift with the direction of flight.

#### Surf

Where a wave meets steep stone it stands up, throws water into the air and leaves foam on the sea. The stone is wet up to where the water came and
runs off until the next wave. This happens at the cliffs, at boulders and sea stacks, at the breakwaters of the yard, at the slopes of armour stone and the walls
of the port. Flat sand keeps the wash that it had. How much comes follows from the waves that arrive there, with their [lee](#sheltered-water). No
timer starts it, and a calm sea gives nothing.

Quench does the work ([Surf.h](https://github.com/m-brtn/Quench/blob/main/include/quench/water/Surf.h)). [BaySurf](src/sections/BaySurf.h) tells it
about the coast, by rules and without a list of places:

- **Where waves strike** follows from the ground, from the stones of the map that the sea reaches, and from the `barrier` rows of the plans that
  let through no more than half of the height. Under a deck on piles nothing strikes. Behind a large ship at a quay 0.12 of the height is left, which is an estimate.
- **What the waves break on** is the bed of the sea in the picture (`InstanceDesc::waterBed`): the ground, the stones and the solid parts of the yard, its harbour and the port.
  `Footings` finds these parts on the coarsest level of their models. Such a part has stone or concrete down to its foot, the foot lies more
  than 1.2 m under the water at rest, and most of what it covers is solid at the waterline. A deck on piles, a float, paving, a ladder or a boat is not. The front of the
  cargo quay is on piles too, which its `barrier` row says.

The flank walls of the cargo quay have no `barrier` row yet. The waves end at them and no water flies there.

Run `ctest --preset release -R '^(bay_surf|isles_surf)$'`. `bay_surf` checks the rules on the installed plans and counts the blows of half a minute at three places.
`build/release/bay_surf_tests table` prints every part that stands in the water and what it was found to be. The [scenario](scenarios/isles_surf.txt) looks at
the main arm, a cliff in a storm, the cargo quay and the open bay. In a scenario `set surf 0` takes the surf away and `set surf 1` brings it back. Readings:

| Reading | What it says |
| --- | --- |
| `surf_places` | pieces of steep shore that are followed around the eye |
| `surf_blows` | waves that have struck since the start |
| `surf_bursts` | water in the air that was in view |
| `surf_under_decks` | pieces under a deck that would throw water: always 0 |
| `water_bed_instances`, `water_bed_draws` | parts of the bed in the picture, and maps of it that this frame drew anew |

The weathers of the game blow off the land at the breakwaters of the yard. Use `set wind_from 100` and `set swell_from 100` with `set sea breeze` to see them struck.

#### Sound of the surf

You hear the waves that you see break. Each one starts at the moment it strikes and reaches the ear with the time that the distance takes. No loop
plays and no timer runs. Lulls and sets come from the sea, and water with a [lee](#sheltered-water) is quiet or silent. The sound belongs to
Free cruise in the great bay, in every view and in free flight.

The recordings are 90 single waves from [Saltwind](assets_src/sounds/CREDITS.md#surf): a cove, a beach, a rocky shore and the open sea, each in several strengths.
[SurfSound](src/sections/SurfSound.h) chooses among them for each wave:

- **Which shore.** Rock, a gully, a mound of rubble and a wall are told apart by the coast of the surf and by the `barrier` rows of the plans. On sand the waves spill or plunge by
  the slope of the beach and the length of the waves. Each shore has a mix of its own from all four collections.
- **How strong.** The height of the wave picks the strength of the recording and its pitch: a high wave is slower and deeper. Its energy sets the level.
- **No two alike.** A recording rests for at least 10 seconds and 6 others, together with those that sound like it. The murmur and the single waves keep 4 seconds between them. Pitch, tone and side change a little each time.
  Only about one wave in twelve is built of several recordings: the blow, its weight, the water that falls back and the water that runs off. Chance leaves some of them out, so no two are built alike.
  When every loud wave had all of them, they sounded the same. A wave that does not stand out from what still sounds is left to the murmur.
- **Close and far.** Up to 110 m you hear single waves. From there to 240 m they go over into a soft murmur that swells with the sets, and after some 600 m there is nothing.
  The murmur is put together from overlapping single waves too.
- **Calm water** laps at stones and sand within 60 m. A mirror is silent.
- **The ear.** The air takes the treble on the way. A cabin keeps the hiss out, and under water only the weight is left. At night the far shore is heard a little better.

[SurfSand](src/sections/SurfSand.h) finds the beaches around the eye and the waves that break on them, for Quench follows steep shores only. [SurfMix](src/sections/SurfMix.h)
lays the recordings over one another as one voice of the mixer. [CabinWalls](src/sections/CabinWalls.h) is shared with the [horns](#boat-horns).

Run `ctest --preset release -R '^(surf_sound|isles_surf_sound)$'`. `surf_sound` plays made coasts to a file in memory and checks levels, variety, timing and silence. The
[scenario](scenarios/isles_surf_sound.txt) visits six places and records `build/release/checks/isles_surf_sound.wav` without playing it. In a scenario `set surf_sound 0` mutes the surf,
`set surf_log 1` writes each recording that is played to the log, and `set surf_<layer> 0` takes one layer away: `strike`, `body`, `fall`, `runoff`, `wash`, `lap`, `near` or `far`. Readings:

| Reading | What it says |
| --- | --- |
| `surf_events`, `surf_full` | waves that were near enough to be heard alone, and those with all layers |
| `surf_laps`, `surf_washes`, `surf_grains` | laps, washes on sand and pieces of the murmur so far |
| `surf_parts`, `surf_parts_most`, `surf_dropped` | recordings that sound now, the most so far, and those that found no place |
| `surf_repeats` | recordings that came back before they had rested: always 0 |
| `surf_late` | how late the latest strike was, in seconds: at most 0.09 |
| `surf_loudest`, `surf_murmur` | level of the last strike and of the far shore (LUFS) |

Levels, distances and the mixes are estimates, measured against the engines of the game.

### Free cruise HUD

Press **F2** to cycle through **Full**, **Compact** and **Minimal**. Press **F1** or tap the instruments
at the bottom to choose a layout in **HUD view**. The cruise pauses while you choose.
This works aboard the boats, in the [Cay 172](#fly-the-cay-172) and in the
[Fastback GT](#drive-the-fastback-gt). On a phone you can switch **Touch controls** off here
and tap the instruments again to bring them back. Strategy and Last Light keep their own controls.

- On a boat, **Full** puts heading, time and conditions across the top. Read speed in knots,
  heel in degrees, depth in metres, helm to port or starboard and throttle along the bottom. The
  helm bar fills from the centre towards the side you steer to. In landscape you can
  compare the RPM of each engine. On sailboats, watch the sheet angle and wind instead.
  On wide desktop windows, **Full** and **Compact** group speed, heel, depth and helm on the left
  and power or sail readings on the right. Click either group to open **HUD view**.
  The game does not simulate fuel use.
- **Compact** reduces the instruments and folds **Systems**. **Minimal** leaves just speed on the
  lower boat display, a smaller live chart and a radar contact count. **F3** adds the live
  frame rate and shows power demand, helm and heel when the panel omits them.
- **Systems** starts folded. Press **M** or use the sliders icon on the right, just above the chart
  on desktop. Use the heading to fold it again. The switches depend on the craft and what's in reach.
  For example, **Mooring** appears alongside a berth.
- The three lines at the top right open **Quick actions**. Use **V** to change camera, **F1** for
  **HUD view** and **P** for the [pause menu](#pause-menu). On a boat, **F4** opens **Map** and
  **F5** opens **Radar** even when their small displays are hidden. These keys work at the helm
  and in the panel. Tap outside the panel or use **Esc** to close it.
- On a phone, steer the boat with the wheel under your left thumb. Drag the wide handle on the
  right above the white line for ahead or below it for astern. Release to coast.
  Fold **Systems** to reach the chart or lever if the panel covers them.
- In the home lagoon, the craft icon at the top left or **B** opens [Fleet](#harbour-fleet).

On a boat, open **HUD view** to choose **Off** or **On** separately for **Boat labels**,
**Waypoint**, **Radar** and **Chart**. In Full, labels show a name and distance with a line
to the boat. The line follows the boat each frame. The distance updates twice a second and the label
stays on the same side while there is room. Hiding the waypoint over the water keeps the point on the chart.

The square chart and radar update as you travel. In **Full** and **Compact** on desktop the chart
matches the radar's diameter. In Great Bay the north-up chart widens to 4 km
in open water so you can see the headlands, islands and channel marks. Near shore it closes in
to 1 km, or 500 m on phones and in Minimal. The radar always looks 300 m ahead and around the boat.
On a phone the chart and radar count sit near the top.
Click or tap either to enlarge it and pause the cruise. The full-screen map uses the same
**Relief**, **Chart** and **Layers** controls as [Select Scene](#main-menu). Drag to pan.
Pinch, scroll or use **+** and **−** to zoom. Click or tap to place or move a waypoint.
The line shows the direct distance. You still choose a course around shoals and steer the boat.
**Clear waypoint** or **Backspace** removes the point. Choose **Back** to return to the helm.

The [navigation check](scenarios/water_hud_navigation.txt) covers the layouts, overlays, waypoint,
Fleet and pause. The [Great Bay chart check](scenarios/isles_helm_chart.txt) follows Jet 190 from
deep water towards the north point. The [label check](scenarios/water_hud_labels.txt) pans past the same boat and
shows the header in calm weather and a storm. Run `water_hud_touch` and `water_hud_touch_portrait` for the
[phone controls](scenarios/water_hud_touch.txt). The `water_hud` and `water_hud_portrait` checks
include glare, night, spray, the car and the floatplane.

The [UI Kit importer](tools/assets/import_ui_kit.py) reads the site's catalogue through Vite and
converts the SVG paths to strokes. The game builds from [the exported data](src/sections/KitIconData.h).
To refresh it, install the site's dependencies with `pnpm install` in the site checkout and
`svgelements==1.9.6` in a Python environment. From the game root run
`python3 -B tools/assets/import_ui_kit.py ../cruiser-site`. Append `--check` to compare without writing.

### Controller

Free cruise and Last Light use the first connected SDL gamepad. The prompts
use Xbox names. On other layouts, A is the bottom button, B the right, X the
left and Y the top. **Start** pauses the game. Use the D-pad to move through
menus, **A** to confirm and **B** to go back.

| Where | Controls |
| --- | --- |
| At the helm | **RT** ahead, **LT** astern, left stick to steer. Release both triggers to coast. |
| Saltwind yard, small pier of the port | **A** makes fast at a free berth or casts off. |
| Boat ignition | Press the left stick to stop or start the engines. Release both triggers before starting. |
| Camera | **Y** cycles views. Look around with the right stick. Press it to restore the chase camera. Zoom with D-pad up and down. On Free cruise boats with a horn, hold the right stick button while zooming. |
| [Boat horns](#boat-horns) | In Free cruise, hold D-pad down to sound the horn. D-pad up still sets the wipers where fitted. |
| Free cruise HUD | Hold the right stick button and press D-pad left to cycle layouts or D-pad right to open the boat chart. |
| Free cruise map | Pan with the left stick and zoom with the triggers. **Y** changes view and **X** opens Layers. With Layers closed, **A** marks a waypoint, D-pad down clears it and **B** returns to the helm. |
| Free cruise | **B** opens Fleet in the home bay. **Back / View** opens Last Light. |
| Last Light | D-pad left and right select the call. **A** starts it. **X** calls the flare, focuses the searchlight or switches the aerial lens. Pan the finder with the right stick. |
| Results | **X** opens the voyage log. **A** plays or pauses it. D-pad left and right step five seconds. **B** closes the log. |
| Sailboats | **X** furls or sets the sails. **LB / RB** trim in or ease out. The triggers still run the auxiliary motor. |
| Sport Cruiser | **X** opens or closes the roof. **RB / LB** trim both stern drives out or in. D-pad up sets the wipers. |
| Jet 190 | **X** unfolds or folds the top, **RB** opens or closes the gate in the windscreen. |
| Bowrider | **X** opens or closes the gate in the windscreen. |
| Angler, Bowrider, Squall 33 | **RB / LB** raise or lower the outboards. Two quick presses run to the stop. |
| Angler | D-pad up sets the wiper. |
| Gale 38 | D-pad up sets the wipers and D-pad right switches the searchlights, from either helm. |
| Squall 33 | **X** slides the roof hatch. D-pad right switches the searchlight, D-pad left lets go the anchor or hauls it in, D-pad up sets the wipers. |
| Thunder | Hold **X** for full thrust and boost. |
| Cay 172 | Press the left stick to start or stop the engine. **RT / LT** adjust throttle. The left stick banks and pitches, **LB / RB** operate the rudder and **X** cycles flaps. |
| Fastback | **RT / LT** drive and reverse. Left stick steers. Hold **X** for the handbrake. |

### Harbour fleet

In the home lagoon (`--helm`) free cruise opens aboard the Sport Cruiser by the pier. Eleven boats and the Cay 172
floatplane share the bay off Saltbay House. Press **I** in neutral to start the engines.
Use **W/S** for ahead and astern,
**A/D** to steer and **C** to restore the chase camera.

Use `--angler`, `--pilot` or `--squall` to take the Angler, the Gale 38 or the Squall 33 directly from its berth.
A dedicated Angler preview built with `-DCRUISER_START=angler` starts there
with no command-line arguments. All normal launch options remain available.

Press **B** or tap the craft at the top left to open **Fleet** and pause. Click or tap a row,
or use the arrow keys and **Enter**. A check mark identifies your current craft.
**Esc**, **B** or a tap outside the menu cancels the choice.

The camera rises over the bay and settles behind the new craft. Wait for the
camera to arrive before steering. The time of day and weather carry over.
Leave a boat in clear water and it stays at anchor there, ready for your
return later in the same cruise. Shallow water, a conflict with another
mooring or a capsize sends the boat back to its home berth. At anchor it
[swings in the wind](#wind-on-the-boats) while you are away. A plane left
in flight also returns to its mooring.

| Choose in Fleet | What to try |
| --- | --- |
| Sport Cruiser, Bowrider, Motor Yacht | [Compare sterndrives, an outboard and twin shafts](#compare-the-three-boats). |
| Thunder | Hold **W** to accelerate, then hold either **Shift** key for turbo. On touchscreens, hold **Turbo** for full throttle and boost. |
| [Ternwick Gale 38](#ternwick-gale-38) | Steer the twin-shaft launch from the wheelhouse or the open bridge. |
| Angler | Steer all three outboards together with **A / D**. |
| Squall 33 | [Run her at 60 knots](#squall-33), lie at anchor and look for buoys with the searchlight. |
| Jet 190, Spark 90 | [Steer under power](#jet-propulsion-and-sailing) and try the reverse bucket. Unfold the top on Jet 190. |
| Sloop 22, Tiki 26 | [Sail or motor](#jet-propulsion-and-sailing) a monohull and a catamaran. |
| Cay 172 | [Take off from the bay](#fly-the-cay-172) and look back at the moorings. |

Each helm has two onboard views. Press **V** once for the driver's
eyes, behind the wheel, the bars or the tiller. The camera moves with
acceleration and waves and looks into turns. Press **V** again for a wider
overview on the centreline, further back and steady on the deck, with the
controls and the water ahead. Continue to the next helm on Gale 38. After the last overview you return outside. **C** goes
straight to chase. Use **Y** on a gamepad or **Quick actions → Change camera** on a touchscreen
to cycle views. Thunder has no cabin and one camera, on the roof.
Check the views of the whole fleet with `water_seats`.

On Sport Cruiser and Motor Yacht the wheel follows the rudder and the two
levers move together with the signed throttle. The gear light shows F, N
or R. Their charts wake when you enter the helm view. At dusk they dim
and cast light on the adjacent surfaces. Leaving the view puts them to sleep.

The [fixed displays](scenarios/water_displays.txt) stay lit while you are aboard, even in chase,
under a roof by day or with the engines stopped. Leaving the boat cuts their power.
The VHF sets on Angler, Gale 38, Squall 33, Sport Cruiser and Motor Yacht have pale backlit LCDs.
On the stereo of Bowrider and Squall 33 the colour lettering and symbols glow against a dark background.
On Squall 33 the amber voltage reading also lights up. The channels, frequency and voltage are fixed.
The game estimates brightness and dims the screens automatically as the sun drops from 2° above
the horizon to 8° below it. The lamp switches are independent.

The roof over the Sport Cruiser's helm opens. Press **G** from the chase view or at the
wheel, or tap **Systems → Sliding roof**. Shut, the panel of tinted glass lies in its opening,
level with the roof. Four carriages first raise it 22 mm, the aft edge ahead of the front one,
then it slides aft on two rails. All of it takes about six seconds. Press again to send it
back, also on its way. Shut, it lets 15% of the light into the cabin. Check it with
`water_roof` and `roof_panel`.

- Sport Cruiser has a starboard wheel, a chartplotter, a combined twin
  tachometer with speed, depth and heading, and a small navigation repeater.
  The radio and switches are on the left and the throttles are on the right.
- On Sport Cruiser **O** steps the two wipers through interval, low, high and off, on a gamepad D-pad up. They sweep towards each
  other from the corner posts and clear [the water on her windscreen](#water-on-the-windscreen).
- Motor Yacht has a central helm, a separate throttle console and three main
  screens under one hood. The radar sweeps every 2.5 seconds and shows banks,
  nearby buoys and traffic on a 150 m scale. Four auxiliary panels show wind,
  speed and depth, attitude and rudder position. This is a simulation using
  the scene contacts. It does not model radio propagation.
- Angler has a port chartplotter and a second display for speed, depth and
  heading. Its lower panel shows radar. Three digital tachometers follow the
  port, centre and starboard drives individually. The two throttle levers
  move together and control all three outboards.
  Selecting Angler powers the displays, including in the exterior view.
  The overview includes the lower radar panel. The upper vent stays shut.
- On Angler **O** steps the wiper through interval, low, high and off, on a gamepad D-pad up. It clears
  [the water on her windscreen](#water-on-the-windscreen) and finishes its stroke when switched off.
- No engine holds one exact speed. At idle each one wanders by a few rpm on
  its own. From about 800 to 1200 rpm the controls bring the engines of one
  boat together, as on real twin and triple installations, and they move by
  up to 0.3% as one. The revs swing slightly as the boat pitches, and a
  propeller that leaves the water races up to the limiter. Gauges and sound
  share these revs on every boat. The figures step by 10 rpm, up to four
  times a second on the bridges and Angler, and the needles move smoothly.
  Thrust does not depend on any of this. The sizes are estimates, see
  `src/sections/EngineRevs.h`.
- The charts on the physical instruments stay north-up. They cover 300 metres either side of centre, 200 on
  the smaller displays of Bowrider and Gale 38.
  They sample the same seabed used for grounding. The depth reading includes
  wave elevation. The display print and seat sheet are shared across levels.
- Bowrider has physical gauges for speed, revs, trim and fuel. The Saltwind display beside them shows a live chart with
  contacts, depth and heading while someone is at her helm. The lever
  of her throttle moves with the power.
  The stereo sits between the port edge of the black panel and the wheel boss.
  Below it are one ignition key for the Rivaro 200 and a capped 12 V outlet.
  The cap, switch legends and fuel reading are fixed.
- Jet 190 carries the same ignition switch to the right of the wheel, above the throttle. Both Bluefin boats have one
  blue key with the signature from Bowrider's wheel on both sides. The keys stay in place
  while you operate the ignition with the usual engine controls.

On Sloop 22 and Tiki 26 the driver sits beside the tiller, to starboard.

In any onboard boat view, hold and drag the left mouse button, slide a
finger on the open view or use the right stick to glance around. Release
to look ahead. On a touch screen a second finger can still steer.

After a Fleet transfer, **R** returns just your current craft to its home berth.
Before the first transfer, **R** restarts the current preset. **F** or **Esc → Debug → Next cruise**
starts the next preset with fresh moorings. Use it to change
the starting scene or [drive the Fastback GT](#drive-the-fastback-gt).

Thunder's amber bar shows how much extra power the twin waterjets
are delivering. Turbo builds as the hull comes onto plane and eases off
at hard steering lock. As speed builds, the chase camera moves back and
widens the field of view. Release Shift to ease back to normal power, or
release the throttle to coast. The peripheral blur fades with the pullback.
Press **V** or tap **Quick actions → Change camera** for a view from the front lip of the roof. It stays
fixed to the boat while the field of view opens under boost. **C** restores
the chase view.
The effect is exclusive to Thunder. The [Saltwind model](assets_src/vessels/CREDITS.md)
is a photo-based reconstruction of the modified Scarab. Turbo is a gameplay feature.

<a id="pilot"></a>

### Ternwick Gale 38

Choose **Gale 38** in Select Boat or start with `--pilot`. Ternwick Marine builds this
11.70 m all-weather launch. Look for **PORT** on the wheelhouse. The Ternwick mark and
model name sit further forward. The lifebuoys carry **GALE 38** and **SALTBAY**.
The radio call sign **Port 867** uses the service marking and the hull number.

Leave the levers in neutral and press **I** to start both engines.
**W / S** moves both throttles together. **A / D**
turns the rudders behind the screws. The shafts are fixed and short: both screws stand close under the transom. Use **V**, gamepad **Y**
or **Quick actions → Change camera** to cycle through these positions.

| View | Position | Sound |
| --- | --- | --- |
| 1 | At the wheel in the wheelhouse | Enclosed |
| 2 | Above and behind the lower seat | Enclosed |
| 3 | At the wheel on the flybridge | Open |
| 4 | Above and behind the upper seat | Open |

The next press takes you to chase. **C** takes you there directly. Course, power
and propeller motion continue through the change. The two steering stations are linked.
The game omits the real transfer interlock and independent throttle selection.

A head sea takes way off her. At full throttle she makes 24.6 knots in calm water, about 19 against waves of 1.6 m and
18 against 2.3 m, and she keeps her speed with the waves behind her. The loss is fitted to the added resistance that
Savitsky and Brown measured on planing hulls in 1976. For higher seas it is an estimate. In the storm she makes 17 to
18 knots against the waves and seldom leaves the water. `pilot_trial` compares her with their formula. The other boats do not
have this resistance.

Read the port and starboard cranks on the two analogue tachometers. Each small division
is 100 rpm. The north-up chart shows nearby contacts, speed through the water in knots,
depth in metres and heading in degrees. Depth uses the existing seabed and wave sample.
Echo history is [planned](plan.md#later). The VHF and switch labels are for appearance.
Each microphone lead hangs from its own clip and plug. The two leads respond independently
to the motion at their mounts. **O** steps the three wipers through interval, low, high and off, on a gamepad D-pad up,
from either helm. They clear [the water on the front windows](#water-on-the-windscreen).

**N**, D-pad right or **Systems → Searchlight** switches the pair of searchlights on the wheelhouse roof. They work by day
too, and in haze their beams show in the air. At night four floodlights light the foredeck and the after deck, and downlights,
a dome lamp and step lights the cabin. In the game both searchlights look ahead and hold the water before the bow. A real pair turns by
remote control, each on its own. The light of the forward floodlights starts at the edge of the brow instead of the lens, since it casts no shadows. The
brightness and spread of all these lamps are estimates.

The two steps inside the after door lead to the wheelhouse sole, 624 mm
above the design waterline. The square inlay between the suspension seats
covers a service well. Three more steps to port of the wheel lead to the
forecabin, 6 mm above the waterline. The passage and seating follow the
yard photographs. The step heights, lower joinery, well, seat installation
and smoke tint of the forward hatch are estimates. The door, inspection
cover and glazed forehatch stay closed. Their [inspection joints](assets_src/vessels/pilot-boat-access.json)
travel only in the workshop. The model ends at the approach to the machinery space.

The after deck can take water on top. The dry region extends under the deck,
along the galley and under the forward berths. A narrower part rises
to the smoked hatch. These cuts approximate the interior. Three pairs of
samples at the foot and head of the sloping front panes estimate how far
a crest reaches up the glass. Allow 25 mm for unsampled curvature. The
[immersion check](scenarios/water_pilot_surfaces.txt) looks through port,
starboard and aft glass at the floor, then across the wet foredeck.

The spray follows five measured points on each side of the hull. The drops
meet the forward-leaning wheelhouse glass and the short, curved deflector
upstairs. A drop can clear that rail and land on the open bridge.
The [fitted bow sections](src/sections/CockpitWater.h) approximate the
moulding under the rubbing band. The return around the stem, the entry
below the waterline and the protection of the console are estimates.

The [Interceptor 38](https://www.safehavenmarine.com/interceptor-38-pilot) inspired the hull
and twin D8 installation. The [Berbera drawing](https://www.safehavenmarine.com/single-post/2020/04/17/-sanaag-a-new-pilot-boat-for-the-port-of-berbera-somaliland-in-africa-delivered-by-safeh) supplied the sheer, wheelhouse,
stern and fenders. That launch has different engines. Gale 38 carries a second
station above the wheelhouse and the 425 hp pair from the faster version.
Signal Red remains the standard finish. The roof and upper station match the hull.

The [equipment views](scenarios/water_pilot_equipment.txt) show each lifebuoy,
the raft container and the two air intakes below the open helm. Compare the
grain along a folded bracket with the moulded ring it carries. The white
50 mm lashings have woven edges. The green break bands have a pressed pattern.
The [shared materials](src/sections/PilotSurfaces.h) keep the non-skid
panels, smooth drainage margins and curved coaming distinct on all five
finishes. On the flying bridge, the reflection of the ivory coaming
softens as it crosses onto the tread. Look inside the right corner of
the guard to see the three-way socket clear of the radar arch. Its
dimensions and the mountings are estimates. The silver
patches use reflected scene light as an approximation of retroreflective film.
The vent internals, section of the rails and depth of the surface relief are estimates.

The sea and the seabed use eight points along the keel. Only the skeg
reaches full draft. The spray fans and bow sound move aft together as
the bow rises. The travel is estimated from calm-water sections at speed.

The [calm and rough water trials](tests/PilotTrialTests.cpp) use the game's
rigid body, shaft forces and steering. At full ahead in calm water she reaches
about 24.6 knots at 2200 rpm. At 90% lever she runs at about 21.7 knots. She
is a heavy boat and stays deep in the water. The bow climbs to 5 degrees over the
hump and settles at 3.9. At full speed her centre of gravity stands 20 cm higher
than at rest and the transom 11 cm lower. The angle and the rise are estimates
guided by Savitsky's method. The
4.5 tonne-force target comes from the yard's [higher-powered 38](https://www.safehavenmarine.com/interceptor-38-crew).
The flybridge, hull sections, 13.5 t loaded displacement, shaft inclination,
gear reduction, engine stagger, governor response, propeller slip, drag, lift,
effective skeg area and added mass in heave and pitch are estimates. Six
buoyancy stations approximate the hull. The long 10 m swell in the test
has no breaking crests.

The [Gale 38 trial sheet](https://github.com/m-brtn/saltmarsh/blob/main/Library/packs/pilot-boat/trials.html)
and [seven drive readings](https://github.com/m-brtn/saltmarsh/blob/main/Library/packs/pilot-boat/trials.csv)
are in the Saltwind catalog under **Sea trials and engine sound**. From an
idling start on flat water the boat takes 2.32 s to reach 10 knots and
7.76 s to reach 20. Both engines full astern bring her from 24.66 knots
to rest in 4.02 s over 23.82 m. These are measurements in the simulation.

Each four-stroke inline six fires three times per turn. The game uses
760 rpm at idle (38 Hz) and 2200 rpm at full speed (110 Hz) per engine.
The estimated 1.525 to 1 reduction gives about 1443 shaft rpm and
96.2 blade passages per second at full speed. Both shafts rest in neutral.
The starter turns at an estimated 190 rpm. The current clip catches
1.05 s after each press. Starboard follows port by 700–1200 ms. The idle flare peaks
at 1150 rpm and the shutdown lasts 0.95 s.

The [installation notes](devlog/2026-12-29.md#pilot) and
[trial results](devlog/2026-12-29.md#berbera-hull-and-sea-trials) give the sources and checks. Compare
the [four views](scenarios/water_pilot_views.txt), [instruments](scenarios/water_pilot_console.txt),
[cabin in a sea](scenarios/isles_pilot.txt) and [both helms in a shower](scenarios/isles_pilot_rain.txt).

To check the floor from both sides of the glass, run the first two scenarios
below. The first puts the sea above the sole. The second stops a landing
and hides the bow spray for one of three matched views. Look for streaks
through the windscreen and clear instruments and boards underneath it.
The [floor check](tools/check_pilot_water.py) and the [equipment check](tools/check_pilot_equipment.py)
need Pillow. The third scenario shows the reflection crossing onto the
tread and compares the raft lettering at two texture settings.

```sh
ctest --preset release -R '^(water_pilot_surfaces|isles_pilot|water_pilot_equipment)$'
python3 -B tools/check_pilot_water.py build/release/checks/water_pilot_surfaces \
    --landing build/release/checks/isles_pilot
python3 -B tools/check_pilot_equipment.py build/release/checks/water_pilot_equipment
```

### Squall 33

Squall 33 is a rigid inflatable from the Saltwind yard: a deep hull inside a black tube, a wheelhouse with a cabin in
front of it and two Saltwind 400 outboards. She reaches about 56 knots with the engines right down and 61 trimmed out by
10°, and it takes her about half a minute.

- **G**, gamepad **X** or **Systems → Roof hatch** slides the roof hatch. The bar under the lid turns, the lid lifts to its vent and runs aft.
  The sound follows the lid. Listen for a muted knock at the open stops and a firmer one when the lid seats on closing.
  Press again partway through and the sound changes direction with the hatch.
- **N**, D-pad right or **Systems → Searchlight** switches the searchlight on the roof. In haze its beam shows in the air.
- **X**, D-pad left or **Systems → Anchor** lets go the anchor and hauls it in. The anchor falls by its own weight and takes the chain
  with it, and the clutch of the windlass keeps it from running away. It splashes, turns in the water, lands, and the chain
  comes down on the bed behind it until about four times the depth is out. The plough turns onto its point and digs in when
  the boat pulls. She lies to the chain with one white light all round and [swings in the wind](#wind-on-the-boats). The engines give a gentle push at most. The gear
  works in up to 11 m of water and at walking pace. It drags in a hard pull, and hauling in stops when the pull is too much
  for the windlass.
  Listen at the bow as the windlass takes up slack, lifts the plough and seats it on the roller.
  The [recordings](assets_src/sounds/CREDITS.md#squall-33-windlass-and-chain) keep their original pitch.
  Longer runs repeat the middle of each recording. The sound follows the wheel through the fall, the slack and a reversal.
- **E** and **Q** trim and tilt both engines, from 6° under to 64°. The displays and **Systems → Tilt** read [0 to 25](#raise-the-outboards).
- The four displays at the helm are live: the chart, the revs of either engine, speed, depth, heading and the clock. The
  counter overhead shows the chain that is out.
- The aerials whip and the short lead of the radio sways a little as the boat moves. Angler and Sport Cruiser share the aerial motion.
  The microphone leads on Angler and at both helms of Gale 38 use the same [simulation](src/sections/RadioCord.h).
  Each end stays in its boot. The mass, spring rate, damping and contact surfaces are estimates.
- At night two downlights over the seats and a dome lamp in the forward cabin light her inside. They burn with her other lamps,
  at rest and under way.
- **O** steps the wipers through interval, low, high and off, on a gamepad D-pad up. They clear
  [the water on her windscreen](#water-on-the-windscreen) and finish their stroke when switched off.
- The front door stays shut.

Her tube carries her only when she sits deep or leans on it. `BoatDynamics` has no such part, so `FleetBoat` adds its lift
and the way her bow climbs and comes down again at speed. In a hard turn she leans some 18°, until the lower tube lies in the
water and holds her. That angle is an estimate. The sources of her shape and engines are in the
[credits](assets_src/vessels/CREDITS.md). Estimates are the weights, the windlass (its clutch starts to hold at 1.6 m/s,
0.35 m/s in, 5 kN), the drag and the friction of the chain, the hold of the sand (some 2.6 kN with the chain along the bed),
the sand and the bubbles that the anchor stirs up, the stiffness of the aerials and the brightness of the lamps.

Nothing in the fall of the anchor is a recorded motion: `GroundTackle.h` moves a rigid anchor and a chain of rods three links
long by weight, water, sand and the pull of the boat. Simplified are the chute, which guides the anchor as a rail, the
couple that turns a pulled plough onto its point, and the bed, which is a height without single rocks to catch on.

The cockpit floor lies 26 mm below the design waterline. The [water cut](src/sections/CockpitWater.h) follows the
vee below it and widens under the aisles. At the stern it follows each step separately, leaving the water around the
outboards visible. This only clips the rendered sea. The hull, engines and wake still meet the same waves.

Check the treads at all four levels with `cockpit_clearance` and the turn in the great bay with
[`isles_squall`](scenarios/isles_squall.txt). Other checks include `water_squall`, `water_squall_touch`, `water_hatch_sound`,
`water_anchor`, `water_anchor_sound`, `windlass_sound`, `rib`, `whips` and `anchor_gear`.

### Views and graphics

Start beside the stilt house with `--saltbay` or cycle to **Saltbay** with **Esc → Debug → Next cruise** from `--helm`.
The boat starts stationary, looking across the deck toward the veranda.
Orbit the [Saltwind house](assets_src/saltmarsh/House-Credits.md) to see the
reclining chairs and sunshade, the potting bench with seedlings and hand tools,
and the weights on the terrace.

Press Esc and choose **Graphics → Distant scenery** to compare the far shore while paused.
This switch controls blur, tree detail and palm movement together. The game remembers it
independently of the quality preset.

**Night** opens with the moon over the anchored yacht. Orbit the Sport Cruiser
to see the red port and green starboard lights on the forward corners of the
hardtop. From astern you can see the warm cockpit lighting and the submerged
lamps shining through the wake. Look up to see Orion on a
clear night. The star field represents a fixed sky at 25° N. For the illuminated storm shelf,
choose **Storm** and **Pause → Graphics → Clouds → Volumetric**. The night and storm
camera returns to the chase angle as you accelerate.

In **Pause → Graphics → Render scale**, use the arrows to select 50%, 60%, 75%, 90% or 100%.
The scene updates while paused. The interface stays at the display resolution. Below 100% a Mac
builds the full picture from several frames with MetalFX, so 75% is hard to tell from 100% and
costs far less in a large window. Phones stretch the smaller picture. A first start in a window
of far more pixels than 1080p, such as a Retina screen's, chooses a scale with about as many
pixels as 1080p. A saved choice always wins.

**Graphics → Textures** sets how much graphics memory the surface maps take. **High** keeps their full
size. **Medium** halves both sides of every map larger than 512 pixels and **Low** halves them once more.
Dials, switch labels and lettering stop at half size so that they stay legible. Around the start pier the maps hold
about 570, 160 and 70 MB. The change also shows while the game is paused. It does not depend on the
quality preset. Use it when memory is short: it is not meant to raise the frame rate. A larger share
belongs to ray tracing: once no choice in the menu uses rays, their data (about 1 GB in Saltbay) is freed
after some ten seconds. The row needs a Quench
build with `changeTextureSkipLevels`. Scenarios use `set helm_textures high|medium|low` and read
`texture_mib`.

On a Mac or PC every map is also only as large as its distance needs, whatever the row says: about 110 to 190 MB
in the home lagoon at 1600 × 900 with **High**. It needs a Quench build with `fitTextures`. A texture that a shader does
not lay by the mesh's own coordinates needs a rule in `src/sections/TextureSizes.h`, or it blurs. To compare,
scenarios use `set texture_fit off|on` and read `textures_coarse`, the maps that are too coarse for the view. Phones and
the website keep whole maps until somebody has looked at it there.

**Graphics → Texture filter** sets how sharp a floor, a road or a wall stays when it is seen at a shallow angle:
**Bilinear**, **Trilinear** or **Anisotropic 4x**, **8x** and **16x**. A computer starts with 8x, phones and the website with 4x. On an
M4 Pro at 1920 × 1080 8x costs up to 0.55 ms of a frame's GPU time more than 4x and 16x up to 1.3 ms at a render scale of 60 % and
2.6 ms at 100 %, both with a concrete floor across the picture. From the air 16x costs about 0.2 ms. Below 100 % with MetalFX the textures keep the detail of the window's size,
which the upscaler puts together from several frames. The choice does not depend on the quality preset. Scenarios use
`set helm_filter bilinear|trilinear|4x|8x|16x` and read `texture_anisotropy` and `texture_mip_bias`. A shader that fades fine detail
measures the pixel with `pixelAcross` or `pixelAlong` (`shaders/SurfaceRelief.hlsli`): by the pixel's long side the detail goes
at a shallow angle whatever the filter does.

The waves of the sea follow the same row from 8x up and the window's size. From the air the sea also shows fields of wind and lulls
(`SeaControls::windPatches`, an estimate by eye). `set wind_patches 0..1` changes them in a scenario.

Louvres, railings and stairs whose spacing nears a rendered pixel used to flash as a whole. Quench's flicker filter calms them on every surface
and is always on. `set flicker_filter 0` shows the picture without it.

Choose **Graphics → Indirect light** to compare the seats, roof and controls as the
boat turns relative to the sun. **Sky** uses ambient sky light. **Screen** adds light
from nearby surfaces visible in the frame. **Hybrid** combines that pass with a
local grid of ray-traced probes. At the helm the grid moves with the vessel. It can
pick up colours and occlusion from surfaces behind the camera. **Full** gathers the light
with rays from a probe on every 8 × 8 pixels of the picture, out to 50 m, so each fitting,
seat and frond receives the light thrown back by what stands around it. The two large helms
also have baked cabin visibility and local reflections that remain in Sky.

The initial choice is Full on ray-capable desktop hardware and Screen elsewhere.
The menu remembers the setting separately from the quality preset and reports
fallbacks when a pass is unavailable. Try Screen first if memory is tight.
The light grid and the switches for sun shadows and water reflections are independent.

Choose **Graphics → Ray shadows** to switch between shadow maps and ray-traced sun shadows
on the same paused view. Press **T** in Graphics, while driving or in free flight. The header shows FPS and
average frame time. At the helm, press **F3** to show FPS. **RT** beside it means traced shadows are active.
Allow a second for the average to settle after switching. The game remembers this choice
independently of the preset. The switch is unavailable on backends without ray queries.

With **Ray shadows** on, the size of a rendered pixel helps determine how close the
sun's rays start to the surface. Look for shadows from small handles when zooming in.
**Shadows** controls the resolution of shadow maps. Mesh detail follows the size
of the object on screen in either mode.

With **Ray shadows** on or **Indirect light → Full**, nearby water checks how much
sky a hull, deck or pier hides. The effect fades between 60 and 80 m. The window
material on the two anchored ships keeps the clear part distinct from its printed
border in every mode.

<a id="path-tracing"></a>
**Graphics → Path tracing** is available in Settings and on the pause screen. It starts **Off**.
Desktop devices with ray tracing offer **On pause**. Open the pause menu and hold the view still
to let the image settle. Moving the camera or changing the light restarts the average. Resume
to return to the usual lighting, shadows and upscaling.

**Live** follows the boat in motion and needs a denoising upscaler such as MetalFX.
It traces one path per pixel per frame with up to three bounces. Try **Render scale → 50 %**
first. Changing the mode preserves the scale you chose. If the device rejects the requested
mode, the game returns to ordinary rendering for this session. The choice is stored separately
from the preset in `cruiser-path-v1.txt`.

The path tracer takes over shadows, reflections and indirect light. Those controls return when
you switch it off. Whitecaps, some wake detail, underwater lighting and high clouds are still
missing in traced views. See [Quench's path tracer](https://github.com/m-brtn/Quench/blob/main/docs/render.md#path-tracer).

To compare reflections, pause at **Saltbay**, select **Graphics → Water → Medium** or **High**,
then cycle **Reflections** between **Off** (sky only), **SSR** (screen space) and **RT + SSR**.
On mobile the choices are **Off** and **SSR**. A saved **RT + SSR** preference is converted
to **SSR** before the first frame to avoid a startup crash on iPhone. On desktop **RT + SSR**
needs a Quench build with `waterRayReflections` and a ray-capable backend.
It can show the hidden side of the hull and pier in nearby waves. Distant water keeps SSR.
The **RT water** badge beside FPS indicates the pass ran. Ray shadows are independent.
Low water always shows the sky alone.

The game enables the open-sea reflection filter when the Quench checkout
supports it. Short waves still change brightness inside a reflected hull.
Longer waves steer the screen and ray lookups. For a fixed view in a
scenario, compare `set reflection_filter 0` and `set reflection_filter 1`.
The sea also mirrors what the plane or a boat within 80 m of the camera hides
from view, where the Quench checkout has `RenderSettings::waterNearReach`.
Compare `set near_image 0` and `set near_image 1`. The value `near_image`
counts what was left out of the second image.
Quench supplies the filter since 0.34.0 on Medium and High.
Run `scenarios/water_ripples.txt` at 1920 × 1080 with `--no-settings` to
compare the quarter view, a hybrid request, dusk and the sky fallback.

Start with `--saltbay` and compare **Graphics → Shadow range** while paused.
**Full** keeps the original distance for each cruise. **120 m max** limits the reach
of dynamic sun shadows. Shorter ranges, mesh detail and shadow map resolution stay unchanged.

### Compare the three boats

After **Saltbay**, **Esc → Debug → Next cruise** selects **Bowrider**, then **Yacht**, **Cay 172**, **Fastback GT**,
**Jet 190**, **Sloop 22**, **Tiki 26**, **Spark 90**, **Gale 38**, **Angler**, **Thunder**, **Squall 33** and **Day**.
Start directly with `./build/release/cruiser --yacht` or `./build/release/cruiser --bowrider`.
The 40 m yacht starts in the bay. A second yacht remains at anchor offshore.

Start the engines with **I** in neutral, then orbit below the surface while accelerating.
The 6.6 m Bowrider turns its Rivaro 200 outboard
on a fixed transom mount. The Sport Cruiser turns both stern drives.
The yacht's two propellers stay on fixed shafts while the rudders
turn behind them. All three use a single throttle. Release it to watch the wash disperse.

Each drive leaves one stream of aerated water, which `shaders/plume.hlsl` marches as a volume.
Its billows start fine at the screw or nozzle and grow downstream. Water keeps the way it left the
drive, so turns, throttle steps and the current bend the stream. A loaded propeller adds thin tip
vortices. At low revs it draws little air and the stream is thin. After the throttle closes, the
milky water lasts about two seconds and the single bubbles near the lens a little longer. The
streams fade out between 70 and 130 metres from the camera. Water quality sets the steps of the
march.

On **Angler**, orbit just below the transom and turn at half power. The three
propellers follow their steering legs. The centre motor has a longer leg than
the two wings to follow the deeper centre of the hull. The mounting plates
and trim tabs stay on the transom. Each shaft feeds its own underwater
stream. The surface wake shares the middle shaft between the port and
starboard trails, weighted by the load on each drive. Briefly lifting one
propeller clear of a wave leaves the other two working. On Jet 190 and
Spark 90 the nozzle and reverse bucket determine the wash direction.

On the plane, look aft over Angler's motors. Three streams leave the hubs, come up to the
surface within about two metres and gradually join. Just beyond them, the two sides of the
hollow meet in a ridge and a burst of spray. The ridge parts into two crests that run out to
either side. Watch for reflections between the strands of foam. In a chop each side of the
hull leaves a fan where it strikes the water. Turn hard and let go of the throttle. The crests
keep spreading. Each patch of bubbles loses most of the speed the propeller gave it and stays
in the water the boat crossed. Look for the pale arc that remains after the white strands have
broken up.

On Jet 190 look under the stern platform at speed. The pump draws through a grate under
the hull. Water leaves the back edge of the ride plate and a hollow opens behind it.
The steering nozzle can be in the air while the intake stays submerged. The jet fills
the bore, breaks up in flight and throws a fan of drops when it strikes the surface.
The clear part approximates refraction through a rippled cylinder.
[The wash scenario](scenarios/water_wash.txt) follows Angler, Jet 190 and Bowrider above
and below the water.

In a wake long waves outrun short ones, as on deep water. A slow boat leaves a smooth, shallow
wake, and one that climbs onto the plane gets the hollow, the ridge and the white water with the
speed for her length. The hollow closes in the time measured behind a
[model on the plane](https://www.mdpi.com/2077-1312/8/7/516). The ridge stands about half as high
as the measured one. The foam and the pale water of the track stay in a square of 768 m around
the boat. The spray follows the recent course of the transom, with a delay for the two sides to
meet. It starts at about 9 knots, which is an estimate. Crest heights, the flight and spread of
the streams, the way on which they come up from the propellers, their air at part throttle, the
light scattered by bubbles and the size and speed of the drops are visual estimates. So is the
mixing rate. On the plane, each time the boat advances fourteen propeller diameters, mixing
alone takes about two thirds off the excess speed of an earlier parcel. A free jet starts mixing
on entry.
The boat still rides on the sea that Quench calculates for buoyancy.

### Stop and start the engines

In Free cruise you board with the engines off. This includes the sailing auxiliaries and applies
after a reset (**R**), a new cruise (**F**) or a transfer through **Fleet** (**B**), even when
you return to a boat you left running. Thunder keeps its original controls.

Press **I**, press the **left stick** or open **Systems** and use the engine switch.
Its label identifies the installation, for example **Outboards ×3** on Angler or **Auxiliary**
on a sailing boat. One switch works the whole bank. On boats with powered **Tilt** or **Trim**,
hold an arrow in the same panel to move the drives. Release to stop partway or press twice
for a full stroke. Check the panel with `water_engine_menu`, `water_engine_menu_touch` and
`water_engine_menu_touch_portrait`.

To start, release the throttle to neutral. Raised outboards start too and
[stop by themselves](#raise-the-outboards) without cooling water.
The batteries still run the instruments and the trim pump with the engines off. A moving boat coasts.

Coming to a stop, pausing, tying up, casting off and changing cameras leave the ignition as you set it.
In Strategy the automatic pilot takes care of starting when you hand back the helm.
A shared switch, immediate starting and the automatic restart after a cooling
cut-out with the key still on are simplifications.

In neutral, look just astern of the lower units on **Bowrider**, **Angler** and **Sport Cruiser**. Bubbles
rise from each submerged outlet in a short, translucent trail. Uneven pulses ripple the reflections
around each leg. Only the stronger pulses leave a trace of froth. Switch off and the last bubbles
fade while the ripples spread. The propellers can turn slowly in the moving water without driving the boat.
The fraction of exhaust released below water, the trail length (roughly 30 to 50 cm), the amount of
foam and the rate of free rotation are estimates.
**Jet 190** and **Spark 90** stir the surface with water diverted at the gate. The neutral flow on Spark is a
visual approximation with no extra steering force. The normal powered wake takes over as the throttle opens.
Check with `water_idle`, `water_ignition`, `water_ignition_touch` and `water_drives`.
Scripted measurements that need an engine already at idle can use `set warm_engines 1`.
It sets the initial key position for the current boat and later boardings in that scenario.

### Raise the outboards

The three engines of **Angler**, the two of **Squall 33** and the single one of **Bowrider** trim and tilt on their brackets.

| | Raise | Lower |
| --- | --- | --- |
| Keyboard | **E** | **Q** |
| Gamepad | **RB** | **LB** |
| **Systems → Tilt** | Up arrow | Down arrow |

Hold to move them and let go to stop anywhere. Press twice quickly and they run to the stop by themselves. Any press
ends that. The whole way takes about ten seconds: slowly over the first 20 degrees, twice as fast above them.

The **Tilt** reading follows a Mercury gauge. **0** is right down, **10** is the end of the trim
range and **25** the upper stop. The scale has no unit and is the same on all three boats.

- **Up to 20°**, or 10 on the gauge, is trim. The engines give full power. In calm water the bow rises a little with each
  step and the boat loses some speed at the end of the range.
- **Above 20°** is for shallow water and for the mooring. The engines run slowly, with about a fifth of the power at most,
  and the wheel turns them less and less.
- **A lever held ahead or astern** for about a second makes the propellers in the water push raised engines back to 20°.
  Under power they do not go beyond it. Short pushes and a gentle trigger creep on without lowering them.
- **With a raised propeller completely clear of the water**, its engine stays at idle even at full lever travel in either
  direction. This is a game simplification. The helm shows **Idle only** when all the propellers are clear.
  Each engine responds again as its own propeller enters the water, even if you keep holding the lever.
  In the trim range a wave can still uncover a propeller and let the engine race.
- **At idle** a raised propeller turns slowly ahead, at about 30 rpm. The oil of the gearcase drags it along and no water
  holds it. It runs out when the engine stops. The speed is an estimate. Check with `water_raised_idle`.

No angle switches the engines off. Their cooling water comes in at the gearcase, and with that in the air they run hot. After
15 seconds **No cooling water** lights up, and 20 seconds later the engine stops. On Angler the outer two lose their water at
about 34° and the centre one at 44°, so in between only the centre one keeps running. Lower a stopped engine and it starts
again in the water. The key also starts raised engines, for those 35 seconds. One that has just stopped is still hot and
gets only the last 20. The manuals forbid a dry start. None of the pages consulted has a device on the engine that prevents it.
Whoever leaves the boat switches the engines off. Boats at a mooring keep them as high as you left them.

A propeller that has left the water gives no thrust, and its jet, foam and spray are gone. Angler stops at 64° and
Bowrider at 62°, where the cowls come close to the hulls.

The electric pump starts at the speed for the current angle. Its whine rises as the short trim rods fall behind.
Release the switch halfway up and it winds down. At either end it strains briefly. Thrust can push a leg down
without running the pump. The lift still works after the engine has stopped for lack of cooling water.

Each motor has a pump at the ram. At rest the propeller splashes as it enters or leaves the water.
The pump remains audible under way. The tilt splash keeps its full level through 0.5 m/s, then fades to
silence at 2 m/s ahead or astern as flow along the hull builds. These speeds are estimates for the mix.
A crossing under way stays silent when the boat slows.
On **Angler** the three pumps differ slightly in pitch. The middle propeller sits deeper and comes clear last
on level water. The pitch differences and splash timing within a crossing are estimates. A wave washing over
the same blade does not repeat the splash during a continuous stroke. [Sound sources](assets_src/sounds/CREDITS.md#outboard-tilt).

The rules follow the manuals: the trim range and the way back to it above 2000 rpm those of Mariner and Mercury, slow running
beyond it those of Mercury and Suzuki, the alarm and the 20 seconds those of Honda. The angles of the brackets come from Yamaha's
and from the shapes of the two hulls. Estimates are the speeds of the motion, the fifth of the power, the push of the lever that
counts as more than 2000 rpm, the 15 seconds until the alarm and the place of the intakes. An engine that starts by itself in the
water with the key still on is a simplification. The cooling water alarm is visual only.

Check it with `water_tilt`, `water_tilt_shallows`, `water_tilt_bowrider`, `water_tilt_fleet`, `water_tilt_touch` and `outboard_tilt`.
Check throttle response with `water_raised_throttle` and `water_dry_prop`. The sound checks are `outboard_sound`,
`water_tilt_sound` and `water_bowrider_sound`.

### Trim and heel under way

On **Sport Cruiser**, **E / Q**, **RB / LB** or the up and down arrows in **Systems → Trim** move both stern drives out or in together.
The display shows the angle from level with its sign, as
[Volvo Penta's instrument](https://www.manualslib.com/manual/945581/Volvo-Penta-D4.html?page=60) does. The boat starts at 0°
and remembers the angle while moored. The running range is −5° to +6°. The lower stop for this transom and the rate of
4.5° per second are estimates. Beach and trailer positions are outside this model.

Each drive has a [hydraulic pump](assets_src/sounds/CREDITS.md#sport-cruiser-trim-pumps)
inside the transom under the aft deck. They are quiet there. Listen with the diesels off. The pump sounds a little lower
on the way up. Letting go partway gives a short wind-down. At either stop the pump strains briefly.
Both onboard views carry the vibration through the deck. Outside the hull muffles the whine.
Changing camera keeps both pumps in step with the drives. The mounting positions and sound
transmission are estimates. Check both directions with `outboard_sound` and `water_tilt_sound`.

Try **Bowrider**, **Angler** and **Sport Cruiser** on calm water. Hold the throttle steady and trim out.
The propeller shafts direct more force down at the stern and the bow rises. Trim in to bring the bow down.
Each submerged propeller contributes its own thrust. The running hull changes how much water it touches,
how much weight it carries dynamically and how much resistance it meets. At speed, less wetted surface
can save friction while a higher bow costs pressure drag and the shaft gives less forward thrust.

The game estimates the change in running angle from the loaded shafts and the stiffness of the waterplane.
`PlaningTrim.h` uses an approximate pressure shift, wetted area and skin friction, with the lift dependence
on angle taken from Savitsky's flat-bottom relation. These are estimates for play. They do not predict a
measured best angle for a real boat. Check with `planing_trim`, `water_trim` and `water_roof_touch`.

Watch the bow from the side when pressing **W** from rest. On the Sport Cruiser and Bowrider,
thrust below the centre of mass lifts the bow immediately. As speed through the water increases,
trim peaks and then decreases while the hull rides higher. The 40 m yacht stays in displacement.
On these two the game approximates the transition with smooth curves around a beam Froude number of 1.5
([Marín and Benites](https://shipjournal.co/index.php/sst/article/download/70/248?inline=1)).
Using the physics hull widths gives reference speeds of 24 km/h for the Bowrider and 31 km/h
for the Sport Cruiser. The `water_planing` scenario checks the initial response to **W**, running
trim and settling after throttle release in flat water.

Squall 33, Angler, Jet 190 and Spark 90 climb and settle by a [curve for each hull](src/sections/RunningTrim.h) after
Savitsky's method. The deadrise, the centre of gravity and the share of the angle that the game shows are estimates.
From rest at full throttle in calm water the bow goes up to 5.3° on Angler, 5.8° on Jet 190 and 6.3° on Spark 90 and comes
down to 2.8°, 2.6° and 2.2°. `running_trim` checks the angles, the speed and the rise.

At full helm the Sport Cruiser banks into the turn and takes a wider arc at speed.
If a boat overturns, its engine and steering cut out and the hull takes on water.
Press **R** to relaunch in Free cruise. In Strategy the other vessels remain available.
Restart the session to restore the fleet. The [capsize scenario](scenarios/water_capsize.txt)
checks both turns, flooding under held controls and recovery.

All three boats use Quench's `render::BowSpray` in Free cruise and Strategy.
Look along either side of the hull. The breaking crest moves aft as the
bow rises, throws short-lived drops and leaves foam on the water. In a turn
the outside crest gains strength. In Strategy each moving boat retains its
own spray when you select another. Switching off wakes clears the effect.

In Free cruise the boat you drive has a crest fitted to her hull ([`BowFan.h`](src/sections/BowFan.h)). As the bow goes into
a wave, its foot moves forward along the stem and out along the flare, so the water comes off the outside of the hull at the height
where the sea stands. [`bowfan.hlsl`](shaders/bowfan.hlsl) lets it come apart into tongues, clots and drops. A hull in the
air presses no water aside, so no hill of water rises under a boat that leaps off a wave. After a hard blow the crest rests
until the pit in the sea beside her has closed, for about a second.

The breadth of a hull below her waterline, the time that the pit takes to close, how far the shoulders of Gale 38 open and the height
of her crest are estimates. So is how much of the forward keel has to lie in the water before the bow raises a wave.

With Quench's `WakePropellers` API each submerged screw also raises a crest
in the surface wave map. The jets follow thrust and steering as the boat
starts, turns or reverses. On the sport cruiser, look through the water
at the rear rotors. Their streams widen as they rise and throw a few drops
where they break the surface.

### Wind on the boats

At her anchor Squall 33 swings in the wind. It blows her off until the chain comes taut, brings her round, and then she sheers
from side to side, as boats do. In a steady 11 m/s over calm water she comes round in about two minutes and moves through some 70°.
More wind makes her quicker and the swing wider. In a light breeze it takes several minutes, most of them until the chain is taut.

With **Esc → Debug → Current → Boat drift** the wind also carries every boat that has stopped. In **Breeze** (6.5 m/s) she makes some 40 m in
four minutes, in **Fresh wind** (11 m/s) 70 to 90 m, lying roughly across the wind. The switch is off at first, or the boat would leave while
you look around. Strategy and the rescue leave the wind out: the rescue has a drift of its own.

[`HullWind.h`](src/sections/HullWind.h) works out force, turning moment and heel from the areas of each boat above the water, measured on the
models by [`windage.py`](tools/assets/windage.py). The coefficients are Blendermann's for a speed boat, as printed in the
[Marine Systems Simulator](https://github.com/cybergalactic/MSS/blob/master/LIBRARY/environment/blendermann94.m). Simplified are:

- one set of coefficients for all boats, from the Spark 90 to the yacht;
- the top of Jet 190, which counts as set up also when it is furled;
- the drag across of Bowrider, Sport Cruiser and the yacht at rest, and how they let go of their keel below 1.2 m/s. Both are estimates;
- the anchors of all boats but Squall 33. They are not drawn yet, and a boat that you leave hangs on up to 10 m of rode;
- boats at their home berths, in the yard and in the far anchorages, and the Cay 172. They lie still.

A boat that you leave out on the water goes on swinging, on [`AtAnchor.h`](src/sections/AtAnchor.h). The water and the wind on her are those of
the boat that you drive, and Squall 33 keeps her own chain. She stops short of the shallows, a quay, a rock and any other boat, yours included. Where there
is no room for her to come round, or alongside in the yard, she lies still. You find her where the wind has put her.

The wind keeps its direction, only its strength changes in gusts and showers. Check with `hull_wind`, `hull_wind_anchor`,
`hull_wind_left`, `water_wind` and `isles_left_at_anchor`.

### Hard landings

In a storm a fast boat leaves the crest of a wave and comes down on the next. Where the bottom strikes, she throws the
water aside, the more and the higher the harder she falls. It leaves her sides as two wide sheets, turquoise at the foot
where the water is still in one piece, and white above. They tear into strands and heavy drops and fall back, while the
finest of it hangs in the air and goes with the wind. The sea gives way under her, a ring runs out and foam stays where
the water came down. Running in calm water throws none of this. A small hop throws a little.

The bow takes the blow first. Water climbs her flare there, comes over the bow, and the boat runs into it: drops streak past
the windscreen, over the roof of a cabin, or into your face on Spark 90. The blow then runs aft and loses force, and the two
sides never throw the same. In an ordinary breeze a few drops come over now and then. In a gale they come in showers. On
a heavy boat a blow throws tens of litres at a time, which stay together as froth before they part into drops.

Quench's [`HullSlam`](https://github.com/m-brtn/Quench/blob/v0.46.0/docs/water.md#a-blow-on-the-water) finds the blow from the
motion of the hull and the waves: how fast bottom and water met, how much water was pushed aside, where, and on which side.
[`SlamBurst.h`](src/sections/SlamBurst.h) turns that into the burst, and [`slam.hlsl`](shaders/slam.hlsl) draws it as one
volume in which every place belongs to the speed that brought the water there. The water keeps out of the boat and her cabin.
[`BowWater.h`](src/sections/BowWater.h) follows five places on each side of the bow through the waves and sends off the single
drops, and [`bowwater.hlsl`](shaders/bowwater.hlsl) computes the path of each from its number, up to 110,000 in a frame.

These are simplifications and estimates:

- How much faster than the fall the water leaves the hull, its angles, the share that turns white, the drag of the air and
  the life of the dust were chosen beside photographs. The devlog of [29 December](devlog/2026-12-29.md) has the links.
- The burst does not push the boat: her own model of the hull already feels the blow.
- Only the boat you drive throws it, in Free cruise. Boats in Strategy and other boats under way do not.
- Sun, sky, moon and haze light it. The lamps of the boat do not.
- It wets the boat no more than the bow spray does.
- The share of the boat's way that the water over the bow takes along, its angles and the number of drops are estimates too. The
  drops do not wet the glass by themselves: her coat of spray does that, as before.
- A drop shows the picture behind it bent as a ball of water bends it. What lies outside the picture is a plain sky over a plain
  sea. Drops do not show each other. How long the water at the bow stays white, longer in a heavy blow, and its
  light under clouds are estimates.
- The stem, the height of the bow, the glass and the cabin that keep the drops out are measured on the models. Those of the
  yacht are estimates.
- The beams of Squall 33, Angler, Jet 190, Bowrider, Sport Cruiser and the yacht are those of their models. Other hulls
  use their floating box and 10 cm on each side.

In scenarios `set boat_drop 2.6` lifts the boat by so many metres and lets her fall, and `set boat_way 14` puts her under way
at once. `slam_count`, `slam_speed` (m/s), `slam_volume` (m³ a side), `slam_bursts` and `slam_height` (m) read the last blow
and what is in the air. `bow_blows`, `bow_met` (m/s), `bow_litres` and `bow_drops` do so for the water over the bow. [isles_slam](scenarios/isles_slam.txt) runs in calm water, hops and falls.

### Water on the boats

Take any boat out at speed and look along her side when you stop. Spray leaves drops on the paint, the steel and the
glass, darkens teak and canvas, and dries off in some ten minutes. Slow running in a calm hardly wets her, a rough
sea does it within seconds. Rain wets every boat from above, also at her berth, but not under a roof or behind glass.
On the low glass before the open helm of Gale 38 the rain runs as on a windscreen.
What counts is the roof that is over a place at the moment, so a cabin stays dry under way too, from snow as well. The open helm of
Gale 38 gets drops on its pad, wheel and levers, while the same parts in the wheelhouse below stay dry.
A boat that has been under a [passing shower](#passing-showers) takes its water along and dries in the sun beyond it.

One system serves the whole fleet. [`BoatWater.h`](src/sections/BoatWater.h) holds how wet a boat is and tells from
the names of Saltwind's finishes what water does on each: drops on polished ones, flatter drops on vinyl and plastic, a
darker tone on teak and cloth, nothing on dials and in cabins. [`BoatWater.hlsli`](shaders/BoatWater.hlsli) draws it. The drops
sit on the surface itself, in metres and in the frame of the boat. They stay round over an edge, have the same size on every boat
and at every level of detail, and stay in place when she heels. The largest are 9 mm across on a level deck and about 4 mm on
the side of a hull, where heavier ones would run off.

In the sun the waves throw a moving net of light at the side of a boat. [`WaveLight.hlsli`](shaders/WaveLight.hlsli) keeps it there: what
lies inside her gunwale or behind the windows of her house stays without it.

On Squall 33, Angler, Sport Cruiser, Gale 38, Jet 190 and Bowrider water also runs. A sea that comes over the bow goes aft over the tubes, the side decks or the
coamings, the foredeck, the wheelhouse or the console and the roof as one clear sheet, down with its weight and aft with the air. It is thickest at its front, thins and tears into
fingers within a few seconds, sooner on a wall than on a deck. What it has reached stays wet for minutes: darker, with a gloss, and with
thin winding threads running down whatever is steep. The roof dries first. How far up and aft a sea gets depends on the blow. The
wheelhouse of Squall 33 and the saloon of Sport Cruiser stay dry inside, the saloon also with her roof open. On Angler the helm stands in the lee of the console, and only the largest seas reach
her hardtop, 2.6 m up. On Gale 38 it runs over the red sides and the belting, the foredeck, the front of the wheelhouse and the side decks. Her
wheelhouse stays dry inside, and the upper helm stands in the lee of its own coaming.

On Jet 190 and Bowrider it runs over the bow seating and breaks at the windscreen. With the gate closed the cockpit behind the screen
stays in its lee, but for the walkway below the sill of the gate. [Open the gate](#jet-propulsion-and-sailing) and the sea comes through it: down the
walkway, over the seats on both sides of it, and the drops of a blow fly in as well. The further the gate stands open, the higher up it wets them.

These are simplifications and estimates:

- Drops stand, shrink and give way to new ones. They do not merge. The
  [windows of Squall 33, Angler, Sport Cruiser, Gale 38, Jet 190 and Bowrider](#water-on-the-windscreen) are the exception.
- The running sheet is drawn from the time and size of the last two seas, not followed drop by drop. Its speed, its
  thickness and the time it takes to tear are estimates. It does not gather in corners or pour off an edge, and it does not
  stand on the deck of Angler or in the cockpit of an open boat. The width of the lane behind an open gate is an estimate, as is how far
  aft the wheelhouse and the coaming of Gale 38 keep the deck behind them dry. The other boats have no running water yet.
- The angles at which a drop meets gelcoat, the drying time, how far the spray flies and the speeds at which it starts
  are estimates. The devlog of [26 December](devlog/2026-12-26.md#water-on-every-boat) has the sources.
- A drop on glass shows a bright and a dark half in place of a true picture of the view behind it. Drops smaller than a pixel
  turn into a faint haze.
- Ray-traced reflections show the boats dry.
- The rain of a shower covers a boat within half a minute and dries off within some six minutes, on every finish alike. Teak really stays dark for longer.

In scenarios `boat_wet` sets and reads the water of the current boat from 0 to 1, `boat_drops` reads the clock of her drops.
`sea_over 1.6` sends a sea 1.6 mm deep over the foredeck of one of these six boats.

### Water on the windscreen

Squall 33, Angler, Sport Cruiser, Gale 38, Jet 190 and Bowrider share the same
[bow spray](src/sections/GlassSurge.h). A blow sends a broken fan up the windscreen. Gaps between its tongues leave
parts of the view clear. Spray comes around the posts and lands directly on the windward windows. Windows farther
aft get less and get it later. The same blades clear the film and the drops. With the wipers parked the film drains
by itself. The [fleet check](scenarios/water_glass_fleet.txt) repeats one blow on each boat.

Take the wheel of [Squall 33](#squall-33) in rain and press V for the driver's eyes. Rain and spray land on her two front panes
as single drops. Small ones cling. Larger ones run, take in what they meet and draw streams, which run side by side, seldom meet
and break up into beads once they run dry. The boat's own motion pulls at them.
Slow ahead the water runs down. At some 25 to 30 knots through the air the larger drops turn and climb. Faster still the air parts
on the middle of the front and drives them up and out to the sides with short tails, while the finest stay where they are.
The film comes down in folds and leaves a few drops behind. Its slope bends the view.

Her six side windows carry the same water. No wiper serves them, so a sea leaves them by itself. For some seconds after it, and
as long as it rains, the roof sheds more over their upper edge, in portions that run down in streams. Under way the air pushes them aft.

Angler has the same water on four panes of her console: the one before the driver with a wiper, the vent above the rail and one to
each side. Her hardtop stands out over all of them. At rest it keeps steep rain off the glass. The faster she goes, the higher up
the rain comes in beneath it. The narrow curved corners between the panes keep the standing drops of the shared system.

Sport Cruiser has one curved windscreen, 2.9 m wide, and long side windows. Her water runs along the curve: each half of the glass is
followed on a chart bent with it, so a stream keeps its width and its way down from the middle to the corner. Two pantograph
wipers stand mirrored at the outer posts and meet by the middle line. Each blade is a metre long and has three jointed lengths
that follow the curve. A narrow strip in the middle and the upper corners stay unwiped, as on a real one. **O** or D-pad up sets
their pace. In Free cruise, tap **Systems → Wipers** to cycle through the same settings.

Gale 38 carries water on twelve panes, including three windows across the wheelhouse, each with a wiper, four to a side and the low glass before the
open helm above. The front windows lean forward under a brow. At rest rain passes them, from some ten knots on it comes in, and the air
drives the water down and out to the corners. The wipers are pantographs on the sill, one to a window. They park to starboard and
move together. The two outer windows are narrower and take a smaller sweep. The windows aft, the doors and the hatch keep the
standing drops of the shared system. Spray that clears the wheelhouse reaches the flybridge later and mostly as drops.

Jet 190 and Bowrider have no wipers. Their screens carry the water on three panes: the gate, and to each
side of it a wing that bends round the corner, from the walkway to the side of the cockpit. Rain, spray and seas leave them by themselves. The
front of a wing meets the rain, its flank lies along the wind, gets less and sheds it aft. The water on the gate goes with the pane as it swings and
turns with the weight on the way, until it runs down the face that lies on the port wing. The folding top of Jet 190 keeps the rain off
the glass at rest, but for the edge of each flank. Under way the rain comes in beneath its front.

The Cay 172 has no wipers, as the real one. Her windscreen, the two windows to a side, the rear screen and the lights in the roof carry
the water on [eight panes](src/sections/CayGlass.h). On the water it runs down, and the wing keeps the rain off the doors. As the engine runs up and she gathers
speed, the streams break up and the drops run up the glass and out to the sides, with long tracks behind them. The faster she flies the more the wind spreads
them over the glass into a film that hardly bends the view, and the fewer are left. They still stand as she lifts off, from some 100 knots on only faint traces
remain. On the side windows they run aft. Rain falls out of the base of the clouds: above it only their mist settles on the glass, and over the clouds
nothing does. Most of the water is off within ten seconds, some drops stay for a minute or more and dry in the end. Her paint, floats and struts wear the drops of
[the shared system](#water-on-the-boats), her cabin stays dry.

The wipers sweep the water up, carry it along and leave it at the end of the stroke. There it runs down as a rivulet along each
side of the wiped field. Off the lower edge it runs in streams. A sea goes the same way: the blade takes it off the glass and the
strip behind it is clear. While the sea still pours over the glass, the strip closes again within a second.
Only the wet parts of the blade leave a faint track. A blade sweeping dry glass leaves none.

[`WetPane.h`](src/sections/WetPane.h) follows the water in metres of the pane and knows neither the renderer nor the boat. Every
cubic millimetre that lands is on the glass, has run off or has dried. [`ScreenWipers.h`](src/sections/ScreenWipers.h) has the motion
of the arms and blades, [`BoatGlass.h`](src/sections/BoatGlass.h) the panes of each boat, [`WetGlass.h`](src/sections/WetGlass.h) and [`wetglass.hlsl`](shaders/wetglass.hlsl) draw the water over the
finished picture. It is followed up to 26 m from the camera.

[One sound source](src/sections/WiperSound.h) follows the middle of the moving blades on each boat. From either view behind
the windscreen you hear the inside recording. On the flybridge of Gale 38 and outside the boat you hear the outside one.
Quench sets the volume and pan from the distance and direction to the glass. The motor starts as the blades leave park
and stops when they get back, including in interval mode. A change of view keeps the blades and the sound in step.

The rubber sounds dry, softer or wet according to how much water it picks up. Before the first sweep the game estimates
that load from the water on the panes the blades serve. With water simulation off it uses local rainfall instead.

These are simplifications and estimates:

- The way the air spreads over the front follows the flow before a flat plate. Its strength, and how much sooner a drop lets go in
  fast air, are estimates.
- The angles at which water meets marine glass, its speed on it, the share of the wind that reaches a drop, how long the glass
  stays wet, and the size and speed of the swellings in a rivulet are estimates.
- A blade carries at most 40 mm³ of a sea to each of its 48 parts and throws the rest off the glass at once, an estimate.
  The track reaches full strength at 1.1 mm³ per part, the estimated volume of a drop formed from fine beads.
- How slowly the strip behind a blade closes under a pouring sea is an estimate. The water that would close it at once leaves the glass.
- How much spray a blow sends onto the glass is an estimate from the water over the bow. The roof visor of Squall 33 shelters nothing yet.
- The interval rests for four seconds, an estimate. Dealers list the two speeds for a comparable motor.
- Under the hardtop of Angler the upper limit of the rain follows its fall and the edge of the roof. That gusts blur it by 10 cm
  each way is an estimate. The spray of a blow gets everywhere, and the hardtop sheds nothing onto her glass.
- Of a sea over the bow 15% gets to the glass on the flybridge of Gale 38, 4 m up. Where the air parts below it is an estimate too, as
  is the place on her front windows.
- A place under a roof that has just closed, such as the top of Jet 190, loses its rain at once instead of drying.
- A typical side window gets 65% of the wind along the hull and half the fine spray. How much the roof sheds,
  for how long and where it comes over the edge are estimates.
- On Sport Cruiser the forward side panes get 65% of the wind along the hull and the aft pair 50%. The intercepted share of
  bow spray, the spread, delay and speed of each burst, and what the roof sheds are estimates. The free-flight trial holds
  the boat's attitude and the local wind fixed for the duration of a burst.
- On Sport Cruiser the pull of the water and the air are followed in 14 steps along the curve and fitted to it, within 1.5 m/s² of the exact
  value. The lengths of her wiper arms, the sprung hinge that lets them follow the glass and the path of the blades are estimates
  from photographs and the limits of the maker's range.
- On Jet 190 and Bowrider the rain that lands on either face of a pane runs on its outer one. The share of the wind and the spray that the flank gets
  is an estimate. What the gate sheds onto the wing below it is left out.
- The glass of the roof hatch of Squall 33 and of the sliding roof of Sport Cruiser has the sheet of [the shared system](#water-on-the-boats), which does not bend the view. The glass of the
  other boats keeps its standing drops.
- On the Cay 172 the speed of the slipstream comes from the momentum of the propeller's disc. The share of the air that reaches the glass, the length
  of the tracks, the wind at which a stream breaks up, how far the speed spreads the drops and takes them off (`CayGlass::thins`), the mist that settles in a cloud and how long the last drops stay are estimates.
- On a pane that is out of sight the time runs at a quarter, unless a sea is arriving or stands on it. The amount and the mixture of the drops stay
  the same, so nothing shows when the view turns there.
- The audible range of the wipers is an estimate. Volume falls from 65 cm to silence at 7 m. The wettest blade sets
  the mix for the whole drive. The full wet sound at half a millilitre and the two-second decay across turns are estimates.

In scenarios `wipers` sets the pace from 0 to 3, `glass_wet` puts so many mm of water on the glass at once and `wiper_placed` holds
the blades at a share of their way. `wipers`, `wiper_way`, `glass_drops` and `glass_water` (mm) can be read.
`glass_bare` is 1 when the glass is ready and all panes are free of visible water and wiper tracks.
[`water_wiper_sound`](scenarios/water_wiper_sound.txt) checks dry strokes, playback, the listening position and the wet mix on the boats.
[`wiper_sound`](tests/WiperSoundTests.cpp) listens for the turns in the mix at 24, 60 and 120 frames per second.
[`isles_cay_rain`](scenarios/isles_cay_rain.txt) takes the Cay 172 from her mooring through the rain and the clouds into the sun.

<a id="sport-cruiser-spray-trials"></a>

#### Windscreen spray trials

The [two blows in Great Bay](scenarios/isles_glass_surge.txt) check the default fan on Sport Cruiser. To repeat the run with a different
pattern, [film the approach](tools/film_glass.py) with the release build. Choose `0`, `A`, `B`, `C` or `D` and
`ahead`, `port` or `starboard` for a nine-second take. Each take gets its own directory in `build/`. The 1080p60
movies need FFmpeg with libx264. Use `--stills` to skip the movie and keep ten PNGs. Both modes also save the speed, bow
impacts and film coverage at 20 Hz in `coverage.csv`. Add `--lagoon` for the [home lagoon approach](scenarios/water_glass_lagoon.txt)
at 289° with the helm displays on. The first frame of the reference recording falls about 1.6 seconds into
that take. Choose `ride` for a continuous 24 seconds in the lagoon. The driver looks at the pilot boat to
starboard, looks to port, switches on the wipers and turns to port. The `glass_surge` switch is for scripts only.
For another boat, choose `--boat squall`, `angler`, `pilot` (Gale 38), `jet` or `bowrider`.
Each takes the same course. The time of each impact depends on the hull. The continuous ride uses Sport Cruiser.
Choose `storm` to [cross Great Bay in a thunderstorm on Squall 33](scenarios/isles_glass_storm.txt).
Use `--boat` to repeat the crossing on another boat.
The driver looks to starboard, then ahead. The wipers run at both speeds where fitted. The sea supplies the blows.
`--light` records 768 × 432 at 60 fps with one worker and one encoder thread. It asks SDL to pace the game at
16 frames per second of wall time while keeping all 120 simulation steps per second of the take.

```sh
python3 tools/film_glass.py B ahead
python3 tools/film_glass.py B ahead --lagoon
python3 tools/film_glass.py B ride
python3 tools/film_glass.py D starboard --stills
python3 tools/film_glass.py B ahead --boat squall --light
python3 tools/film_glass.py B storm --light
```

| `set glass_surge` | Spray on all six windscreens |
| --- | --- |
| `0` | Original sheet across each pane |
| `1` | A · Fine spray with short tracks |
| `2` | B · Broken fan rising from the sill |
| `3` | C · A heavier wash from one bow |
| `4` | D · Packets in free flight that must hit the glass in its current pose |

`glass_cover` measures the fraction of the glass before the active helm under more than 0.08 mm of moving film.
`glass_sides` measures the same fraction over the side windows together. The [beam wind check](scenarios/water_glass_crosswind.txt)
uses `glass_port` and `glass_starboard` for each side. On Jet 190 and Bowrider the front and side readings split at the bend
in the wing, and `glass_gate` follows the centre pane through its swing. These readings exclude separate beads
and the damp track of a wiper. The water is clear, so a covered patch can still show the view behind it.

### Jet propulsion and sailing

Choose a craft from [Fleet](#harbour-fleet) to start in the bay. For an open-water
start, launch Free cruise with `--jet`, `--sloop`, `--tiki`, `--spark` or `--thunder`.
These five craft are exclusive to Free cruise.

| Input | Jet 190 and Spark 90 | Sloop 22 and Tiki 26 |
| --- | --- | --- |
| I | Start or stop the engine | Start or stop the auxiliary |
| W / S | Power / reverse bucket | Auxiliary forward / reverse |
| A / D | Steer the jet | Steer the rudder and auxiliary |
| G | | Lower or raise both sails |
| Q / E | | Trim in or ease the automatic sheet limit |

On Jet 190, start the engine in neutral, orbit beneath the swim platform and press **W**. The impeller
spins up and the stream follows the steering nozzle. Hold **S** to lower
the gate and split the flow into two streams. The stream depends on the water
picked up by the intake and the height of the outlet relative to each wave.
Clear of the water it falls as a rope that breaks into strands and drops.
At full speed in a swell the intake can lift out for a moment and cut the jet.

At low speed the boats turn on circles of a few lengths. With the throttle released the
pump of Jet 190 idles, so **A** and **D** still steer while the boat has way on, but not at rest. The
outboards of Angler steer up to 26 degrees below about 4 knots, 21 at 12 knots and 19 at full
speed. Out of gear they steer as long as the boat has way. On Spark 90 and Thunder give a little power to
turn. Any slow boat yaws more in waves than at speed.
Check it with `ctest --preset release -R water_slow_turn --output-on-failure`.

Angler lies over into a turn and stays there until the wheel comes back: about 15 degrees with the wheel
hard over at full speed, 7 with a third of it, 3 at 10 knots. Check it with
`ctest --preset release -R water_heel --output-on-failure`.

Bowrider leans by the same rule: about 18 degrees as a hard turn begins at full speed, 8 once it has slowed her down, 5 with a third
of the wheel. Check it with `ctest --preset release -R water_heel_bowrider --output-on-failure`.

**G** opens the centre pane of her windscreen and clears the way to the bow, from the chase view or at the wheel. On a touch
screen use **Systems → Windscreen gate**. Two latches turn a quarter, the pane swings forward over the port side, lands on two rubber buffers and
snaps into its catch. It takes four seconds each way, and another press turns it round. She keeps it as you left it when you take
another boat. The owner's manuals of such boats ask for a [secured windscreen under way](https://www.manualslib.com/manual/3903274/Yamaha-Ar190.html?page=68).
The game leaves that to you and shows an amber warning above the instruments. The times and the last angle of 179 degrees are estimates.
The latches click softly at their stops. The pane swings silently and lands on the buffers when opening or against
the gasket when closing. If you reverse the motion, the other recording takes over where the pane is.
Check it with `water_gate`, `water_gate_touch`, `water_gate_fleet`,
`water_gate_sound` and `screen_gate`.

The red coiled lanyard of her stop switch hangs from its clip under the throttle and moves with the deck: aft when she
gathers way, aside in a turn, up and down over a chop, and it comes to rest at the berth. `src/sections/Lanyard.h` swings it.
Its lengths are those of a [Mercury lanyard](https://vxb.com/products/replace-mercury-marine-kill-switch-lanyard-with-a). The
weights, the spring, the friction and the air behind the windscreen are estimates. The
[manual](https://www.manualslib.com/manual/1099342/Mercury-150.html?page=18) wants its hook on the driver while the engine
runs. Nobody sits at the helm in the game, so it always hangs free. That is a simplification, and it does not stop the engine.
Check it with `lanyard` and `water_lanyard`.

Her lamps follow the rules of the road. Under way the side lamps burn with the white light on its staff, each side lamp in its own
sector. At her berth only the white light and the lamps under water do. The docking lights burn under way at every speed, the lamps under
water too. Check them with `ctest --preset release -R water_lamps_bowrider --output-on-failure`.

Going astern on Jet 190 and Thunder the stern follows the wheel, as in a car: their reverse buckets
turn with the nozzles. On Spark 90 the bow follows the bars instead, as on a Sea-Doo.
The flat transom holds the planing boats back: at full reverse Jet 190 and Spark make 4 to 5 knots,
Thunder 7 and Angler 10. The propellers of Angler, Gale 38 and the two sailing boats push astern
with about two thirds of their thrust ahead. Check it with
`ctest --preset release -R water_astern --output-on-failure`.

For scripted captures, `set helm_hud 0` hides the instrument overlay and
touch controls while keeping helm input, camera tracking and hull motion.
Use `set helm_hud 1` to restore them. The pause menu stays available.
In Strategy the switch applies to manual flight and driving. It leaves the strategy map alone.
See [Free cruise HUD](#free-cruise-hud) for the display checks.
The two `strategy_flight_hud` checks follow an
active mission into the cockpit and back. They include a touch near the
stick, a change of craft, both zoom keys and the map. Projected rescue
labels avoid the visible controls and point back at their contacts.

The rig starts up with automatic trim. You can sail with the auxiliary off.
For motor sailing, press **I** in neutral and hold **W**. Press **G** or tap **Systems → Sails**
to lower the sails and use the auxiliary alone. On a phone, use the arrows above the wheel to
trim in or ease out. **Sheet** shows the main angle and permitted maximum in degrees,
or **Down** with the sails lowered. **Astern** follows actual motion through the water.
**F3** adds auxiliary power demand and any hidden helm and heel readings.
Strong heel turns the angle amber in Full and Compact and shows a warning in Minimal.
Try a turn across the wind. Watch the main and jib flatten and fill on the
new tack. Heading into the wind takes the drive out of the sails and lets
their free edges flutter.

Mistral carries a Rivaro 8 XL to port of its rudder. Moana carries a Rivaro 6 XL
between the hulls. Both motors stay lowered. Orbit below the surface to see
Mistral's four blades or Moana's three blades spin as the rudders turn.

On Mistral, look either side of the cabin entrance at the helm. The compass
card turns under the fixed orange index. The other dial shows where the
apparent wind comes from relative to the bow, with its speed in knots.
Red is port and green is starboard. With the sails down in calm water, a
run under power moves the needle to the bow. At less than half a knot
the needle holds the last direction.

The helm's second number is the current mainsheet stop. **Q** and **E**
move both stops through the same fraction of each sail's travel. At full
ease the main and jib reach 56° and 63° on Mistral, 32° and 55° on Moana.
These are clearances for the modelled rigs. The cloth bends away from the
shrouds as it fills. Use **V** and look up to see the light through the seams.

With a jet, steering authority depends on flow. Jet 190 loses some speed
climbing a wave and dampens pitching while the hull is in contact with water.
As the boat planes, the outside chine takes more of the load. The hull
banks into a turn and changes sides as the yaw rate reverses.
On **Jet 190**, press **V** or tap **Quick actions → Change camera** to sit at the wheel. The camera follows
hull roll, shifts with acceleration at the seat and looks into the turn.
The left needle reads speed in knots and the middle one shows pump speed
as a percentage of maximum. The fuel reading is fixed. Press **V** again
for the wide view, where the lever moves with the throttle. **C** returns
directly to chase view. Look aft to see how the tower feet sit on the
gunwales. The pinned arch stays locked in the running position.

**G** unfolds the top of the Jet 190, from the chase view or at the wheel. On a touch screen use **Systems → Bimini top**.
Furled, it is a roll on the main bow under the arch. The front bow swings forward on its clamps and draws the canvas off
the roll, the middle bow slides along it in two jaws, then the main bow leans aft on two telescopic props until the
canvas is taut. All of it takes about seven seconds. Press again to send it back, also on its way. It stays as it is
under way, and other boats left at anchor keep theirs. Each way has its own recording, cut to the motion. A change of
mind fades into the other one where the top is. The canvas is navy acrylic, with its panels, hems and stitching in one
sheet of maps. Check it with `water_bimini`, `water_bimini_touch`, `water_bimini_fleet` and `bimini_top`.

**H**, gamepad **RB** or **Systems → Windscreen gate** opens the centre pane of her windscreen.
It is the [Bowrider's gate](#jet-propulsion-and-sailing) on her own posts: the same latches, four seconds and sound. The
pane passes 32 cm under the top wherever that is on its way, so both can move at once. Yamaha's
[AR190](https://www.manualslib.com/manual/3903274/Yamaha-Ar190.html?page=68), her prototype, holds the open pane with a strap to
the port deck. Ours has the Bowrider's rubber buffers and catch instead. Check it with `water_jet_gate`,
`water_jet_gate_touch`, `water_jet_gate_sound` and `water_gate_fleet`.

Spark has a smaller jet, a moving handlebar and a separate reverse bucket.
Power builds progressively off the line. Hold **W** and full **A** or **D**
to carve a tight circle. The rider leans in and the hull sheds speed through
the turn. Straighten the bars to accelerate again.
The rider is included in the loaded mass without a
character mesh. Both jet pumps keep spinning forward in reverse.
The lamps of all boats follow the rules of the road (`src/sections/BoatLamps.h`). The lenses of the models glow and
the light stands in them. Under way the side lamps burn, each in its own sector, at a berth only the white ones do.
The docking lights burn under way at every speed, the lamps under water and in the cabin at a berth as well. A real crew puts
the docking lights out for a passage, because they outshine the side lamps. Under sail Mistral shows her masthead lamp
aft only and Moana a sternlight. Under power Mistral's shows all round and Moana's ahead. Spark has no lamps.
From afar a lens is smaller than a pixel. A soft glare over it (`src/sections/LampGlares.h`) stands for it from 20 to 60 m on,
within the lamp's sector. Its size and brightness are estimates. Thunder and the yacht do not have it.

The motor yacht shows a masthead light and a sternlight under way and the all-round light on its mast at anchor.

Simplified: Thunder has no masthead light in its model. Moana's masthead lamp also serves as the anchor light. Check the lamps with
`ctest --preset release -R 'boat_lamps|water_lamps' --output-on-failure`.

On **Spark 90** (Skipper), press **V** or tap **Quick actions → Change camera** once for the rider's view over
the bars, twice for the overview and again to return to chase view.
**W** pulls the short right throttle trigger. **S** pulls the longer left
brake and reverse lever. Watch the deck-mounted LCD as you release the throttle.
It shows speed in km/h, an RPM bar and the drive setting (**F**, **N** or **R**).
The display can read **N** while you are still coasting.

On **Tiki 26** (Moana), a transverse link connects the two tillers and
follows their pins through a turn.

The game uses the Saltwind packs in [vessels](assets_src/vessels/CREDITS.md).
Refresh them with `python3 tools/assets/import_vessels.py`. Each member keeps
the catalog origin across all four authored levels. LOD switches at 24, 65 and
155 m with a 12% return margin. Check all four with `water_craft`.
The game feeds controls, wind and hull motion to Quench's
[BoatDynamics](https://github.com/m-brtn/Quench/blob/5851c3a3f870d012b03713c9081805d1a908a444/docs/water.md#boat-dynamics)
and applies the resulting forces and moments to the active body.

### Drive the Fastback GT

Select **Fastback GT** after **Cay 172** or launch `./build/release/cruiser --fastback`.

| Control | Action |
| --- | --- |
| W / Up | Accelerate forward, or brake while reversing |
| S / Down | Brake, then hold to back up |
| A / D or Left / Right | Steer |
| Space | Lock the rear wheels with the handbrake |
| V / C | Toggle hood view / return to chase view |
| R / F | Reset at the quay / return to Day |

The two white lamps follow reverse gear. The six red blades and the centre
strip brighten when braking. The Full display shows km/h, gear and RPM.
**F3** adds steering and slip. On a phone, steer with the left arrows and use
the right arrows as pedals. Press both pedals for the handbrake.

The chassis uses Jolt suspension and steering, rear drive with a limited-slip
differential and a six-speed automatic. Street collisions use raised sidewalk
tops and selected visible wall and post triangles. Foliage and small decorative
props are passable. The ground is a simplified town and avenue roadbed.

See [vehicle assets](assets_src/vehicles/CREDITS.md) for the Blender source.
Run `ctest --preset release -R 'fastback_physics|water_fastback' --output-on-failure`
to check steering, load transfer, braking, real street travel and route changes.

### Boat horns

In Free cruise, hold **J**, D-pad down or **Systems → Horn** for as long as you want the
blast to last. A tap gives a short blast. The switch works with the engines off on all ten
boats equipped with a horn. Spark 90 has none. Pausing or changing craft stops the sound.

The [horns](src/sections/MarineHorn.h) use Saltwind's [live generator](assets_src/sounds/CREDITS.md#marine-horns) and
[ten profiles](src/sections/saltwind/horns/Fleet.h) unchanged. Try Sport Cruiser's pair
of electric trumpets, the compressor on Squall 33 and the gas horn on a sailboat.
Each press works the same horn, even if the previous blast is still dying away.

The blast starts at the trumpet and [reaches you by every way there is](src/sections/HornField.h):
straight through the air, off the moving water, off the deck and sides of your boat, off the ships at
anchor and the yard's sheds, and back from the shores in view. Try it at the home berth in Great Bay,
beside the anchored ferry and out at sea, where nothing answers. The horn is brighter from ahead than from
behind, and its pitch shifts as you move towards it or away. In a closed cabin it is quieter and muffled.

The trumpets of Sport Cruiser, Gale 38, Angler and Squall 33 are placed from their models. The other
six models show no horn yet, so their positions are estimates. So are the range, the share of sound that rock,
trees and grass return, and the loudness. An echo is louder beside the blast than in nature. At its
true level it would be lost under the water.
The `marine_horn` and [`water_horn`](scenarios/water_horn.txt) checks cover the profiles, the echoes and playback.

### Listen to the fleet

In [the browser demo](https://m-brtn.github.io/Quench/?--helm), release **W** at
speed to hear the propellers slow while water still rushes past the hull.
Press **P** to pause.
The [Quench audio demo](https://m-brtn.github.io/Quench/) has separate throttle and speed
controls under **Audio → Listen**. For the Cay 172 on the water and in flight, run Cruiser: Saltbay.

Cruiser: Saltbay uses [Saltwind engine sounds](assets_src/sounds/CREDITS.md) for the outboards,
waterjets, Sport Cruiser, Gale 38 and Cay 172. Quench's `EngineSynth` still powers the yacht,
Thunder and the sailing auxiliaries. [HullWaterSound](src/sections/HullWaterSound.h) handles water against the hull or floats.
Build the game and start the fleet on a 16 km map with

```sh
cmake -S . -B build/release -DCMAKE_BUILD_TYPE=Release -DFETCHCONTENT_SOURCE_DIR_QUENCH=
cmake --build build/release --target cruiser
./build/release/cruiser --strategy-km 16
```

In Strategy, sound follows each vehicle and the listener follows the camera. In Free cruise use
`--helm`, `--bowrider`, `--yacht`, `--pilot` or `--cay172`. Bowrider uses a single
four-cylinder outboard (760–5500 rpm) with a three-bladed propeller.
The Sport Cruiser profile assumes twin six-cylinder diesels (650–3500 rpm). Crank speed
depends on throttle and speed through water. At 19 knots under power it targets about
2580 rpm. The curve approximates the [Bavaria R40 Fly sea trial](https://boattest.com/boats/bavaria/r40-fly-2017).
The audio follows the three- and four-bladed counter-rotating propellers on each drive
and the vibration they transmit to the deck. The yacht has slower twelve-cylinder engines (620–1950 rpm)
and five-bladed screws. Audio settings leave propulsion and vessel physics unchanged.

On Jet 190 and Spark 90 the crank drives the waterjet impeller directly, even at idle.
Sport Cruiser has a separate spatial sound source for each diesel. Both onboard views use
the **Helm** mix and the chase camera uses **Outside**. The pump and propeller sounds
fade as their intakes or hubs leave the water. Engine positions and smoothing times between
game updates are estimates. The [Saltwind importer](tools/assets/import_inboard_sound.py)
supplies the recordings and running sounds for these boats, Gale 38 and Cay 172.

Gale 38 uses [D8 Take 03 on the flybridge and Take 01 in the wheelhouse and outside](assets_src/sounds/CREDITS.md#gale-38-and-cay-172)
for both 760–2200 rpm inline sixes. Both takes follow the same playback position on each engine.
Each four-bladed screw stops in neutral and its sound follows its own shaft
and immersion. The estimated gear ratio puts each shaft at 1443 rpm at rated power. Listen
to **Wheelhouse** from either view inside, **Flybridge** at the upper helm and **Outside** in chase.
The [cold start](scenarios/water_pilot_sound.txt) and [speed trial](scenarios/water_pilot_diesel.txt)
keep the same two emitters across all five views.

For the yacht, `EngineSynth` estimates slip by comparing water speed along each shaft with
the theoretical advance at an assumed pitch of 2.85 m per turn. None of these settings changes thrust.

To record all four profiles, run from the project root

```sh
for model in sport bowrider yacht cay172; do
    ./build/release/cruiser --frame-size 480x270 --offscreen --no-settings \
        --script "$PWD/scenarios/${model}_sound.txt" --user-dir "$PWD/build/checks/${model}_sound" \
        --audio-capture "$PWD/build/${model}.wav"
done
```

#### Listen to the water

Each bow shoulder or float has a separate spatial source. With the key off in flat water,
listen for small, irregular taps on the sides. In chop, a fresh crest makes a short slap as
the water rises. The lap fades between 0.55 and 3 m/s through the water (about 1–5.8 knots),
even in reverse or a sideways slide. The boat's running spray comes in over the same range.
At speed the continuous rush and spray follow immersion.
The outboard tilt mechanism has its own sounds.

When switching boats through Fleet, listen through the camera's arrival. The new hull settles
onto the water even in a dead calm. In Free cruise the sound follows this movement quietly
for about 1.25 seconds, then blends in the local waves over the next 1.25 seconds. These are
mix estimates. Getting under way can end the wait early. A hard landing still sounds immediately.

Listen for shorter knocks on small waves while the bottom stays in the water. As the wave
climbs the side, the hull answers with a damped thump. On flat water acceleration alone
produces none. A landing takes precedence if it starts in the first 32 ms of a knock.

A hard entry sets the hull ringing as a sheet of water breaks away. The droplets scatter and
fall back in stages. [SlamFlight](src/sections/SlamFlight.h) gives the spray and its sound
the same flight times. On Cay 172, forward speed drives the rush. The descent of each float
or wingtip at first contact determines the impact. After lift-off only the last spray dies away.

The [32 Saltwind clips](assets_src/sounds/CREDITS.md#hull-and-float-water) include alternate
takes for successive hits. Squall 33, Bowrider and Angler use the standard response. The yacht,
Sport Cruiser, Gale 38 and Thunder have a deeper, heavier response. Jet 190, Sloop and Tiki have
a lighter one. Spark 90 has a short hollow resonance. Cay 172 uses a separate float sound.

Use **V** to compare the sound outside and aboard. In a closed boat cabin a blow comes through
the structure 5 to 7 dB louder than the same blow outside, so that it stands out from the engines.
The water it throws drums on the roof and the glass without its hiss, and small waves slap the
panels. The hardest landings are held back softly. All of this follows the opening. The quiet taps
and Cay's float sound keep their levels. The closed wheelhouse of Squall 33 takes 3 dB off her outboards.
On Squall 33 and Sport Cruiser, opening the hatch or sliding roof lets more of
the spray through. The two wheelhouse views on Gale 38 are enclosed. Both views on the flybridge stay outdoors. The speed limits for
lapping, the hull responses and the amount of shelter are listening estimates.

Run `ctest --preset release -R '^(wave_contact|hull_water_sound|water_wave_sound|water_running_sound)$'` after
building the tests. Record [Squall on the plane](scenarios/water_running_sound.txt) to hear
the knocks die away as the sea flattens. For two hard entries, use the command above with `--isles`
and [isles_slam.txt](scenarios/isles_slam.txt). For a quiet drop with the engines off,
use [water_wave_sound.txt](scenarios/water_wave_sound.txt) without `--isles`.

#### Listen to Bowrider

Choose Bowrider in **Select Boat**, or run `./build/release/cruiser --isles --bowrider`
to test her directly in the great bay. Press **V** once to sit at the wheel.
In neutral, press **I** to hear the starter and idle.
Hold **W** to accelerate and release it
to hear the propeller slow. At idle, **E** raises the motor and **Q** lowers it.
Listen for the exhaust as the hub crosses the surface.

The [200 hp inline four](assets_src/sounds/CREDITS.md#bowrider-200-hp-inline-four)
uses one positional source in Free cruise and Strategy. The starter, idle and shutdown
play at their recorded speed. Once the engine catches, the same crank that drives the
tachometer sets the firing rate. Load brings out the intake under the cowl. The
three-bladed propeller follows shaft speed and immersion. The motor mounts and the
propeller excite four fixed hull resonances. Their frequencies, gains and the short
response times between game updates are listening estimates.

The [helm run](scenarios/bowrider_helm.txt) records the whole mix in calm water.
The estimated full-throttle curve rises from 2850 rpm at rest
to 5500 rpm at 9.275 m/s, the speed measured after 14 seconds in `water_planing`.
This puts the engine in the middle of the [F200 operating range](https://www.pieces-yamaha.ca/thumbs/y/pdf/p6da2819971e.pdf#page=15).
The needle and sound follow the same crank. Load and waves can change the reading.

```sh
./build/release/cruiser --frame-size 480x270 --offscreen --no-settings \
    --script "$PWD/scenarios/bowrider_helm.txt" --user-dir "$PWD/build/checks/bowrider_helm" \
    --audio-capture "$PWD/build/bowrider_helm.wav"
```

#### Time between engine starts

The first starter turns immediately on a successful start. Set `engineStartIntervalMs`
per boat in [boats.json](assets/boats.json). One whole number in the array sets a fixed
gap. Two numbers give inclusive limits for a uniform draw in milliseconds. Each next
starter follows the preceding one by a fresh draw. On Angler, gaps of 1230 and
1370 ms start the motors at 0, 1230 and 2600 ms. Key-off cancels pending starts.

| Boat | Setting in ms |
| --- | --- |
| Gale 38 | `[700, 1200]` |
| Squall 33 | `[1000, 1300]` |
| Angler | `[1200, 1400]` |
| Sport Cruiser | `[40]` |
| Motor yacht | `[1000, 1300]` |

These are listening choices that simulate pressing individual buttons. The motor yacht
interval is an estimate. Her two shafts share one thrust calculation, so the game
uses half thrust while only the first motor runs. The simulation responds on the next
physics tick. Sport Cruiser's paired recording uses the exact interval at 48 kHz.
Scripted runs use a repeatable random sequence. Changing cameras keeps the same starts.

#### Listen to Angler and Squall 33

Use `--isles --angler` or `--isles --squall` for direct tests in the great bay.
**I** operates the whole bank. Angler carries three 115 hp inline fours and Squall 33
two 400 hp V8s. Each engine has a moving sound source, its own crank and propeller,
and separate wet and exposed exhaust loops. The idle loop phases are estimates. Squall's instruments idle at 650 rpm. Her approved 700 rpm
idle plays at its original speed. Under power the crank sets the firing frequency.

The [bank run](scenarios/water_bank_sound.txt) captures both boats at the helm,
then switches to Gale 38 during shutdown. The [raised throttle run](scenarios/water_raised_throttle.txt)
checks each drive when only Angler's deeper centre propeller touches the water.

### Fly the Cay 172

Choose **Cay 172** from [Fleet](#harbour-fleet) to board in the bay. For the
flight preset, select **Cay 172** after **Yacht** or run `./build/release/cruiser --cay172`.
In Free cruise and standalone flight the parked plane starts with the engine off.
Press **I** or the **left stick** to start or stop it on the water or in flight.
On a phone use **Systems → Engine** in Free cruise or the ignition button in Fly.
Strategy's automatic pilot and missions that begin airborne
start with the engine running.

One game control combines mixture, ignition and starter. From rest, the engine fires after
1.50 s, in time with the Saltwind starter sound, and settles to 740 rpm at idle. Switching off
cuts thrust. In flight the airflow can keep the propeller turning. The game estimates this
windmilling speed from airspeed. Restarting while it windmills skips the starter.

In [Take 01](assets_src/sounds/CREDITS.md#gale-38-and-cay-172) the throttle sets the load on
the engine sound. The opposed four
drives the fixed-pitch, two-blade propeller directly, so both sounds follow the same rpm.
At 2650 rpm the firing pulses and blade passages both reach 88.3 Hz. **Cockpit** brings out
vibration through the airframe, panel and glazing. **Outside** gives more weight to the exhaust
and blades. Each float has its own water sound that fades on takeoff and returns on touchdown.

For an audio comparison, record `scenarios/cay172_cabin.txt` with the capture
options above. It starts in the cockpit, switches outside at full power, then
reduces power and returns inside. The mix follows the camera. Press **V** for
the cockpit and **C** for chase view to compare them at the same power setting.

With the engine running, hold **W** to reach full power. Release **W** or **S** to keep
the current throttle setting.
The floatplane starts with 10 degrees of flap. Let the floats get on the step,
then ease the nose up or let the wing lift the aircraft clear at full power.
Gain height before retracting the flaps with **Z**. Watch the climb rate as
the wing unloads. Use **S** to reduce power for a water landing.

In the cockpit every instrument works. The scales follow the
[172N handbook](https://ascensionflighttraining.com/wp-content/uploads/2025/09/Cessna-172N-1977-POH-1.pdf#page=112).
Both wheels turn with the ailerons and slide through their bearings as the
elevator moves. The pedals follow the rudder, the lever between the seats
raises the water rudders. Key, mixture, throttle and flap switch move with
their controls. Afloat with the engine off the radios go dark and the gyros lean over.
They stand up a few seconds after the start.

The flight model has no fuel, oil or electrical system. Fuel, oil, suction,
ammeter and carburettor pointers show estimates within the green arcs.
The delay of the pointers and the run-up of the gyros are estimates too.
See the [dimensions and sources](https://github.com/m-brtn/saltmarsh/blob/main/Detail/Aircraft/README.md#forward-profile-and-controls).

In Free cruise the flight over the reef uses a light trade wind. The
focus range follows the camera above the water, so the wave pattern
remains visible across the channel. The extra haze thins on approach.
Night and storms use their own settings.

The Cay carries steady red (left), green (right) and white (tail) position lights.
The red fin beacon and white wingtip strobes flash independently of the camera.
The paired landing and taxi lamps illuminate the approach at dusk and at night.

| Control | Action |
| --- | --- |
| I | Start or stop the engine on the water or in flight |
| Space | Set full throttle, or return to idle from full throttle |
| W / S | Increase / decrease throttle. Release to hold the setting. |
| A / D or Left / Right | Bank left / right, gentle course corrections on water |
| Down / Up | Raise / lower the nose |
| Q / E | Left / right rudder, primary steering on water |
| Z / X | Retract / extend flaps one step (0, 10, 20, 30 degrees) |
| V / C | Pilot’s eyes, cabin overview, then outside / straight to chase view |
| R / F | Reset the aircraft / next vehicle in Free cruise |

On a phone in Free cruise, bank with the round joystick on the left. Pull down to raise the nose or push up
to lower it. Drag the right handle for power and release to hold the setting. Open **Systems**
for **Rudder** and **Flaps**. Tap **Quick actions → Change camera** to change views. In Full, the horizon moves
with pitch and bank between speed in knots and altitude in feet. Read RPM and flap angle at
the left end of the panel and power at the right. Bank and climb rate appear under speed
and altitude. **F3** adds angle of attack and load factor in flight.

In Strategy's **Fly** view, hold **T− / T+** for power. The arrows below bank the plane.
Hold either side of **‹ RUD ›** for rudder. **DN** lowers the nose and **UP** raises it.
Tap **FLP** to cycle the flaps and use the view button to switch cameras.

In the cockpit the lowest radio shows
the distance, speed and time to Saltbay in Free cruise or to the boat in Fly. The pointer of
the radio compass turns towards the same station and the radio above it times the flight.
Lamps in the instruments and behind the legends come up at dusk.
Cay 172 has the two onboard views of the boats. The first is through the pilot's eyes, close enough to read both
rows of instruments with the horizon above the glare shield in level flight. The [camera springs](src/sections/DeckCamera.h)
allow a belted pilot a little movement during the takeoff run, in turns and over waves. You can still look freely over
either shoulder. The flight model has no rough air. What a gust does to the
head is an estimate from the wind ([PilotHead.h](src/sections/PilotHead.h)) and does not move the plane. The second view
stands between the front seats and stays steady in the cabin.
Hold the left mouse button and drag, use the right stick or slide a finger
across the open view to look over either shoulder. The pilot leans towards
the aisle and the radio readouts stay on the panel. Release to look forward.

The flight model tracks velocity separately from attitude. Control deflection
changes rotation rates, so releasing a key leaves some momentum. Counter
the roll to level the wings. **AOA** shows angle of attack in degrees and
**G** shows the wing load factor. A high angle of attack reduces lift and
aileron response. **STALL** clears as flow reattaches. Lower the nose and
let speed build before pulling up again.

To try the in-game maneuvers over open water, climb first. With flaps up,
build about 110 knots for a loop, hold **Down** through the inverted part,
then release as the nose approaches the horizon. For a roll, start in a climb,
hold **A** or **D** and release a little before the wings return to level.
For a stall, slow down at altitude and hold **Down** at idle. The game uses
tuned aerodynamic coefficients and simplified water contact. Each float and
wingtip leaves its own wake when skimming the surface. Drag slows the aircraft
and the water pushes the low wing up. A submerged fuselage or grounding
stops the aircraft until reset.

After changing the [Blender export](assets_src/aircraft/CREDITS.md), run
`python3 tools/assets/rig_cay.py` before rebuilding. This generates
`Cay172Flight.glb` from the static `Cay172.glb` and preserves the joint order used
by `CayRig`. The desktop build includes `cay_flight_tests`. Run
`ctest --preset release -R 'cay_flight_physics|water_flight|water_aerobatics' --output-on-failure`
to check the dynamics, takeoff, controls, pause, landing, reset, return to a boat,
loop and roll. The optional `scenarios/water_stall.txt` captures the stall and recovery.

### Scene controls

Launch with `--section water` for the scene controls. Run `ctest --preset release` for the
offscreen scenarios. Distant scenery softens from 35 to 110 metres. In the scene controls,
toggle **Distant blur**, **Reduce distant trees** or **Rest distant palms** independently.
All three are on by default.

With **Distant scenery** on, palms and broadleaf trees keep individual leaves farther
across the water at higher render scales. An intermediate model bridges the gap to the
distant silhouette. In the town the desktop version draws the full-detail model within
about a quarter of that range, where its separate leaves are wider than a pixel. Broadleaf
trees pass to the silhouette at 36 to 96 metres by their height at 1080p, as on the cays. Use
`--mobile` on Mac to preview the phone's choice.

Free cruise keeps the intermediate and distant meshes from `groves.glb`
resident. The town and larger garden specimens stream the matching LOD 0
pairs from `garden.glb` to the GPU. The near and intermediate levels share
materials. The game checks the bounds of all three levels against buildings.
When the camera follows the boat, the preload distance increases with speed.
After a camera jump, LOD 1 covers pending uploads. The tree stream scenario
leaves Saltbay for Yacht, verifies that the entire LOD 0 working set leaves
the GPU and checks detail recovery on return.

The Saltbay house selects one of three cooked meshes by distance and field of view. The previous mesh
stays visible during loading. The `water_house_lod` scenario compares the same view at
full and reduced detail.

[Quench 0.27.0](https://github.com/m-brtn/Quench/releases/tag/v0.27.0) includes experimental cluster LOD and renderer-driven page requests. Launch
`./build/release/cruiser --section water --cluster-lod`.
In the scene controls, **Cluster LOD error (px)** starts at 1.5. Set it to zero for full geometry.
The pilot keeps the full Saltbay source resident while choosing detail per area of the house,
coastal bluffs, breakwaters and boulders. The normal launch keeps the existing distance switches.

Great Bay takes the option too: `./build/release/cruiser --port --cluster-lod`, also with `--isles` or `--yard`.
There it covers the rigid opaque parts of all models, on top of their own levels, and selects the clusters on the GPU without command
lists and without the depth test. In the port it gains up to a tenth of the frame on the quay and nothing from the air, and takes some
130 MiB more ([measurements](devlog/2027-01-01-clusters.md)). It is off by default. Run `isles_port_clusters` after a change, and
[the port route](scenarios/bench/port.txt) with and without the option for its cost.

**Select cluster LOD on GPU** enables compute selection. On supported native Apple Metal devices, **GPU command lists** moves instance matching to the GPU and issues
indirect draws by material and mesh. **Scene Hi-Z**, **Previous frame Hi-Z** and **Adaptive Hi-Z**
are enabled in the cluster pilot. The next frame tests against the previous opaque image
before water and moving foliage. The panel shows the sampled savings and whether Hi-Z is
paused. Turn off **Adaptive Hi-Z** to force temporal testing after warmup. Turn off
**Previous frame Hi-Z** for the current-frame prepass. Existing screen-space and ray
prepasses always use current depth. Turning off **Scene Hi-Z** keeps the lists alone.
Disable lists for the portable single-dispatch path with CPU-matched runs. Disable GPU
selection for CPU cuts. Leave **Estimate GPU triangles on CPU** off for performance tests.
Its estimates precede scene-depth refinement.

The scene panel reports live cluster buffer capacity and its cap. The **Instance visibility buffer**
option replaces Hi-Z with per-pixel instance ownership and a second draw of surviving runs.
The default workspace cap is 96 MiB. The rock stream independently allows 32 MiB of published detail.
These figures exclude ordinary meshes, textures, CPU caches and driver allocations.

### Spatial pages on desktop

In native desktop builds the `cruiser_pages`
target runs the offline baker automatically when building the game. It reads the cooked Saltbay
model and uses the same procedural recipes as the resident coast. The generated `assets/pages/`
folder contains base models, page indices, separate compressed detail models and two CPU height maps.
Rebuild after editing the recipes or the source GLB. Keep the original assets for ordinary launches
and for testing the two loaders side by side. Generated packs stay in the build tree.

Run `./build/release/cruiser --cluster-pages` for the paged pilot. Add `--saltbay --cluster-memory-mib 48` to start at the helm with a 48 MiB workspace. The Saltbay house, six boulder
variants, two bluffs and the revetments share a 32 MiB pool of uploaded detail with the dense test rock.

With `MeshStream::bakeBranch` in the pinned engine, the cooker emits CRP2 indices. Each
streamed root either loads a terminal mesh or a pair of proxies. Once the pair is ready,
GPU selection can refine each half separately. Moving away releases the children and restores
the resident parent. The earlier 0.26.0 release still cooks and reads CRP1. Keep each executable
with its own cooked assets. Both paths use `--cluster-pages`. Only streamed files use the new
precision settings on disk. With Quench 0.27.0 the paged scene also opts into compact GPU vertex
buffers on native Metal. Eligible rigid meshes use 44 bytes per vertex, with full-precision positions
and UVs, half-float colours and 16-bit normalized directions. CPU decoding keeps full vertices.

With `gpuPageRequests` enabled (the default), native Metal selects visible page
roots on the GPU and merges placements by page ID. The largest projected error gets priority.
The compute pass uses current opaque Hi-Z when available, including when draws use temporal
depth. Adaptive bypass skips only the depth test. The stream consumes the newest finished
readback without blocking. File jobs and uploads remain on the CPU. The fallback stays
visible until detail arrives. A camera turn can release detail without changing the eye position.
Zero tolerance requests full visible detail subject to the pool cap. Portable renderers select on the CPU.
The 32 MiB cap excludes base meshes, CPU jobs, textures and the
separate renderer workspace.
Use `--cluster-lod` for the resident comparison. The usual distance switches remain the default.

### Spatial pages on iPhone

The Xcode build can use the macOS baker from the same checkout. Build it on the Mac
and supply the executable when configuring a separate device build directory.

```sh
cmake --preset release
cmake --build --preset release --target cruiser_bake_pages
cmake --preset host-tools
cmake --build --preset host-tools
cmake --preset ios-xcode -B build/ios-pages -DQUENCH_IOS_TEAM="<team id>" \
    -DCRUISER_HOST_BAKE_PAGES="$PWD/build/release/cruiser_bake_pages"
```

In `build/ios-pages/Cruiser.xcodeproj`, select the cruiser scheme and add
`--saltbay --cluster-pages --cluster-memory-mib 48` to the launch arguments.
The host baker uses the iOS cook of Saltbay. Xcode stages the resulting pages
before signing. Rebuild the host tool when changing the geometry recipes or engine.
The standard iOS preset omits these optional packs.

### Measuring page streaming

```sh
ctest --test-dir build/release -R water_cluster_pages --output-on-failure
python3 -B tools/cluster_pages_bench.py
```

The macOS benchmark uses `/usr/bin/time -l` and runs the same [route](tools/cluster_route.py) in
both orders. See `build/clusters/pages/memory.csv` and the adjacent per-run logs and captures.
The process peak covers both views and is repeated on their two rows. Detail peak is cumulative.
For a historical A/B run, keep a separate Release binary built with Quench 0.25.0.
Run `python3 -B tools/cluster_pages_bench.py --baseline-exe build/old/cruiser --out build/clusters/isolated48`
to compare resident geometry, distance-based pages and renderer-selected pages with the same 48 MiB
workspace. Finish other GPU tests before timing. `water_cluster_feedback` checks a turn in place
and a return to the house separately from the benchmark.
The original grid view mainly measures base meshes. The scenario test separately approaches a
rock inside the grid and checks unloading. Run the benchmark with `--summarize` to re-read the logs.

Run `python3 -B tools/cluster_pages_bench.py --gpu-pages --out build/clusters/gpu48` with the
pinned Release build to compare CPU selection, GPU selection and GPU with adaptive Hi-Z
disabled (depth always on). Replace `--gpu-pages` with `--prior-exe PATH` to also run a saved
CPU feedback binary. All use 48 MiB including request buffers. The script resets counters at
the start of each measured section and fails if GPU modes fall back to CPU. In a scenario,
`set cluster_page_gpu off` isolates the CPU path. `page_hidden` counts occluded placements
before merging, and `page_buffers` reports feedback storage in bytes.

To compare against a preserved 0.26.0 Release binary and its own assets, run
`python3 -B tools/cluster_pages_bench.py --flat-exe PATH --out build/clusters/hierarchy48`.
Use `--tree-exe PATH` instead of `--flat-exe PATH` for a previous hierarchical build.
Both builds run the same 48 MiB route with GPU requests, first in forward and then reverse order.
For independent image comparisons run `--script scenarios/water_cluster_views.txt` with
`--cluster-pages --frame-size 1120x630 --offscreen --no-settings --no-audio` and a separate
`--user-dir` per build. The script fixes the wave clock after loading and freezing the scene.
`page_splits` and `page_refinements` count cumulative placement transitions.
`page_source` counts encoded bytes published by the stream including reloads. These counters
span the process, so the grid row includes the preceding coast. The distant grid tests the
resident base. Add `--close-grid` with a fresh output directory to time a third camera
after the shared dense meshes load. This extends the process lifetime and can affect both
memory peaks. Run `ctest --preset release -R water_cluster_branches` with the pinned engine
to exercise close-up refinement and release in the shared grid.

For a separate memory check on macOS, repeat 90 refinements and evictions without restarting.
The generated scenario uses the 48 MiB branch test. It samples live resources, CPU memory and
physical footprint after each eviction. Growth is measured from the third lap.

```sh
mkdir -p build/clusters/soak
python3 -B tools/cluster_route.py soak > build/clusters/soak/route.txt
/usr/bin/time -l build/release/cruiser --cluster-pages --frame-size 1120x630 --offscreen \
  --no-settings --no-audio --user-dir "$PWD/build/clusters/soak" \
  --script "$PWD/build/clusters/soak/route.txt" > build/clusters/soak/run.log 2>&1
```

### Resident comparison

Run the same moving camera and 100-pair grid in separate processes to measure memory on macOS.
Build the Release preset. The control keeps the prepared
assets and disables runtime selection. Repeat in reverse order. Each process peak covers both views.

```sh
out="$PWD/build/clusters"
mkdir -p "$out"
for mode in off on low ids; do
    if [ "$mode" = low ]; then
        python3 tools/cluster_route.py on --mib 48 > "$out/$mode.txt"
    else
        python3 tools/cluster_route.py "$mode" > "$out/$mode.txt"
    fi
    /usr/bin/time -l ./build/release/cruiser --frame-size 1120x630 --offscreen --no-settings --no-audio \
        --cluster-lod --script "$out/$mode.txt" --user-dir "$out/run-$mode" > "$out/run-$mode.log" 2>&1
done
```

For a streaming run use `--cluster-stream` instead of
`--cluster-lod`. This restores the house distance switches and requests the six detailed boulder
meshes on background workers. Small rocks remain visible while their replacements load. Cliffs
and breakwaters remain resident. The `water_cluster_stream` check exercises eviction and return.

Run `ctest --test-dir build/release -R water_cluster_lod --output-on-failure` for paired captures under
`build/release/checks/water_cluster_lod`. For timings, use
`./build/release/cruiser --cluster-lod --offscreen --frame-size 1120x630 --no-settings --no-audio --script "$PWD/scenarios/water_cluster_cost.txt"`.
Use `scenarios/water_cluster_gpu_cost.txt` with the same options to compare CPU and GPU selection
on the same source. The capture scenario saves `-full.png`, `-cpu.png` and GPU-preferred `.png` views.
The two comparisons use the same resident source. Measure ordinary launches separately to include
the existing whole-house LOD and rock culling.

For the resident stress test run the following from the repo root with a Release build. Change the build directory if needed.

```sh
out="$PWD/build/release/stress"
mkdir -p "$out"
python3 tools/cluster_stress.py > "$out/grid.txt"
./build/release/cruiser --cluster-lod --offscreen --frame-size 1120x630 --no-settings --no-audio \
  --user-dir "$out" --script "$out/grid.txt" > "$out/grid.log" 2>&1
python3 tools/cluster_stress.py "$out/grid.log" > "$out/grid.csv"
```

The script places 1, 5, 10, 50 and 100 copies of Saltbay with one boulder per house,
then runs 100 boulders alone. Full and cluster modes share the 176-ring source.
Classic uses the cooked far house mesh and the original 44-ring boulder. The camera
keeps every house beyond the far threshold. Repeated meshes share assets and can
use ordinary instancing. Each case runs twice in opposite orders after warm-up.
CSV timings are frame-weighted. The two p95 values belong to the separate runs.
GPU and CPU input counts split the eligible geometry during timing. A separate
CPU audit estimates selected triangles across both paths. For batched Quench builds, CSV also
includes the dispatch count, extra shared instances, reserved and budgeted index bytes,
the subset of GPU input matched on the CPU, and triangles skipped by hierarchical depth.
The open grid has no occluding walls between copies. Use the engine's renderer tests to
check combined wall coverage and openings. Add `--selection` to
both Python commands and use a separate output directory to compare CPU-only
and GPU-preferred cluster selection.

Pass `--visibility` to both Python commands for a third comparison on native Metal.
The same binary runs portable batches (`batched`), native lists alone (`lists`), current
depth (`current`), forced history (`history`) and adaptive history (`cluster`). The
script sets `cluster_driven`, `cluster_hiz`, `cluster_temporal` and `cluster_adaptive` and requests one `cluster_readback`
before each native timing interval. `list_triangles` counts all rigid opaque list geometry
in that submitted frame, including meshes without a cluster tree. `audit_hiz` refers only
to the CPU estimate for authored walls. The CSV also records command slots, actual list
executions, depth levels and dedicated prepass draws. Check `lod_temporal` for the
history path and `lod_history` for actual reuse. Forced history should report both after warmup.
In adaptive mode, `lod_sample` indicates a completed asynchronous sample. `lod_saved_bp`
reports its savings in basis points. `lod_bypass` marks the cooldown. The renderer
occasionally probes again even if the camera stays still. A single readback or a counter
from the end of the interval describes one frame, while frame time includes the probes.

`lod_resident` counts bytes occupied by the native tree and index arena, including
slots awaiting reclamation. `lod_upload` counts new geometry copied into that arena this
frame. `lod_cached` indicates reuse of the unoccluded cut. On an unchanged view with
Hi-Z paused, both geometry copies and selection dispatches should fall to zero.

The shoreline uses smaller groups of triangles so the camera can skip hidden parts
during depth and colour rendering. Each sun shadow map skips objects whose shadows
cannot reach its part of the view, allowing for wind and underwater refraction.

The assets under `art/` are editable sources. Running the game does not require Blender.

## Seabed design rules

**Start with the silhouette.** Sketch a different curved ridge for each island.
Vary its width along the way from a broad, planted end to a tapering sand spit.
Leave a distinct inlet on the inside of a bend. Set the height from the local
width so the tip barely clears the water and continues beneath it. Raising a
central plateau and grading outwards fills in the inlet and leaves a round stump.

In Strategy, edit the ridge stations in [StrategySea.h](src/sections/StrategySea.h).
Each station gives a local centre and a half-width. In metres, the change in
half-width must be smaller than the distance between successive centres.
Keep the whole beach and its rocks inside the floatplane's takeoff exclusion area.

Shape the reef, submerged sand, wet beach and dry bank as one continuous slope.
Use **0.15 m of rise per horizontal metre** for reef approaches and **0.16 m/m** across
the waterline as starting grades. Measure in world space so small islands keep gentle
beaches. Seat rocks and palms on the finished surface and sample those same triangles
for grounding.

Vary the width of exposed sand along each shore. Let sand tongues extend into the
lagoon and break up the opposite edge with patches of seagrass and coral. Avoid
uniform halos, repeated rings and patterns that reveal the terrain grid. Blend the
colour and normals where the detailed shore meets the channel floor.

Small sand cays have clear beaches by default. Reserve exposed limestone for
an occasional outcrop on a larger island. Enable it per island with `Cay::limestone`.
Group palms and scrub unevenly on the higher ground and leave the low spit open.
Keep the wet sand subtle so it doesn't trace a dark outline around the island.

Compare several islands at normal Strategy zoom. The inlet and taper should
read at that distance, and each island should be recognisable by its outline.
Check the result overhead, obliquely and from the helm with sunlight and caustics
enabled. Long parallel light streaks or stretched grain call for a slope check.
In Strategy, keep offshore reefs passable (about 3 m deep) and confine grounding
to the island beaches. Verify that the pilot can cross a reef, detour around an
island and stop in safe water when ordered onto land.

### Boat navigation

The three pilots share a survey of the central physics bed sampled every 2 m when
the scene loads. Each builds its own clearance map using
mean water level and static draft from the buoyancy box, calculated as mass
divided by seawater density and waterplane area. The Bowrider draws about
0.35 m, the Sport Cruiser 0.52 m and the Motor Yacht 1.08 m.
Allow 0.45 m under the keel plus 0.25 m for terrain between
samples. Keep narrow hazards in the physics bed and check their footprint
against the survey grid. Decorative mesh details alone do not affect routing.

[StrategyNavigation.h](src/sections/StrategyNavigation.h) checks straight
passages against beam and hull overhang. For detours it searches a 4 m grid
with A*, reserving room for the hull to swing and preferring wider turns.
On the large charts, each pilot caches up to 96 outer clearance tiles
of 256 m with a 96 m overlap on each side. In water known to be deep enough
only the island shelves need sampling. Routes over 800 m try a 32 m grid
first and fall back to 4 m. Both check every leg against the 2 m survey.
Changing hull dimensions, mass or mean water level replots the active order.
Individual waves still act on the body without moving the planned route.
The planner also checks the length, beam and orientation of moored vessels.
It updates local obstacles independently of the depth tiles. Automatic pilots
also predict close encounters with the other boats. They can slow down,
wait for a crossing, steer to starboard in a head-on encounter or hold back
behind a slower boat. Manual steering takes priority. The prediction uses
current motion, so allow braking room when changing course abruptly.
Run `strategy_traffic` to check crossing, head-on and following approaches.

The scenario probes `nav_draft` and `nav_depth` report metres at rest and
water depth at the boat's centre respectively. `nav_clearance` reports
horizontal room beyond the hull's turning disc. `nav_legs` counts remaining
route segments. Run `strategy_boat` for alternative hulls and `strategy_islands`
for a crossing, a beach order and a navigable reef in the game. Run
`strategy_fleet` for concurrent orders, switching helms and restarting.
To compare all three boats on the same long passage, run this optional replay
from the repository root. It saves a beach capture per boat.

```sh
./build/release/cruiser --strategy --window 960x540 --offscreen --no-settings \
  --script "$PWD/scenarios/strategy_passage.txt" \
  --user-dir "$PWD/build/release/checks/strategy_passage"
```

## Marine materials and build size

The [Saltwind finishes](assets_src/materials/CREDITS.md) ship in
`assets_src/materials/marine/`. The hulls share tiled 4096 × 4096 colour
maps. Wood with physical plank seams uses bare timber. Decks that need
printed seams use the caulked variant with its own relief. Vinyl has a
separate normal map. The helm sheets keep the print at native scale
and reuse it for night lighting. Mistral's scales are on its 4096 × 2048
paint sheet. The long name on the Sport Cruiser transom comes from
Saltwind's original vector, on the 4096 × 2048 enamel sheet.
The mainsails and jibs use four 2048 × 4096 prints and a separate relief
and light-transmission map per cut. Every cut keeps the same material
through its four authored levels.

The cockpit uses smaller directional textures for light. Each steering
station has two 512 × 256 panoramas traced inside its own housing and a
512 × 1040 transfer map. The glass, chrome and leather respond to the
direction of the eye, sun and lamps. Static transfer omits moving
equipment. Chart marks and contact positions come from the game.
The steering wheels have a material of their own, with the relief of the
leather in the slot where the displays keep the chart.

To refresh a published pack, run `python3 tools/assets/import_finishes.py`
with Saltwind checked out at `../saltmarsh`. Review the generated bindings
and credits. The game builds from this checkout alone.

The host tool `cruiser_pack_models` reads cooked models, applies the
published slot assignments and shares byte-identical KTX2 files across
the pack. It keeps the platform's texture format, mip chain and all authored
levels of detail. The raw cook remains available to the page baker. Build
the `host-tools` preset before configuring iOS or Web. Run
`ctest --test-dir build/release -R model_integrity --output-on-failure`
to check all packed models against the original cook and bindings.

### The website's demo

`CRUISER_ISLES` builds a smaller version for the browser. It opens in Great Bay with
the Jet 190, Angler, Bowrider, Sport Cruiser, Squall 33 and Cay 172. It ships only
the fleet, the yard and the islands' plants, at every authored level except the
closest trees, with textures of up to 1024 pixels a side. Build `host-tools` first. The build needs Emscripten.

```sh
emcmake cmake --preset web -DCRUISER_ISLES=ON
cmake --build --preset web --target cruiser
python3 <quench>/tools/package_web.py --build build/web --name cruiser --out dist/web
```

`<quench>` is the Quench checkout or `build/web/_deps/quench-src`. `dist/web`
holds the files of the page. The large ones are gzip data that the page
unpacks itself, cut into parts of 80 MiB. `web/shell.html` is the page with the loading screen. Quench
fills in the script that counts the download and the shaders.
The frame rate stops at 60, clouds are a flat sheet and a Retina window starts at a
reduced scale. Players can change all of it under Graphics.
`scenarios/isles.txt` checks the six craft and the menus, `isles_flight.txt`
the takeoff. Run them with `web_check.mjs` from the Quench checkout, which
starts headless Chrome.

### Measuring fleet and shoreline costs

On macOS, supply two Release executables, each beside its own assets.
Use a new output directory. With Pillow installed, add `--frames` to
compare matched views in a separate fixed-clock pass.

```sh
python3 tools/bench_fleet.py --before build/reference/cruiser --after build/release/cruiser \
    --out build/fleet-comparison --rounds 2 --size 1440x810 --frames
```

For the great bay, add `--routes yard` to the command. The
[yard route](scenarios/bench/yard.txt) covers fourteen views, including
the far shore by night, the flight over the hoist, the piers in both
lights, the shops, a tree-lined lane and a control looking away from
the yard. It waits for the texture changes to finish and records the
resident texture memory of the entire scene. The last view repeats the
first from the same eye to check what stays resident on return. It also
works against a build of the great bay before the yard existed.
With `--routes yard approach`, a second
[route](scenarios/bench/approach.txt) measures Sport Cruiser crossing
the distance where the buildings load at night and turning between
the piers during the day. Wait for other game runs to finish before measuring.
Check thermal status in `samples.csv` and compare the median and the
99th percentile as well as draw counts, shadow triangles and lights.
For ray-capable builds, compare the instance count and memory used by
ray tracing at the end of each region too.

By default the benchmark runs the same [sixteen views](scenarios/bench) in both orders
on Metal. It sets the render scale to 100%, keeps TAA, clouds and water
reflections on and checks the actual resolution, AA, water level and shadow
map size recorded for each sample. High uses High water and 4096 shadows.
Use `--quality standard` for Medium water and 2048 shadows at full scale.
It saves logs and captures per route, individual measurements in
`samples.csv` and medians across runs in `medians.csv`. The peak memory
footprint covers a whole route. `bay_ms` measures scene preparation once
per route and excludes subsequent streaming. A negative frame-time change means less
time per frame. These offscreen measurements exclude display pacing.
Use `--summarize` with the same output directory, quality, size and round count to read
existing results. With `--frames`, open `index.html` in the output directory.
Drag the split or switch to a sixfold amplification of absolute differences.
The images use the simulation clock and the measurements use wall time.
`frames.csv` counts RGB channel values that differ by more than five levels.
Expect intentional differences where materials, lighting or sail motion changed.

Add `--routes bridge underway` when both builds support the two steering
stations. The script can set and verify the mode on each marine route with
`--before-indirect` and `--after-indirect`. Omit either flag for historical
builds. The HTML and CSV files include the measured mode for both builds.
The coast, yard and approach routes keep their original lighting settings.

For a single-build comparison of Sky, Screen and Hybrid, run

```sh
python3 tools/bench_indirect.py build/release/cruiser --out build/indirect-comparison --rounds 3
```

The sweep rotates the order across runs and reports each of the three views
separately. Use `--screen-only` on devices without ray queries.

## Develop the game and engine together

Keep the two repositories next to each other. Use a separate build directory to work against live
engine changes. The path only enters the local CMake cache.

```sh
cmake --preset release -B build/local -DFETCHCONTENT_SOURCE_DIR_QUENCH="$PWD/../engine"
cmake --build build/local --target cruiser
ctest --test-dir build/local --output-on-failure
```

Commit and push engine work in its own checkout. To adopt a published engine revision, set
`GIT_TAG` in this project's `CMakeLists.txt` to that full commit hash, rebuild in a clean
directory without the override and push the game changes here. For an existing cache, clear
the override with `-U FETCHCONTENT_SOURCE_DIR_QUENCH` at configure time.

Keep game exports here. Git LFS handles Blender, GLB, FBX, EXR and PSD files through
`.gitattributes`. The material credits are in
`assets_src/materials/CREDITS.md`.
