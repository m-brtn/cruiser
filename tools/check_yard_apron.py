"""Check the continuous concrete of the north apron in isles_yard_apron."""

import argparse
from pathlib import Path
from statistics import median

from PIL import Image, ImageStat


def check(folder):
    with Image.open(folder / "plot.png") as source:
        w, h = source.size
        if w < 800 or abs(9 * w - 16 * h) > 16:
            raise SystemExit("Use a landscape 16 by 9 capture at least 800 pixels wide")
        frame = source.convert("RGB")

    # The overhead view spans 45.8 m across the quay. Use half-metre
    # patches so a narrow seal between two concrete pours cannot dominate.
    def sample(x, y):
        bounds = (
            round((x - 0.006) * w),
            round((y - 0.01) * h),
            round((x + 0.006) * w),
            round((y + 0.01) * h),
        )
        return ImageStat.Stat(frame.crop(bounds)).median

    # Compare each row to the apron just outside the old property line.
    # Brick and gravel are warmer than the slab. The old roof, unfilled
    # ground and the shadows of leftover fittings differ in brightness.
    failures = []
    # Leave the shadow of the outfitting hall above the first reference row.
    for y in (0.21, 0.33, 0.50, 0.64, 0.73, 0.81, 0.89):
        border = [sample(x, y) for x in (0.258, 0.268, 0.278)]
        r, g, b = [median(channel) for channel in zip(*border)]
        if min(r, g, b) < 70 or max(r, g, b) - min(r, g, b) > 35:
            raise SystemExit(f"Inspect the reference concrete at row {y} in plot.png")
        print(f"Row {y:.2f}  concrete {r} {g} {b}")
        for x in (0.33, 0.415, 0.493, 0.57, 0.665):
            red, green, blue = sample(x, y)
            if (
                abs(red - green - (r - g)) > 5
                or max(abs(red - r), abs(green - g), abs(blue - b)) > 28
            ):
                failures.append(f"({x}, {y}) = {red} {green} {blue}")
    if failures:
        raise SystemExit(
            "Inspect the north apron in plot.png at " + ", ".join(failures)
        )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    check(parser.parse_args().folder)
