Strand Key, Dune meadow, Beach daisies and Floating driftwood are original
Saltwind models. Source and placement in Library/blender/StrandKey.blend
and Library/packs/strand. The game uses the full beach and branch and all
four levels of both ground covers. Levels 2 and 3 include Saltwind's
Strand clumps atlas baked from the original grass and leaf meshes.
Tree and shrub references use the existing vegetation exports and credits.
No reference screenshots are bundled.

Tern Spit is an original Saltwind coastal model by the Cruiser project.
Library/tern.py and Library/packs/tern-spit contain its sounding lines,
survey mesh, sediment and vegetation channels and planting plan. All four
catalog levels reference one surface with its pivot 38 m below mean sea
level. The planting plan uses mean sea level as its datum. The standalone
game uses this surface and instances of the credited vegetation
and reef models. No third-party map data is included.

The great bay is an original Saltwind island by the Cruiser project, invented
and not surveyed from a real one. Library/greatbay.cpp writes great-bay.survey
(heights, plant cover, rock, sand and light), Library/greatbay_plants.cpp
writes great-bay.plants. After the yard pass, Library/greatbay_keys.py adds
the outer southwest reef, its sand spits and their planting to the same two
files, bringing the total to 1,870,734 plants and stones. great-bay-ground.png
holds four fine patterns of the ground, packed by Library/greatbay_maps.py:
painted turf and leaves, the rock of
[Rock Face 03](https://polyhaven.com/a/rock_face_03) by Dario Barresi and
Rico Cilliers (CC0) and the gravel of Saltwind's reef pavement described below.
great-bay-plants.png and great-bay-relief.png are pictures of the Highland
models and of Saltwind's coconut palms, fan palm and mangroves, taken by
Library/impostors.py. The scans on those models are in the
[vegetation credits](../vegetation/CREDITS.md). Species, sources and estimates
are in Library/packs/highland/README.md. No reference photography and no
third-party map data is included.

The two Great Bay summit sites are original
[Saltwind models](https://github.com/m-brtn/saltmarsh/tree/main/Library/packs/summit-stations).
The game uses all four authored levels of `weather-radome`, `summit-tower`,
`antenna-mast`, `radar-compound` and `mast-compound`. Each GLB is the catalog
export with its original pivot, materials and vertex colours. The metal and
concrete use the [house maps](../saltmarsh/House-Credits.md). The membrane
weathering is original Saltwind artwork. The gravel combines the stone and
reef pavement channels of the Great Bay surface credited above. Saltwind's
[`summit_weather.py`](https://github.com/m-brtn/saltmarsh/blob/main/Library/summit_weather.py)
supplies matching OpenGL normals and roughness for both the laminate and the gravel.
To refresh these models from the game root, run
`python3 -B tools/assets/import_summits.py ../saltmarsh/Library`. Add
`--check` to compare the exports without changing them.

Coral Garden and its surface maps are original Saltwind work for Cruiser.
The six Coast models coral-tubes, coral-vase, coral-brain, coral-scroll,
coral-staghorn and coral-elkhorn retain all four published detail levels.
Library/packs/corals holds the meshes, pigments and eastern lagoon layout.
Library/packs/tern-spit supplies the independent outer lip garden and
the western Sea Trials bed fragment surveyed from Cruiser. The finished
game includes no reference photography.

Coral Spurs uses all four Saltwind Coast levels of reef-lagoon and reef-lip.
Saltwind authored the supporting limestone, shell grit, angular fragments,
young plate colonies and site-specific pigments. The reef pavement colour,
normal and packed surface maps combine the CC0 Tidal limestone textures
credited below with original calices and shell deposits. The first record
of each garden plan locates the supporting shelf in the game. The filmed
Sea Trials bed remains a separate site.

Cleft limestone, Undercut reef ledge and Limestone spur are original Saltwind
Coast assets. Library/blender/Reef.blend and Library/packs/reef contain the
source and four authored levels of reef-cleft, reef-scarp and reef-spur.
Linear vertex colours carry the limestone and algae patina.
The packed colour and OpenGL normal maps are 1K reductions of
[Rock Face 03](https://polyhaven.com/a/rock_face_03) by Dario Barresi and
Rico Cilliers (CC0). Cruiser shares the original scans with the shore.
See [material credits](../materials/CREDITS.md).

Turtle grass is an original Saltwind model for Cruiser: Saltbay. The four
runner sections eelgrass-1 through eelgrass-4 and all their detail levels
come from Library/packs/eelgrass and Library/blender/Seagrass.blend.
Library/eelgrass.py builds the leaves with vertex colour and a length
coordinate for water motion. No photographs are included.
