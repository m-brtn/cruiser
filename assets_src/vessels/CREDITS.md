# Saltwind small craft

These are original Saltwind Blender models with four authored levels of detail.
Each member GLB keeps the common origin of its pack, including the fittings,
control surfaces, rig or jet parts that move independently. Re-export from
the catalog with `python3 tools/assets/import_vessels.py`, followed by
`python3 tools/assets/import_finishes.py` for the shared marine textures.

| Pack | Name | Registration | Blender source | Dimensional reference supplied for the project |
| --- | --- | --- | --- | --- |
| sport-cruiser | Sport Cruiser | L3 871P A2 | SportCruiser.blend | User-supplied locker profile and helm photographs |
| motor-yacht | Motor Yacht 40 | L3 878P A2, L3 879P A2 | MotorYacht.blend | User-supplied yacht helm photographs |
| jet-190 | Bluefin | L3 872P A2 | Jet 190.blend | Yamaha Technical Review, AR190/SX190 |
| sloop-22 | Mistral | L3 873P A2 | Sloop 22.blend | Catalina Yachts, Catalina 22 Sport |
| tiki-26 | Moana | L3 874P A2 | Tiki 26.blend | James Wharram Designs, Tiki 26 study plans |
| spark | Skipper | L3 880P A2 | Skipper.blend | 2023 Sea-Doo Spark 2up 90 |
| squall-33 | Squall 33 | L3 330P A2 | Squall 33.blend | Rayglass Protector 330 Targa, see below |
| thunder | Thunder | L3 881P A2 | Thunder.blend | [Scarab 43 photo profile](https://www.boatjournal.ru/boats/fiberglass/thunder) |

Bowrider carries Saltwind's [Bluefin Bowrider](https://github.com/m-brtn/saltmarsh/tree/main/Library/packs/bowrider),
`bowrider-hull`, `bowrider-wheel`, `bowrider-gate` and `bowrider-lanyard` at four levels. Her plan, profile, beam and deadrise follow the published brochure and
photographs of the [Sea Ray SPX 210 Outboard](https://www.searay.com/eu/en/boats/spx/spx-210-outboard). They were looked at,
not copied. Names and marks belong to their respective owners.

The [lower panel](https://github.com/m-brtn/saltmarsh/tree/14a22ffbfcf5976a95273cd4fabdb10660aed387/Library/packs/bowrider#stereo-ignition-and-outlet) uses
Saltwind's Squall 33 stereo, port ignition switch and capped 12 V outlet.
All three share `marine_squall_faces_a.png` with the original instruments. The
[Bluefin key](https://github.com/m-brtn/saltmarsh/blob/main/Library/bluefin_key.py) has its own moulding.
Its enamel badge uses the wheel's `marine_lounge_a.png` and `marine_lounge_n.png` on both sides.
The [column base](https://github.com/m-brtn/saltmarsh/commit/6ab8fcea8fb26adbc7a13dc224ee688d683794b3)
seats on the lower panel. The wheel turns about its original axis.

Her engine is Saltwind's [Rivaro 200](https://github.com/m-brtn/saltmarsh/tree/main/Library/packs/bowrider-drive)
at all four levels. `bowrider-mount` holds the clamp brackets on the transom. `bowrider-tilt` holds the swivel
bracket, the ram and the trim rods, each on a joint of its own. `bowrider-harness` is the rigging sleeve on 17 joints,
with one end fixed to the splash well and the other in the engine pan.
`bowrider-drive` turns about the steering axis and the tilt tube, and `bowrider-prop` spins
on its shaft. The player and parked boats share these four meshes and
the [Rivaro finish](../materials/CREDITS.md). The 200 marking is an estimate.
After 14 seconds of acceleration in calm water, `water_planing` measured
9.275 m/s. At the game's full 9,000 N thrust and an assumed 55% propeller
efficiency, this corresponds to 152 kW at the shaft, about 206 metric
horsepower. The 200 hp class keeps the original thrust and handling.

Mistral carries Saltwind's [Rivaro 8 XL](https://github.com/m-brtn/saltmarsh/tree/main/Library/packs/sloop-22-drive)
with a four-bladed propeller. Moana carries the [Rivaro 6 XL](https://github.com/m-brtn/saltmarsh/tree/main/Library/packs/tiki-drive)
with a three-bladed propeller. Each pack supplies its own mount, drive and
propeller at four levels of detail. The mounts and drive legs stay fixed
while the rudders turn. Each propeller spins about its discharge point
in the model's waterline frame. Both use the [Rivaro sailboat sheet](../materials/CREDITS.md).

Angler carries the [sectional hull, deck and XXL centre drive](https://github.com/m-brtn/saltmarsh/tree/e3a0ca29a69e718d4280ed6988f51511d3d9cf05/Detail/Boats)
from `Library/blender/Angler.blend`. Its wing engines use two instances of
Saltwind's [XL drive](https://github.com/m-brtn/saltmarsh/tree/e3a0ca29a69e718d4280ed6988f51511d3d9cf05/Library/packs/angler-drive)
from `Library/blender/Angler Drive.blend`. Each shaft carries the three-blade
`angler-prop`. The port instance is mirrored and turns in the opposite direction
to the centre and starboard units. The sleeves on all three engines share
one skin with 17 joints for each. The two UV components encode the drive and the
place along each sleeve, keeping the six plugs fixed in their sockets.
`angler-tilt` holds the three swivel brackets with their rams and trim rods. The brackets of both
boats follow the drawings in Yamaha's owner's manuals for the
[F250 and F300](https://cdn2.yamaha-motor.eu/prod/owner-manuals/Outboard%20Engines/6KA-28199-75-E0.pdf) and the
[F175 and F200](https://www.pieces-yamaha.ca/thumbs/y/pdf/p6da2819971e.pdf).
Saltwind revision `cc3b2fc15b4bfebb3a6c73da0321415e1a9a606e` supplies the
Offshore cowls, faired legs and gearcases at all four levels. The
recessed aft intake rolls into the same surface as the shoulders and
flush access door. The intake, cowl latch and double seal follow a
user-supplied outboard reference. The swivel pin, end seals and lower
arm turn with the drive.
The 115 marking is an estimate. At full immersion and full throttle the
game's straight-ahead thrust curve peaks in useful power at 13 m/s,
giving 3,550 N × 13 m/s = 46.15 kW per drive. Assuming 55% propeller
efficiency gives about 114 metric horsepower at the shaft. The marking
rounds this to the nearest five and does not change propulsion.
The [wrap](../materials/CREDITS.md) now shows 115 alone on the back of all three
cowls. The [115 hp inline four](../sounds/CREDITS.md#angler-115-hp-inline-four-and-squall-33-400-hp-v8)
supplies the sound of each drive. The wrap and source vessels share the Saltwind terms.

Saltwind revision `58b1839a4fe666e94edac62520677d7570a44863` supplies the
Angler centre console and hardtop. The export follows revision
`f881fd83276289e6bf1ffb13025258f4caa00c3b`, including the shared radar
and switch panel and the raised lettering on both sides of the hull.
Saltwind revision `8cea61b9fd3e95bdef585b3e7e9e344df65e748b` supplies
the original four deck levels, including the open-back chairs and their
slides, the forward cooler seats, the post, hardtop mounts, parked
pantograph and foredeck fittings. The chair dimensions draw on the
[Boca Sport Gen. 2](https://tacomarine.com/taco-seating-helm-chairs-ha4-25-gen2).
Saltwind revision `eb1d504d8e2222e9b1dd93126a84959054cc7876` supplies
the console pad, displays, throttle, steering boss, compass flange, wheel
leather and quarter step, and moves the seats 0.16 m towards the wheel.
Saltwind revision `a8f39f4ea2be7a1def5f024cd33864f8d4458aef` parts the wiper
into `angler-wiper-arm`, `angler-wiper-link` and `angler-wiper-blade` and leaves
its two spindles in the deck. Its motion is `Library/wiper_motion.py` there.
Each level keeps the glass in `angler`,
the mouldings and hardware in `angler-deck`, and the display faces, bezels
and overhead electronics in `angler-station`. The chart and gauges share the marine bridge sheet.
The [overhead radio](https://github.com/m-brtn/saltmarsh/tree/770a2aad1df2685822241d711d238026af6ce496/Detail/Boats#angler-28) uses the VHF
and microphone of Gale 38 with `marine_pilot_chart.png`. The separate `angler-radio-cord` follows
the 17 joints of the pack at all four levels. The game animates it at the nearest level.
The [Canyon 306](https://www.gradywhite.com/models/canyon-306/) and
[280 Outrage](https://www.bostonwhaler.com/us/en/boats/outrage/280-outrage)
informed the console and hardtop layout. All artwork is original.

Squall 33 carries Saltwind's [Squall 33](https://github.com/m-brtn/saltmarsh/tree/main/Library/packs/squall-33): the hull with
her tube, wheelhouse and cabin, and 29 members that move or hang by themselves. Her proportions follow the
[Protector 330 Targa](https://www.rayglass.co.nz/protector/targa/330-targa/) in the builder's photographs, a
[tour](https://my.matterport.com/show/?m=5RM21oAf3Ea) of the shorter 310 and a
[listing](https://ancasta.com/boats-for-sale/new/power/protector/targa-330-special-r-edition/46526/). They were looked at,
not copied: name, livery, badge, displays, seat covers, anchor and engines are Saltwind's own. `squall-33-rode` is a run of 20 links. The
game lays it along the chain that is out.

Her two outboards are the [Saltwind 400](https://github.com/m-brtn/saltmarsh/tree/main/Library/packs/saltwind-400), a V8 with
a mount, head, rams, rods, drive and a propeller for either hand. Size, bracket and motion follow the owner's
[manual](https://www.manualslib.com/manual/4194355/Mercury-Verado-Series.html?page=71) and photographs of the Mercury Racing
[400R](https://www.mercuryracing.com/engines/r-series/400.html). The cowl is Saltwind's own. In calm water she reaches 56 knots with
the engines right down and 61 at 10° of trim, against 60 to 63 reported for the R edition of the prototype. The thrust curve was
fitted to that, so the 400 on the cowl is no measurement of the game's.

Thunder uses the Saltwind `thunder` pack, including its painted port and
starboard atlas, twin steerable nozzles and hinged reversing buckets.
Its hull stations and deck layout are reconstructed from photographs.
Both gates, their hinge axes and the moving hardware come from
the [Saltwind jet assembly](https://github.com/m-brtn/saltmarsh/blob/e3a0ca29a69e718d4280ed6988f51511d3d9cf05/Detail/Boats/twin_jet.py).
The jet propulsion and turbo are gameplay choices. The [production
article](https://manuals.plus/m/b62af86d6bffd957f01c5c4a9d574a4d1810d449b18e9e43750cd06c32cabb48.pdf#page=78)
describes three V8 engines. Reference photos are excluded. Names and marks
belong to their respective owners.

Sources live in Saltwind under `Library/blender`. The hulls use Saltwind
marine materials, wood and original markings. The canvas uses the shared
polyester weave with UV-mapped seams, reinforcement and emblems.
During export, `tools/assets/rig_vessels.py` binds each mainsail and jib to
37 animation joints at all four levels. The binding bakes the catalog
node translation into the skinned mesh and keeps the original faces,
UVs and materials. Joint zero anchors the luff. The remaining joints
drive changes in camber and movement of the trailing edge in `SailRig.h`.
See `Detail/Surfaces/Jetcraft.md`, `Detail/Surfaces/Sailcloth`,
`Detail/Surfaces/Tiki26` and `Library/packs/sloop-22` in the catalog.
The reference drawings, manuals and brand artwork are not distributed here.
These interpretations are for the game and unsuitable for construction.

## Jet 190

The folding top, the tower without its fixed cover bow and the smaller stern
signature come from [Saltwind at a8771ee](https://github.com/m-brtn/saltmarsh/tree/a8771ee211fefa35491202cfc030b2bc72045684/Library/packs/jet-190).
Six more members make up the top: three bows, the two halves of the props and
the canvas, each with its four authored levels. `rig_vessels.py` binds every
vertex of the canvas to one of the 49 rows in the `bimini` table and the roll
to a joint of its own. The arrangement follows Yamaha's canopy on the
[AR195](https://www.manualslib.com/manual/2742124/Yamaha-Ar195.html?page=72).
Clamps, slides, sag and timing are estimates. The navy cloth is Saltwind's
[sewn canvas](https://github.com/m-brtn/saltmarsh/blob/a8771ee211fefa35491202cfc030b2bc72045684/Detail/Surfaces/Marine/README.md#sewn-canvas),
one sheet for both faces. Its [sounds](../sounds/CREDITS.md) have their own notes.

`jet-190-gate`, the centre pane of the windscreen with its two latches, and the posts, buffers and catch in the hull come from
[Saltwind at 1b0b78d](https://github.com/m-brtn/saltmarsh/tree/1b0b78d/Library/packs/jet-190#walk-through-gate). The latches and
the way of the pane follow the [AR190 manual](https://www.manualslib.com/manual/3903274/Yamaha-Ar190.html?page=68). The buffers and the
catch in place of its strap, the angle and the times are estimates.

The hull, Bluefin paint, intake, impeller, swivel, gate and both actuator
members come from [Saltwind at 1574dd7](https://github.com/m-brtn/saltmarsh/tree/1574dd7e7aa41db268aa2a6bb80378e69fb685b6/Library/packs/jet-190).
All four authored levels use the same seven member IDs, including the
unchanged wheel. The [cartridge](https://github.com/m-brtn/saltmarsh/blob/1574dd7e7aa41db268aa2a6bb80378e69fb685b6/Library/jet_drive.py)
shares castings with the offshore jets. The intake, bolted mounting, ride
plate and impeller are specific to Bluefin. The game animates the published
members and attaches spray at the moving discharge.

The catalog's [helm groups](https://github.com/m-brtn/saltmarsh/tree/main/Library/packs/jet-190)
carry the original speed and pump pointers at LOD 0, plus the throttle lever,
release button and grip at LOD 0 and 1. `tools/assets/rig_vessels.py` turns
the published pivots into rigid joints. All other primitives stay unskinned.
The far levels keep the Saltwind distance meshes. The fuel gauge and
switch legends are cosmetic. The tower clearance, closed cup wells, returned
seat edges and pivot are authored in Saltwind. The [tower assembly](https://github.com/m-brtn/saltmarsh/blob/bf2224250834dcb4582e152c8ed3128bc441fb99/Library/jet_arch.py)
includes the front sockets, aft clevises, pins and fitted gaskets. The
[source notes](https://github.com/m-brtn/saltmarsh/tree/bf2224250834dcb4582e152c8ed3128bc441fb99/Library/packs/jet-190)
list the design references and fit checks. The two near levels use
`Cruiser / Jet trim` for the console pads, visor and seat covers.
The steering rim uses `Cruiser / Jet grip`, Saltwind's moulded grip pair
`marine_grip_a.png` and `marine_grip_n.png`. Bowrider's rim shares it.
The [ignition switch](https://github.com/m-brtn/saltmarsh/tree/8362e00a60364d9159459c5dc3479ca6729c0946/Library/packs/jet-190#ignition)
above Jet 190's throttle shares its lock, print and Bluefin key with Bowrider.
Saltwind's [instrument panel](https://github.com/m-brtn/saltmarsh/tree/8d91dc47f13e8aa615e57879cb50d8c87458e6f2/Library/packs/jet-190#steering-column) carries
the four-fold boot on a 92 mm bezel. The six switches clear the column to port.

## Skipper

The two-seat craft measures 2.79 × 1.18 × 1.045 m overall. Saltwind's
`Library/spark.py` joins 21 transverse sections into one hull mesh. The
editable **Skipper • hull cage** in `Skipper.blend` uses Catmull–Clark
subdivision with weighted creases along the keel, chines and footwells.
The [side](https://library.rvusa.com/owners-manual/ps/2020-Sea-Doo-Spark-om.pdf#page=62)
and [top](https://library.rvusa.com/owners-manual/ps/2020-Sea-Doo-Spark-om.pdf#page=104)
views in the 2020 operator's guide informed the silhouette. The styling also draws on
the [GTI saddle](https://www.bike-parts-sea-doo.com/diagram/14229-07-body-seat?machine_id=1244),
[hatch](https://www.bike-parts-sea-doo.com/diagram/14239-07-body-front-cover?machine_id=1244)
and [steering assembly](https://www.bike-parts-sea-doo.com/diagram/14227-03-mechanic-steering?machine_id=1244).

The [Spark 90 steering assembly](https://www.flamingomotorsports.com/Parts/Parts-Diagrams/sea-doo/watercraft/2023/002-spark-90-2up/03-mechanic-steering/345d79dc-ff48-4a10-b6e2-d46922a43aba)
and [2023 operator's guide, pp. 115–116](https://library.rvusa.com/owners-manual/ps/2023-Sea-Doo-Spark-om.pdf#page=117)
informed the deck support, wear ring and cable attachment. The steering arm
moves a pinned rod through a fixed cable guide. The model includes only
the column end of the steering cable.
The 17° column tilt and 62 mm arm radius are estimates for Skipper.
The short right throttle trigger and longer left brake and reverse lever
each pivot independently on the turning handlebar assembly.

Saltwind's `Library/spark_surface.py` supplies the original Skipper tread,
polymer and grip maps. The nearest GLBs embed all six colour and normal
maps from `Detail/Surfaces`. The second level keeps the tread colour map
for the drainage grooves. The outer two use averaged tints and adjusted
roughness. The footwells and boarding step share the tread. The knee pads
and handlebar grips share the rubber dots.
The saddle retains the shared marine vinyl. See Saltwind's
`Detail/Surfaces/Jetcraft.md` for the map scales and usage terms.

## Lettering and instruments

Saltwind's `Library/spark_livery.py` at revision `653d0b6` prints a 4096 × 2048
sheet with custom **SKIPPER 90** lettering and the Saltwind sails on both
sides. The stern carries the sails over **SALTWIND** in Avenir Next Bold.
The switches and LCD use DIN Alternate Bold. The
deck-mounted LCD uses the same atlas for live speed and drive glyphs.
The game sets the RPM bar from the simulated pump speed.

Skipper's registration and the [shared stern markings](../materials/registrations.png)
use Arial Bold. Saltwind's `Library/registrations.py` bakes the shared
texture into `Detail/Surfaces/Registrations.png`. Copy it to
`assets_src/materials/registrations.png` separately from the GLB import.
The boat material selects three digits for each hull and orients the mark
on each side. The game ships rasterized lettering only.

## Surface profile

The exported GLBs retain their portable embedded maps. The build applies
[Saltwind's shared marine finishes](../materials/CREDITS.md#shared-marine-finishes)
to named slots on every matching authored level. After importing updated vessel
members, run `python3 tools/assets/import_finishes.py ../saltmarsh/Library` from
the game repository. The build uses the checked-in copies and bindings.

The Sloop 22 masthead terminal comes from the
[revised Saltwind standing rig](https://github.com/m-brtn/saltmarsh/commit/c7e1f231d682800e5ab4f318aad6a5d19fb1bae8).
The main stays at its original area on all four levels. The shroud positions
in `tests/SailRigTests.cpp` are waterline coordinates from the published rigs.

[Saltwind's native boat assemblies](https://github.com/m-brtn/saltmarsh/tree/e3a0ca29a69e718d4280ed6988f51511d3d9cf05/Detail/Boats)
supply the stations, wheels and levers on both vessels, the Sport Cruiser
locker and swim step, and the seats in both cabins. The game places these published
members in the waterline frame of the existing hulls. Each moving part uses
the pivot in the marine profile. The glass and seat prints are [shared
assets](../materials/CREDITS.md). The four member levels use the same names
and materials as the Saltwind packs.

The Sport Cruiser's members use Saltwind revision
`17147e1416450d9769575c81a1f7b4a6ed67db05`. Its
[moulded dash](https://github.com/m-brtn/saltmarsh/blob/5e17adc2ac3cea19826278686b618e22dc1c6a12/Detail/Boats/express_cowl.py)
has a white case, a satin hood and a stitched roll that end at distinct depths
on both sides of the helm, inside the side glass. [express_glazing.py](https://github.com/m-brtn/saltmarsh/blob/5e17adc2ac3cea19826278686b618e22dc1c6a12/Detail/Boats/express_glazing.py)
builds the five panes, their mouldings and the printed border,
`express_rails.py` the rails, the gutter, the seal, the arms and the carriages of the sliding roof,
`express_wipers.py` the pantograph wipers and `express_lamps.py` the running
lights. The wipers are the member `sport-cruiser-wipers`. They move by
[express_motion.py](https://github.com/m-brtn/saltmarsh/blob/17147e1416450d9769575c81a1f7b4a6ed67db05/Library/express_motion.py),
which `src/sections/ExpressScreen.h` repeats. Each pane is a member of its own, because blended glass sorts by
instance. The roof's glass and its arms move as one. The carriages are a member of
their own: their pins lift the glass out of its opening before it slides.

The [Ternwick Gale 38 in the Saltwind catalog](https://github.com/m-brtn/saltmarsh/tree/7b7b5639d2179b7688d4a44c97ab4e22dfec5406/Library/packs/pilot-boat)
has 47 members at each of four levels. The game places the two shaft lines,
rudders, aerials, wheelhouse, flybridge, individual panes and nine parked
[wiper members](https://github.com/m-brtn/saltmarsh/blob/7b7b5639d2179b7688d4a44c97ab4e22dfec5406/Library/packs/pilot-boat/WIPERS.md)
at their supplied datums. The [access table](pilot-boat-access.json) retains
the hinge, glass and opening dimensions of the weather door and both covers.
The [six seats](https://github.com/m-brtn/saltmarsh/blob/7b7b5639d2179b7688d4a44c97ab4e22dfec5406/Detail/Boats/pilot_seat.py)
share the marine vinyl, braid and Squall trim sheets. Separate material names
keep the five sheltered seats dry. Both helms share the instruments and the radio lead
with its joints. The stowed lift extends beyond the moulded hull. The
import keeps the whole assembly on the moulded midpoint and the shared
waterline. The [deck, sole, scales and liveries](../materials/CREDITS.md)
come from the same workshop. The builder photographs and equipment drawings
linked in the [installation notes](../../devlog/2026-12-29.md#pilot) are references.
The [moulded bridge](https://github.com/m-brtn/saltmarsh/blob/7b7b5639d2179b7688d4a44c97ab4e22dfec5406/Detail/Boats/pilot_coaming.py)
retains its two air inlets at all four levels. The deck also carries
the [rescue gear](../../devlog/2026-12-29.md#rescue-equipment-and-the-open-helm)
with separate finishes for the shell, carrier, adhesive film and straps.
The [upper guard](https://github.com/m-brtn/saltmarsh/blob/7b7b5639d2179b7688d4a44c97ab4e22dfec5406/Detail/Boats/pilot_bridge.py)
includes the corner, bedded sockets and the welded feet of both arch tubes.
The two [S200 searchlights](https://github.com/m-brtn/saltmarsh/tree/7b7b5639d2179b7688d4a44c97ab4e22dfec5406/Library/packs/saltwind-s200)
on her roof and the [control head](https://github.com/m-brtn/saltmarsh/tree/7b7b5639d2179b7688d4a44c97ab4e22dfec5406/Library/packs/saltwind-control-head)
at each helm are Saltwind products with cards of their own. The manuals and photographs
behind them are in the [30 December notes](https://github.com/m-brtn/saltmarsh/blob/7b7b5639d2179b7688d4a44c97ab4e22dfec5406/devlog/2026-12-30.md#gale-38-stern-gear-helms-lights-and-cabin-gone-over).

Motor Yacht uses its fitted boarding stairs
and hooded lights, with independent shafts, bearings and rudders.
The Tiki lashings use the two published rudder weights and a stationary
joint. The line ends move with their respective gudgeons.

The [Sloop 22](https://github.com/m-brtn/saltmarsh/tree/e3a0ca29a69e718d4280ed6988f51511d3d9cf05/Library/packs/sloop-22)
cockpit includes the fitted companionway, locker lids and two stowed sheets.
The compact joinery and locker plates share the charts of the
[marine masters](../materials/CREDITS.md#shared-marine-finishes).

## Traffic ships

The Saltwind bay-traffic pack supplies [Bay 24 **Daybreak**](https://github.com/m-brtn/saltmarsh/tree/a8c6dc039fac14c3f775e2a812d402b8917dc99a/Library/packs/bay-traffic)
(`bay-sunreach`, SB 2451 SR) and [Ro-Ro 67 **Sound Runner**](https://github.com/m-brtn/saltmarsh/tree/d20078d9eb724f1653ebc0609d32103961e88160/Library/packs/bay-traffic)
(`ro-ro-channel`, SB 6310 CF). Each ship retains all four
authored levels, hull lettering and marine finishes. The [lamp list](traffic-lights.txt)
uses the positions and directions in the GLB materials. The importer checks
that they agree across all four levels.

Daybreak's hull and housed bow anchor travel together in each GLB. To compare all
four files with a Saltwind checkout, run
`python3 -B tools/assets/import_vessels.py ../saltmarsh/Library --traffic bay-sunreach --check`.
Omit `--check` to refresh that ship and the lamp list, then recalculate the saloon fields.

The [saloon light fields](../../tools/assets/traffic_irradiance.py) in
`materials/marine/traffic-*.png` store lighting calculated from these same
two level-zero exports. Both ships use the same fields through all levels.
The game tints the underside of Daybreak's roof over the passenger seats
light grey. Her exterior keeps its original enamel.
