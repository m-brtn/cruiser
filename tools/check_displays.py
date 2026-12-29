"""Compare the fixed displays in the 960 × 540 captures from water_displays."""

import argparse
from pathlib import Path
from statistics import quantiles

from PIL import Image


def check(directory):
    failures = []

    def sample(name, box, kind):
        # Encoded SDR levels. Use percentiles so individual highlights on glass
        # cannot pass for luminous type and a single black pixel cannot pass for ink.
        with Image.open(directory / (name + ".png")) as frame:
            if frame.size != (960, 540):
                raise ValueError(f"{name} needs water_displays at 960 × 540")
            patch = frame.crop(box).convert("L")
            levels = quantiles(patch.tobytes(), n=100, method="inclusive")
        dark, middle, bright = levels[1], levels[49], levels[97]
        print(f"{name:15} {kind:8} {dark:5.0f} {middle:5.0f} {bright:5.0f}")
        if kind == "LCD":
            passed = middle > 140 and middle - dark > 90
        elif kind == "symbols":
            passed = middle < 80 and bright - middle > 95
        else:
            passed = bright < 165 and bright - dark < 60
        if not passed:
            failures.append(f"{name} ({kind})")
        return middle

    print("Capture         Glass       2%   50%   98%")
    angler = (435, 235, 526, 281)
    vhf = (752, 190, 821, 231)
    stereo = (145, 188, 225, 239)
    for light in ("day", "night", "dark"):
        sample("squall-" + light, vhf, "LCD")
        sample("squall-" + light, stereo, "symbols")
        sample("bow-" + light, (421, 185, 532, 274), "symbols")
    sample("squall-empty", vhf, "off")
    sample("squall-empty", stereo, "off")
    sample("sport-night", (240, 170, 620, 325), "LCD")
    sample("yacht-night", (417, 200, 613, 327), "LCD")
    sample("volts", (480, 212, 532, 239), "symbols")

    sample("angler-empty", angler, "off")
    sample("angler-dark", angler, "LCD")
    day = sample("angler-day", angler, "LCD")
    night = sample("angler-night", angler, "LCD")
    for light in ("dawn", "dusk"):
        if not night < sample("angler-" + light, angler, "LCD") < day:
            failures.append(f"Angler dimming at {light}")
    if failures:
        raise SystemExit("Check " + ", ".join(failures))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    check(parser.parse_args().directory)
