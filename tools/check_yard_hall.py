"""Compare five views of the backlit shop and the night shift in isles_yard_hall."""

import argparse
from pathlib import Path
from statistics import median

from PIL import Image


def measure(path):
    # Encoded Rec. 709 luma tests image contrast on an SDR capture.
    # These are 16:9 regions in the scripted cameras, in fractional units.
    with Image.open(path) as source:
        w, h = source.size
        if abs(9 * w - 16 * h) > 16 or w < 640:
            raise ValueError(f"{path} has size {w} by {h}. Use e.g. --frame-size 1280x720")
        frame = source.convert("RGB")

    def patch(x, y, width, height):
        region = frame.crop((round(w * x), round(h * y), round(w * (x + width)), round(h * (y + height))))
        pixels = region.load()
        return median(.2126 * r + .7152 * g + .0722 * b
                      for i in range(region.width) for j in range(region.height)
                      for r, g, b in [pixels[i, j]])

    return (patch(.412, .274, .163, .111), patch(.456, .772, .104, .131), patch(.22, .012, .59, .133))


def check(folder):
    samples = {}
    print("Capture            Door   Aisle  Above")
    for name in ("opening", "unweighted", "outside", "assembly", "night-shift"):
        door, floor, overhead = samples[name] = measure(folder / f"{name}.png")
        print(f"{name:16s} {door:6.1f} {floor:6.1f} {overhead:6.1f}")

    # Compare identical HDR lighting with only the meter changed.
    # In the third view the camera has stepped outside. The same patch
    # of cloudless sky should return to the ordinary daylight exposure.
    door, floor, _ = samples["opening"]
    standard, dark, _ = samples["unweighted"]
    outside = samples["outside"][0]
    if door - standard < 2 or floor - dark < 3 or abs(standard - outside) > 4:
        raise SystemExit("Check metering in the wide doorway and the return to outdoor exposure.")
    if door >= 253 or door - floor < 95:
        raise SystemExit("Check the contrast and clipping of the sunlit view.")

    # The second camera looks past the suspended boats. Leave headroom
    # for direct sun from the door and differences between renderers.
    day = samples["assembly"]
    night = samples["night-shift"]
    if day[0] - night[0] < 95 or night[0] >= 115:
        raise SystemExit("Daylight or excess gain remains outside the night opening.")
    if not (21 < night[1] < 115 and 12 < night[2] < 102):
        raise SystemExit("Inspect the work lights and the fill reaching the trusses.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("captures", type=Path)
    check(parser.parse_args().captures)

