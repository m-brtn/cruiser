# Cruiser: Saltbay project plan

[Game title and naming rules](AGENTS.md#game-title)

[Tasks](#tasks) · [Areas](#areas) · [Development](#development) · [History](#history)

## Tasks

**Keep the project rules current.** After building a feature such as the weather effects, the wipers
or the outboard tilt, update [AGENTS.md](AGENTS.md). Before closing the task, describe what the feature requires
of new and updated models and how to check it in the game.

### Up next

- [ ] **Let the player raise and lower the outboards.**
  Check that the engines clear the transom and each other on the way up and down.
  Once a propeller is fully out of the water, its thrust and the jet behind it should disappear.

  [Boat and engine models](assets_src/vessels/CREDITS.md) · [Mounts and steering of the Angler's engines](src/sections/FleetBoat.h#L195-L212) · [Propeller check](scenarios/water_outboard.txt)

- [ ] **Finish the main menu.** Start, Settings and Quit are cards, and the way into the game works.
  - [ ] **Decide what other cards it needs.** The modes, the fleet or the last cruise.
  - [ ] **Try it on a phone, with a real gamepad and on an HDR display.** Nobody has.

  [How it works](README.md#main-menu) · [What was checked](devlog/2026-12-25.md)

- [ ] **Finish the comparison of textures by distance.** The large test on Quench's side is done.
  - [ ] **Compare whole and fitted maps** (`set texture_fit off|on`) at the helm of every boat and aircraft that has
    not been compared yet, in Drive, in Strategy and in the town. Start with the planks of the Pilot's cockpit, which
    are slightly softer.
  - [ ] **Measure memory and time while the game loads.**

  [What has been compared](devlog/2026-12-24.md) · [Rules per texture](src/sections/TextureSizes.h)

- [ ] **Finish the great bay.** The high island north of the archipelago is the scene the game starts in since 0.33.0.
  - [ ] **Choose a tree distance.** Compare the six steps of **Graphics → Tree distance** from the plane, by their look
    and by the FPS in the menu, and decide on the default.
  - [ ] **Look for the border between models and pictures.** Trees change one by one. If a border still shows in
    flight, match the brightness of the pictures to the models, against the sun first.
  - [ ] **Try it on an iPhone.** Nobody has. Until then the game starts in the home lagoon there.
  - [ ] **Bring the whole fleet, Last Light and Strategy to the bay.** They are in the home lagoon, and the menu starts
    the game again to get there.
  - [ ] **Finish the plants in Saltwind.** Bay rum, fig and guava berry need sheets with simple leaves. The sea stack
    waits for a place off the headlands.
  - [ ] **Give trees a body.** A boat and a plane pass through them today.

  [The great bay](README.md#great-bay) · [Nine views](scenarios/isles_bay.txt) · [What was measured and what is open](devlog/2026-12-24.md)

- [ ] **Settle the haze in the flight scenario.** `water_aerial` expects the haze of 0.32.0 in two places, in rain and
  over the channel, and today's is thinner (.00096 for .0015, .00012 for .00031). Look at both views, then change the haze or the expectation.
  Until then package with `tools/package_macos.sh --no-flight`.

  [The scenario](scenarios/water_aerial.txt) · [The numbers](devlog/2026-12-23.md#cruiser-saltbay)

### Boat materials and bump mapping

Before marking any of the four refinements or two new boats below complete, check its
[materials and bump mapping](README.md#marine-materials-and-build-size). Use the
[Saltwind finishes and normal maps](assets_src/materials/CREDITS.md#shared-marine-finishes)
to match the roughness, grain direction and scale of each surface to real-world references.
Inspect the hull, deck, upholstery, controls, sails and rubber where fitted. Check for
stretched textures, visible seams and excessive relief under low-angle light, both
[up close](scenarios/water_materials.txt) and through all four detail levels.

### Boat model refinements

Refine these four boats in Saltwind before the fleet-wide water drop work.
Leave Thunder unchanged. It is a test boat.

- [ ] **Mistral (Sloop 22)** — refine the hull, deck fittings, rigging and cockpit instruments.
  [Sailing controls](README.md#jet-propulsion-and-sailing) · [Rig checks](scenarios/water_rig.txt)
- [ ] **Moana (Tiki 26)** — refine both hulls, the connecting deck, rigging and linked tillers.
  [Twin tillers](README.md#L803-L804) · [Sailing rig](src/sections/SailRig.h)
- [ ] **Pilot** — refine the red hull, wheelhouse and flybridge, including both helm stations.
  [Pilot checks](scenarios/water_pilot_rig.txt) · [Instruments](scenarios/water_instruments.txt)
- [ ] **Bowrider** — refine the open bow, seating, helm and transom around the single Rivaro 200 outboard.
  [Outboard assembly](assets_src/vessels/CREDITS.md#L19-L25) · [Helm checks](scenarios/water_dials.txt)

For each boat, [check real-world references](AGENTS.md#modeling-references), refresh the
[Saltwind exports](assets_src/vessels/CREDITS.md) and verify all four detail levels and
[both onboard views](AGENTS.md#onboard-cameras) in the game.

### New boat types

- [ ] **Heavy four-engine speedboat.** Add a new high-speed boat with four engines.
  Check how its mass affects acceleration, turning and stopping at speed.
- [ ] **Twin-engine rigid inflatable boat (RIB).** Fit a rigid hull with an inflatable
  rubber collar around the bow and along both sides.

Build both models in [Saltwind](AGENTS.md#model-sourcing) using [real-world references](AGENTS.md#modeling-references).
Verify [both onboard views](AGENTS.md#onboard-cameras) and check that each engine has
its own [matching tachometer and sound source](AGENTS.md#multi-engine-helms).

### Later

- [ ] **Make water drops a system of the game.** Today the paint shader draws them as a pattern on the texture
  coordinates of the model, so a rounded edge can stretch a drop into a stroke.
  The game should place the drops on the surface itself, in metres, and add them from spray and rain.
  Do this before the drops for the whole fleet and the rain on glass and hulls below. Both should build on this system.
  Check that drops stay round on edges, have the same size on every boat and at every detail level
  and stay in place when the boat heels.

  [The `sprayBead` shader](shaders/sand.hlsl#L1033-L1106) · [Wetness of the Sport Cruiser](src/sections/Cruiser.h#L213-L222) · [Drops as strokes](devlog/2026-12-23.md#sport-cruiser-rebuilt-deckhouse-and-a-steering-display)

- [ ] **Add water drops to every boat.** Start only after the work on all the models is finished.
  Today only the Sport Cruiser has drops. Use it as the example for [the rest of the fleet](README.md#harbour-fleet).
  On each boat check the size of the drops up close and that they stay in place when the boat heels.

  [The `sprayBead` shader](shaders/sand.hlsl#L1033-L1106) · [Drop size on the deck and cushions](devlog/2026-12-22.md#boats-glass-and-water) · [Boat models](assets_src/vessels/CREDITS.md)

- [ ] **Improve the weather system and get the wipers working alongside it.**
  - [ ] **Rain on glass and hulls.** On glass the drops merge and run down in rivulets.
    A wet hull shows runs and highlights. The effects follow the intensity of the rain.
  - [ ] **Wipers.** Keep the movement of the blades in step with the clearing of the glass. From the wheelhouse
    the player should see the blades sweep the water away in an arc and drops gather there again between strokes.

  [Rain and storm scenario](scenarios/water.txt#L75-L88) · [Glass and wipers of the Sport Cruiser](assets_src/vessels/CREDITS.md#L184-L192) · [Current state of the wipers](devlog/2026-12-22.md#the-sport-cruisers-glasshouse)

- [ ] **Add flags to the boats.** The player can choose a boat, put a flag on it and take it down.
  Check that changing the flag on one boat leaves the others alone.

  [Fleet](README.md#harbour-fleet) · [Boat models](assets_src/vessels/CREDITS.md) · [Rules for models](AGENTS.md#model-sourcing)

- [ ] **Replace the eelgrass built in code with Saltwind models.** Today the game bends every blade in the home lagoon
  as its own ribbon. Three beds near the camera took 41 MiB of mesh memory, before their copy for ray tracing.
  A trial with copies of 12 tufts of the same blades freed about 100 MiB with rays on, at the same frame time.
  Build several different tufts in Saltwind with all their detail levels, then place them as instances in the same beds.
  Vary the tufts, their angle, size and tint so that no pattern shows, and keep them leaning with the current.
  Check that the roots sit on the sand, that levels change unnoticed as the camera swims in
  and that memory and frame time by the beds are lower than before.

  [How a blade is built](src/sections/Reef.h#L11-L48) · [Loading the beds by distance](src/sections/EelgrassStream.h) · [Eelgrass views](scenarios/water_eelgrass.txt) · [Rules for models](AGENTS.md#model-sourcing)

- [ ] **Plant the eelgrass in the archipelago.** Do this after the Saltwind tufts above have replaced the grass of
  the home lagoon. The free cruise among the keys has no underwater grass today. Use the same models there.
  Model them with care for this level: study photographs of real eelgrass meadows first and compare the result with them
  side by side. Plant meadows of different shape and density on the sheltered sand, thinning towards their edges,
  with bare sand, reef and boat channels left clear.
  Check the meadows from under the water, from the helm through clear water and from the plane.
  Compare frame time and the size of the browser demo before and after, since the demo ships this level.

  [Archipelago views](scenarios/isles.txt) · [Seabed design rules](README.md#seabed-design-rules) · [The website's demo](README.md#the-websites-demo) · [Modeling references](AGENTS.md#modeling-references)

- [ ] **Add DLSS on Windows.** Starts once the maintainer has a PC with an RTX card, since none of it can be checked
  without one. The work is mostly in Quench, which has the places for the first two: on the Mac MetalFX fills them.
  - [ ] **Super Resolution.** In the place of the temporal upscaler. Compare it with the engine's own anti-aliasing at
    100 % and at each render scale, on rigging, palms and the horizon in motion.
  - [ ] **Ray Reconstruction.** In the place of the denoising upscaler. It takes over from the engine's denoiser and
    from Super Resolution while it is on. It needs albedo, normals, roughness and the length of the reflection rays.
    Look at reflections on the water and at light under the trees.
  - [ ] **Frame Generation.** For RTX 40 and 50 cards. NVIDIA requires Reflex with it, and the picture without the
    instruments and menus apart from them. Measure the delay at the helm, not only the frame rate.
  - [ ] **Multi Frame Generation?** Decide after Frame Generation. It needs an RTX 50 card.

  Settle two things first. The DLSS libraries are under NVIDIA's own licence, while Quench takes permissive ones only:
  they would have to be an option of the build, stay out of both repositories and be named in the credits. And DLSS works
  on the resources of Direct3D 12 or Vulkan themselves, so choose between extending SDL's drivers, as for the ray queries,
  and the native backends of Quench's stage 15. Every other computer keeps today's upscaling.

  [Ray queries on Windows](https://github.com/m-brtn/Quench/blob/main/docs/windows-ray-queries.md) · [Stage 15 of Quench](https://github.com/m-brtn/Quench/blob/main/docs/roadmap.md) · [Play on Windows](README.md#play-on-windows) · [NVIDIA's guides](https://github.com/NVIDIA-RTX/Streamline/tree/main/docs) · [DLSS licence](https://github.com/NVIDIA/DLSS/blob/main/LICENSE.txt)

### Proposals

The current town will be removed, and how the next city is made is still open. These two points do not choose a method.
They are what to weigh when one is chosen, since a finished city costs far more to rework.

- [ ] **Let the city repeat its parts.** Whatever makes the buildings, windows, balconies, railings and wall sections
  should be shared models placed as instances, with enough variants, colours and wear that streets do not repeat.
  For scale: the buildings of the current town are meshes of their own. They and their weatherboards take about
  170 MiB, and ray tracing holds a second copy.

- [ ] **Let the city load by blocks.** The current town stays in memory as a whole. The next one should be divided so that
  only the blocks near the camera are loaded and the rest stand as simple silhouettes, the way the islands of
  the large charts work.

Try both on one block before building more: memory with rays on, frame time, the street from close up, and whether blocks
change unnoticed from the water, from the car and from the plane.

[Loading islands on large charts](README.md#large-chart-experiments) · [Spatial pages](README.md#spatial-pages-on-desktop)

## Areas

| Area | Description and materials | How to check |
| --- | --- | --- |
| Free cruise | [Fleet and instruments](README.md#harbour-fleet) · [Sails and water jets](README.md#jet-propulsion-and-sailing) · [Sound](README.md#listen-to-the-fleet) | [Fleet](scenarios/water_fleet.txt) · [Sound](scenarios/water_audio.txt) |
| Strategy and Drive | [Commanding the fleet](README.md#open-sea-strategy) · [Navigation](README.md#boat-navigation) | [Routes](scenarios/strategy_route.txt) · [Manual control](scenarios/strategy_drive.txt) |
| Fly | [Flying the Cay 172](README.md#fly-the-cay-172) · [Model](assets_src/aircraft/CREDITS.md) | [Flight](scenarios/strategy_fly.txt) · [Cabin](scenarios/cay172_cabin.txt) |
| Fastback GT | [Driving the car](README.md#drive-the-fastback-gt) · [Model](assets_src/vehicles/CREDITS.md) | [Drive](scenarios/water_fastback.txt) |
| Rescue missions | [Last Light](README.md#last-light) · [Lifeline](README.md#lifeline) | [Last Light](tests/LastLightTests.cpp) · [Lifeline](tests/LifelineTests.cpp) |
| Water and weather | [Reflections and graphics](README.md#views-and-graphics) · [Foam and spray](devlog/2026-12-23.md#the-spray-at-the-bow) | [View from the air](scenarios/water_aerial.txt) · [Weather](scenarios/strategy_weather.txt) |
| Islands and vegetation | [Tern Spit](README.md#tern-spit) · [Seabed relief](README.md#seabed-design-rules) · [Planting](AGENTS.md#coastal-planting) | [Strand Key](scenarios/strategy_strand.txt) · [Groves](scenarios/water_groves.txt) |
| Large charts | [Scale and island streaming](README.md#large-chart-experiments) | [Crossing between areas](scenarios/strategy_crossing.txt) · [Horizon](scenarios/strategy_horizon.txt) |

## Development

- **Building** · [macOS](README.md#play-on-macos) · [Windows](WINDOWS_TEST.md) · [iPhone](README.md#spatial-pages-on-iphone) · [CMake presets](CMakePresets.json)
- **Code** · [Game systems](src/sections/) · [Shaders](shaders/) · [Working with Quench](README.md#develop-the-game-and-engine-together)
- **Saltwind** · [Import rules](AGENTS.md#model-sourcing) · [Tools](tools/assets/) · [Exports](assets_src/) · [Boats](assets_src/vessels/CREDITS.md) · [Vegetation](assets_src/vegetation/CREDITS.md) · [Materials](assets_src/materials/CREDITS.md)
- **Checks** · [Tests](tests/) · [Game scenarios](scenarios/) · [Status after the move to Quench 0.35.0](devlog/2026-12-23.md#quench-0350-1145)
- **Performance** · [Fleet and shoreline](README.md#measuring-fleet-and-shoreline-costs) · [Geometry streaming](README.md#measuring-page-streaming) · [Benchmark scenarios](scenarios/bench/)
- **Video** · [Filming the demo and the promo](studio/README.md) · [Filming results](devlog/2026-12-23.md#the-films-once-more-1130)

## History

[Development log](devlog/) · [Changes in 0.32.0](docs/releases/v0.32.0.md) · [All releases](docs/releases/)
