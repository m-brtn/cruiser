"""Check the daylight footing and the canopy beam in isles_yard_fuel captures."""

import argparse
from pathlib import Path
from statistics import median

from PIL import Image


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

    # A lit display alone can hide a blocked light. Sample the boards
    # on both sides of the mounting rail and two patches beyond the beam.
    meter, brow, door, boot, near, far, side, middle = samples(
        folder / "register.png", (507, 233, 35, 13), (511, 216, 25, 11),
        (539, 325, 15, 16), (508, 407, 13, 9), (536, 504, 39, 13), (631, 233, 35, 16),
        (612, 433, 34, 11), (671, 279, 38, 16))
    print(f"Night   LCD {meter:.1f}  hood {brow:.1f}  door {door:.1f}  under boot {boot:.1f}"
          f"  deck near {near:.1f}  far {far:.1f}  side {side:.1f}  middle {middle:.1f}")
    if meter < 155 or door < 110:
        raise SystemExit("Check the display and the beam from the diffuser to the door.")
    # Dark timber reduces the absolute luma difference. Check contrast
    # within this exposure and keep a floor for a nearly black deck.
    if near < 3.5 * far or side < 2 * middle or min(near, side) < 25:
        raise SystemExit("Check the pool of light on both sides of the mounting rail.")
    if brow > 34 or door - boot < 43:
        raise SystemExit("Check that the meter hood and nozzle holder cast shadows under the canopy.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("captures", type=Path)
    check(parser.parse_args().captures)
