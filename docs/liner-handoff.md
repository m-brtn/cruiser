# Hesperine and Marisande · upper decks

The maintainer paused the refit for a handoff. Resume with final packaging and checks. Both repositories use the branch `flagship-upper-decks`. Keep them together. Read the game's plan and both AGENTS files first. The Saltwind skills are `.agents/skills/flagship-boat/SKILL.md` and `.agents/skills/saltwind-objects/SKILL.md`. Read the game's Quench workflow before running the build.

## What to preserve

- The two 270 m ships are traffic vessels. Ship motion, bridge readouts, scanners, wind instruments, carriage wipers, the moving pool roof and the lighting circuits follow the ship. The anchors stay housed in the game. The lowering sequence belongs to Blender. There is no new playable ship, audio or traffic windscreen water simulation.
- Work on surfaces visible from outside, through glazing or through actual travel. The maintainer explicitly asked to skip hidden internals and performance measurements. Existing workshop studies can stay in Blender. Keep `studio_only` objects out of exports. The latest pass omits closed swivel bearings, hidden clamps and threads. Mounted downlights keep the visible trim and diffuser.
- Saltwind owns the models, four detail levels, maps, material names and placements. The loose collection has 77 entries, including the espresso machine, grinder and cups. Keep reusable equipment individually accessible. Make no geometry in the game or import scripts. Consult real drawings and photographs before further geometry edits.
- The complete sources and references are in Saltwind `docs/port/upper-decks.md`, `docs/port/ship-liner.md`, `Detail/Boats/Liner/`, `Detail/Boats/liner_*.py`, `Library/port_more_liner*.py` and `Library/packs/saltwind-furnishings/README.md`. Game notes are in [the first pass](../devlog/2027-01-01-liner.md) and [the upper decks](../devlog/2027-01-02-liner.md). Preserve the distinction between measured values and estimates.
- For presentation use Blender Cycles, including `Detail/Boats/liner_at_sea.py` and `liner_portraits.py`. Use the game for technical checks. The photographs are development renders. Earlier wide views predate some fittings.

## Start here

Use the existing dedicated worktrees if available. On this Mac they are `/private/tmp/flagship-saltwind` (repository `m-brtn/saltmarsh`) and `/private/tmp/flagship-cruiser` (`m-brtn/cruiser`). On a different machine use two checkouts at the same branch with Git LFS hydrated. Fetch both remotes and review newer main changes before incorporating them. Other people are working in these repositories. Leave unrelated worktrees, assets and untracked files alone.

The latest importer comparison passed for 811 exported levels and 180 maps across 28 ships. The 308 loose furnishing GLBs were checked after the omissions. The latest bar lighting is an **80-sample preview**. The earlier game checks predate the bar. The last rebuild stopped during CMake regeneration because a local dependency override pointed into a missing Outpost build tree, first at Jolt Physics. The new bar tests and expanded scenario have yet to run. No fresh code failure was observed at that point.

### 1. Refresh the Saltwind elevations and catalogue

Use a shell with brace expansion. Adjust paths as needed. The existing Python environment is `/private/tmp/liner-env`. It includes NumPy, Pillow, SciPy, Shapely, fontTools and mapbox-earcut. Run commands in order and stop on failure.

```sh
export SW=/private/tmp/flagship-saltwind
export GAME=/private/tmp/flagship-cruiser
export PATH="/private/tmp/liner-env/bin:$PATH"
cd "$SW/Library"
python -B furnishings.py --check
python -B furnishings_check.py
python -B port_more_liner_cameras.py
python -B port_more_liner.py --near
python -B port_more_liner_station_check.py
python -B port_more_liner_bake.py
python -B port_more_liner.py
python -B port_more_liner_station_check.py
python -B normal_check.py --strict saltbay-ships-liner
python -B port_more_liner_check.py hesperine
python -B port_more_liner_check.py marisande
python -B port_more_liner_upper_check.py
```

