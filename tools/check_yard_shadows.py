"""Measure cast shadows in the game frames from isles_yard_shadows."""

import argparse
from pathlib import Path

from PIL import Image, ImageStat


def luminance(image, box):
    """Sample the original pixels using the 1920 by 1080 reference frame."""
    scale = image.width / 1920
    bounds = tuple(round(v * scale) for v in box)
    return ImageStat.Stat(image.crop(bounds)).mean[0]


def check(folder):
    failures = []
    # Each pair spans the shaded and lit ground in one light pool. Keep
    # the samples off tyres, bodywork, contact stamps and painted lines.
    probes = {
        "stores": [
            ("cylinder cart", (291, 377, 318, 384), (291, 360, 318, 368), 0.87),
            ("bin at the door", (657, 383, 683, 390), (657, 393, 683, 401), 0.84),
        ],
        "wheels": [("tool cabinet", (884, 619, 1030, 633), (884, 676, 1030, 694), 0.78)],
        "truck_lamp": [("counterweight", (475, 942, 588, 976), (169, 942, 282, 976), 0.52)],
        "truck_low": [("one lamp", (475, 942, 588, 976), (169, 942, 282, 976), 0.56)],
        "tyres": [("under the chassis", (771, 644, 1019, 658), (771, 747, 1019, 761), 0.55)],
    }
    # An opaque part inside a small lamp used to black out its pool.
    # Compare one riser with its tread and the gaps between rail lights
    # with the lit planks. Both stay dimmer than the high mast lights.
    probes["treads"] = [("step light", (800, 468, 940, 498), (800, 506, 940, 526), 0.39)]
    probes["truss"] = [("bridge light", (886, 771, 1060, 814), (1092, 669, 1202, 715), 0.78)]
    minimum = {"treads": 38, "truss": 24}
    for name, pairs in probes.items():
        with Image.open(folder / f"{name}.png") as source:
            if abs(source.width * 9 - source.height * 16) > 16 or source.width < 800:
                raise SystemExit(f"{name} needs a landscape 16 by 9 capture at least 800 pixels wide")
            image = source.convert("L")
        for what, dark, lit, limit in pairs:
            a = luminance(image, dark)
            b = luminance(image, lit)
            print(f"{what:<21}  shadow {a:5.1f}  clear {b:5.1f}")
            if b < minimum.get(name, 60) or a > b * limit:
                failures.append(f"{name} ({what})")
    if failures:
        raise SystemExit("Check light on the ground in " + ", ".join(failures))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    check(parser.parse_args().folder)
