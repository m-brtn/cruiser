"""Check where brick, gravel and the quay meet in isles_yard_loft."""

import argparse
from pathlib import Path

from PIL import Image, ImageChops, ImageStat


def check(folder):
    with Image.open(folder / "plot.png") as image:
        w, h = image.size
        if w < 800 or abs(9 * w - 16 * h) > 16:
            raise SystemExit("Use a landscape 16 by 9 capture at least 800 pixels wide")
        # All three surfaces have similar brightness at midday. The red
        # excess over green separates neutral concrete, sand and fired clay.
        warmth = ImageChops.subtract(image.getchannel("R"), image.getchannel("G"))

    def sample(x, y):
        bounds = (round((x - .009) * w), round((y - .008) * h),
                  round((x + .009) * w), round((y + .008) * h))
        return ImageStat.Stat(warmth.crop(bounds)).median[0]

    # Stay inside the spread at the stair, clear of the pots on either
    # side, and short of the joint where the path reaches the hardstand.
    failures = []
    beyond = sample(.495, .884)
    for side, x in (("left", .45), ("right", .55)):
        concrete = sample(x, .884)
        landing = sample(x, .555)
        print(f"{side}: quay {concrete}, landing {landing}")
        if abs(beyond - concrete) > 5:
            failures.append(f"quay beyond the walk on the {side}")
        if landing < sample(x, .607) + 12:
            failures.append(f"{side} end of the landing")
        for y in (.607, .68, .75, .822):
            gravel, walk = sample(x, y), sample(.495, y)
            print(f"  row {y:.3f}: gravel {gravel}, walk {walk}")
            if gravel < concrete + 4:
                failures.append(f"{side} gravel at {y}")
            if walk < gravel + 12:
                failures.append(f"walk beside {side} gravel at {y}")
    if failures:
        raise SystemExit("Inspect the repair loft plot in plot.png: " + ", ".join(failures))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    check(parser.parse_args().folder)