Update the dimensions, pack totals, maps and light fields in `docs/port/ship-liner.md` from the finished pack. The full ship library and distant sheets still reflect the earlier fit. Rebuild them even if the close model looks right.

```sh
cd "$SW"
B=/Applications/Blender.app/Contents/MacOS/Blender
T=$(mktemp -d)
"$B" -b --factory-startup -t 4 --python-exit-code 1 -P Library/vegetation_blend.py -- Library/packs/saltbay-ships-liner "$T"
"$B" -b --factory-startup -t 4 --python-exit-code 1 -P Library/preview.py -- "$T" ship-hesperine-sea ship-hesperine-port ship-marisande-sea ship-marisande-port port-far-hesperine port-far-marisande ship-liner-lights
"$B" -b --factory-startup -t 4 --python-exit-code 1 -P Library/port_more_liner_blend_check.py
cd "$SW/Library"
python -B check.py
```

The previous whole-library check stopped on missing port vehicle previews starting with `thumbs/port-car-sedan-plain.png`. Check current upstream first. If still blocked, run the real checker on both relevant packs and disclose the unrelated gap. Do not edit the vehicles.

```sh
P=$(mktemp -d)
ln -s "$SW/Library/packs/saltbay-ships-liner" "$P/saltbay-ships-liner"
SALTWIND_DATA="$SW/Library/packs/saltwind-furnishings" SALTWIND_PACKS="$P" python -B check.py
```

### 2. Refresh the game from those packs

```sh
cd "$GAME"
python3 -B tools/assets/import_ships.py "$SW"/Library/packs/{bay-traffic,saltbay-ships-coasters,saltbay-ships-feeder,saltbay-ships-liner}
python3 -B tools/assets/import_ships.py "$SW"/Library/packs/{bay-traffic,saltbay-ships-coasters,saltbay-ships-feeder,saltbay-ships-liner} --check
uv run --python 3.12 --with embreex --with numpy --with pillow python -B tools/assets/traffic_irradiance.py --ship ship-hesperine
uv run --python 3.12 --with embreex --with numpy --with pillow python -B tools/assets/traffic_irradiance.py --check
```

Use the default 512 samples. The sisters share four fields including the pool bar. There are six traffic fields in the game. Preserve other ships' maps. Leave `ships.txt` and `models.cmake` entirely to the importer.

### 3. Reconfigure and verify Cruiser: Saltbay

Use the pinned Quench dependencies. Avoid reusing the stale absolute paths in the old cache or `upper-deps.txt`. A clean configure in the dedicated worktree can fetch the pinned versions. A new build directory also avoids altering the old tree. Keep the ship input at this checkout's own `assets_src`.

```sh
cd "$GAME"
cmake --preset release -B build/liner-release
cmake --build build/liner-release --target cruiser ship_tests port_site_tests -j 8
ctest --test-dir build/liner-release --output-on-failure -R '^(ships|port_site)$'
ctest --test-dir build/liner-release --output-on-failure -R '^(isles_liner_decks|isles_traffic|isles_port_ships|isles_ship_contacts)$'
python -B tools/check_traffic_lights.py build/liner-release/checks/isles_traffic
```

Check that all six names actually ran. Inspect logs and captures at 960 × 540 and higher resolution. The expanded `scenarios/isles_liner_decks.txt` checks both sisters, the bar by day and night, wind and radar movement, wet and parked blades, opposite thruster pitch and three roof positions. Check the moving ship stays together. Verify normal indirect lighting and shadows, close and distant lamps, both sides at 170 m and across the bay, daylight, sunset, night and storm. Confirm no dark band at the distance change. Compare nearby glazing, lettering and furniture with the reference photographs. Preserve the actual timing of the roof and wipers if a scenario needs more time.

Resolve any issues in Saltwind first and repeat the dependent steps. Record actual results and estimates, update the large ship rules if required, and remove this temporary handoff before final integration. Follow each repository's validation, Git LFS and branch cleanup rules. Keep work on the two feature branches until it has passed and been looked at.
