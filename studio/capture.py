"""Expand take sheets into native Quench scenarios and capture live telemetry."""

import csv
import math
import re
import shutil
import subprocess
from dataclasses import dataclass
from pathlib import Path

HERE = Path(__file__).resolve().parent
PROJECT = HERE.parent
FPS = 24
MASTER = (3840, 1728)
SIZES = {
    "demo": {"sport": (5760, 2592), "jet": (5760, 2592)},
    "promo": {
        "firstlight": (5760, 2592),
        "sport": (5760, 2592),
        **dict.fromkeys(("crest", "light", "eyes", "lift5", "gold"), (4800, 2160)),
    },
}


@dataclass(frozen=True)
class Cut:
    take: str
    shot: str
    first: int
    frames: int

    def indices(self):
        return range(self.first, self.first + self.frames)

    def samples(self):
        return (self.first, self.first + self.frames // 2, self.first + self.frames - 1)

    def source(self, i):
        if self.shot == "sunset" and i >= 144:
            return ("lunar", "moon", i)
        return (self.take, self.shot, i)


def filename(name, index):
    return f"{name}{index:03}.raw"


def script(film, take, size):
    source = HERE / film / "takes" / f"{take}.txt"
    lines = []
    frames = []
    for number, line in enumerate(source.read_text().splitlines(), 1):
        if line.startswith("frames "):
            _, name, start, count = line.split()
            if not name.isidentifier() or int(count) < 1 or int(start) < 0:
                raise ValueError(f"{source}:{number} invalid frame range")
            for i in range(int(start), int(start) + int(count)):
                frames.append(filename(name, i))
                lines.append("capture " + frames[-1])
        elif line.startswith("capture "):
            raise ValueError(f"{source}:{number} use a frames directive")
        elif line.startswith("expect render_w =="):
            lines.append(f"expect render_w == {size[0]}")
        elif line.startswith("expect render_h =="):
            lines.append(f"expect render_h == {size[1]}")
        else:
            lines.append(line)
    if not frames or len(frames) != len(set(frames)):
        raise ValueError(f"{source}: empty or duplicate capture names")
    return "\n".join(lines) + "\n", frames


def edit(film):
    with (HERE / film / "edit.csv").open(newline="") as stream:
        cuts = [
            Cut(row["take"], row["shot"], int(row["first"]), int(row["frames"]))
            for row in csv.DictReader(stream)
        ]
    total = sum(c.frames for c in cuts)
    if total != {"demo": 2472, "promo": 870}[film] or len(
        {c.shot for c in cuts}
    ) != len(cuts):
        raise ValueError(
            f"Check the {film} edit against the soundtrack and chapter durations"
        )
    available = {}
    for cut in cuts:
        if not cut.take.isidentifier() or not cut.shot.isidentifier() or cut.frames < 1:
            raise ValueError(f"Invalid edit: {cut}")
        for i in cut.indices():
            needed = [cut.source(i)]
            if cut.shot == "sunset" and 83 < i < 144:
                needed.append(("lunar", "moon", i))
            for take, shot, index in needed:
                if take not in available:
                    available[take] = set(script(film, take, MASTER)[1])
                if filename(shot, index) not in available[take]:
                    raise ValueError(f"Missing frame {shot} {index} in {take}")
    return cuts


def resolution(film, take, preview):
    return (960, 432) if preview else SIZES[film].get(take, MASTER)


def telemetry(text, names, size):
    """Match the actual index on the capture, even when warm-up takes longer."""
    ids = {}
    values = {}
    for line in text.splitlines():
        if line.startswith("STUDIO "):
            _, number, *data = line.split()
            values[int(number)] = [float(v) for v in data]
        hit = re.search(r"captured (\w+\.raw) \((\d+)x(\d+), frame (\d+),", line)
        if hit:
            name, w, h, frame = hit.groups()
            if (int(w), int(h)) != size:
                raise ValueError(f"Unexpected resolution {w}x{h} at {name}")
            ids[name] = int(frame)
    if list(ids) != names or not values.keys() >= set(ids.values()):
        raise ValueError("Missing or out-of-order frames or camera samples")
    for name, i in ids.items():
        row = values[i]
        if len(row) not in (18, 22) or not all(math.isfinite(x) for x in row):
            raise ValueError(f"Invalid telemetry at {name}")
    return ids, values


def capture(exe, folder, film, take, preview):
    destination = folder / take
    destination.mkdir()
    size = resolution(film, take, preview)
    body, names = script(film, take, size)
    need = len(names) * size[0] * size[1] * 3
    if shutil.disk_usage(folder).free < need + 2 * 1024**3:
        raise RuntimeError(f"Need {need / 1024**3 + 2:.1f} GiB free for {take}")
    scene = folder / (take + ".txt")
    scene.write_text(body)
    log = folder / (take + ".log")
    print(
        f"Capture {film}/{take} · {len(names)} frames at {size[0]}x{size[1]}",
        flush=True,
    )
    with log.open("wb") as stream:
        run = subprocess.run(
            [
                exe,
                "--offscreen",
                "--frame-size",
                f"{size[0]}x{size[1]}",
                "--no-settings",
                "--user-dir",
                destination,
                "--script",
                scene,
                "--audio-capture",
                "take.wav",
            ],
            check=False,
            cwd=PROJECT,
            stdout=stream,
            stderr=subprocess.STDOUT,
        )
    text = log.read_text(errors="replace")
    if run.returncode or "FAIL line" in text or "audio: captured take.wav" not in text:
        raise RuntimeError(f"Recording failed. See {log}")
    for name in names:
        if (destination / name).stat().st_size != size[0] * size[1] * 3:
            raise ValueError(f"Incomplete RGB frame: {name}")
    ids, values = telemetry(text, names, size)
    if film == "promo" and take == "eyes":
        driver = [values[n] for name, n in ids.items() if name.startswith("spray")]
        if (
            not all(row[1] for row in driver)
            or not driver[0][10] > 0.5
            or not driver[-1][10] < -0.5
        ):
            raise ValueError(
                "Jet 190 must steer right then left during the first-person shot"
            )
    return ids, values


def samples(cut, recording):
    ids, values = recording
    first = ids[filename(cut.shot, cut.first)]
    for i in cut.indices():
        name = filename(cut.shot, i)
        if ids[name] != first + i - cut.first:
            raise ValueError(f"Time discontinuity in {name}")
        if values[ids[name]][0] <= 0:
            raise ValueError(f"Camera reached water at {name}")
    return first
