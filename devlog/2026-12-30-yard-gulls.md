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
The apparent length of a bird selects a mesh at 92, 45 and 15 pixels,
with hysteresis. Smaller birds update every second or fourth frame. Below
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
recorded 47 landings in ten simulated minutes, 30 on the water, and 48
phrases. The fastest bird reached 10.31 m/s. In four further half-hour
trials with a moving boat and rotating winds at 0, 8, 16 and 28 m/s, and
four with repeated storms at 0, 8, 12 and 20 m/s, no bird centre entered
the test volumes for the sheds and crane beams. I also
checked 320 passes across the rafts. The clearance check used a box
11 m long, 4.2 m wide and 3.5 m high around the test boat. Run
`build/release/gull_flock_tests --stress` to repeat these eight patrols
and all the passes. The smallest centre separation across the patrols
was 0.66 m. This checks body clearance. The test does not model individual
wing feathers.

In a survey trial with 158 visiting groups and 21 islet circuits I saw
no resting bird on dry land and no flight through the terrain. Caching
the squares brought the mean cost of 2,492 survey visits spaced 50 m apart
from 0.262 ms to 0.011 ms on an Apple M4 Pro. This measures the search alone.

For the yard simulation alone I measured seven three-minute runs with
each count. With 12 and 32 birds the median CPU costs per 120 Hz tick
were 0.44 and 1.92 µs at rest, 0.54 and 2.57 µs with a boat passing
through the group. These times exclude rendering, animation and sound.

The [sound test](../tests/GullSoundTests.cpp) checks delay, ground return,
walls, doors, enclosure and range. The [yard scenario](../scenarios/isles_gulls.txt)
checks the two shores, the pier, rocks, roof, jib, water, the three notes of
the first phrase, a reply out of view, pause and leaving earshot. I
repeated its 59 checks at 960 × 540 and in the mobile profile at 844 × 390
on the Mac. The three birds at the island kept their silhouettes with
no active skeletons. Moving close to the glider restored just its rig.
The [Jet 190 approach](../scenarios/isles_gull_watch.txt) zooms from a fixed
eye, returns to the boat and brings her alongside. Moving back 790 m
and using the wheel again brought the wingbeats of 11 birds back into
view without a sound at that distance. The [weather run](../scenarios/isles_gull_weather.txt)
compares the open air and the cabin of Sport Cruiser, then checks the
change from a breeze to a storm and the sheltered perches.

The [day crossing](../scenarios/isles_yard_voyage.txt) from the anchorage
to the south pier passed all 129 checks in 401 s of simulated time. Two
birds crossed ahead of Sport Cruiser on the way west. As she came
alongside, the first gulls left the pier. The boat finished clear of
the piles with all three lines fast.
On the [night approach](../scenarios/isles_yard_night.txt) all 49 checks
passed. There were 32 birds in the area, none flying at the entrance
and no calls on the way in, during mooring or on departure. I also
checked the yard lights with `tools/check_yard_lights.py` at 1440 × 810.
