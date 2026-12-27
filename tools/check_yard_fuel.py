"""Check the footing, dual registers and blue service lights in isles_yard_fuel captures."""

import argparse
from pathlib import Path
from statistics import median

from PIL import Image, ImageStat


def samples(path, *regions):
    # Rectangles in the 960 by 540 test cameras. Compare encoded SDR
    # contrast within each exposure, allowing for different backends.
    with Image.open(path) as source:
        width, height = source.size
        if width < 800 or abs(9 * width - 16 * height) > 16:
            raise ValueError(f"{path} has size {width} by {height}. Use e.g. --frame-size 960x540")
        frame = source.convert("RGB")
    pixels = frame.load()
    for x, y, w, h in regions:
        yield median(.2126 * r + .7152 * g + .0722 * b
                     for i in range(round(x * width / 960), round((x + w) * width / 960))
                     for j in range(round(y * height / 540), round((y + h) * height / 540))
                     for r, g, b in [pixels[i, j]])


def check(folder):
    # The end with the switch faces away from the sun. The rear door
    # faces the sun. The seal sits in shadow under the folded lip.
    end, back = samples(folder / "cabinet.png", (392, 373, 38, 38), (493, 339, 40, 22))
    lip, seat, plank = samples(folder / "mounting.png",
                               (459, 378, 36, 9), (451, 358, 37, 5), (461, 420, 39, 12))
    print(f"Day     end {end:.1f}  rear {back:.1f}  lip {lip:.1f}  seal {seat:.1f}  plank {plank:.1f}")
    if back - end < 50 or min(lip, plank) - seat < 40:
        raise SystemExit("Check the sunny side of the door and the shadow under the cabinet.")

    # Each glazed sale panel has three apertures. Check the middle
    # row on both sides. A lit LCD alone can hide a blocked light.
    gas, diesel, cheek, door, boot, near, far, side, middle = samples(
        folder / "register.png", (509, 192, 37, 11), (575, 173, 32, 12),
        (455, 177, 23, 14), (507, 298, 23, 29), (437, 378, 23, 21),
        (544, 471, 21, 14), (632, 233, 35, 16), (619, 387, 38, 12), (683, 293, 33, 12))
    print(f"Night   gas {gas:.1f}  diesel {diesel:.1f}  end {cheek:.1f}  door {door:.1f}  boot {boot:.1f}"
          f"  deck near {near:.1f}  far {far:.1f}  side {side:.1f}  middle {middle:.1f}")
    if min(gas, diesel) < 155 or door < 110:
        raise SystemExit("Check both displays and the beam from the diffuser to the door.")
    if min(near, side) < 24 or near < 1.8 * far or side < 1.6 * middle:
        raise SystemExit("Check the pool of light on both sides of the mounting rail.")
    if cheek > 34 or door - boot < 60:
        raise SystemExit("Check the shadow on the side of the cabinet and the nozzle holder.")

    # At the head of the pier, both blue lenses and the warm register
    # fit in one exposure. Inspect the spill on the planks independently.
    with Image.open(folder / "service_night.png") as source:
        frame = source.convert("RGB")
    if frame.size != (960, 540):
        frame = frame.resize((960, 540), Image.Resampling.BOX)
    for name, lens, deck in (
        ("Inner", (201, 131, 221, 141), (175, 183, 200, 195)),
        ("Outer", (730, 320, 808, 360), (656, 451, 696, 471)),
    ):
        r, g, b = ImageStat.Stat(frame.crop(lens)).mean
        dr, dg, db = ImageStat.Stat(frame.crop(deck)).mean
        print(f"{name}   diffuser {r:.0f} {g:.0f} {b:.0f}  deck {dr:.0f} {dg:.0f} {db:.0f}")
        if b < 120 or b - r < 43 or g - r < 28 or db - dr < 10 or db < dg + 4:
            raise SystemExit(f"Check the {name.lower()} service post and its blue pool.")
    r, g, b = ImageStat.Stat(frame.crop((328, 149, 353, 186))).mean
    if r < 75 or r - b < 13:
        raise SystemExit("Check the warm light between the shore connections.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("captures", type=Path)
    check(parser.parse_args().captures)
