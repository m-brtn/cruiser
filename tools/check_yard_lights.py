"""Check the night views from isles_yard_horizon at 1440 by 810 with Pillow."""

import argparse
from pathlib import Path
from statistics import median

from PIL import Image


def measure(path):
    # All cameras aim at the yard. Compare the same rows to either side
    # to account for the difference between dark land and brighter sky.
    with Image.open(path) as frame:
        if frame.size != (1440, 810):
            raise ValueError(f"{path} has size {frame.size}. Use --frame-size 1440x810")
        centre = frame.crop((620, 395, 820, 415)).convert("RGB")
    pixels = centre.load()

    def strip(first, last):
        for x in range(first, last):
            for y in range(20):
                red, green, blue = pixels[x, y]
                yield .2126 * red + .7152 * green + .0722 * blue

    # Encoded sample levels for a contrast test, not physical luminance.
    reference = median([*strip(0, 52), *strip(148, 200)])
    patch = list(strip(56, 144))
    return reference, max(patch), sum(value > reference + 40 for value in patch)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("captures", type=Path)
    folder = parser.parse_args().captures
    readings = {}
    print("Capture          Background   Peak   Bright pixels")
    for name in ("sea_5200", "sea_10200", "sea_16200", "sea_20000", "sea_23200",
                 "flight_23200", "blocked", "crest", "mist", "fog-gone"):
        base, peak, count = measure(folder / f"{name}.png")
        print(f"{name:16s} {base:10.1f} {peak:6.1f} {count:15d}")
        readings[name] = count

    # Leave room for sampling and GPU differences. The last mast light
    # near 20 km is too dim to demand even one pixel above this threshold.
    for name in ("sea_5200", "sea_10200", "sea_16200", "flight_23200", "crest", "fog-gone"):
        if readings[name] < 5:
            raise SystemExit(f"{name} lost the lights. Inspect the centre of the frame.")
    for dark, lit in (("sea_23200", "flight_23200"), ("blocked", "crest"), ("mist", "fog-gone")):
        if readings[dark] > readings[lit] * .1:
            raise SystemExit(f"Too little contrast between {dark} and {lit}. Inspect both views.")


if __name__ == "__main__":
    main()
