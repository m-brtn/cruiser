"""Measure the repeated ripples and moving crown edges in the Great Bay captures."""

import argparse
import math
from pathlib import Path

from PIL import Image, ImageFilter


def ripples(path):
    # The downward view in isles_lee. For each pixel on a flat sea, project the point
    # one Breeze patch away back into the image. Keep out broad changes of reflection.
    with Image.open(path) as frame:
        grey = frame.convert("L")
    if grey.size != (960, 540):
        raise ValueError(f"Expected 960 by 540 in {path}")
    w, h = grey.size
    patch = 5.407  # metres, shortest cascade in Breeze
    f = h / (2 * math.tan(math.radians(41 / 2)))
    down, yaw = map(math.radians, (29, 149))
    s, c = math.sin(down), math.cos(down)
    a, b = math.cos(yaw), math.sin(yaw)
    detail, light = grey.load(), grey.filter(ImageFilter.GaussianBlur(h / 81)).load()
    # The bottom and right include the pier and sun glitter.
    left, right = w // 10, 7 * w // 10
    result = []
    for dx, dz in ((patch * a, -patch * b), (patch * b, patch * a)):
        xx = yy = xy = 0.0
        pairs = 0
        for row in range(1, h // 3, 2):
            y = row + 0.5 - h / 2
            depth = 7 / (s + c * y / f)
            scale = f / (depth - dz * c)
            j = math.floor(h / 2 + scale * (y * depth / f + dz * s))
            if not 0 <= j < h:
                continue
            for col in range(left, right, 2):
                x = col + 0.5 - w / 2
                i = math.floor(w / 2 + scale * (x * depth / f + dx))
                if left <= i < right:
                    # A moving boat or a bright glint must not outweigh the surrounding chop.
                    u = max(-12, min(12, detail[col, row] - light[col, row]))
                    v = max(-12, min(12, detail[i, j] - light[i, j]))
                    xx += u * u
                    yy += v * v
                    xy += u * v
                    pairs += 1
        # A blurred reflection can also lose its repeat. Require local contrast on both sides.
        if not pairs or min(xx, yy) < pairs * 3.0**2:
            raise ValueError(f"Too little ripple detail in {path}")
        result.append(abs(xy) / math.sqrt(xx * yy))
    print(path, "correlation at 5.41 m along x and z", *(round(v, 3) for v in result))
    return max(result)


def crowns(directory):
    # Both approaches end at the same camera. Measure the directional change on
    # bright pixels beside dark leaves, excluding the strip newly entering the view.
    images = []
    for name in ("east", "west", "still"):
        with Image.open(directory / f"{name}.png") as frame:
            if frame.size != (1440, 810):
                raise ValueError("Expected 1440 by 810 in isles_wood_motion")
            images.append(frame.convert("L"))
    east, west, still = (im.load() for im in images)
    change = count = 0
    w, h = images[0].size
    for y in range(32, h - 32):
        for x in range(32, w - 32):
            centre = still[x, y]
            if centre <= 85:
                continue
            left, right = centre - still[x - 2, y], centre - still[x + 2, y]
            if max(left, right) > 30 and min(left, right) < 10:
                delta = east[x, y] - west[x, y]
                change += delta if left > right else -delta
                count += 1
    if count < 5000:
        raise ValueError("Too few crown edges in isles_wood_motion")
    print(directory, "directional change in luma", round(change / count, 2), "on", count, "edges")
    return abs(change / count)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("checks", type=Path, help="directory with isles_lee and isles_wood_motion")
    root = parser.parse_args().checks
    peak = max(ripples(root / "isles_lee" / name) for name in ("ripples.png", "ripples_next.png"))
    bias = crowns(root / "isles_wood_motion")
    if peak > 0.15:
        raise SystemExit("The short chop repeats across the harbour.")
    if bias > 5.0:
        raise SystemExit("The dark edges of the trees move with the camera.")
