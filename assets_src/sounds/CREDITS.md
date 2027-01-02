# Sounds

## Main menu

The four WAVs come unchanged from Saltwind's `Library/sounds` at revision
`40cdb3474821bea2516ff370de4289059347059a`.

- `still-current/Still-Current-Extended-Loop.wav` is the extended edit of
  [Still Current](https://suno.com/song/a585553c-6485-4ffa-a39f-68fce9eb7cb3),
  generated with Suno for Cruiser: Saltbay. It joins sections of take 5B.
- The three `menu-buttons` clips are © Epidemic Sound. `Select-Positive-03.wav`
  plays on Home. `Select-Positive-03-Low.wav` is its opening pop.
  `Close-14-Pop-01.wav` uses the 102–182 ms interval of Close 14.

## Lesser black-backed gull

The 60 mono recordings in `lesser-black-backed-gull/` come unchanged from
[Saltwind's gull calls](https://github.com/m-brtn/saltmarsh/tree/4ce88a349bf221f63a131988227e7950a2583cd6/Library/sounds/lesser-black-backed-gull).
They were generated with OpenAI Sound and edited in Saltwind for timing, pitch,
filtering, fades and level. The four takes A to D cover three notes of Call,
seven of Chatter and five of Long call. Each start in
[GullCalls.h](../../src/sections/GullCalls.h) comes from the accompanying
`cues.json` and includes the lead to the peak of that recording.
See the [model and motion credits](../wildlife/CREDITS.md).

## Marine horns

The ten player horns use Saltwind's approved [marine horn bench](https://github.com/m-brtn/saltmarsh/tree/d20078d9eb724f1653ebc0609d32103961e88160/Library/horns)
and the Fleet installations in its [sound catalog](https://github.com/m-brtn/saltmarsh/tree/d20078d9eb724f1653ebc0609d32103961e88160/Library/sounds/marine-horns).
Saltwind made these original sounds for Cruiser: Saltbay. Pitches follow Marco and Kahlenberg examples.
The installation choices, response times, timbre and relative listening levels are estimates.

[MarineHorn.h](../../src/sections/MarineHorn.h) plays the unmodified 48 kHz mono generator with the bench's
profiles and seeds. A second press can reopen a valve while the bells are still ringing.
[HornField.h](../../src/sections/HornField.h) carries it from the trumpet to the ear, with the echoes of the scene.
The mix estimates cabin attenuation and audible range.
Run `python3 -B tools/assets/import_marine_horns.py ../saltmarsh/Library --check` to compare the exported
headers with Saltwind. Omit `--check` to refresh them.

## Jet 190's folding top

`jet-190-top/Unfold-Soft.wav` and `jet-190-top/Fold-Soft.wav` come from the collection
[Jet 190 folding top](https://github.com/m-brtn/saltmarsh/tree/a8771ee211fefa35491202cfc030b2bc72045684/Library/sounds/jet-190-top)
in Saltwind. They were edited for Cruiser: Saltbay from CC0 recordings of a stage curtain, fabric and fasteners, one for
each way, as long as the motion of the top.

## Bowrider 200 hp inline four

The [raised](https://github.com/m-brtn/saltmarsh/tree/dd86a5481a731556fb9e2365a923d00e6527c24e/Library/sounds/outboard-raised)
and [lowered](https://github.com/m-brtn/saltmarsh/tree/dd86a5481a731556fb9e2365a923d00e6527c24e/Library/sounds/outboard-lowered)
Saltwind collections each supply `200-Start.wav`, `200-Idle.wav` and `200-Stop.wav` unchanged at 48 kHz mono PCM16.
These original effects were made for Cruiser: Saltbay with OpenAI Sound and models of the starter, engine pulses
and vibration. The Yamaha F200 XCA guided the sound. The clips contain no audio from reference videos.

The [Saltwind RPM bench](https://github.com/m-brtn/saltmarsh/tree/dd86a5481a731556fb9e2365a923d00e6527c24e/Library/rpm)
supplies `Outboard.h` and `Bowrider.h` for the running motor, propeller and hull. The game places the code in
`demo::saltwind` and uses the standard C++ float overloads of `std::sqrt` and `std::abs` for portability.
The voice reads the floats decoded by Quench, which applies Saltwind's PCM16 scale of 1/32768.

## Angler 115 hp inline four and Squall 33 400 hp V8

The same [raised](https://github.com/m-brtn/saltmarsh/tree/dd86a5481a731556fb9e2365a923d00e6527c24e/Library/sounds/outboard-raised)
and [lowered](https://github.com/m-brtn/saltmarsh/tree/dd86a5481a731556fb9e2365a923d00e6527c24e/Library/sounds/outboard-lowered)
collections supply Start, Idle and Stop for one motor of each boat. The six clips per motor are unchanged
48 kHz mono PCM16. Saltwind made them for Cruiser: Saltbay with OpenAI Sound and models of the starter,
exhaust pulses and engine vibration. No audio from the reference videos is included.

| Boat | File prefix | Sound reference | [Saltwind RPM profile](https://github.com/m-brtn/saltmarsh/tree/dd86a5481a731556fb9e2365a923d00e6527c24e/Library/rpm) |
| --- | --- | --- | --- |
| Angler | `115-` | Yamaha F115B | `Angler.h`, 760–5900 rpm |
| Squall 33 | `400-V8-` | Yamaha XTO 400 | `Saltwind.h`, 700–6600 rpm |

Both profiles use the shared `Outboard.h` for the motor, propeller and hull. The upper speeds and shaft speeds
follow the game installations. The resonances and the strength of the vibration through each hull are estimates.

Run `python3 -B tools/assets/import_bowrider_sound.py ../saltmarsh/Library --check` from the game root to verify
all 18 outboard clips and the four headers. Omit `--check` to refresh them.

<a id="jet-190-spark-90-sport-cruiser-and-pilot"></a>

## Jet 190, Spark 90 and Sport Cruiser

Each [Saltwind collection](https://github.com/m-brtn/saltmarsh/tree/79f3dc1/Library/sounds)
supplies Start, Idle and Stop for one engine, unchanged at 48 kHz mono PCM16.

| Boat | Collection | File prefix | Engine reference | RPM take |
| --- | --- | --- | --- | --- |
| Jet 190 | `jet-190-engine` | `I4-` | Yamaha 1.8 L inline four | 01 |
| Spark 90 | `spark-90-engine` | `I3-` | Rotax 900 ACE inline three | 01 |
| Sport Cruiser | `sport-cruiser-engine` | `I6-` | Volvo Penta D6-370 inline six | 02 |

Saltwind made the clips for Cruiser: Saltbay with OpenAI Sound and models of the starters,
engines and hulls. Separate OpenAI Sound studies supply the mechanical textures at 8 kHz.
The [RPM profiles](https://github.com/m-brtn/saltmarsh/tree/79f3dc1/Library/rpm) model the
waterjets or propellers and vibration through the mounts. The listening levels are estimates. Sport Cruiser's pressure pulse and filters come from
Quench 0.45.1 EngineSynth, copyright 2026 m-brtn, under the
[MIT license](../../src/sections/saltwind/rpm/Quench-LICENSE.txt).

Run `python3 -B tools/assets/import_inboard_sound.py ../saltmarsh/Library` to refresh the clips,
tables and native voices. The importer keeps the signal paths in separate namespaces, uses
the shared float PCM reader and standard C++ math, and gives each Sport Cruiser its own
peak detector. The game supplies engine speed, shaft speed and load.

<a id="pilot-and-cay-172"></a>

## Gale 38 and Cay 172

The [importer](../../tools/assets/import_inboard_sound.py) copies the original 48 kHz mono
PCM16 WAVs, textures and signal processing from each Saltwind revision. Saltwind used
OpenAI Sound for starter engagement and mechanical textures for Cruiser: Saltbay.

- [Gale 38](https://github.com/m-brtn/saltmarsh/tree/10415dfa5bf092e8eb5bdb57d182e0e0b2cc0e92/Library/sounds/pilot-engine)
  uses Take 01 (`pilot-engine/I6-*.wav`) in the wheelhouse and outside. Flybridge Take 03
  (`pilot-engine/Flybridge-*.wav` and `PilotFlybridge.inc`) reduces flutter in the block recording.
  The [D8 profile](https://github.com/m-brtn/saltmarsh/blob/10415dfa5bf092e8eb5bdb57d182e0e0b2cc0e92/Library/rpm/Pilot.cpp)
  models two Volvo Penta D8-MH 425s, the mounts and the four-blade screws. OpenAI Sound
  also supplied wet exhaust texture. **Wheelhouse**, **Flybridge** and **Outside** share
  the same two independent cranks and shaft speeds.
- [Cay 172 Take 01](https://github.com/m-brtn/saltmarsh/tree/79f3dc1f324b7911ac61cf85ccd6e90600a4ad38/Library/sounds/cay-172-engine)
  uses `cay-172-engine/H4-*.wav`. The reference was a Cessna 172N floatplane with a
  Lycoming O-320-H2AD opposed four and a McCauley 1A175/ETM8042 propeller. **Cockpit**
  and **Outside** share the same engine and propeller speed.

Starter and shutdown timing, mount vibration, resonances and sound insulation are estimates.

## Cay 172 airframe

`cay-172-airframe/Light.wav` matches the 48 kHz mono recording in
[Saltwind](https://github.com/m-brtn/saltmarsh/tree/efa8057fac449e3bf5cbe0c7864f262a5b7d5393/Library/sounds/cay-172-airframe).
The maintainer supplied a recording from Sound Effect Database. The quiet passages
were joined, slowed slightly and filtered, with the strongest knocks removed.
The same clip plays inside and outside. Gust response and audible range are estimates.

## Windscreen gates of the Bowrider and the Jet 190

`bowrider-gate/Open.wav` and `bowrider-gate/Close.wav` come from the collection
[Bowrider windscreen gate](https://github.com/m-brtn/saltmarsh/tree/bf9dcc2ef37302fff520d00a2678305d4dee770f/Library/sounds/bowrider-gate) in Saltwind.
Both recordings use OpenAI Sound effects edited for Cruiser: Saltbay. The latch stops, catch, buffers and gasket follow
Saltwind's `Library/gate_motion.py`. Both boats share the motion and the recordings.

## Windscreen wipers

The 16 mono WAVs in `windscreen-wipers/` come unchanged from the
[Saltwind collection](https://github.com/m-brtn/saltmarsh/tree/022994b6e26d30b729af080a7a4ba1025651c27f/Library/sounds/windscreen-wipers).
OpenAI Sound supplied the motor, linkage, rubber and water effects for Cruiser: Saltbay.
The silent close-up supplied the timing. Each file uses 48 kHz, 16-bit PCM.

Choose `Inside` or `Outside` and keep the same playback position across both views.
`Dry` and `DrySoft` are the two dry passes from take 01. `Wet` is take 03, with the
water alone reduced by 4 dB. The loops include the motor and both reversals.

| Loop | Round trips per minute | Samples per round trip | Round trips per file |
| --- | ---: | ---: | ---: |
| Low | 35 | 82,286 | 3 |
| High | 55 | 52,364 | 3 |

Each round trip begins at park and turns halfway through. Overlay `Start` (240 ms)
once as the blades leave park. Play `Stop` (245 ms) at the final return to park.
For Interval, use one Low round trip and leave the drive silent until the next start.

## Squall 33 roof hatch

`squall-33-hatch/Open.wav` and `squall-33-hatch/Close.wav` are the approved
[Saltwind recordings](https://github.com/m-brtn/saltmarsh/tree/c5808c7f8366c7729a8244c427a7b5a003e6cb27/Library/sounds/squall-33-hatch).
The bar, seal, sliding pins and panel impacts were generated with OpenAI Sound for Cruiser: Saltbay and edited to
follow Saltwind's `Library/hatch_motion.py`. Each 3.2 s stroke has 0.2 s of decay.

## Squall 33 windlass and chain

`squall-33-windlass/PayOut.wav` and `HaulIn.wav` come from [Saltwind](https://github.com/m-brtn/saltmarsh/tree/96ccd1fcd915ca1b6c430befa61fc56964ec7454/Library/sounds/squall-33-windlass).
[Anchor chain](https://freesound.org/people/byjoshberry/sounds/435670/) by byjoshberry is licensed under
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The motor layers use
[Electric Actuator Under Load 1](https://freesound.org/people/mpuffenbarger/sounds/683806/) and
[Electric Actuator Jack 1](https://freesound.org/people/mpuffenbarger/sounds/683808/) by mpuffenbarger
([CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/)). The Freesound HQ MP3 previews were
filtered, cut, levelled and layered at original speed for the two directions in Cruiser: Saltbay.

## Outboard tilt

The 18 mono WAVs in `outboard-tilt/` come from the [Saltwind outboard tilt collection](https://github.com/m-brtn/saltmarsh/tree/4bf12876b268261456b1ff9336bc06b0735712a8/Library/sounds/outboard-tilt).
They were generated with OpenAI Sound and edited for Cruiser: Saltbay. A recording of a Mercury 200 V6 guided the
pitch only. The pitch of the Saltwind 115 is an estimate. Each boat has two pickups, two loops, two releases and
two end stops. They share the sounds of a propeller entering and leaving the water.

## Sport Cruiser trim pumps

The eight mono WAVs in `sport-cruiser-trim/` come unchanged from
[Saltwind's Sport Cruiser trim pumps](https://github.com/m-brtn/saltmarsh/tree/c32ef404cc543b0b35fcf829fbd8a47e48177e74/Library/sounds/sport-cruiser-trim).
The approved recording combines an edited OpenAI Sound effect with synthesized motor and gear
harmonics. The pitch and load at the stops are estimates. Each direction has a start, a loop,
a release and an end stop. The stereo example stays in the catalog. Cruiser: Saltbay plays
one source per pump and filters it through the deck or hull as the camera moves.

## Hull and float water

The 32 WAVs in `hull-water/` come unchanged from Saltwind's
[Hull and float water](https://github.com/m-brtn/saltmarsh/tree/66a6324fbb6f9613f645ecc432d0aac4c2afac97/Library/sounds/hull-water)
collection. Saltwind edited OpenAI Sound effects for Cruiser: Saltbay. The crests, breaking
sheets, scattered drops and falling water use filtered excerpts from Saltwind's
[Open sea](https://github.com/m-brtn/saltmarsh/tree/746bb3bf72008b78b1b48ea010e733d358828905/Library/sounds/open-sea)
and [Surf](https://github.com/m-brtn/saltmarsh/tree/746bb3bf72008b78b1b48ea010e733d358828905/Library/sounds/surf)
collections.

`Lap`, `Wash` and `Spray` each have two loops. The other clips cover wave crests, hull strikes,
aircraft float contact and the spray that breaks away and falls back. All are 48 kHz mono PCM16.
Run `python3 -B tools/assets/import_hull_water.py ../saltmarsh/Library --check` from the game
root to verify the approved files. Omit `--check` to refresh them.

## Surf

The 90 WAVs in `surf/` are single waves from Saltwind's
[Surf](https://github.com/m-brtn/saltmarsh/tree/746bb3bf72008b78b1b48ea010e733d358828905/Library/sounds/surf)
(75 takes: a sheltered cove, a sandy beach and a rocky shore, each in five strengths) and
[Open sea](https://github.com/m-brtn/saltmarsh/tree/746bb3bf72008b78b1b48ea010e733d358828905/Library/sounds/open-sea)
(15 takes: the three higher strengths). Saltwind generated them with OpenAI Sound, then trimmed, filtered, faded and
level-matched each take.

The importer only cuts the quiet ends. What is left is the same sample for sample, 48 kHz mono PCM16. `Cove-2` ends half a
second in, where a hum begins, and `Cove-4-C` before a short tone. The names say the shore, the strength from 1 (calm) to 5
(storm) and the take. No sound of the surf is synthesized. Cruiser: Saltbay layers the takes and changes their pitch, tone and
level to suit the wave ([SurfSound](../../src/sections/SurfSound.h)).

`python3 -B tools/assets/import_surf_sound.py ../saltmarsh/Library` writes the WAVs and `src/sections/SurfTakes.h`, with the
moment at which the water of each take strikes and its loudness. Add `--check` to compare without writing.
