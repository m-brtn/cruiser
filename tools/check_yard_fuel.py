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
    # The shaded end with the switch and the sunlit return share the
    # same finish. Read the contact line under the flange against the wood.
    end, back, notice = samples(folder / "cabinet.png", (420, 240, 23, 39),
                                (535, 276, 43, 29), (540, 319, 35, 38))
    seat, plank, sun = samples(folder / "mounting.png",
                              (431, 380, 27, 5), (460, 424, 33, 12), (693, 320, 49, 22))
    print(f"Day     end {end:.1f}  rear {back:.1f}  notice {notice:.1f}  seal {seat:.1f}"
          f"  wood {plank:.1f}  sun {sun:.1f}")
    if back - end < 17 or notice - back < 50 or min(plank, sun) - seat < 25:
        raise SystemExit("Check the sunlit return and notice, then the shadow at the foot of the F2.")

    # The cast shadow crosses the amber handle. A median straddling its
    # edge flips between light and shade when the resolution changes.
    # Sample the lit shoulder and the shaded return separately.
    gas, diesel, cheek, grade, boot, grip, shade, near, far, side, middle = samples(
        folder / "register.png", (489, 187, 24, 7), (550, 173, 23, 8),
        (435, 239, 14, 24), (469, 263, 27, 17), (549, 281, 13, 19),
        (514, 309, 9, 10), (505, 315, 6, 9),
        (548, 452, 25, 16), (633, 262, 33, 13), (603, 403, 26, 13), (687, 293, 33, 12))
    print(f"Night   gas {gas:.1f}  diesel {diesel:.1f}  end {cheek:.1f}  grade {grade:.1f}"
          f"  grip {grip:.1f}  shade {shade:.1f}  boot {boot:.1f}"
          f"  deck near {near:.1f}  far {far:.1f}"
          f"  side {side:.1f}  middle {middle:.1f}")
    if min(gas, diesel) < 150 or grade < 120:
        raise SystemExit("Check both displays and the grade panel below the Fenrow plate.")
    if min(near, side) < 20 or near < 1.4 * far or side < 1.3 * middle:
        raise SystemExit("Check the pool of light beside the cabinet and along the berth.")
    if cheek > 34 or grip - max(boot, shade) < 30:
        raise SystemExit("Check the shadow across the amber handle, inside the boot and on the cabinet.")

    # At the head of the pier, both blue lenses and the warm register
    # fit in one exposure. Inspect the spill on the planks independently.
    with Image.open(folder / "service_night.png") as source:
        frame = source.convert("RGB")
    if frame.size != (960, 540):
        frame = frame.resize((960, 540), Image.Resampling.BOX)
    for name, lens, deck in (
        ("Inner", (198, 134, 213, 140), (175, 183, 200, 195)),
        ("Outer", (730, 343, 756, 350), (656, 451, 696, 471)),
    ):
        r, g, b = ImageStat.Stat(frame.crop(lens)).mean
        dr, dg, db = ImageStat.Stat(frame.crop(deck)).mean
        print(f"{name}   diffuser {r:.0f} {g:.0f} {b:.0f}  deck {dr:.0f} {dg:.0f} {db:.0f}")
        if b < 120 or b - r < 43 or g - r < 28 or db - dr < 10 or db < dg + 4:
            raise SystemExit(f"Check the {name.lower()} service post and its blue pool.")
    # The lamp itself is under a pixel tall here. Read the underside of
    # the hood and its spill on the bare deck, clear of the yellow label.
    r, g, b = ImageStat.Stat(frame.crop((344, 145, 363, 150))).mean
    dr, dg, db = ImageStat.Stat(frame.crop((351, 279, 379, 290))).mean
    print(f"Centre  hood {r:.0f} {g:.0f} {b:.0f}  deck {dr:.0f} {dg:.0f} {db:.0f}")
    if r < 45 or r - b < 9 or dr < 16 or dr - db < 7 or dg < db:
        raise SystemExit("Check the warm light between the shore connections.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("captures", type=Path)
    check(parser.parse_args().captures)
