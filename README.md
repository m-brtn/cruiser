# Cruiser

A coastal boating game built on [Quench](https://github.com/m-brtn/Quench). The island town,
its vegetation, the offshore fleet, the boats and the game's shader sources live here.

## Open Sea strategy

Run `./build/release/cruiser --strategy` or choose **Strategy** from the cruise pause menu.
The usual launch still starts at the helm. Press **2** for Strategy and **1** to return to the
cruise. The Strategy menu also has **Free cruise**. Switching keeps each scene's state in memory.

The sport cruiser is already selected. Right-click the sea to send it to a point on the 1.2 km square
chart. It turns, accelerates and brakes on approach. A new order replaces the destination.
A coral marker shows the destination on the water and on the mini-map. The autopilot uses the
same throttle, steering, buoyancy and drag as Free cruise. The wheel needs forward or reverse
motion to turn the hull. The pilot can reverse to a nearby point astern or back up for room
to approach a close target off the beam. Allow room for the turn and for braking.

Press **Esc** for **Graphics**, **Time of day** and **Weather**. Both modes use the same graphics
preferences. Each scene keeps its own time and weather. **H** shows the advanced panels for wind,
swell, water colour and sun direction. Press **H** again to return to the chart controls.

With Quench's `WaterCurrent` API, **Esc → Current** sets speed (0–3 m/s), direction of flow
(0° north, 90° east) and turbulence independently of the wind. The default is 0.5 m/s north
with 25% turbulence. **Wake foam & waves** carries the existing wake and **Propeller wash**
carries the froth and submerged jets. Each switch controls drift only. Set speed to zero to
stop all current. **Boat drift** is optional in Free cruise and always off in Strategy.
Each mode keeps its settings for the session. Older engine pins omit the current controls.
Run `ctest --preset release -R water_current --output-on-failure` to check both modes.

| Input | Action |
| --- | --- |
| Right-click on water or tap the touchscreen | Set the destination |
| Left-click on water | Leave the current order unchanged |
| X or Stop | Cancel the order and brake |
| WASD, arrows, left drag or finger drag | Pan and release follow mode |
| Wheel, + / -, pinch or zoom buttons | Zoom between 24 and 520 m from the camera target |
| Middle drag or Alt (Option) + left drag | Rotate horizontally and tilt vertically |
| Q / E | Rotate the view |
| Z / C | Lower the camera angle / look more directly down |
| Click compass / R | Face north / restore camera and follow the boat |
| F or click the boat card | Follow the boat |
| Click Following | Release the camera |
| Left / right click on the mini-map | Move the camera / send the boat |
| Space | Pause movement while keeping navigation and orders available |
| Esc or P | Open or close the pause menu |

Manual tilt holds through zoom changes until R resets the view. The mini-map stays north-up. The scale above it measures distances at the centre of the main view.
Run `ctest --preset release -R strategy --output-on-failure` for the navigation and scene checks.

## Play on macOS

Install Xcode with the Metal toolchain, CMake 3.28 or newer, Ninja, Python 3 and Git LFS.
Run the following from the checkout. The first configure downloads the pinned engine and its dependencies.

```sh
git lfs install
git lfs pull
cmake --preset release
cmake --build --preset release
./build/release/cruiser
```

Drive with WASD, toggle the chase camera with C, reset with R and cycle cruises with F.
Start beside the stilt house with `--saltmarsh` or cycle to **Saltmarsh** with **Next cruise**
in the pause menu. The boat starts stationary, looking across the deck toward the veranda.
Press Esc and choose **Graphics → Distant scenery** to compare the far shore while paused.
This switch controls blur, tree detail and palm movement together. The game remembers it
independently of the quality preset.

**Night** opens with the moon over the anchored yacht. Look up to see Orion on a
clear night. The star field represents a fixed sky at 25° N. For the illuminated storm shelf,
choose **Storm** and **Pause → Graphics → Clouds → Volumetric**. The night and storm
camera returns to the chase angle as you accelerate.

In **Pause → Graphics → Render scale**, use the arrows to select 50%, 60%, 75%, 90% or 100%.
The scene updates while paused. The interface stays at the display resolution.

Choose **Graphics → Ray shadows** to switch between shadow maps and ray-traced sun shadows
on the same paused view. Press **T** in Graphics or while driving. The header shows FPS and
average frame time. At the helm, **RT** beside the FPS counter means traced shadows are active.
Allow a second for the average to settle after switching. The game remembers this choice
independently of the preset. The switch is unavailable on backends without ray queries.

To compare reflections, pause at **Saltmarsh**, select **Graphics → Water → Medium** or **High**,
then cycle **Reflections** between **Off** (sky only), **SSR** (screen space) and **RT + SSR**.
The last option needs a Quench build with `waterRayReflections` and a ray-capable backend.
It can show the hidden side of the hull and pier in nearby waves. Distant water keeps SSR.
The **RT water** badge beside FPS indicates the pass ran. Ray shadows are independent.
Low water always shows the sky alone.

Start with `--saltmarsh` and compare **Graphics → Shadow range** while paused.
**Full** keeps the original distance for each cruise. **120 m max** limits the reach
of dynamic sun shadows. Shorter ranges, mesh detail and shadow map resolution stay unchanged.

After **Saltmarsh**, **Next cruise** selects **Bowrider**, then **Yacht**, **Cay 172**, **Fastback GT** and **Day**.
Start directly with `./build/release/cruiser --yacht` or `./build/release/cruiser --bowrider`.
The 40 m yacht starts offshore near the bridge. The second yacht remains at anchor.

Orbit below the surface while accelerating. The 6.4 m bowrider turns its outboard and the sport
cruiser turns both stern drives. The yacht's two propellers stay on fixed shafts while the rudders
turn behind them. All three use a single throttle. Release it to watch the wash disperse.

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
strip brighten when braking. The instrument panel shows km/h, gear and RPM.
On touch screens use the arrow pads. Press both pedals for the handbrake.

The chassis uses Jolt suspension and steering, rear drive with a limited-slip
differential and a six-speed automatic. Street collisions use raised sidewalk
tops and selected visible wall and post triangles. Foliage and small decorative
props are passable. The ground is a simplified town and avenue roadbed.

See [vehicle assets](assets_src/vehicles/CREDITS.md) for the Blender source.
Run `ctest --preset release -R 'fastback_physics|water_fastback' --output-on-failure`
to check steering, load transfer, braking, real street travel and route changes.

### Fly the Cay 172

Select **Cay 172** after **Yacht** or run `./build/release/cruiser --cay172`.
Hold **W** to reach full power, then release it. Power holds its setting.
The floatplane starts with 10 degrees of flap. Let the floats get on the step,
then ease the nose up or let the wing lift the aircraft clear at full power.
Gain height before retracting the flaps with **Z**. Watch the climb rate as
the wing unloads. Use **S** to reduce power for a water landing.

| Control | Action |
| --- | --- |
| Space | Set full power, or return to idle from full power |
| W / S | Increase / decrease power |
| A / D or Left / Right | Bank left / right, gentle course corrections on water |
| Down / Up | Raise / lower the nose |
| Q / E | Left / right rudder, primary steering on water |
| Z / X | Retract / extend flaps one step (0, 10, 20, 30 degrees) |
| V / C | Toggle pilot view / return to chase view |
| R / F | Reset the aircraft / continue to Day |

On touch screens use the left arrows to steer, UP and DN for the nose,
the right arrows for power, FLP to cycle the flaps and V for the pilot view.
The instrument strip shows knots, heading, altitude in feet, climb in feet per
minute, RPM, flap position, power and flight state. The cockpit stack shows
the bearing and nautical miles to Saltmarsh and elapsed time since reset.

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
distant silhouette. The desktop version keeps its full-detail range. Use `--mobile` on
Mac to preview the phone's earlier switch to the intermediate model.

Cruiser streams shared close and intermediate tree meshes automatically. Background
workers rebuild the trees from their original seeds. When the camera follows the boat,
the preload distance increases with speed. After a sudden camera jump, a silhouette
can appear first. The tree stream scenario leaves Saltmarsh for Yacht and returns,
checking mesh eviction and detail recovery.

The Saltmarsh house selects one of three cooked meshes by distance and field of view. The previous mesh
stays visible during loading. The `water_house_lod` scenario compares the same view at
full and reduced detail.

The shoreline uses smaller groups of triangles so the camera can skip hidden parts
during depth and colour rendering. Each sun shadow map skips objects whose shadows
cannot reach its part of the view, allowing for wind and underwater refraction.

The assets under `art/` are editable sources. Running the game does not require Blender.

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

Keep game assets here. Git LFS handles Blender, GLB, FBX, EXR and PSD files through
`.gitattributes`. The palm generator is in `tools/assets/`. The material credits are in
`assets_src/materials/CREDITS.md`.
