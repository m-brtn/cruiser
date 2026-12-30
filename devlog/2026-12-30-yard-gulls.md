# Cruiser: Saltbay · Gulls in Great Bay

## Places to watch

Run `build/release/cruiser --yard`. This starts in Calm. The Jet 190 faces a group
of three lesser black-backed gulls on the wooden pier. Wait for one to call.
A neighbour usually answers. Press **I** and give the boat a little way with
**W**. The first birds to move are the ones in her path.

The starting group of 20 includes five on that pier and its landing, nine
on the water, two on a roof, one on each crane and two in flight. Seven
more rest on the boulders south of the entrance and five on the north pier.
The perches in [GullFlock.cpp](../src/sections/GullFlock.cpp) are in metres
from the quay. I measured the feet against the boards, concrete, caps, jib
tips beyond the stays and the placed boulders in Highland. An incoming bird
reserves a place and turns away if a boat crosses its approach or a neighbour
starts to leave. Launches allow for the slide of an incoming bird and
the first wing sweeps of a neighbour. On the way back a bird clears
the shed ridges and the full length of each crane jib.

I checked the nine boulder contacts against the overlapping rock meshes,
including the two spare sites. One early site had a neighbour 27 cm
above the feet within reach of the bill. The new perch leaves the
bird room to lower its head. I sampled the first 4.61 m of travel across
a 1.6 m strip at all three rock levels. Beyond the first 13 cm the
surface lay at least 5 cm below the ascending path. This is a geometric
check of the strip. The test does not model individual feathers.

A distant picture of a boulder cannot support a bird seen through a
long lens. Only these nine boulders join the sea stacks in keeping their
models. They keep the same slope and position as the collision bodies.
A level change can lower the seat by 2 cm and then by a further 8 cm,
so [BayStands.cpp](../src/sections/BayStands.cpp) also checks how much
of a pixel the drop would cover. I compared the same view at 5° before
and after the change, about 27 m from the birds.

Farther afield, [GullCoast.cpp](../src/sections/GullCoast.cpp) surveys the
water within reach of the eye. Every 48 m it checks a sliding five-by-five
grid of 240 m squares. Each square keeps its soundings for the visit.
A candidate needs a shore behind it, room for the group and a clear way
out over the water. Three visiting groups of two or three birds fit at once.
With a long lens the camera can keep a passing group for up to 1.6 km
while its movements remain visible. The seed holds for a voyage.
Scenarios use 7127 to revisit the same places.

The two low islets at X −1010, Z −3010 and X 1130, Z −2820 have room for a
circuit over water around their wooded rims. A bird can finish its turn
over the raft and come down beside the pair. In open water a single bird
can cross ahead of a moving hull. The course is checked against the seabed
before the bird sets out. A change of course can take the boat away from it.

I followed one of these birds with the free camera. When the end of
the flight depended on the boat alone, the bird disappeared 3.3 m
from the eye and 10.3 m above the water. Now the survey checks the
water 192 m beyond the crossing and leaves room for the bird to turn
if a boat follows it. A visitor still in range of the eye uses the last
38 m to glide down and settle, keeping its colour, size and flight path.
The same place in the rendering budget covers the crossing and the
swimming bird. It leaves the simulation at the same range as a raft.

## References and estimates

