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
            raise ValueError(
                f"{path} has size {width} by {height}. Use e.g. --frame-size 960x540"
            )
        frame = source.convert("RGB")
    pixels = frame.load()
    for x, y, w, h in regions:
        yield median(
            0.2126 * r + 0.7152 * g + 0.0722 * b
            for i in range(round(x * width / 960), round((x + w) * width / 960))
            for j in range(round(y * height / 540), round((y + h) * height / 540))
            for r, g, b in [pixels[i, j]]
        )


def reference_size(path):
    with Image.open(path) as source:
        frame = source.convert("RGB")
    if frame.size != (960, 540):
        frame = frame.resize((960, 540), Image.Resampling.BOX)
    return frame


def check_piers(folder):
    # The north pier used to have six lamps above its timber deck.
    # Compare each former diffuser with the adjacent bare planks.
    frame = reference_size(folder / "north_pier.png").convert("L")
    for x, y in ((61, 255), (255, 278), (455, 255), (655, 278), (850, 255), (921, 278)):
        old = ImageStat.Stat(frame.crop((x - 2, y - 2, x + 3, y + 3))).mean[0]
        deck = ImageStat.Stat(frame.crop((x - 2, 267, x + 3, 272))).mean[0]
        if old > deck + 20:
            raise SystemExit(
                f"Check the north pier for a remaining pedestal at ({x}, {y})."
            )

    # Read the two diffusers on each finger from the walkway outwards.
    # Verify blue light on the concrete separately from the lens.
    frame = reference_size(folder / "fingers_night.png")
    for name, lens, deck in (
        ("Outer root", (131, 210, 144, 214), (190, 283, 210, 293)),
        ("Outer tip", (239, 298, 256, 305), (317, 397, 341, 409)),
        ("Middle root", (448, 161, 459, 165), (487, 221, 503, 227)),
        ("Middle tip", (616, 210, 629, 215), (661, 285, 681, 293)),
        ("Inner root", (650, 131, 659, 134), (678, 180, 692, 185)),
        ("Inner tip", (826, 162, 837, 166), (856, 221, 872, 227)),
    ):
        r, g, b = ImageStat.Stat(frame.crop(lens)).mean
        dr, dg, db = ImageStat.Stat(frame.crop(deck)).mean
        print(
            f"{name}   diffuser {r:.0f} {g:.0f} {b:.0f}  deck {dr:.0f} {dg:.0f} {db:.0f}"
        )
        if b < 120 or b - r < 43 or g - r < 28 or db - dr < 10 or db < dg + 4:
            raise SystemExit(
                f"Check the {name.lower()} service post and its blue pool."
            )


def check(folder):
    # The shaded end with the switch and the sunlit return share the
    # same finish. Read the contact line against the lid of the service channel.
    end, back, notice = samples(
        folder / "cabinet.png",
        (420, 240, 23, 39),
        (535, 276, 43, 29),
        (540, 319, 35, 38),
    )
    seat, cover, sun = samples(
        folder / "mounting.png",
        (431, 380, 27, 5),
        (460, 424, 33, 12),
        (802, 320, 49, 22),
    )
    print(
        f"Day     end {end:.1f}  rear {back:.1f}  notice {notice:.1f}  seal {seat:.1f}"
        f"  lid {cover:.1f}  sun {sun:.1f}"
    )
    if back - end < 17 or notice - back < 50 or min(cover, sun) - seat < 25:
        raise SystemExit(
            "Check the sunlit return and notice, then the shadow at the foot of the F2."
        )

    # Both yellow sleeves sit in front of neutral concrete. Read the
    # underside of the weather visor above the illuminated header.
    day = reference_size(folder / "services.png")
    for guard in ((382, 284, 388, 301), (531, 309, 537, 326)):
        r, g, b = ImageStat.Stat(day.crop(guard)).median
        if r - g < 15 or g - b < 25:
            raise SystemExit(
                "Check the two guards and their yellow sleeves beside the F2."
            )
    r, g, b = ImageStat.Stat(day.crop((425, 77, 520, 82))).median
    if g > 75 or b - r < 8:
        raise SystemExit("Check the dark visor above the Starling header.")

    # The cast shadow crosses the amber handle. A median straddling its
    # edge flips between light and shade when the resolution changes.
    # Sample the lit shoulder and the shaded return separately.
    # Compare the lit concrete shoulder with the inner shoulder on
    # the far side of the channel and the shadow from the hose.
    gas, diesel, cheek, grade, boot, grip, shade, near, far, side, hose = samples(
        folder / "register.png",
        (489, 187, 24, 7),
        (550, 173, 23, 8),
        (435, 239, 14, 24),
        (469, 263, 27, 17),
        (549, 281, 13, 19),
        (514, 309, 9, 10),
        (505, 315, 6, 9),
        (548, 452, 25, 16),
        (220, 395, 27, 12),
        (603, 403, 26, 13),
        (565, 421, 16, 10),
    )
    print(
        f"Night   gas {gas:.1f}  diesel {diesel:.1f}  end {cheek:.1f}  grade {grade:.1f}"
        f"  grip {grip:.1f}  shade {shade:.1f}  boot {boot:.1f}"
        f"  deck near {near:.1f}  far {far:.1f}"
        f"  side {side:.1f}  hose {hose:.1f}"
    )
    if min(gas, diesel) < 150 or grade < 120:
        raise SystemExit(
            "Check both displays and the grade panel below the Fenrow plate."
        )
    if min(near, side) < 20 or near < 1.4 * far or side < 1.3 * hose:
        raise SystemExit(
            "Check the pool of light beside the cabinet and along the berth."
        )
    if cheek > 34 or grip - max(boot, shade) < 30:
        raise SystemExit(
            "Check the shadow across the amber handle, inside the boot and on the cabinet."
        )

    # Catch duplicate posts at either former seat on the fuel finger.
    frame = reference_size(folder / "service_night.png")
    for lens in ((241, 200, 256, 205), (796, 260, 820, 267)):
        r, g, b = ImageStat.Stat(frame.crop(lens)).mean
        if b >= 120 and b - r >= 43 and g - r >= 28:
            raise SystemExit("Check for a service post left on the fuel finger.")

    # The lamp itself is under a pixel tall here. Read the underside of
    # the hood and its spill on the bare deck, clear of the yellow label.
    r, g, b = ImageStat.Stat(frame.crop((456, 175, 475, 180))).mean
    dr, dg, db = ImageStat.Stat(frame.crop((439, 351, 467, 359))).mean
    print(f"Fenrow  hood {r:.0f} {g:.0f} {b:.0f}  deck {dr:.0f} {dg:.0f} {db:.0f}")
    if r < 45 or r - b < 9 or dr < 16 or dr - db < 7 or dg < db:
        raise SystemExit("Check the warm work light on the fuel finger.")
    check_piers(folder)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("captures", type=Path)
    check(parser.parse_args().captures)
