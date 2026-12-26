# Cruiser: Saltbay studio

Reshoot the two films from the current game checkout on macOS. Studio rebuilds the game scene, runs the recorded camera and control cues, then edits the new pictures. The reference sheets never supply footage.

| Film | Reference | Edit at 24 fps | Sound |
| --- | --- | --- | --- |
| `demo` | [Sea Trials EN V7](demo/storyboard.jpg) | [23 shots](demo/edit.csv) · 1 min 43 s | Live game audio, English instruments and [11 chapters](demo/chapters.txt) |
| `promo` | [Saltwater Rush V11](promo/storyboard.jpg) | [15 shots](promo/edit.csv) · 36.25 s | Local V11 mix when available, otherwise live game audio |

## Start here

Use the repository root as the working directory. Install the [game build tools](../README.md#play-on-macos), Git LFS, CMake 3.28 or later, Ninja, Python 3.13 and FFmpeg with libx264 and ffprobe. Use a Metal-capable Mac with the Xcode Metal tools and the system fonts Avenir Next and Helvetica Neue.

```sh
git lfs pull
./studio/studio list
./studio/studio setup
./studio/studio preview promo --take eyes
```

`list` checks the edit sheets and prints the start time, take, shot and frame count using only Python's standard library. The first preview or render also runs setup if needed. Run setup again after changes to [requirements.txt](requirements.txt).

The preview plays through the take offscreen at 960 × 432. The contact sheet shows the first, middle and last edited frames of each shot. Check the second row of `eyes` for the Jet 190 turn from the helm. Preview the whole film after moving a shoreline or changing boat physics.

```sh
./studio/studio preview demo
./studio/studio preview promo
./studio/studio render demo --take jet
./studio/studio render demo
./studio/studio render promo
./studio/studio render all
```

For the short form, run `export PATH="$PWD/studio:$PATH"` from the repository root. Then `studio render all` works from any directory. Each run gets a new directory. No command uploads, publishes or replaces a master.

## What changes with the game

The [filming target](Studio.cmake) uses the current sources, assets, shaders and Quench configuration in `build/release`. A new build uses the game's pinned Quench revision. An existing engine override stays in effect. The regular game does not include the director or the raw frame writer.

Each recorded frame advances five physics steps at 120 Hz. Slow rendering changes the wall time of the shoot. Camera moves, control cues and edit points stay on the same timeline. The game still computes the vessel's position, attitude, wake, light and audio. Changes to physics or terrain can change the framing. Adjust the affected take and preview it again. The storyboard is a visual reference, not a pixel match.

## Adjust a shot

1. Look up the take in [demo/edit.csv](demo/edit.csv) or [promo/edit.csv](promo/edit.csv). Each row selects a zero-based first frame and a count from a named shot. Rows define the final order. Keep the 2,472 and 870 frame totals aligned with the chapters and soundtracks.
2. Edit the corresponding file in [demo/takes](demo/takes/) or [promo/takes](promo/takes/). These are Quench scenarios with one shorthand. For example, `frames spray 0 90` records 90 consecutive frames, starting at `spray000.raw`. Preserve the waits, including the run-up before the camera starts.
3. Preview the take. Use `--take sun` for both demo bookends or `--take solar` for the promo finale. The finale records both daylight and moonlight, dissolves over frames 84–143 and continues on the moon take from frame 144.
4. Render the film to include its entire edit and soundtrack. A single-take render includes only the selected shots. The demo reads instrument values from the new telemetry. If the timing changes, update the [captions](demo/overlay.py), [sound edits](demo/audio.py) and chapter boundaries together.

[Director controls](src/Director.h) use metres, seconds and degrees.

| Directive | Meaning |
| --- | --- |
| `set track` | Duration followed by two comma-separated camera keys. Each key contains yaw, pitch, distance, target height, longitudinal offset, lateral offset, vertical field of view, height follow and roll. The camera follows the subject's heading. |
| `set bearing` | Same keys with a world-relative heading. |
| `set deck` | A camera fixed to the boat: metres to starboard, up and aft, then yaw, pitch and vertical field of view. Two such keys after a duration move it from one to the other. It heels and pitches with her. |
| `set lock 1` | Anchor the camera path to the current boat position and yaw. Release with `set lock 0`. |
| `set cue 0,1,1,1.76,1,-1` | Timed triples of seconds, power and helm. This example holds full power and changes from right to left at 1.76 seconds. |
| `set rider_view 1` | Use the helm camera. The next track or bearing returns to the exterior camera. |
| `set duo` and `set aircam 1` | Stage a floatplane at x, z and yaw alongside the boat, then follow the plane. |

A track holds for six frames before moving. A `wait .245` lets it settle before recording. See [the Jet 190 take](promo/takes/eyes.txt) for a complete example.

## Restore the promo soundtrack

The approved V11 master contains the music and effects mix. It stays local in `studio/promo/mix.m4a` and is excluded from Git. On a new machine, import the authorized master once to reproduce the original sound.

```sh
./studio/studio import-mix "/path/to/Cruiser-Saltwater-Rush-V11-4K.mp4"
```

The importer copies the first stereo 48 kHz AAC track and checks its length. It refuses to overwrite a local mix. The full promo uses that track without re-encoding. If the file is absent, the promo uses the game audio recorded with each take and has no music. The demo always uses fresh stereo audio.

## Outputs and troubleshooting

- Find the JPEG preview or the 3840 × 1728 and 1920 × 864 H.264 masters in `dist/studio/<run>/`. Both videos use 24 fps, BT.709 and stereo AAC.
- Find expanded scenarios, capture logs, WAV recordings and intermediate shots in `build/studio/runs/<run>/<film>/`. The console prints both paths. After delivery, the run directory under `build` can be removed independently of the masters.
- Allow at least 30 GiB free for a normal full shoot after building. The largest raw take is about 22.5 GiB. By default Studio removes its raw frames after editing each take. Use `--keep-frames` only when needed. Both films together then retain about 96 GiB of RGB data.
- If recording stops, inspect the take log for a failed scene command, unexpected resolution, missing frames or camera position. The Jet 190 helm shot checks the steering reversal. The flight take checks that both floats lift clear. Correct the cue or route before the next shoot.
- [Frames.cpp](src/Frames.cpp) uses Quench's internal capture writer. When updating Quench, check its capture interface and the log format consumed by [capture.py](capture.py). [edit.py](edit.py) handles shot assembly, sound and delivery.

## Credits

The reference sheets use footage from Cruiser: Saltbay. The game retains the model and material credits in [assets_src](../assets_src/). Studio uses the installed macOS fonts at render time. The V11 soundtrack is supplied separately by the project owner. Keep its distribution rights separate from the source code.
