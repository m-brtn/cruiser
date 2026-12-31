"""Repeat a spray take at the helm with the regular game and its 120 Hz scenario clock."""

import argparse
import csv
from dataclasses import dataclass
import math
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[1]
VIEW = {"ahead": (), "port": ("rightx -.81", "righty -.29"), "starboard": ("rightx .62",),
        "ride": (), "storm": ()}
PATTERNS = "0ABCD"
BOATS = ("sport", "squall", "angler", "pilot", "jet", "bowrider")
READINGS = ("boat_speed", "bow_blows", "bow_litres", "bow_met",
            "glass_cover", "glass_sides", "glass_port", "glass_starboard")


@dataclass(frozen=True)
class Route:
    script: str
    flags: tuple
    start: float
    stills: tuple
    seconds: int = 9

    @property
    def frames(self):
        return 60 * self.seconds


BAY = Route("isles_glass_surge", ("--isles",), 5.2, (60, 70, 80, 84, 93, 145, 192, 195, 218, 360))
STORM = Route("isles_glass_storm", ("--isles",), 4., (0, 60, 115, 175, 200, 237, 321, 359, 455, 521))
LAGOON = Route("water_glass_lagoon", (), 6.4, (76, 96, 123, 194, 311, 313, 316, 328, 368, 407))
RIDE = Route(LAGOON.script, (), LAGOON.start, (114, 144, 311, 336, 672, 705, 924, 1098, 1236, 1428), 24)


def ride_controls(route, boat):
    """An axis command takes one tick between captures. Keep both glances and steering on the game clock."""
    if route is STORM:
        gated = boat in ("jet", "bowrider")
        # From Angler's seat the opening is almost ahead. On Jet 190 look down at the low wing.
        yaw, pitch = {"sport": (.72, -.12), "squall": (.43, -.14), "angler": (.36, -.39),
                      "pilot": (.57, -.39), "jet": (.54, .50), "bowrider": (.61, .08)}[boat]
        turns = ((2.1, 3., yaw, pitch), (4.15, 5.1, 0, 0))
        cues = {210: f"expect rider_glance > {int(65 * yaw)}", 325: "expect rider_glance < 1"}
        if gated:
            cues[355] = "expect wipers == 0"
        else:
            cues.update({330: "set wipers 2", 355: "expect wipers == 2",
                         418: "set wipers 3", 465: "expect wipers == 3"})
    else:
        turns = ((.18, 1.34, .53, -.115), (1.34, 2.7, .73, -.13), (2.93, 4., 0, 0),
                 (8.75, 10.06, -.79, -.29), (10.06, 11.85, -.86, -.27), (12., 13.2, 0, 0))
        cues = {114: "expect rider_glance > 45", 672: "expect rider_glance < -60",
                903: "set wipers 2", 924: "expect wipers == 2", 1019: "set wipers 3",
                1098: "expect wipers == 3", 1209: "set wipers 0", 1428: "expect boat_yaw > 100"}

    def ease(t):
        return .5 - .5 * math.cos(math.pi * max(0., min(t, 1.)))

    last = [0., 0., 0.]
    for frame in range(route.frames):
        t = (frame + 1) / 60
        x = y = 0.
        for start, end, yaw, pitch in turns:
            if t <= start:
                break
            f = ease((t - start) / (end - start))
            x += (yaw - x) * f
            y += (pitch - y) * f
        rudder = -.75 * ease(min((t - 18.14) / .61, (21.5 - t) / .75)) if 18.14 < t < 21.5 else 0.
        demand = (round(x, 5), round(y, 5), round(rudder, 5))
        # Alternate pitch and yaw while turning the head. The wheel moves after both glances.
        between = "wait .005"
        for j in (frame % 2, 1 - frame % 2, 2):
            if last[j] != demand[j]:
                axis = ("rightx", "righty", "leftx")[j]
                last[j] = demand[j]
                between = f"gamepad axis {axis} {last[j]}"
                break
        yield cues.get(frame), between


def scenario(pattern, view, movie, route, boat):
    source = (ROOT / "scenarios" / (route.script + ".txt")).read_text()
    approach, marker, _ = source.partition("# End of the shared approach")
    if not marker:
        raise ValueError(f"Check the shared approach in {route.script}.txt")
    if route is STORM or boat != "sport":
        board = "set cruise squall" if route is STORM else "set cruise day" if route is BAY else "set helm 1"
        if approach.count(board) != 1:
            raise ValueError(f"Check the boarding command in {route.script}.txt")
        approach = approach.replace(board, "set cruise " + ("day" if boat == "sport" else boat))
    lines = [approach.rstrip(), f"set glass_surge {PATTERNS.index(pattern)}"]
    if route in (RIDE, STORM):
        lines.extend(["set helm_hud 0", "until time >= 3.2 60", "gamepad attach"])
    elif VIEW[view]:
        lines.extend(["until time >= 3.2 60", "gamepad attach", "wait .15"])
        lines.extend("gamepad axis " + cue for cue in VIEW[view])
    # Accumulated time can miss an exact second by a rounding error. Wait for the closest tick.
    lines.append(f"until time >= {route.start - .5 / 120:.6f} 60")
    if VIEW[view]:
        lines.append("expect rider_glance != 0")
    controls = ride_controls(route, boat) if route in (RIDE, STORM) else None
    for i in range(route.frames):
        cue, between = next(controls) if controls else (None, "wait .005")
        if cue:
            lines.append(cue)
        if i % 3 == 0:
            for name in READINGS:
                lines.append(f"expect {name} >= 0")
        # A capture occupies one tick. Leave the other tick to the game, including when skipping a still.
        lines.append(f"capture view{i:04}.png" if movie or i in route.stills else "wait .005")
        lines.append(between)
    lines.extend(["up W", "quit", ""])
    return "\n".join(lines)


