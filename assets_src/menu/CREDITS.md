# Cruiser: Saltbay studio

The cyclorama comes from the [Saltwind Squall 33 film stage](https://github.com/m-brtn/saltmarsh/blob/fbf5d53/docs/squall-33/film/stage.py).
Run `tools/assets/import_menu_stage.py` in Blender 5.3 to export just that object.
The camera tracks and lighting follow [the short film](https://github.com/m-brtn/saltmarsh/blob/fbf5d53/docs/squall-33/film/reel.py).
The boats use the [game's models](../vessels/CREDITS.md).

The [music and button sounds](../sounds/CREDITS.md#main-menu) ship with the native game.

The archived home page study used the [Saltwind twin sails](https://github.com/m-brtn/saltmarsh/blob/c964457/Library/icons/emblem.svg)
on the [yard-flag print surface](../yard/CREDITS.md) from `saltwind-yard`. The game no longer builds this texture. The linear
`emblem.png` stores the edge normal in red and green, roughness in blue and
signed distance in alpha. The glass uses a softened distance field in the original
view box, with zero at half alpha and a range of ±1.6 units. Keep the mip chain
in RGBA8 to preserve the polished edges in close passes. To refresh it with Node
and FFmpeg, run

```sh
node tools/assets/import_menu_emblem.mjs ../saltmarsh/Library
```

The maker marks in `makers.png` use the [Saltwind, Bluefin and Cay Aircraft artwork](https://github.com/m-brtn/cruiser-site/tree/5451a1e/content/brands).
The fourth mark, [Ternwick Marine](https://github.com/m-brtn/saltmarsh/blob/da3c49f84a006afc9d304618081c84db4247d75c/Detail/Surfaces/Liveries/pilot-sign.svg),
comes from the Gale 38 wheelhouse sheet. The dark lettering and orange bow use lighter inks in the studio.
Export the four marks with `python3 tools/assets/import_menu_marks.py ../cruiser-site ../saltmarsh` and librsvg.
Angler shows the boat name and class without a separate maker mark.

The rounded samples in `swatches.png` come from the stock Saltwind surfaces and
[alternate fleet liveries](../materials/CREDITS.md#fleet-liveries). On macOS, with librsvg
and the original surfaces installed, run the following from the Saltwind catalog root.

```sh
sh Detail/Surfaces/Liveries/samples.sh ../cruiser/assets_src/materials/liveries Detail/Surfaces ../cruiser/assets_src/menu/swatches.png
```

Conditions draws five symbols in the interface over a live view of the sea. The old
reference images are kept out of the game build. Each archived strip
holds Day, Dawn, Sunset, Night and Storm from the same camera on one map.
Run these commands from the game root with a native Release build.

```sh
capture_weather() {
    local script="$1" strip="$2"
    shift 2
    local folder="$PWD/build/$strip"
    mkdir -p "$folder"
    build/release/cruiser "$@" --frame-size 768x480 --offscreen --no-settings --no-audio \
        --script "$PWD/scenarios/menu_weather_$script.txt" --user-dir "$folder" &&
    ffmpeg -v error -y -framerate 1 -start_number 0 -i "$folder/tile%d.png" \
        -vf 'scale=384:240:flags=lanczos,format=rgb24,tile=1x5' -frames:v 1 "assets_src/menu/$strip.png"
}
capture_weather images weather --section water
capture_weather bay weather-bay --isles
capture_weather keys weather-keys --menu
```
