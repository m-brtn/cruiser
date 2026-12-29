"""Check the immersed sole and the optional stopped landing from isles_pilot."""

import argparse
from pathlib import Path
from statistics import median

from PIL import Image, ImageChops, ImageFilter


# Aisles between the forward seat plinths, clear sole between rows and
# views through the three windows. Exclude the wood on the opposite wall
# and the sills. Coordinates are fractions of a 16 by 9 frame.
VIEWS = {
    "inside": ((.37, .44, .63, .97), ("immersed-port",)),
    "stbd": ((.37, .44, .63, .97), ("immersed-stbd",)),
    "seats": ((.11, .33, .89, .97), ("seats",)),
    "starboard": ((.31, .40, .65, .70), ("through-starboard", "deep-starboard")),
    "port": ((.43, .40, .78, .70), ("through-port", "deep-port")),
    "aft": ((.26, .49, .74, .94), ("through-aft", "deep-aft")),
    "stair": ((.36, .42, .65, .93), ("immersed-stair",)),
    "cover": ((.29, .22, .71, .86), ("immersed-cover",)),
    "below": ((.39, .29, .61, .98), ("immersed-below",)),
    "steps": ((.42, .29, .58, .86), ("immersed-steps",)),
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


def spray_mask(folder):
    # With time stopped at the crest, hide just the bow spray between
    # identical views. Ignore pixels changing even between the two controls.
    def delta(a, b):
        if a.size != b.size:
            raise ValueError("Both frames must have the same size")
        r, g, blue = ImageChops.difference(a, b).split()
        return ImageChops.lighter(ImageChops.lighter(r, g), blue)

    a, b, c = (patch(folder / f"landing-{name}.png", (0, 0, 1, 1)) for name in ("on", "off", "again"))
    seen = ImageChops.darker(delta(a, b), delta(c, b)).point(lambda x: 255 if x > 24 else 0)
    stable = delta(a, c).point(lambda x: 255 if x < 5 else 0)
    return ImageChops.darker(seen, stable)


def count(mask, box):
    w, h = mask.size
    x0, y0, x1, y1 = box
    return mask.crop((round(x0 * w), round(y0 * h), round(x1 * w), round(y1 * h))).histogram()[255]


def check_landing(folder):
    # A spray streak covers adjacent pixels. Reject isolated edges that
    # sparkle with the simulation stopped. Use a tenth of full scale.
    mask = spray_mask(folder).filter(ImageFilter.MedianFilter(3))
    # Separate rectangles on the centre glazing, overhead vent housing,
    # instrument panel and lower cabin. Leave the raked side panes clear.
    glass = count(mask, (.35, .27, .65, .416))
    roof = count(mask, (.34, .03, .66, .182))
    dash = count(mask, (.27, .515, .73, .67))
    sole = count(mask, (.20, .67, .80, .99))
    print(f"Landing spray pixels    windscreen {glass}, overhead {roof}, panel {dash}, lower cabin {sole}")
    if glass == 0:
        raise SystemExit("No bow spray visible through the windscreen. Check the impact and camera.")
    if roof or dash or sole:
        raise SystemExit("Check for spray inside the wheelhouse during the landing")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path, help="Capture directory, e.g. build/release/checks/water_pilot_surfaces")
    parser.add_argument("--landing", type=Path, help="Impact frames, e.g. build/release/checks/isles_pilot")
    args = parser.parse_args()
    folder = args.folder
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
    if args.landing:
        check_landing(args.landing)


if __name__ == "__main__":
    main()