def check(log, movie, route, size="1920x1080"):
    captures = re.findall(rf"captured view(\d{{4}})\.png \({size}, frame (\d+),", log)
    expected = range(route.frames) if movie else route.stills
    first = round(route.start * 120)
    if [(int(i), int(f)) for i, f in captures] != [(i, first + 2 * i) for i in expected]:
        raise ValueError("The simulation or capture cadence changed. Check the timestamps before comparing takes.")
    samples = re.findall(r"scenario: ok +line \d+: (\w+) >= 0 \(actual ([^)]*)\)", log)
    if ", 0 failed" not in log or [key for key, _ in samples] != list(READINGS) * (route.frames // 3):
        raise ValueError("Missing or out-of-order glass readings. Check the game log.")
    return [value for _, value in samples]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pattern", choices=list(PATTERNS), help="0 for the original or A–D for a trial")
    parser.add_argument("view", choices=VIEW, help="ride turns in the lagoon, storm looks to windward in Great Bay")
    parser.add_argument("--boat", choices=BOATS, help="Defaults to Squall 33 in storm and Sport Cruiser elsewhere. "
                                                     "Use pilot for Gale 38.")
    parser.add_argument("--light", action="store_true", help="768x432, one worker and at most 16 game frames per wall second")
    parser.add_argument("--lagoon", action="store_true", help="repeat the helm recording in the home lagoon")
    parser.add_argument("--stills", action="store_true", help="take ten PNGs without encoding a movie")
    args = parser.parse_args()
    if args.boat is None:
        args.boat = "squall" if args.view == "storm" else "sport"
    if args.view == "ride" and args.boat != "sport":
        parser.error("Only Sport Cruiser follows the pilot boat. Choose ahead, port, starboard or storm.")
    if args.view == "storm" and args.lagoon:
        parser.error("The storm crossing starts in Great Bay. Remove --lagoon.")
    movie = not args.stills
    if movie and not shutil.which("ffmpeg"):
        parser.error("Recording a movie needs FFmpeg with libx264.")
    game = ROOT / "build/release/cruiser"
    if not game.exists():
        parser.error("Build cruiser with the release preset first.")
    route = {"ride": RIDE, "storm": STORM}.get(args.view, LAGOON if args.lagoon else BAY)
    take = ("lagoon-" if route in (LAGOON, RIDE) else "") + f"{args.pattern}-{args.view}"
    if args.boat != "sport":
        take = f"{args.boat}-{take}"
    size = "768x432" if args.light else "1920x1080"
    out = Path(tempfile.mkdtemp(prefix=f"glass-{take}-", dir=ROOT / "build"))
    print(out, flush=True)
    script, log = out / "take.txt", out / "game.log"
    script.write_text(scenario(args.pattern, args.view, movie, route, args.boat))
    with tempfile.TemporaryDirectory(dir=out) as scratch:
        frames = Path(scratch) if movie else out
        command = [game, *route.flags, "--offscreen", "--no-settings", "--frame-size", size,
                   "--user-dir", frames, "--script", script]
        env = os.environ.copy()
        if args.light:
            command.extend(["--worker-threads", "1", "--no-audio"])
            env["SDL_MAIN_CALLBACK_RATE"] = "16"
        if movie:
            command.extend(["--audio-capture", "take.wav"])
        with log.open("w") as stream:
            subprocess.run(command, cwd=ROOT, env=env, stdout=stream, stderr=subprocess.STDOUT, check=True)
        values = check(log.read_text(), movie, route, size)
        with (out / "coverage.csv").open("w", newline="") as stream:
            rows = csv.writer(stream)
            rows.writerow(("frame", "seconds", *READINGS))
            for i in range(0, route.frames, 3):
                start = i // 3 * len(READINGS)
                rows.writerow((i, f"{i / 60:.2f}", *values[start:start + len(READINGS)]))
        if movie:
            threads = ["-threads", "1"] if args.light else []
            subprocess.run([
                "ffmpeg", "-v", "error", *threads, *(["-filter_threads", "1"] if args.light else []),
                "-framerate", "60", "-i", frames / "view%04d.png",
                "-ss", str(route.start), "-i", frames / "take.wav", "-t", str(route.seconds), "-c:v", "libx264",
                *threads, "-crf", "15", "-preset", "veryfast" if args.light else "fast", "-g", "60", "-pix_fmt", "yuv420p",
                "-vf", "scale=in_range=full:out_range=tv:out_color_matrix=bt709",
                "-colorspace", "bt709", "-color_trc", "bt709", "-color_primaries", "bt709",
                "-c:a", "aac", "-b:a", "192k", "-af",
                f"afade=t=in:d=0.03,afade=t=out:st={route.seconds - .06:.2f}:d=0.06",
                "-movflags", "+faststart", out / f"{take}.mp4",
            ], check=True)
            for i in route.stills:
                shutil.copyfile(frames / f"view{i:04}.png", out / f"view{i:04}.png")


if __name__ == "__main__":
    main()
