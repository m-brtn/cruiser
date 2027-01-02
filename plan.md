# Cruiser: Saltbay project plan

[Game title and naming rules](AGENTS.md#game-title)

[Tasks](#tasks) · [Areas](#areas) · [Development](#development) · [History](#history)

## Tasks

**Keep the project rules current.** After building a feature such as the weather effects, the wipers
or the outboard tilt, update [AGENTS.md](AGENTS.md). Before closing the task, describe what the feature requires
of new and updated models and how to check it in the game.

### Up next

- [ ] **Outboard sounds and cooling alarm.**
  - [x] Play the approved Saltwind pumps and propeller splashes on Angler and Bowrider. A release along the way and
    the strain against a stop have different endings.
  - [x] Create and approve the Raised and Lowered sounds in Saltwind. All four outboards have Start, looping
    Idle and a short Stop with the exhaust above and below water, 24 clips in all.
  - [x] Connect the [three installed profiles](#later) to Bowrider, Angler and Squall 33.
  - [ ] Source a recording of the cooling water alarm and play the buzzer when the warning comes on.

  [How the tilt works](README.md#raise-the-outboards) · [Its motion](src/sections/OutboardTilt.h) · [Its sound](src/sections/OutboardSound.h)

- [ ] **Finish the main menu.** Try the black menu and the live studio in the game.
  - [x] **Choose a craft and a departure.** Keep Start above Select Boat and Select Scene on desktop.
  - [x] **Fit the menu to a phone.** Group the two selectors and keep Start and Settings
    on the home page. Put Back and Customize at the top of each picker. Browse at the bottom.
    Pinch to zoom the chart. [Phone controls](README.md#main-menu) · [Portrait](scenarios/menu_touch.txt) · [Landscape](scenarios/menu_touch_landscape.txt)
  - [x] **Choose the departure.** Pick open water on the relief map or chart and start in one craft.
    Keep the yard and its boats in place.
  - [x] **Float the craft in the studio.** Use the night lights at berth, animate the selection and close
    the progress bar before the squares turn.
  - [x] **Share the studio water and navigation.** Keep [one view of the water](scenarios/menu_pool.txt)
    on Home and Select Boat. Hold the camera on Home while the water moves. Show the selected craft
    in place and pause its camera track on Back. [Travel to Settings](scenarios/menu_transition.txt)
    across the pool and let the player turn back partway.
    Switch boats directly. Ease only pitch and distance about the new opening shot's fixed target.
    Keep the studio water empty in Settings. Show a full-screen map in Select Scene.
    Change maps with the arrows and keep the view steady on hover.
  - [x] **Group Settings and Quit at the bottom left on desktop.** Open graphics over the water. Light the focused button
    in place and shorten the mouse cue. Keep keyboard and gamepad cues at their usual volume.
  - [x] **Centre the departure.** Use a clear starting point in each scene. Put the zoom and layer buttons on the
    right and give controllers a guide below the map.
  - [x] **Keep settings navigation on the left on desktop and below the list on phones.** Use mint for Start
    and loading and pink for Quit.
  - [x] **Start from Home.** Keep Back at the top left on inner pages. Retain the craft, finish,
    conditions and chart marker on return. Centre the labels by the height of the capitals.
  - [x] **Choose a finish in the studio.** Include Angler, move to a steady view in Customize and carry each
    craft's paint into Free cruise. Show texture samples in wide windows.
  - [x] **Choose the conditions on the chart.** Select one of five presets by its symbol.
    Keep the marker and zoom while changing the time, sky and sea state.
  - [x] **Preview the departure weather.** Open Conditions over a live sea with the selected
    sky, waves and time of day. Hold the horizon steady while the sun, moon and weather change.
    Keep the studio lighting on the other pages.
  - [x] **Calibrate HDR in Settings.** Compare paper white with the chosen peak brightness.
    Keep the setting through departure and adapt to the display's available range.
    [HDR output](README.md#hdr-output) · [Calibration check](scenarios/menu_hdr.txt)
  - [x] **Share the buttons with the [pause menu](README.md#pause-menu).** Keep Resume, Graphics,
    Debug and Main Menu on the first page. Scroll longer lists and put scene and craft controls
    in Debug. [Return to the studio](scenarios/menu_return.txt) and start another trip.
  - [ ] **Check the full menu on a phone, with a real gamepad and on an HDR display.**
    [Cold launch with HDR Auto and departure](devlog/2026-12-29.md#iphone-menu-startup) passed on iPhone.
    Try pinch and pan by hand and check the calibration pattern by eye.
  - [ ] **Profile memory warnings on iPhone during departure.** Measure the peak while warming the first frames.

  [How it works](README.md#main-menu) · [Studio checks](devlog/2026-12-28.md#the-menu-studio)

- [ ] **Check the [Free cruise HUD](README.md#free-cruise-hud) on a phone and with a gamepad.**
  - [x] Fit Full, Compact and Minimal to the boats, Fastback GT and Cay 172. Put fitted equipment in
    Systems and show actual depth and helm position on boats. Fuel use is outside the simulation.
  - [x] Keep the small chart and radar live. Pause on the full-screen map, share Relief, Chart and Layers
    with Select Scene and let the player set and clear a waypoint. Separate boat labels from the waypoint in HUD view.
  - [ ] Try steering and changing power together on a phone in portrait and landscape. Open Systems,
    sound the horn and switch camera through Quick actions. Check chart controls by hand and zoom without sounding
    the horn on a gamepad.

  [Navigation](scenarios/water_hud_navigation.txt) · [Touch controls](scenarios/water_hud_touch.txt) · [HUD rules](AGENTS.md#free-cruise-hud)

- [ ] **Finish the comparison of textures by distance.** The large test on Quench's side is done.
  - [ ] **Compare whole and fitted maps** (`set texture_fit off|on`) at the helm of every boat and aircraft that has
    not been compared yet, in Drive, in Strategy and in the town.
  - [x] [Compare the deck, cabin sole and controls on Gale 38 at a fixed camera and time](devlog/2026-12-29.md#pilot).
  - [ ] **Measure memory and time while the game loads.**

  [What has been compared](devlog/2026-12-24.md) · [Rules per texture](src/sections/TextureSizes.h)

- [ ] **Bring the whole fleet, Last Light and Strategy to the great bay.** The high island with the islands at its entrance is
  the scene the game starts in since 0.33.0. The rest is in the home lagoon, and the menu starts the game again to get
  there.

  [The great bay](README.md#great-bay) · [Nine views](scenarios/isles_bay.txt) · [What was measured and what is open](devlog/2026-12-26.md)

- [ ] **Keep the waves on Performance.** Reported by the maintainer: when Graphics goes down to Performance, waves disappear from the
  sea, and that changes the game, in a storm for example. A preset may take detail off the water. The sea that a
  boat has to cross stays the same on all of them.
  - [ ] **Find out what gets lost.** Performance sets **Water** to Low, and phones start with it. In Quench that means a quarter
    of Medium's waves in each cascade and a mesh twice as coarse, without caustics or the scene's reflection. The hulls
    ride on waves of their own (`m_waves` in `WaterSection.cpp`), the same at every level. So the picture and the motion of the boat may
    disagree, which has not been checked yet. Film one storm on Low, Medium and High from the wheel, from chase
    and from the air, and compare the height of the sea beside the hull with what the hull rides on.
  - [ ] **Show every wave that moves a boat at every level.** Height, length and steepness stay. Save on ripples, foam,
    reflections and the far water instead. If Low cannot draw them, the change belongs in Quench.
  - [ ] **Check it in the game.** The same run into a storm on all three presets: when a crest can be seen coming, hard landings, water over the bow,
    the surf and the lee of the moles. Measure the frame on Performance before and after, on a phone too.

  [Presets](src/sections/CruiserMenu.h) · [Water levels in Quench](https://github.com/m-brtn/Quench/blob/main/docs/water.md#quality-levels-and-fallbacks)

- [x] **Cay 172 in rough air.** The [wingtips](src/sections/CayWings.h) flex under load and
  respond separately to gusts. Turbulence rocks the plane and [rattles the cabin](src/sections/CayAirframeSound.h).
  Thin [trails](scenarios/isles_cay_wings.txt) form in damp air or a firm pull in clear air.

### Boat materials and bump mapping

For every new or refined boat below, check the
[materials and bump mapping](README.md#marine-materials-and-build-size). Use the
[Saltwind finishes and normal maps](assets_src/materials/CREDITS.md#shared-marine-finishes)
to match the roughness, grain direction and scale of each surface to real-world references.
Inspect the hull, deck, upholstery, controls, sails and rubber where fitted. Check for
stretched textures, visible seams and excessive relief under low-angle light, both
[up close](scenarios/water_materials.txt) and through all four detail levels.

### Boat model refinements

Refine these boats in Saltwind. Prepare the glass and any fitted wipers
[while working on each model](AGENTS.md#preparing-boats-for-rain-and-wipers).
Leave Thunder unchanged. It is a test boat.

- [ ] **Mistral (Sloop 22)** — refine the hull, deck fittings, rigging and cockpit instruments.
  [Sailing controls](README.md#jet-propulsion-and-sailing) · [Rig checks](scenarios/water_rig.txt)
- [ ] **Moana (Tiki 26)** — refine both hulls, the connecting deck, rigging and linked tillers.
  [Twin tillers](README.md#jet-propulsion-and-sailing) · [Sailing rig](src/sections/SailRig.h)
- [x] **[Ternwick Gale 38](README.md#ternwick-gale-38)** — rebuild the hull, wheelhouse and flybridge with two working helms.
  [Four views](scenarios/water_pilot_views.txt) · [Instruments](scenarios/water_pilot_console.txt) ·
  [Twin shafts](scenarios/water_pilot_diesel.txt) · [Cabin in a sea](scenarios/isles_pilot.txt)
  - [x] Use Ternwick Marine as the builder, Gale 38 as the model and PORT on the wheelhouse.
    Keep the catalog IDs and saved selections. Check the [selector and hull markings](scenarios/menu_pilot.txt).

For each boat, [check real-world references](AGENTS.md#modeling-references), refresh the
[Saltwind exports](assets_src/vessels/CREDITS.md) and verify all four detail levels and
[both onboard views at each helm](AGENTS.md#onboard-cameras) in the game.

### New boat types

- [ ] **Heavy four-engine speedboat.** Add a new high-speed boat with four engines.
  Check how its mass affects acceleration, turning and stopping at speed.
- [x] **Twin-engine rigid inflatable boat (RIB).** [Squall 33](README.md#squall-33) with two Saltwind 400
  outboards, a working anchor and a searchlight, and [water and wipers on her glass](README.md#water-on-the-windscreen).

Build new models in [Saltwind](AGENTS.md#model-sourcing) using [real-world references](AGENTS.md#modeling-references).
Prepare each for [rain and wipers](AGENTS.md#preparing-boats-for-rain-and-wipers) before export and take her through the
[boat-water skill](.agents/skills/boat-water/SKILL.md). A new boat can sail with the shared drops before she gets running water.
Verify [both onboard views](AGENTS.md#onboard-cameras) and check that each engine has
its own [matching tachometer and sound source](AGENTS.md#multi-engine-helms).
Follow the rules for [propulsion and running trim](AGENTS.md#propulsion-and-running-trim-on-a-new-boat)
and [ignition and idle water](AGENTS.md#ignition-and-water-at-idle). Take her through the
[running-trim skill](.agents/skills/running-trim/SKILL.md) and the [boat-wind skill](.agents/skills/boat-wind/SKILL.md). Allow for all four
drives on the speedboat when sizing per-engine state and effects.

### Later

- [ ] **Anchors for the rest of the fleet.** Only Squall 33 has [working ground tackle](README.md#squall-33). Give the other
  boats the gear that suits each of them. [What was found on Gale 38 and in the models](devlog/2026-12-29.md#anchors-for-the-fleet)
  - [ ] **Separate the gear from Squall 33.** Keep the physics in [GroundTackle.h](src/sections/GroundTackle.h) and move the
    anchor, chain, rope, places on the bow and way of handling into a table per boat. [AnchorGear.h](src/sections/AnchorGear.h)
    now holds her chute and windlass as constants. Check what becomes of an anchor that is down
    when the player changes boats. Squall 33 has to behave as before.
  - [ ] **Add anchoring by hand.** A short chain and a rope go over a roller or fairlead to a cleat or bitt. The crew lowers
    the anchor, pays out, makes fast and hauls in. The rope stretches and is lighter in water than chain. No windlass sound.
    Agree with the maintainer how to show the work, since there is no crew on deck.
  - [ ] **Gale 38 first.** Her prototype shows a bitt and a flush foredeck hatch, with no roller, windlass or anchor in sight.
    Proposal: an anchor of about 20 kg, chain and rope stowed below that hatch, handled by hand and made fast to the bitt.
    Find out how the line passes the bow fender without chafing. Look for photographs of the open hatch or ask the yard.
    Keep the foredeck clear for the pilots.
  - [ ] **Angler and Sport Cruiser.** Both have a bow roller. Check the makers' manuals of comparable boats for a windlass,
    then add the anchor, the rode and its locker.
  - [ ] **Bowrider and Jet 190.** Both have a lid over an anchor locker. Give the lid its hinge and stow a light anchor
    with a short chain and rope inside.
  - [ ] **Sloop 22 and Tiki 26.** Fit the gear during their [model refinement](#boat-model-refinements). On the catamaran
    check a bridle between the bows.
  - [ ] **Motor Yacht.** Find the arrangement for a 40 m yacht: anchors in hull pockets, heavy chain and a windlass each.
    Her chain needs links and a depth limit of her own.
  - **Leave out Thunder and Spark 90.** One is a test boat, the other a jet ski.

  Build each set in Saltwind from [real references](AGENTS.md#modeling-references) at all four levels, with the joints that the
  game moves. Keep X, D-pad left and **Systems → Anchor** for all boats.
  Check every boat in calm water, in wind and in a sea: letting go, lying to the anchor, dragging, hauling in, a change of boat
  and the anchor light. New sounds need [approval](AGENTS.md#sound-approval). Extend `anchor_gear` and `water_anchor`.

- [ ] **Finish the [boat horns](README.md#boat-horns).** Ten boats have a working horn in Free cruise.
  Spark 90 is a jet ski and goes without.
  - [x] Import the approved [Saltwind generator and profiles](assets_src/sounds/CREDITS.md#marine-horns) unchanged.
    Hold J, D-pad down or **Systems → Horn**. Allow another press during release. Stop on pause or a change of craft.
  - [ ] **Check each installation against makers' manuals.** Compare pitch and loudness for the boat's length with
    [COLREGS Annex III](https://www.ecfr.gov/current/title-33/chapter-I/subchapter-E/part-86).
    Any change of sound needs [approval](AGENTS.md#sound-approval).
  - [x] **Let the horn sound through the scene.** It leaves the trumpet and comes back from the water, the boat, the ships at
    anchor, the yard and the shores. [How it works](README.md#boat-horns)
  - [ ] **Find or fit it on the model.** Saltwind has trumpets on Sport Cruiser, Gale 38, Angler and Squall 33. Fit one on Bowrider,
    Jet 190, the motor yacht and Thunder and give the two sailing boats a gas horn to hold. Add the button at each helm, then replace
    the estimated places in `MarineHorn::mount`.
  - [ ] **Listen** to a tap, a long blast and quick repeats from both views at each helm, from chase and from another boat.
    Later, traffic could answer or give the signals of COLREGS Rule 34 when it turns or goes astern.
  - [ ] **A tanker's horn.** The maintainer approved the voice from two clips, 250 m off and 1.4 km across Great Bay. There is no
    tanker in the game yet. Add the voice to Saltwind's horn bench when one is built, and send it through the same `HornField.h`:
    `{Air, 90, 0, 288, 640, .92f, 1.06f, 1.7f, 640.f, .068f, .212f, 2207431951u}`, the whistle 38 m over the water and 3.4 times
    the gain of a boat's horn. The 90 Hz are those of [Supertyfon MKT 150/90](https://stahl-tranberg.com/?p=6405) for ships of 200 m and more.

  [Profile checks](tests/MarineHornTests.cpp) · [Playback](scenarios/water_horn.txt) · [Horn rules](AGENTS.md#boat-horns)

- [ ] **Extra Gale 38 liveries.** Keep the current Signal Red hull, matching upper helm,
  white wheelhouse and green aft pillars as the factory finish. Add optional schemes inspired by
  the launch photographs in [Safehaven Marine's builder's perspective](https://www.safehavenmarine.com/a-builders-perspective),
  including the green deck edge on red and the orange wheelhouse over a black hull.
  Keep the Ternwick mark, model name and PORT on each finish. Check both sides in
  Select Boat and at sea, and keep the five existing choices in their current order.
- [ ] **Echo sounder.** Add a shared instrument for boats with a transducer. Record depth under
  the transducer over time and draw a scrolling bottom trace. Keep the existing navigation chart
  and depth readout available. Check shoals, deep water and loss of bottom at both Gale 38 helms.
  [Chart survey](src/sections/SoundingGrid.h) · [Bridge displays](src/sections/BridgeDisplay.h)

- [ ] **Wind on the boats.** [How it works](README.md#wind-on-the-boats) · [Rules](AGENTS.md#wind-on-the-hulls)
  - [x] Give every hull a wind load of her own. Squall 33 swings and sheers at her anchor, and with **Boat drift** the wind
    carries every boat.
  - [x] Let the boats that the player leaves at anchor swing too, clear of the shore, the piers and each other.
  - [ ] Let the boats that lie at anchor from the start swing as well: the home berths and the far anchorages. They lie 20 m
    apart, so give them more room first. The same [model](src/sections/AtAnchor.h) serves traffic at anchor.
  - [ ] Let the wind shift slowly, so that boats at anchor go round. Agree with the maintainer how far and how often. Check what follows
    the wind: waves, foam, clouds, showers, flags and sails.

- [ ] **Take the name South Keys out of the game.** The islands stay where they are and are now simply the islands at the
  entrance of Great Bay. The name is still on the chart (`src/MenuChart.cpp`), in `src/sections/Harbour.h`, in a comment in
  `WaterSection.cpp` and in [README.md](README.md#great-bay), [AGENTS.md](AGENTS.md#clouds-and-weather) and
  [isles_keys](scenarios/isles_keys.txt). Afterwards run `menu_map` and `menu_archipelago`.

- [ ] **Local currents and winds.** Set the direction and speed of currents and wind by
  location within each scene. Sample both at the craft's position as it moves.
  - [ ] Add independent **Currents** and **Wind** layers to the chart. Show direction
    and speed from the same fields used in the simulation.

- [ ] **Game-controlled boat traffic.** Ships sail through Great Bay by themselves. Players cannot take the helm
  or issue orders to them, and no ship gives way to the player.
  - [ ] Build the [test version](#traffic-in-great-bay) with one excursion catamaran and two ferries on fixed routes.
  - [ ] Let the ships berth once the bay has its [port](#the-port-and-its-town).
  - [ ] Then add smaller boats and other scenes. Take only boats with a closed cabin, since the game has no people on deck.
  - [x] Place the first two [Saltwind traffic models](assets_src/vessels/CREDITS.md#traffic-ships)
    at [fixed anchorages off the yard](scenarios/isles_traffic.txt).
  - [x] Use [Saltwind models](AGENTS.md#model-sourcing) with less detail than the
    playable boats. The [large ships](README.md#large-ships) stay out of the boat selector and the player’s fleet.
    Up close the catamaran has some 28,000 triangles and a ferry 60,000. The six boats with running water have 200,000 to 850,000.
  - [ ] Keep bow waves, wakes and visible spray. Follow each hull’s speed, turns and
    contact with the waves. Extend the visible bursts on [hard landings](AGENTS.md#hard-landings)
    to traffic. Keep spray external. Skip the simulation of spray landing on the
    windows, hull or deck of traffic boats, including droplets, runoff and wiper clearing.
  - [ ] Check crossings, head-on encounters and overtaking between the ships and with the player.
    Compare wakes and spray up close and at a distance in calm and rough water.
    Measure frame time as traffic increases.

- [x] **Squall 33's roof hatch.** Play the approved [Saltwind recordings](assets_src/sounds/CREDITS.md#squall-33-roof-hatch)
  from the moving lid. Check both directions, a pause and a reversal with [water_hatch_sound](scenarios/water_hatch_sound.txt).
- [x] **Sounds for Squall 33's windlass and chain.** Play the [approved recordings](assets_src/sounds/CREDITS.md#squall-33-windlass-and-chain)
  at the bow. Check the drive, chain and stops with `windlass_sound` and [water_anchor_sound](scenarios/water_anchor_sound.txt).
- [x] **Integrate the approved Saltwind outboard sounds.**
  - [x] Bowrider's single 200 hp I4 uses the [approved clips and RPM bench](assets_src/sounds/CREDITS.md#bowrider-200-hp-inline-four).
    Play Start and Stop once each. Keep the same starter and the existing starting conditions.
    Blend the Raised and Lowered takes as the outlet crosses the surface. Loop each Idle at its own length.
  - [x] The [Bowrider generator](src/sections/OutboardMotorSound.h) follows the tachometer crank, load and propeller
    shaft separately from the catch onward. Check 760 to 5500 rpm, the return to idle, the hull response
    and the handoffs with `bowrider_sound` and [water_bowrider_sound](scenarios/water_bowrider_sound.txt).
    [Record a run from the helm](README.md#listen-to-bowrider) at the speeds the boat makes in calm water.
  - [x] Review Bowrider by ear. Keep the raised idle and the transition through the surface.
    With a raised propeller fully clear, keep its engine at idle in either gear.
  - [x] Give Angler's three 115 hp I4s and Squall 33's two 400 hp V8s one spatial source per engine.
    Check both banks at idle, on restart, under load and when leaving the helm in
    [water_bank_sound](scenarios/water_bank_sound.txt). Keep Squall's approved 700 rpm idle at recorded speed.
  - [x] Match Bowrider's 5500 rpm target to her measured planing speed in calm water. Check both the
    crank and the firing frequency after 15 seconds at full throttle.
  - Keep the approved 200 hp V6 clips and RPM bench in Saltwind for a future boat.

  [Engine speeds](src/sections/EngineRevs.h) · [Ignition](scenarios/water_ignition.txt) · [Three engines](scenarios/water_triple.txt)

- [ ] **Switches for the lamps.** At night every lamp of a boat burns by itself, the docking lights at any speed too.
  Give the crew their own switches: navigation lights, docking lights, lamps under water and the light in the cabin. Navigation
  lights keep to the rules of the road. Add the switches to Systems and the gamepad and keep the settings through a change
  of boat. Squall 33 and Gale 38 already have **Systems → Searchlight**.
  Keep instrument power separate so a radio can be read with the cabin lamps off.

  [Rules today](src/sections/BoatLamps.h) · [Lamps](AGENTS.md#lamps) · [Checks](scenarios/water_lamps.txt)

- [x] **Light the fixed displays whenever the crew is aboard.** The VHF sets, stereos and voltage
  display stay readable in shade and after dark. The LCD background and the lit symbols on dark
  displays dim with the live instruments. See [the fleet check](scenarios/water_displays.txt).

- [ ] **Beach and lift ranges for Sport Cruiser's stern drives.** Today the legs stop at +6°, the end of the running
  range. [Volvo Penta's D4 manual](https://www.manualslib.com/manual/945581/Volvo-Penta-D4.html?page=60) has two more.
  - [ ] Check in Saltwind how far the legs can come up before they meet the transom, the swim platform and each other, with
    the wheel amidships and hard over, at all four levels. Set the upper stop from that and from the manual.
  - [ ] **Beach**, +6° to +30°: shallow water at 1500 rpm at most, with the intakes under water.
  - [ ] **Lift**, above +30°: for the mooring. The engines do not start there, and it is not for use while they run.
  - [ ] Show the ranges as Volvo's instrument does, with the signed angle: TRIM, BEACH with an orange lamp, then a red lamp.
  - [ ] Carry the thrust, wash, pumps and cooling water through the new range. Extend `water_trim` and `water_express`.

  [Trim today](README.md#trim-and-heel-under-way) · [The legs](src/sections/TwinDrive.h) · [Rules](AGENTS.md#propulsion-and-running-trim-on-a-new-boat)

- [x] **Rework the background wave splashes.** At rest and in chop each side follows the local water.
  The lap fades with speed. Hull and float strikes, breaking spray and falling water follow each entry.
  The steady rush and the separate tilt splashes remain.

  [Listen to the water](README.md#listen-to-the-water) · [Contact](src/sections/WaveContact.h) · [Sound rules](AGENTS.md#water-against-the-hull)

- [ ] **The sound of rain and spray.**
  - [ ] Give rain on the windscreen, hard roof, canvas and deck distinct sounds. Follow the
    local rainfall and the shelter over each surface as the roof or hatch opens.
  - [ ] Let rain patter on the sea around the boat and on nearby surfaces such as the planks
    of a pier. Sample [passing showers](README.md#passing-showers) where the rain lands.
    At a berth the pier should be audible on its own side. As the boat pulls away, its sound
    should recede while the rain on the sea continues.
  - [ ] Play the sound of spray landing aboard even in clear weather. Match the timing,
    position and weight of each splash to the water hitting the glass, roof or deck.
    Keep it distinct from the hull strike and the [spray falling back into the sea](README.md#listen-to-the-water).
  - [ ] [Preview each sound in chat for approval](AGENTS.md#sound-approval) before adding it
    to Saltwind. Listen from an open helm, inside the cabin and from chase in drizzle,
    a downpour and a shower passing over the pier and the boat in turn.

- [ ] **Rain, runoff and working wipers across the fleet.** Squall 33, Angler, Sport Cruiser and Gale 38 have the running water, the wet view and the wipers,
  Jet 190 and Bowrider the water without wipers, which goes with [the gate in their windscreens](README.md#water-on-the-windscreen).
  Cay 172 has [the water without wipers](README.md#water-on-the-windscreen), blown off by the slipstream.
  Bring them to the other boats one at a time, each with the [boat-water skill](.agents/skills/boat-water/SKILL.md) and a table in
  [`BoatGlass.h`](src/sections/BoatGlass.h). Drops stand on every boat in rain.

  - [ ] **Record the view from the wheel.** Match real footage of a marine windscreen in drizzle, heavy rain
    and spray, at rest and under way. Compare the same angles from inside and outside, by day and against
    harbour lights at night. Keep a dry view and a wet view at 1080p for comparison. Measure frame time and
    memory before adding the simulation.
    The [Sport Cruiser spray trial](scenarios/isles_glass_surge.txt) repeats two blows at the helm.
  - [x] **Break up bow spray across the six windscreens.** Compare the [four patterns](README.md#windscreen-spray-trials)
    on both sides and use the broken fan on Sport Cruiser, Squall 33, Angler, Gale 38, Jet 190 and Bowrider.
    Check the [change of boat, both helms and the gates](scenarios/water_glass_fleet.txt),
    [reverse the beam wind](scenarios/water_glass_crosswind.txt) and
    [cross Great Bay in a storm](scenarios/isles_glass_storm.txt).
  - [x] **Follow the water on each boat.** On six boats and the Cay 172 the water on [these panes](src/sections/BoatGlass.h) is followed
    in the frame of each. Rain, spray and seas arrive separately, by the rain at the boat, the wind against her, the angle of the pane and
    what shelters it. A gate takes its water along as it swings. What is left drains and dries.
  - [x] **Let drops move and merge.** [Small beads cling, larger ones](src/sections/WetPane.h) take in their neighbours and draw streams.
    Weight, heel, acceleration and the air along the glass pull at them. Water leaves over the lower edge and never crosses
    from one pane to the next.
  - [x] **See through wet glass.** [Drops and streams](shaders/wetglass.hlsl) bend the view behind them. They are drawn over the finished
    picture, by its depth, so the dash, the pillars and the blades stay sharp.
  - [x] **Carry runoff onto the hull and deck.** On the same six boats [water runs](README.md#water-on-the-boats) over paint and steel in winding
    threads. Teak and canvas darken, vinyl keeps flat drops, dials and cabins stay dry.
  - [x] [Let seas run over the sides, the deck and the house of Gale 38](devlog/2026-12-30.md#seas-over-gale-38).
  - [x] **Make the blades work.** Squall 33, Angler, Sport Cruiser and Gale 38 have wipers that work, each from
    [one motion](README.md#water-on-the-windscreen) for the picture and the clearing. No other boat of the fleet is fitted with them.
    [Dry strokes](scenarios/water_wiper_sound.txt) leave the glass clear. A wet track follows only the part of the blade that carries water.
  - [x] **Prepare the [wiper sounds](assets_src/sounds/CREDITS.md#windscreen-wipers).** All four boats share the approved motor and blade
    sounds for wet and dry glass, inside and outside.
  - [x] **Play the sounds in step with [the blades](src/sections/ScreenWipers.h).** [One source](src/sections/WiperSound.h)
    follows the blades on all four boats. [The checks](scenarios/water_wiper_sound.txt) cover both speeds, interval, parking,
    wet and dry glass, a change of view mid-stroke and the fall in volume with distance.
  - [ ] **Finish the wipers of Squall 33.** They run in the game and clear [the water on her glass](README.md#water-on-the-windscreen).
    - [ ] Let the roof visor shelter the upper edge of the glass.
    - [ ] Give the glass of the roof hatch the simulated water, and that of the sliding roof on Sport Cruiser. Both have the painted
      sheet of the hull.
    - [ ] Check arms and blades from afar at all four levels.
  - [ ] **Measure the cost across the fleet.** Keep detailed moving water close to the camera and blend into
    simpler wet finishes at a distance. Repeat the dry and wet measurements at the helm, in chase view and among
    moored boats. Watch all four detail levels change. Switch boats and come back. Each boat keeps its own
    water and wiper state, including boats that share a model.
  - [ ] **Add repeatable scenarios.** Extend [water_drops](scenarios/water_drops.txt) and the
    [storm sequence](scenarios/water.txt#L75-L90) through clearing skies. Add wet runs of the
    [parked copies](scenarios/water_gate_fleet.txt) and
    [sliding roof](scenarios/water_roof.txt). Compare water inside and outside the swept area before a
    stroke, immediately behind the blade and between strokes at different frame rates.
    - [x] [Wet runs of the opening gate](scenarios/water_open_screens.txt) on Jet 190 and Bowrider.
    - [ ] The same wet pane in a hard turn each way and with the throttle cut, drizzle beside a downpour, and wet paint, seams and
      seats in low sun. No devlog records a look at these.

- [ ] **Design the Saltwind office and its flag court.** Looking into the basin from the water,
  study the site on the right before choosing the footprint. Keep views over the berths and a
  clear route for the boat hoist. Take the maintainer's reference of a deep overhang, warm vertical
  siding and dark frames with wide, divided glazing. Check the [full-view sections](https://www.clopaydoor.com/blog/post/blog/2024/04/25/choosing-full-view-doors-that-complement-your-building-s-exterior)
  against an office storefront, with real reveals, interior shade, entry lights and reflections.
  Survey the four existing house flags on the quay and reuse their wind response.
  Check the pair at U = 57 m and U = 79 m on the north apron first. Frame the
  entrance and keep the crane and the route beside the basin clear.
  The old workshop and its forecourt are stored together in Saltwind for a future site.
  Give the flags outside the office tapered poles, halyards, fittings and seats in the paving.
  Study the [Aeolus elevation](https://zeusflagpoles.com/wp-content/uploads/2020/07/Aeolus-25I.pdf) and photographs of waterfront
  installations. Choose the flags, count and spacing with the building. Keep this independent
  of the boat flag controls.

- [ ] **Revisit the stock shelter and skip.** Study the rack for long sections under the lean-to,
  the tube stops, the skip's lifting points and the way scrap sits in it. Use the maintainer's
  close view of this corner as the starting point.

- [ ] **Add flags to the boats.** The player can choose a boat, put a flag on it and take it down.
  Check that changing the flag on one boat leaves the others alone.

  [Fleet](README.md#harbour-fleet) · [Boat models](assets_src/vessels/CREDITS.md) · [Rules for models](AGENTS.md#model-sourcing)

- [ ] **Plant the remaining keys of the archipelago.** The home lagoon and Saltwind yard now share
  [four Saltwind tufts](assets_src/strand/CREDITS.md). Keep the same [streaming and motion](src/sections/EelgrassStream.h)
  on the other keys. Compare photographs of real seagrass meadows with the result
  side by side. Plant meadows of different shape and density on the sheltered sand, thinning towards their edges,
  with bare sand, reef and boat channels left clear.
  Check the meadows from under the water, from the helm through clear water and from the plane.
  Compare frame time and the size of the browser demo before and after, since the demo ships this level.

  [Archipelago views](scenarios/isles.txt) · [Seabed design rules](README.md#seabed-design-rules) · [The website's demo](README.md#the-websites-demo) · [Modeling references](AGENTS.md#modeling-references)

- [ ] **Path tracing of the game's views.** Quench's path tracer meets the water, the lacquer, the haze and the woods, as a slow
  mean for stills and as a live frame through MetalFX.
  - [x] [Graphics → Path tracing](README.md#path-tracing) offers Off, Live and On pause where supported.
    Keep `set path_tracer 1` available for controlled comparisons. [Daybreak check](scenarios/isles_path_tracing.txt)
  - [ ] **What is still missing in it.** Whitecaps and storm foam, the slopes of the wake, lamps under water, the net of light
    from the waves on the hulls, the high clouds, and the pictures of far woods in the sea's mirror image.
  - [ ] **Speed.** On the M4 Pro at 1600 x 900 a live frame takes 125 ms, at half scale 53 ms.
  - [ ] **Metal and roughness in the ordinary frame.** One change in Quench's shader for all surfaces, no edits of materials.
    Compare it with the path traced stills and show it before it goes in.

  [Path tracer in Quench](https://github.com/m-brtn/Quench/blob/main/docs/render.md#path-tracer)

- [ ] **Motion blur.** Nothing blurs the whole frame today. Thunder softens the edges of the picture under boost, the propeller of the Cay 172
  spins into a disc, and rain and snow fall as streaks. A weak blur would help the films first, then Drive, fast flight and
  low frame rates.
  - [ ] **Blur along the motion that Quench already has** for its anti-aliasing: the camera's, and that of each moved instance. The pass
    belongs in Quench, after the temporal filter and before rain, particles and the water on the glass, which would otherwise be blurred
    twice. Set its strength as a shutter time, so that it looks alike at 30 and at 120 frames a second.
  - [ ] **Keep sharp what the eye rests on.** From the wheel the dash, the instruments and the boat herself stay clear, also when the
    driver looks round. The HUD and menus are never blurred. The boat may not bleed into the water behind her.
  - [ ] **Look at the water.** It carries the motion of the camera, not that of its waves, and spray and particles carry none. Check crests,
    wakes, the burst on a rock and rigging against the sky in motion, with and without MetalFX.
  - [ ] **A switch in Graphics**, off at first, and a setting of its own for the studio. Measure the frame with and without it.

  [Order of the frame](https://github.com/m-brtn/Quench/blob/main/docs/render.md#the-frame) · [Thunder's blur](src/sections/TurboBlur.h) · [Filming](studio/README.md)

- [ ] **Add an upscaler for every graphics card.** Before DLSS. Below 100 % render scale only the Mac rebuilds the picture
  from several frames (MetalFX). On Windows it is stretched, so the game starts at 100 % there and draws more pixels than
  the Mac does in a large window. The work is in Quench, on the base of AMD's FSR 3.1 upscaler, whose source is under the MIT
  licence, as that of the simpler FSR 2.2 is. FSR 4, with its neural network, comes as a library for binaries only.
  - [ ] **Measure first.** Frame time on the rented Windows machine at 100 % and 75 %, at the helm, on the beach, in the
    wood and from the air. If it hardly changes, the processor is the limit and this task can wait.
  - [ ] **Fill the place of the temporal upscaler.** The renderer already prepares the jittered frame, depth, motion and
    exposure for MetalFX. Run it on Direct3D 12 and Vulkan, and on Metal for a comparison with MetalFX.
  - [ ] **Look at it in motion.** Rigging, palms, spray, rain, the horizon and the instruments at the helm, at every render
    scale, beside the engine's own anti-aliasing at 100 %. Blended water and spray leave no motion of their own, so look for
    trails behind them.
  - [ ] **Set the default.** A large window on Windows starts at about as many pixels as a 1080p frame, as on the Mac.
    Keep the choice that a player saved.

  [Upscaling in Quench](https://github.com/m-brtn/Quench/blob/main/docs/render.md#upscaling) · [FSR 3.1](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/tree/main/Kits/FidelityFX/upscalers/fsr3) · [Its licence](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/blob/main/docs/license.md) · [FSR 2.2](https://github.com/GPUOpen-Effects/FidelityFX-FSR2) · [Play on Windows](README.md#play-on-windows)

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
  and the native backends of Quench's stage 15. Every other computer uses the upscaler above.

  [Ray queries on Windows](https://github.com/m-brtn/Quench/blob/main/docs/windows-ray-queries.md) · [Stage 15 of Quench](https://github.com/m-brtn/Quench/blob/main/docs/roadmap.md) · [Play on Windows](README.md#play-on-windows) · [NVIDIA's guides](https://github.com/NVIDIA-RTX/Streamline/tree/main/docs) · [DLSS licence](https://github.com/NVIDIA/DLSS/blob/main/LICENSE.txt)

### Traffic in Great Bay

The agreed design of the first, test version. It is for Free cruise in Great Bay only. Coordinates are in metres in the world of
the game: x to the east, z to the south. Depths and distances were measured on `great-bay.survey`, not yet in the game.

![Routes of the catamaran and the ferries](docs/concepts/great-bay-traffic.jpg)

#### What the maintainer decided

- No ship gives way to the player. The player has to reckon with them.
- An excursion catamaran sails the winding round that the maintainer drew on the map.
- The ferries come in from the sea, turn off the future port and leave the bay again. They sail off into the unknown, disappear and
  later come back.
- Until the port exists, nobody berths. The ships come up to it, turn and go.
- The port will stand on the headland in the middle of the north shore, with a small town beside it. [What is open there](#the-north-of-great-bay)
- In a collision the ship sails on. The player's boat is thrown aside and can capsize. There is no damage.
- The ships go round a boat that the player has left at anchor on their way, as they do round a shoal.
- The catamaran sails at a sightseeing speed. She speeds up on the long, dull crossings and slows down in the lagoons.
- In a storm no ship sails. All three stand close to the shore.

#### Ships

| Ship | Saltwind ID | Part | Speed of the prototype |
| --- | --- | --- | --- |
| Evenstar, Bay 24 | `bay-vesper` | Excursion round | [25 kn in service, 27 kn at most](https://www.incatcrowther.com/ships/ferries/tourist/ic11071/) |
| Red Narrows, Ro-Ro 67 | `ro-ro-crag` | First ferry | [10 kn](https://medialibrary.damen.com/m/4f4359a99312c27b/original/damen-ropax-ferry-6716-damen-product-sheet.pdf) |
| North Shoal, Ro-Ro 67 | `ro-ro-shoal` | Second ferry | 10 kn |

Bay 24 is 23.9 m long and 7.9 m wide and draws 0.85 m. Ro-Ro 67 is 67.0 m long and 16.3 m wide and draws 3.3 m.
Daybreak and Sound Runner stay [at anchor off the yard](scenarios/isles_traffic.txt), because several checks rely on them there.

#### Round of the catamaran

Off the port, round the tip of the headland, through the head of the east arm, round the big inner island by the south and out by the
middle passage. Then along the outside of the eastern islands, in by the east passage, along the inside of the islands at the entrance and
out past the lighthouse. A small loop off the south-west coast brings her back in, and between the yard and the two gull islets she returns to the port.

- The round is 23.0 km and takes about 69 minutes at the speeds below.
- The corners of the drawing are smoothed and the track is moved off the shallows, by 68 m at most.
- The least depth is 5.8 m. Water shallower than 1.65 m stays at least 61 m away.
- The tightest bend is the small loop, with a radius of 41 m at (−2074, −868). About 140 m of the round bend more tightly than 100 m.
  She has to slow down there.

The speeds are starting values to be tried in the game. Eight knots in the lagoons, the passages and off the port, 12 for sightseeing, and her
service speed of 25 where there is little to see. The time allows for 0.15 m/s² to gather and lose speed, which is an estimate.

| Stretch, km from the first point | Where | Speed |
| --- | --- | ---: |
| 0–0.4 | Off the port | 8 kn |
| 0.4–2.0 | Round the tip of the headland | 12 kn |
| 2.0–3.5 | Head of the east arm | 8 kn |
| 3.5–4.8 | Down the east shore | 12 kn |
| 4.8–6.6 | Round the big inner island | 8 kn |
| 6.6–9.3 | Across the bay | 25 kn |
| 9.3–10.6 | Middle passage | 8 kn |
| 10.6–12.1 | Outside the eastern islands | 25 kn |
| 12.1–16.2 | East passage and along the inside of the islands | 12 kn |
| 16.2–19.8 | Lighthouse passage, small loop and back | 8 kn |
| 19.8–21.3 | Past the yard and the gull islets | 12 kn |
| 21.3–22.4 | Up to the port | 25 kn |
| 22.4–23.0 | Off the port | 8 kn |

The track, closed, in the order in which she sails it. It lies within 12 m of the smoothed line:

```text
-596,-4619 -526,-4498 -437,-4275 -294,-4059 -162,-3973 -4,-3957 130,-3994 270,-4073 447,-4203 605,-4355 714,-4568
771,-4882 872,-5028 982,-5072 1101,-5062 1209,-5011 1325,-4902 1511,-4526 1758,-4240 1826,-4052 1850,-3894 1839,-3716
1777,-3569 1660,-3462 1453,-3341 1417,-3294 1408,-3215 1481,-2988 1472,-2889 1444,-2837 1337,-2748 1171,-2678
1012,-2668 814,-2692 605,-2762 481,-2825 70,-3203 -26,-3231 -146,-3231 -374,-3163 -518,-3026 -568,-2939 -604,-2825
-632,-2668 -629,-2568 -477,-2198 -401,-2058 -61,-1563 268,-1215 360,-1016 404,-821 461,-672 531,-575 625,-501 797,-451
976,-452 1244,-533 1652,-697 2188,-755 2284,-783 2369,-836 2437,-930 2425,-988 2382,-1055 1980,-1315 1708,-1685
1625,-1771 1445,-1858 1289,-1888 873,-1830 94,-1797 -580,-1707 -797,-1566 -995,-1316 -1249,-1091 -1697,-921 -1896,-826
-1994,-822 -2068,-850 -2053,-901 -1998,-922 -1582,-866 -1424,-881 -1010,-1121 -937,-1190 -879,-1294 -859,-1371
-855,-1591 -896,-1908 -1000,-2273 -1202,-2752 -1284,-2998 -1334,-3212 -1343,-3412 -1300,-3627 -1236,-3816 -955,-4229
-902,-4523 -864,-4615 -820,-4655 -743,-4672 -645,-4652
```

#### Way of the ferries

In by the buoyed passage beside the lighthouse, west of the middle of the bay to the turning area off the port, then down the middle of the
bay and out by the middle passage. With one way in and another way out the two ferries never meet head-on.

- Inside the survey the way is 11.1 km, which takes 36 minutes at 10 knots.
- The least depth is 11.8 m. Water shallower than 4.8 m stays at least 123 m away.
- The turning area lies round (−808, −4648). It is 18 m deep there and deep water reaches 221 m to every side. The line below turns with a
  radius of 86 m. That is little more than her length, so she turns slowly, or in a wider bend.

The survey ends at z = 640. The first and the last point only give the direction out at sea:

```text
-1500,3000 -1104,311 -970,-1502 -648,-3614 -646,-3750 -673,-3881 -867,-4337 -914,-4503 -899,-4666 -867,-4705
-812,-4722 -747,-4690 -703,-4611 -595,-4220 440,-1112 456,-979 455,-570 582,320 900,3000
```

#### How a ferry disappears

- She may go only when the player cannot see her, neither her hull by day nor her lights at night. If the player follows her, she sails on.
- She comes back from the sea in the same way: she appears where nobody can see it.
- Being far away is not enough on a clear day. By an estimate from `SeaLight.h` nearly half of her contrast is left 5.5 km off, where she is still
  about 4 pixels high at 1080p. At 12 km it is a fifth and 2 pixels. Measure this in the game in each weather, from the bay, from
  the open sea, from the air and zoomed in.
- An hourly round is too short: at 10 knots she would turn back 3.7 km beyond the survey. Start with 90 minutes per ferry, 45 minutes apart.
  Then she gets 8.3 km out, and a ferry is on the survey for about four minutes in five. If she is still visible there, make the round longer or lead
  her behind the outer coast of the island.

#### In a storm

This holds for the two weathers that `departure::stormy` names, Thunderstorm and Moonlit storm. The port has no piers yet, so the ships lie at
anchor under the shore, all three in the head of the west arm:

| Ship | Place | Depth | Room to the shallows | Open water to windward |
| --- | --- | ---: | ---: | ---: |
| Red Narrows | (−1960, −4440) | 15.6 m | 151 m | 270 m |
| North Shoal | (−1160, −5112) | 16.2 m | 151 m | 300 m |
| Evenstar | (−1576, −5064) | 6.4 m | 80 m | 140 m |

- The wind of these storms comes from 324° and the swell from 10° (`kStormCruiseSea`). The places lie behind the land for every direction between 309° and
  25°. They are at least 400 m apart and more than 500 m from the turning area. The room limits the chain: work out its length for each ship.
- The waves know this lee now ([Sheltered water](README.md#sheltered-water)). Of the storm's 3.25 m in the open bay 0.14 m are left at the places of Red Narrows and
  North Shoal and 0.10 m at that of Evenstar. Look at the ships there all the same.
- A ship at anchor shows her all-round white lights and swings to the wind on [AtAnchor.h](src/sections/AtAnchor.h).
- If the game starts in a storm, the ships already lie there. If a storm comes up, a ship on her way sails to her place and anchors. A ferry out of sight
  stays away until it is over. Afterwards each ship weighs anchor and goes on with her round. No ship jumps while the player can see her.
- When the port is built, the ships lie alongside instead.

#### Rules of the way

- The ships hold a steady course and change their speed gradually, so that the player can judge them.
- The catamaran gives way to the ferries. She slows down before the crossing and goes astern of the ferry. She decides this minutes ahead: the ferry
  covers only 27 m in the 5.25 s for which [StrategyTraffic.h](src/sections/StrategyTraffic.h) looks ahead.
- The two routes cross in eight places. Three are by the lighthouse, where the passage is narrow, at (−1004, −1126), (−989, −1323) and (−904, −1943).
  Two are off the port at (−910, −4483) and (−732, −4671). The others are in the middle passage at (446, −705) and in the bay at (217, −1804)
  and (−255, −3208).
- `StrategyTraffic.h` gives a player at the wheel the right of way and holds three boats at most. These ships need the opposite rule,
  so do not take it over as it is.

#### Work for the test version

- [x] **Import the ships.** The three sisters with all four levels, their lettering and lamps. [One importer](README.md#large-ships) takes any number of packs, and sisters share their meshes.
- [ ] **Move them.** [Ships](src/sections/Ships.h) already carries a ship from her pose alone, and `set ship_speed` lets one run straight on. Still missing: steering, way and drift. Keep the routes in
  one place with a timetable. Try the plane model of [AtAnchor.h](src/sections/AtAnchor.h) with
  `BoatDynamics` and `HullWind` on these two hulls first. Heave, pitch and roll come from the waves. Far from the camera the place on the
  timetable is enough.
- [x] **Running lights.** Sidelights, masthead lights and stern light with their sectors, switched by the state of the ship. Under way the anchor lights are off.
  Follow [the rules for distant lights](AGENTS.md#distant-lights-on-buildings-and-ships).
- [ ] **Collisions.** The player's boat takes the whole blow and the ship keeps her course.
  - [x] The contact boxes move with the hull and carry its speed. [A ship that casts off](scenarios/isles_ship_contacts.txt) pushes the boat
    across her bow aside at 5 knots.
  - [ ] Try it at 10 and 25 knots from ahead, abeam and astern, also whether the boat capsizes.
- [ ] **Wakes.** While a second hull moves anywhere, Quench no longer keeps its wake map with the player's boat (`simulateWakes` in
  `src/render/Water.cpp`). The boat would lose part of her own wake because of a ferry across the bay. Change Quench so that the game names the hull to
  follow. At the least hand over the wake of a ship only when it is near enough to be seen. The map is 128 m wide, so check how much of a
  ferry's wake fits.
- [x] **Chart, radar and labels.** They show the ships where they are, with their names and as long as they are.
- [ ] **Departure and change of boat.** `clearDeparture` knows only the anchored ships. Do not let the player start in the path of a moving one.
- [ ] **A switch for scenarios.** Turn the traffic off, or set it to a given minute. The existing scenarios and benchmarks of the bay have to stay
  repeatable.

Check from a small boat, from a quay, from the air and across the bay, by day, at night and in mist: every crossing, both passages, the turn off the
port, a collision from ahead, abeam and astern, a boat left at anchor on each route, and a ferry followed out to sea. Let a storm come up with the ships
on their way, and let it pass. Compare the player's own wake with and without
traffic. Measure the frame with all three ships in view and with none.

#### After the test version

- [ ] Let the wake of a passing ship rock the player's boat. Today wakes do not lift floating bodies.
- [ ] Horns: five short blasts when the player comes too close, as in COLREGS Rule 34. Saltwind has proposed voices for both ships
  (`bay-24` and `ro-ro`). They need [approval](AGENTS.md#sound-approval).
- [ ] Engine sound. Saltwind has none for these ships yet. It needs recordings and approval too.

#### The port and its town

The [port](README.md#port-of-great-bay) lies on the west foot of the headland: a cargo quay with room for two ships, a berth for a liner, two
ferry slips, a pier for small boats and the first streets behind them. There is no room for a larger town. That one waits for
[the land there](#the-north-of-great-bay). Until ships berth, the test version of the traffic uses the routes above.

- [x] **Carry the port in the game.** The plan from Saltwind, the ground, the charts and depths, contacts, mooring of the player's boat, lamps, distant
  views and the import of the models.
- [x] **Install the models** of Saltwind with their plan.
- [ ] **Look at each family** from a boat, from the quay, from the air and across the bay, by day, at night and in rain.
- [x] **Measure the frame** at the port and the yard on a quiet machine, beside the game without the port.
- [ ] **Cheaper lamps at night.** By day the port costs 2 ms at most. At night the quay and the town take 13 ms more than the dark wood did, and the middle of the bay 9 ms.
- [x] **Lights that flash**, on the quay heads and the dolphins of the liner. The aviation lights of the cranes burn steadily.
- [x] **Glass to look through**, in the buildings and the vehicles of the port.
- [x] **Plants of the plan**, in planters and along the fences.
- [x] **More than one place from a plan.** The code takes the breakwaters of the yard as a second one.
- [x] **Install the harbour of the yard**, with its flashing heads, the guest landing and the new entrance in `isles_yard_mooring`.
- [x] **No open line from the sea to the piers of the yard.** The main arm runs on past the short one and round its head. At most a tenth of the waves reaches a berth, from
  whatever side they come. The edge of the flat beside the new head is dredged for the turn.
- [ ] **Voyage to the yard.** `isles_yard_voyage` still takes the old approach, which the main arm crosses. Lead it round the red light and north through the mouth, as `isles_lee` goes.
- [ ] **Ways that do not go through:** from the boat shed to the foot of the slip, behind the water tank to its ladder, and down to the boats at the west end of
  the public road.
- [x] **Ships at the berths.** [Every large ship](README.md#large-ships) is a vessel that lies at a berth of the plan, with lines, lamps and what stands on the quay for her.
- [x] **Install the coasters** from Saltwind with their berths: the coaster, the crane barge, the landing craft and the pilot launch, each in two names.
- [x] **Berths for the fishing boats.** Four decked boats at the small pier, five pirogues beside them and at the old jetty.
- [ ] **Boats at buoys.** A line of a ship starts at a bollard, a cleat or the chocks of another ship. Let her lie at a buoy too, swinging with the wind.
- [ ] **Bitts of the ships.** No pack names them, so the eyes of a tug's lines lie half a metre behind the chocks of the ship beside her.
- [ ] **Gear that works.** Cranes, ramps, bow doors and launches have joints in Saltwind's packs. In the game they stand in one place for each state.
  Only the ramp of a landing craft follows the landing, without its wires.
- [ ] **Spray against a wall.** Rain, spray and the water off a bow pass through quays and ships.
- [x] **Calm water in the harbours.** The sea has a [lee](README.md#sheltered-water) behind land, islands and moles.
- [x] **Barriers of the installed plans.** The yard's harbour and the port bring their `barrier` rows from Saltwind.
- [x] **Surf on rocks and moles,** a [first version](README.md#surf). Waves strike cliffs, boulders, breakwaters, slopes of armour stone and walls, with the height that the lee
  leaves them. They throw water up, leave foam and wet the stone.
- [ ] **Refine the surf.** In this order:
  - [x] the look of bursts, foam and wet stone close by, beside photographs and in motion;
  - [ ] the same at night, at dusk and from 100 to 200 m;
  - [ ] light of the lamps on the quays and moles on the water in the air at night;
  - [ ] `barrier` rows from Saltwind for the flank walls of the cargo quay, which throw no water yet;
  - [ ] one level of each stone and mole for the map of the bed, so that a passing boat does not draw it anew;
  - [ ] the flat rocks, the skerry and the reef, which still have the wash of a sand beach;
  - [x] the [sound of the surf](README.md#sound-of-the-surf) at rock, moles, walls, beaches and coves, mixed from Saltwind's recordings. The maintainer heard it and approved it;
  - [ ] an echo of the surf from high cliffs, which the horns have already, and its sound at the flat rocks and the skerry, which sound like sand;
  - [ ] gulls that leave a rock while waves run over it.
- [ ] **A lower sea at the cargo quay.** In a fresh wind 1.3 m reach it, where guides allow a ship of this size 0.5 to 0.8 m. In the highest sea of the menu, 8 m in the open bay,
  crests come over its edge. It follows from the rule that the open bay keeps the sea of the weather. A mole off the quay would change it. The maintainer decides.

### The north of Great Bay

The maintainer dropped the generated draft of the north, with its strait and its low headland. Great Bay keeps the shape that it has in the game. The land
is shaped by hand in the [map editor](#map-editor) from now on.

These wishes are older than that decision, and none of them has a place or a size yet: a town with a port, an airfield for light aircraft up to the
ATR 72-600, a strait through the north with a bridge, and a road along the inner shore. Whatever comes of them follows the land as the maintainer
draws it. The land has to look natural: no smooth or evenly waved shore, no sharp cuts, slits or spikes.

- [ ] **Take a finished map into the game.** Check the yard, the lighthouse, both summit stations, the plants, contacts, the chart, the radar, the waves and
  wind, the gulls and the frame time. Measure the [routes of the traffic](#traffic-in-great-bay) again if the shore or the depths there have changed.
- [ ] **Plan the port and the town** on that land. Weigh the [proposals for the next city](#proposals) first. An ATR 72-600 needs
  [1315 m to take off and 915 m to land](https://www.atr-aircraft.com/wp-content/uploads/2020/07/Factsheets_-_ATR_72-600.pdf) at its greatest weights, at sea level.

### Map editor

The bay is shaped by hand in the [map editor](editor/README.md), a program of its own beside the game. The generator in Saltwind stays for a start
from scratch. Its files become a map once, and a new run never touches a map that exists. The game reads only the finished map.

- [x] Raise, smooth, mountain, plain, strip for a road or runway, rain wear and water depth.
- [x] Grass, sand, rock, seagrass, flowers, woods, and single plants to move, turn and resize.
- [x] Undo, saving with three older versions, autosave and sending a map to the game.
- [ ] **Finish the editor first.** Try every tool on the map of the game as its user would and mend what spoils the work. The maintainer then
  works with it and says what is missing. The next two points wait for that. Until then the editor leaves the ground under buildings and gulls alone.
- [ ] **Wildlife finds its own places.** The gulls do: the build measures the perches of every model and the game looks for homes on the map, the same
  way at every start. Players meet them as often as before. The gull scenarios ask the game where the birds are, so they follow a changed map too. Still open:
  the editor does not show where the birds settle, and the needs of an animal are not in a data file yet.
- [ ] **Buildings belong to the map.** The yard, the lighthouse and both summit stations stand at coordinates in the code, and the editor
  protects these places. Their place and turn move into the map file, the protection follows from their footprints, and the editor can move them.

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
| Free cruise | [Fleet and instruments](README.md#harbour-fleet) · [HUD](README.md#free-cruise-hud) · [Raising the outboards](README.md#raise-the-outboards) · [Sails and water jets](README.md#jet-propulsion-and-sailing) · [Sound](README.md#listen-to-the-fleet) | [Fleet](scenarios/water_fleet.txt) · [HUD](scenarios/water_hud_navigation.txt) · [Sound](scenarios/water_audio.txt) |
| Strategy and Drive | [Commanding the fleet](README.md#open-sea-strategy) · [Navigation](README.md#boat-navigation) | [Routes](scenarios/strategy_route.txt) · [Manual control](scenarios/strategy_drive.txt) |
| Fly | [Flying the Cay 172](README.md#fly-the-cay-172) · [Model](assets_src/aircraft/CREDITS.md) | [Flight](scenarios/strategy_fly.txt) · [Cabin](scenarios/cay172_cabin.txt) · [Wings and clouds](scenarios/isles_cay_wings.txt) |
| Fastback GT | [Driving the car](README.md#drive-the-fastback-gt) · [Model](assets_src/vehicles/CREDITS.md) | [Drive](scenarios/water_fastback.txt) |
| Rescue missions | [Last Light](README.md#last-light) · [Lifeline](README.md#lifeline) | [Last Light](tests/LastLightTests.cpp) · [Lifeline](tests/LifelineTests.cpp) |
| Water and weather | [Reflections and graphics](README.md#views-and-graphics) · [Foam and spray](devlog/2026-12-23.md#the-spray-at-the-bow) · [Clouds](AGENTS.md#clouds-and-weather) · [Passing showers](README.md#passing-showers) | [View from the air](scenarios/water_aerial.txt) · [Weather](scenarios/strategy_weather.txt) · [Clouds](scenarios/isles_clouds.txt) · [Showers](scenarios/isles_showers.txt) |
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