The [RSPB species account](https://www.rspb.org.uk/birds-and-wildlife/lesser-black-backed-gull)
and [Audubon's field guide](https://www.audubon.org/field-guide/bird/lesser-black-backed-gull)
informed the harbour setting and the range of sizes. I compared the groups
with [adults at Ashdod](https://www.israel.gull-research.org/05cymarch.html),
[birds along the edge of a pond near Yavne](https://www.israel.gull-research.org/imagefuscus02/Yavne%204%20water%20storage%20ponds%20pic%207082%20Ashdod%2021.3.09.jpg)
and [a mixed row of postures on a wooden pier](https://unsplash.com/photos/a-flock-of-seagulls-sitting-on-a-wooden-pier-JAr2LJxie8E).
There is space between small groups, with some heads up and others low.

The [adult measurements from Iceland](https://www.tandfonline.com/doi/full/10.1080/03078698.2016.1190617)
and [North Sea observations](https://pure.uva.nl/ws/files/2521892/164267_Sexually_distinct_foraging_strategies.pdf)
suggest differences in size and proportions among adults. The [Cornell
identification guide](https://www.allaboutbirds.org/guide/Lesser_Black-backed_Gull/id/)
shows different shades of grey on the back. Each bird keeps one length,
build, overall tint and shade of grey. [The feather shader](../shaders/gull.hlsl)
separates the mantle from the white underparts and black primaries using
the original vertex colours. The forward scale also sets the distance of
the running takeoff. The single
[Saltwind adult](../assets_src/wildlife/CREDITS.md) and its four supplied
meshes remain intact. There is no separate juvenile plumage.

[Tracking at sea](https://dare.uva.nl/id/ce732333-8f91-4b11-8c27-d14278bc9504)
informed the long spells of drifting. A bird losing its place paddles back.
[Flight observations](https://doi.org/10.1098/rstb.2015.0395)
informed the greater share of gliding in sunshine. A [study of daylight
and tides](https://d-nb.info/1080824987/34) describes more birds asleep
on dark nights than in moonlight. For comparison with other gulls I used
[observations of resting birds watching their neighbours](https://pmc.ncbi.nlm.nih.gov/articles/PMC2657747/)
and a [field study of flocks taking off on San Juan Island](https://digital.lib.washington.edu/researchworks/bitstreams/44ab6534-1e5e-4448-8f24-a21a603f83cf/download#page=1).

The counts, spacing, scale factors, tint, paths, response distances and
timings are estimates for the game. Sun elevation from −2° to 12°,
local rain strength from 0.15 to 0.75 and wind from 10 to 19 m/s give
gradual changes in activity. The night and storm presets also quiet the
flock. A light shower still allows flight. At roost the closed-eye part
of Rest lasts longer, independently for each bird. A close boat always
takes precedence. Birds already in flight have time to come down.
The storm sky or a wave spectrum height above 1.75 m sends 17 birds
off the low perches. I chose this threshold after watching waves wash
over the boards. At the start of a storm visit the birds are already
on the three ridge caps between the roof lights. If the weather turns
during play, the birds fly there or settle on the water. As the sea
falls, the next birds leaving the ridges favour the empty low perches.

## Motion and sound

[BayGulls.cpp](../src/sections/BayGulls.cpp) uses the current camera to
schedule the work. The yard normally wakes within 640 m and sleeps
beyond 740 m. A zoom can extend the first distance to 2.4 km while
the wingbeats are still large enough to see.
Within that region the boat, wind, weather and neighbours control the birds
at 120 Hz, even behind the eye. The camera alone never frightens them.
The mesh changes at 216, 122 and 36 pixels, with hysteresis. A standing
bird uses its length and a flying bird its span. At a narrow field of
view (20° down to 6°) the length used for the mesh grows up to 2.2 times
its projected size to keep the fine edges of the folded primaries.
Smaller birds update every second or fourth frame. Below
6.5 pixels a settled bird keeps a sampled pose. An airborne bird changes
to a held glide below 2.4 pixels. In the 844 × 390 view above the islet,
the glider's body occupies about 0.6 pixels, its wings about 1.6.
The wingspan decides whether the silhouette is still visible. A turn
of the camera or a zoom restores the current action and phase. A bird
outside the view needs no animation job. A floating bird follows the
height and slope of the local sea.

The [Saltwind motion notes](https://github.com/m-brtn/saltmarsh/blob/94bcd67503d0b83a5c6ddaf9e0e538ce9a57e15f/Library/birds.md)
give the foot releases, touchdown cues, running distance and turns.
The graph uses 25 of the 27 actions. We have no food on the boards for
Peck and no manoeuvre that requires Hover. The sampled heading comes out
of the model once as the flight path takes the turn. The first foot and
breast contacts make small disturbances on water. Their sizes are estimates.

On arrival a bird finishes turning before its feet take the load. In
light winds neighbours face different directions. In a strong breeze
they stay closer to the wind. Individual clocks drive Inspect, Look
around, Perch and Float. A head turn on the Head joint lets each
standing bird glance round between these actions. It leaves the neck
and contacts in the original clip. A bird lying down tips its bill to
one side. A third bird can stay on watch while two others sleep.
A long swell can reach the pier even when the wind has died down.
The birds then keep the same freedom to turn on a ridge as on a pier.
At the first calm view, the closest pair of headings among neighbours
less than 2.35 m apart differed by 49° in both places.

A bird about to land chooses its stance by the birds next to its landing
spot. On the water, paddling back against the same current can leave
neighbours side by side facing the same way. Between strokes a floating
bird can ease round at up to 0.12 rad/s. A headwind reduces the angle,
and there is no such turn during sleep or a powered stroke.

I sampled the raft once per second for half an hour in calm daylight.
I counted pairs within 2.75 m with the same action, no call and headings
within eight degrees, before head turns. The longest continuous spell
for a pair fell from 297 samples to one. In the new run there were nine
such pairs across 22,530 observations of neighbouring pairs. With
6.5 m/s of wind there were 92 in 18,570 observations. These are checks
on variation in the game.

The [60 approved recordings](../assets_src/sounds/CREDITS.md#lesser-black-backed-gull)
are unchanged. One take covers a phrase. On the water and in the air a
neck and throat layer lets the bill follow the same cues as on land.
A nearby bird behind the camera can still answer. An unseen caller uses
an estimated head position. A cut into the middle of a phrase skips notes
that have already started.

[GullSound.h](../src/sections/GullSound.h) uses mirror sources for early
returns, following the [image method](https://users.umiacs.umd.edu/~ramanid/cmsc828d_audio/AllenBerkley79.pdf)
and the [FHWA discussion of ground effects and attenuation](https://www.fhwa.dot.gov/ENVIRonment/noise/noise_barriers/design_construction/design/design03.cfm).
The wave takes a direct path and a second path over water, deck or ground.
The strongest return from the quay or a workshop front has its own bearing.
The openings, gables and shelter use the yard's lighting geometry.
Distance, walls and cabin glass soften the top end. The delays are fixed
for each short note to avoid a pitch sweep on a camera cut. Gain, filtering,
the diffuse tail and the 145 m end of the fade are estimates.
I recorded the same three notes twice from Sport Cruiser in a breeze.
On the first note the direct sound had a low-pass cutoff of 1.98 kHz
at the wheel and 6.91 kHz from the chase camera. The two listening
positions have different distances to the bird.

## Checks

I checked the catalog exports with `tools/assets/import_gulls.py` and
`tools/assets/import_yard.py`. The [flock test](../tests/GullFlockTests.cpp)
recorded 48 landings in ten simulated minutes, 28 on the water, and 46
phrases. The fastest bird reached 10.31 m/s. In four further half-hour
trials with a moving boat and rotating winds at 0, 8, 16 and 28 m/s, and
four with repeated storms at 0, 8, 12 and 20 m/s, no bird centre entered
the test volumes for the sheds and crane beams. I also
checked 320 passes across the rafts. The clearance check used a box
11 m long, 4.2 m wide and 3.5 m high around the test boat. Run
`build/release/gull_flock_tests --stress` to repeat these eight patrols
and all the passes. The smallest centre separation across the patrols
was 0.77 m. A separate test launches two birds from the skerry 0.2 s apart.
With parallel departures their centres stay more than one full wingspan apart.
I repeated the stress run with AddressSanitizer and UndefinedBehaviorSanitizer.

The wider test, `build/release/gull_flock_tests --sweep`, covers 154
half-hour patrols, once with a boat and once with squalls at each wind
speed from 0 to 19 m/s in 0.25 m/s steps. It caught crossing water
runs and two arrivals turning onto the same approach. A bird starting
second now holds back for up to 0.72 s for a neighbour on a crossing run.
An arrival needs room to turn and the bird circling above the sheds
leaves room for it to descend. The minimum centre distance in the
wider test was 0.58 m. All 22 separate boat, rock and floatplane checks
in [isles_bodies](../scenarios/isles_bodies.txt) passed.

In a survey trial with 158 visiting groups and 21 islet circuits I saw
no resting bird on dry land and no flight through the terrain. In one
cove two returning birds in close formation kept circling as each
waited for the other. The leader can now turn onto final first in
open water. With the boat passing close by and quiet hours starting
75 seconds into each trial, all the groups had settled by 155 seconds.

On an Apple M4 Pro I repeated the search seven times, with 2,492 visits
spaced 50 m apart in each run. The median of the seven means was 4.82 µs per
visit, including the cost of filling the cache.

For the yard simulation alone I took the median of seven sets of
seven three-minute trials per count. With 12 and 32 birds the median
CPU costs per 120 Hz tick were 0.27 and 0.95 µs at rest, 0.27 and
1.33 µs with a boat passing through the group. These times exclude
rendering, animation and sound.

For 500 crossings in open water I varied the course and seed, with
boat speeds from 3.1 to 24.1 m/s. I followed at 3.3 m. All 500 birds
settled on the water with two contacts each, first feet and then breast.
No step of the approach exceeded 0.125 m at 120 Hz. I also watched
a single continuous shot in the game from the last wingbeats to the
first strokes afloat.

The [sound test](../tests/GullSoundTests.cpp) checks delay, ground return,
walls, doors, enclosure and range. The [yard scenario](../scenarios/isles_gulls.txt)
checks the two shores, the pier, rocks, roof, jib, water, the three notes of
the first phrase, a reply out of view, pause and leaving earshot. I
repeated its 62 checks at 960 × 540 and in the mobile profile at 844 × 390
on the Mac. The three birds at the island kept their silhouettes with
no active skeletons. Moving close to the glider restored just its rig.
The [Jet 190 approach](../scenarios/isles_gull_watch.txt) zooms from a fixed
eye, returns to the boat and brings her alongside. Moving back 790 m
and using the wheel again brought the wingbeats of 11 birds back into
view without a sound at that distance. The [weather run](../scenarios/isles_gull_weather.txt)
compares the open air and the cabin of Sport Cruiser, then checks the
change from a breeze to a storm and the sheltered perches.

The mobile view exposed a limit in the lens. With a 5° vertical
field of view, the three birds 35 to 37 m from the eye subtended
68 to 73 pixels at 844 × 390. All three animated. Switching to the
finest mesh alone barely changed the image. Extending the lens to
3.5° brings the same birds to about 96 to 105 pixels. The nearest
level now comes in by itself. I compared the bills and folded wings
at the pier and the webbing on the highest rock. The normal view
and the three mesh thresholds are unchanged.

I built the iOS app and ran three scenarios on an iPhone 14 in iOS
Simulator 27.2 with Metal and 844 × 390 offscreen frames. The yard
passed 62 checks and the weather run passed 20. The first zoom run
missed the finest model at the pier. With the longer lens all 48
checks of the extended run passed, including the rock at 27 m. The
scenario sends wheel input directly. This checks the lens, animation
and rendering on the simulator. It gives no touch or frame-time
measurement on a physical phone.

The [day crossing](../scenarios/isles_yard_voyage.txt) from the anchorage
to the south pier passed all 129 checks in 401 s of simulated time. Two
birds crossed ahead of Sport Cruiser on the way west. As she came
alongside, the first gulls left the pier. The boat finished clear of
the piles with all three lines fast.
On the [night approach](../scenarios/isles_yard_night.txt) all 49 checks
passed. There were 32 birds in the area, none flying at the entrance
and no calls on the way in, during mooring or on departure. I also
checked the yard lights with `tools/check_yard_lights.py` at 1440 × 810.

## Frame times

I used the [gulls route](../scenarios/bench/gulls.txt) and the standard
settings of [bench_fleet.py](../tools/bench_fleet.py) on an Apple M4 Pro.
The runs used Metal at 1280 × 720, TAA, three 2048 shadow cascades, sky
indirect lighting, reflections and offline audio mixing at 48 kHz. I
rotated the order of the three builds across six rounds. All 72 samples
reported nominal thermal state. Values are the medians of the six frame
time percentiles, in milliseconds.

| View | Median, no birds | Median, 12 | Median, 32 | 95th, no birds | 95th, 32 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Inside the pier | 16.893 | 16.967 | 16.736 | 18.485 | 18.116 |
| Skerry close by | 8.518 | 8.534 | 9.438 | 9.830 | 10.832 |
| Boat scattering the flock | 18.822 | 18.926 | 19.182 | 20.262 | 20.556 |
| Held silhouettes | 11.190 | 11.240 | 11.367 | 12.466 | 12.649 |

The baseline predates the flock. The intermediate build kept the first
12 yard birds, including the two in the air. It had no residents on the
skerry. The full flock adds the most work when the eye is a few metres
from three of the birds on the rocks. In that view the additional shadow
geometry fell from roughly 156,000 triangles to 47,000 after I changed
the perch and the mesh thresholds. I checked the feather edges and bills
at each setting.

I repeated the comparison after the changes to the approaches and
headings on the water. The table gives this second set of six rounds.
At the pier the difference between the full flock and the baseline
went from +0.07 ms to −0.16 ms, within the variation between runs.
The extra time on the rocks was 0.97 and 0.92 ms, on departure 0.30
and 0.36 ms, and in the distant view 0.22 and 0.18 ms. The median CPU
time in the second set rose by 0.11 to 0.31 ms across the four views.
The mobile profile checks framing and animation on the Mac. It gives
no frame budget for a phone.

I also ran the usual [yard views](../scenarios/bench/yard.txt) and
[approach](../scenarios/bench/approach.txt) with the same settings.
Each comparison used two rounds with the order reversed. The median
change across 14 stationary views was −0.07 ms in the first comparison
and +0.09 ms in the second. I inspected the matched frames at all 16
camera positions. Under way the approach took 0.09 and 0.33 ms longer
with the flock, the turn 0.23 and 0.24 ms longer. In the second comparison
the median for the approach went from 14.88 to 15.20 ms and the turn
from 17.04 to 17.29 ms. The corresponding 95th percentiles went from
16.49 to 16.90 ms and from 22.20 to 22.33 ms.
