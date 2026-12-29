"""Check the Gale 38 landing and raft label in the 960 × 540 equipment views."""

import argparse
from pathlib import Path
from statistics import mean, median

from PIL import Image, ImageChops, ImageStat


def frame(directory, name, mode):
    with Image.open(directory / (name + ".png")) as image:
        if image.size != (960, 540):
            raise ValueError(f"{name} needs water_pilot_equipment at 960 × 540")
        return image.convert(mode)


def reflection(directory):
    # Follow the ivory edge below the coaming, from the waterway onto the tread.
    # In green the reflection stands out even where the red paint is sunlit.
    channel = frame(directory, "raft-id", "RGB").getchannel("G")
    contrast = []
    for y in range(63, 124):
        x = round(.84 * y - 19)

        def strip(dx):
            return mean(channel.getpixel((x + dx + i, y)) for i in range(-4, 5))

        contrast.append(strip(0) - (strip(-26) + strip(26)) / 2)

    rim = median(contrast[:23])
    tread = median(contrast[-19:])
    visible = sum(value > 6 for value in contrast)
    print(f"Reflected edge in {visible}/61 rows, contrast at rim {rim:.1f}, on tread {tread:.1f}")
    # The matte deck loses both signals. A sharp cut loses the second alone.
    return rim > 15 and tread > 7 and visible >= 48


def label(directory):
    full, fitted = (frame(directory, "raft-id-" + mode, "L") for mode in ("full", "fitted"))
    passed = True
    for name, box in (("Maker", (395, 49, 571, 76)), ("Capacity", (444, 116, 516, 199)),
                      ("Pack", (398, 225, 566, 287)), ("Boat and port", (394, 307, 563, 372))):
        a, b = full.crop(box), fitted.crop(box)
        ink = min(ImageStat.Stat(i).stddev[0] for i in (a, b))
        difference = ImageStat.Stat(ImageChops.difference(a, b)).rms[0]
        print(f"{name} contrast {ink:.1f}, fitting error {difference:.1f}")
        passed &= ink > 14 and difference < .25 * ink
    return passed


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--reflection-only", action="store_true", help="Compare earlier runs without the label pair")
    args = parser.parse_args()
    ok = reflection(args.directory)
    if not args.reflection_only:
        ok &= label(args.directory)
    raise SystemExit(0 if ok else 1)
