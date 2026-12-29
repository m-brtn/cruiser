"""Check the sole in the matched, frozen views from water_pilot_surfaces."""

import argparse
from pathlib import Path
from statistics import median

from PIL import Image


# The side views look through glass. Exclude the sill and the view out
# of the opposite window. Coordinates are fractions of a 16 by 9 frame.
VIEWS = {
    "inside": ((.25, .65, .88, .97), ("immersed-port",)),
    "starboard": ((.12, .52, .64, .91), ("through-starboard", "deep-starboard")),
    "port": ((.25, .23, .80, .95), ("through-port", "deep-port")),
    "aft": ((.24, .56, .82, .96), ("through-aft", "deep-aft")),
}


def patch(path, box):
    with Image.open(path) as frame:
        w, h = frame.size
        if abs(9 * w - 16 * h) > 16 or w < 640:
            raise ValueError(f"{path} has size {w} by {h}. Use e.g. --frame-size 960x540")
        x0, y0, x1, y1 = box
        return frame.crop((round(x0 * w), round(y0 * h), round(x1 * w), round(y1 * h))).convert("RGB")


def compare(dry, immersed):
    if dry.size != immersed.size:
        raise ValueError("Both frames must have the same size")
    # Mask the warm teak in the control. Water drawn inside the house
    # suppresses red relative to blue. Use the same pixels in the second
    # frame so a submerged board cannot disappear from the measurement.
    before, after = dry.load(), immersed.load()
    ratios = []
    for y in range(dry.height):
        for x in range(dry.width):
            r, _, b = before[x, y]
            if r - b <= 16:
                continue
            red, _, blue = after[x, y]
            ratios.append((red - blue) / (r - b))
    if len(ratios) < .05 * dry.width * dry.height:
        raise ValueError("Too little teak in the control. Check the camera and the floor finish.")
    return median(ratios), sum(x < .45 for x in ratios) / len(ratios)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path, help="Capture directory, e.g. build/release/checks/water_pilot_surfaces")
    folder = parser.parse_args().folder
    failures = []
    for view, (box, shots) in VIEWS.items():
        control = patch(folder / f"dry-{view}.png", box)
        for shot in shots:
            level, lost = compare(control, patch(folder / f"{shot}.png", box))
            print(f"{shot:20} median red-blue difference retained {level:.1%}, weak pixels {lost:.1%}")
            # Tolerate exposure changes, moving sky reflections and plank
            # edges. With the old cut 57–72% of the deep samples failed.
            if level < .80 or lost > .12:
                failures.append(shot)
    if failures:
        raise SystemExit("Check for water across the cabin floor in " + ", ".join(failures))


if __name__ == "__main__":
    main()
