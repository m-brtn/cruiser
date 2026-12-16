# Cruiser

A coastal boating game built on [Quench](https://github.com/m-brtn/Quench). The island town,
its vegetation, the offshore fleet, the boats and the game's shader sources live here.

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

After **Saltmarsh**, **Next cruise** selects **Bowrider**, then **Yacht**, then **Day**.
Start directly with `./build/release/cruiser --yacht` or `./build/release/cruiser --bowrider`.
The 40 m yacht starts offshore near the bridge. The second yacht remains at anchor.

Orbit below the surface while accelerating. The 6.4 m bowrider turns its outboard and the sport
cruiser turns both stern drives. The yacht's two propellers stay on fixed shafts while the rudders
turn behind them. All three use a single throttle. Release it to watch the wash disperse.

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
