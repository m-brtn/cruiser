"""Check both ships alongside and across the bay in the 960 by 540 isles_traffic captures."""

import argparse
from pathlib import Path

from PIL import Image


def pixels(image, box):
    left, top, right, bottom = box
    return (image.getpixel((x, y)) for x in range(left, right) for y in range(top, bottom))


def lit_columns(path, bounds):
    with Image.open(path) as frame:
        if frame.size != (960, 540):
            raise ValueError(f"Expected 960 by 540 in {path}")
        windows = frame.crop(bounds).convert("RGB")
    pixels = windows.load()
    lit = 0
    for x in range(windows.width):
        warm = 0
        for y in range(windows.height):
            red, green, blue = pixels[x, y]
            if red > 85 and red - blue > 36 and green - blue > 9:
                warm += 1
        # A few bright lenses and seat tops can still leave the saloon looking dark.
        if warm >= 3:
            lit += 1
    return lit / windows.width


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("captures", type=Path)
    folder = parser.parse_args().captures
    # Look above the waterline so a reflection cannot stand in for the lamp.
    # The far anchor on the ferry is hidden behind its superstructure from here.
    with Image.open(folder / "across-bay.png") as frame:
        if frame.size != (960, 540):
            raise ValueError("Expected 960 by 540 in across-bay.png")
        image = frame.convert("RGB")
        for ship, mast, cabin in (
            ("daybreak", (603, 258, 612, 265), (598, 265, 617, 270)),
            ("sound-runner", (652, 249, 661, 258), (643, 258, 675, 267)),
        ):
            peak = max(min(pixel) for pixel in pixels(image, mast))
            warm = sum(
                red > 90 and red - blue > 20 and green - blue > 6
                for red, green, blue in pixels(image, cabin)
            )
            print(f"{ship} across the bay has a white peak of {peak} and {warm} warm pixels")
            if peak < 100 or warm < 5:
                raise SystemExit(f"Check the anchor and passenger lights on {ship} in across-bay.png")
    for ship, strip in (("sound-runner", (350, 221, 708, 267)), ("daybreak", (320, 200, 581, 270))):
        share = lit_columns(folder / f"{ship}-low.png", strip)
        print(f"{ship} has warm light across {share:.0%} of the window strip")
        if share < .55:
            raise SystemExit(f"Check the saloon and ceiling in {ship}-low.png")
