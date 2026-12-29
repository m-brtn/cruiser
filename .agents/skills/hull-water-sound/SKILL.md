---
name: hull-water-sound
description: >-
  Add, diagnose and audition water sounds for Cruiser: Saltbay boats and floatplanes.
  Use for lapping, spray, wash past the hull, slamming, hull resonance, float contact,
  takeoff, landing and the sound from a cabin or open helm. Engine firing, propeller
  wash and tilt mechanisms have separate sound paths.
---

# Water against a hull or float

Read [the plan](../../../plan.md) and [the sound rules](../../../AGENTS.md#sound-approval).
Work from the game root. Follow the active craft through `WaterSection::updateVehicleAudio`
in `src/sections/WaterSection.cpp`, then `VehicleAudio.h`, `WaveContact.h` and `HullWaterSound.h`.

## Fit a new craft

- Locate the waterline, bow shoulders, chines and flanks or float steps in the Saltwind export.
  Check the contact probes and emitter positions against both sides of the hull in a turn.
  On a catamaran, listen for a wave reaching one hull before the other.
- Establish displacement, construction, stiffness, cavities and damping separately. Use the actual
  craft and references for comparable boats. Mark estimates. Compare the same blow with the same
  spray and listening position while changing only the hull response. A heavy hull may sound low
  and muted, a light shell sharper, a hollow moulding resonant. A light boat need not sound hollow.
  Choose the closest approved `HullVoice` by ear. A change of loudness alone misses the difference.
- Keep the pressure of the hull strike, the first sheet breaking away and the scattered water
  landing individually controllable. Keep port and starboard spatial and independent. Vary the
  takes without moving the attack off its contact. Trim leading silence and check loop joins
  and decays. Keep engine, tilt and exhaust effects out of the water samples.

## Judge repeated strikes

Use a run of about fifteen blows without the engines, including several in a row on each
hull. A fixed rhythm can expose repetition in an audition. In the game the water sets the
timing. Pick the body, breaking sheet and scattered drops independently, avoiding the last
take of each layer. Vary only the body for a construction comparison. Check the first few
milliseconds in isolation so that fresh spray cannot disguise a repeated knock.

If the shell sounds too plastic, match the level and listen for a pitched ring. On Spark 90
turning down the hit lost its force. The approved version dropped the narrow 159 and 304 Hz
rings and kept a short, broad 115 Hz response with a 10 ms decay constant. Those settings are
estimates for this hull. Check the rest of the sequence after fixing an objectionable pair.

## Find a sound out of place

- **Gurgling at speed.** Listen to the continuous stream with individual impacts muted. Quench's
  original `WaterFlow::Texture::Rolling` can excite pitched bubbles from steady foam even when
  `splash()` is never called. Keep the pressure and rush. Fade all slow laps, including running
  tails, by absolute horizontal speed through the water before weighting by immersion. A nearly
  dry chine or float can still be moving fast. Check astern, sliding sideways and coasting with
  the key off. Read the fade limits in `WaveContact::step`. They are estimates for the mix.
- **A regular slap at rest.** Use `set wind 0` and `set swell 0`. The calm preset still has both.
  Wait for the hull to settle. Listen for faint irregular taps. In chop follow the changing depth
  at each side, fire once as water rises and let pressure unload before another crest.
- **A hiss when changing boats.** With the engines off, record a direct start and a Fleet switch
  from Sport Cruiser to Squall 33. Check the first second, the camera arrival and the next wave.
  A newly placed body sinks and rocks even on flat water. Watch `wave_chop`, `wave_lap` and
  `wave_strikes` together. During settling, track depth and wet fraction, leave quiet taps on the
  mixer clock and wait for fresh rising water before a slap. Bring waves back gradually. A hard
  switch at the end of the camera move can postpone the hiss. Reset wind and swell after each
  `set cruise`, which loads fresh weather. In chop compare the same contact with only the Spray
  loop removed. Rocking alone should leave the wash and individual crests. Bring running spray
  in as the lap fades. Keep floats separate. Pull away at once and check a real landing during
  settling, including the water coming back down.
- **Rush but no beat between landings.** Record [Squall under power](../../../scenarios/water_running_sound.txt).
  Keep the boat in the water. Expect `wave_knocks` to increase while `wave_lap` and the change in
  `wave_strikes` stay zero. On flat water the knocks must stop even if speed increases. Use
  `WaveContact::sidePressure` on each side. Watch the change in wet fraction as well as bow
  immersion. The flank can still load when the bow rides high. A fully wet displacement hull
  can respond to rising water even if the fraction is saturated. Rearm after unloading.
  Give `HullSlam` the first 32 ms to claim a hard strike. The short response uses the hull's
  own takes with a faster decay. Keep this path off the aircraft floats.
- **A second bang or late spray.** Follow the per-side `HullSlam` count. Speed at entry drives
  the blow. Growing displaced volume feeds the same sheet. Use `SlamFlight.h` for the return of
  water in both `SlamBurst.h` and audio. Prime the current count on boarding and resume. Give each
  Strategy vessel its own history even while another is selected.
- **Bath sounds on touchdown.** Forward speed drives the stream. Measure descent at the wet point
  before `CayFlight::waterContact` arrests it. Include rotation. Retain the deepest wet point and
  strongest descent across the physics steps of a frame. A keel or wingtip can skim while the
  aircraft is still flying. Prime dry probes on approach. Ignore momentary dry gaps between
  contacts on the same run. Stop feeding water when clear and let existing spray die away.

## Put the listener in the right place

Repeat one event outside and inside at the same gain. Let a cabin take the hiss off the spray and
keep the low blow transmitted through the structure. Follow the actual travel of a lid or roof
through stops and reversals. Keep the listener distinct from the selected craft and the engine
mix. Both lower Pilot views are inside the wheelhouse. Both flybridge views are outdoors.

Replay a short run first with water alone, then under power at the same engine level on
both passes. A knock that stands out in isolation can disappear under the engines.
Adjust `Cabin` in `HullWaterSound.h` only. It has four paths: the thump and the panels for the blow, the
roof and the glass for the spray. The maintainer found the first version too quiet at the wheel of
Squall 33, where the outboards were as loud as outside and most of a hit lay under their note. The approved
gains bring a blow 5 to 7 dB over the same blow outside, the spray 3 dB with its hiss taken off, and a slap
of the panels (`Attack::Slap`) to each knock. Her closed wheelhouse takes 3 dB off the outboards, by the same
`enclosure` in `WaterSection.cpp`. These are estimates by ear. `hull_water_sound` holds the levels.
Compare the middle of the mix with its loudest fiftieth in bands below 300 Hz and above 1.5 kHz: a hit
that stands 2 dB over the bed is lost, 7 or 8 dB are heard.
Judge the return of spray separately from the attack. Recheck calm taps and float entries
after changing cabin gain. Avoid normalising each comparison to its own peak.

Check chase and both onboard views with `set rider_view 0`, `1` and `2` where available.
Compare `set roof_placed` on Sport Cruiser and `set lid_placed` on Squall 33 at 0, 0.5 and 1.
Check again during the actual travel. Half the operating time may give a different opening.
Squall's wheelhouse stays open aft. Compare an open helm and the Cay 172 cockpit (`tap V`).
Return to chase, change boats, pause and resume. Listen for an old hit, a cut or a stuck filter.

## Review and verify

1. Audition water alone against the timing of a game run, then with the engines off, idling and
   under power. Include a throttle cut. Keep the same gain across perspective comparisons.
   Present each new or revised sound in chat for explicit approval before adding that version
   to Saltwind or the game. Keep auditions outside both.
2. Check `Library/sounds/hull-water` in Saltwind. Import the approved files with
   `tools/assets/import_hull_water.py` and update `assets_src/sounds/CREDITS.md`.
3. Run `ctest --preset release -R '^(wave_contact|hull_water_sound|water_wave_sound|water_running_sound|water_audio|strategy_audio|isles_slam)$'`.
   For float work also run `cay_flight_physics` and `water_skim`. For tilt isolation run
   `water_tilt_sound`. Compare a soft and a hard entry at the same forward speed and at
   different frame rates. Check voice counts and clipping.
4. Use [the fleet recording commands](../../../README.md#listen-to-the-fleet) with audio enabled.
   For [Squall's two drops](../../../scenarios/isles_slam.txt) add `--isles`. Compare the first
   hit and the falling water with the pictures. For takeoff and landing use
   [the Cay run](../../../scenarios/cay172_sound.txt). Inspect `wave_lap`, `wave_enclosure`
   and changes in `wave_knocks`, `wave_strikes` and `wave_returns` alongside the recording. The levels report
   the larger value of the two sides. The counts add both sides, so a single landing can register
   two strikes. Listen through each transition to catch wrong sounds at the right time.
