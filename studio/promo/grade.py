"""Saltwater Rush V11 colour curves, sunset dissolve and end title."""

import functools
import operator

import numpy as np
from PIL import Image, ImageChops, ImageEnhance

from .title import sign


def ease(x):
    x = min(1.0, max(0.0, x))
    return x * x * (3 - 2 * x)


def fade(x, a, b):
    return ease((x - a) / (b - a))


W, H = 3840, 1728
y, x = np.ogrid[-1:1:1728j, -1:1:3840j]


def imagecurve(a):
    return Image.fromarray((255 * a).clip(0, 255).astype("uint8")).convert("RGB")


glass = imagecurve(1 - 0.079 * (x * x + 0.7 * y * y) ** 1.43)
shade = imagecurve(1 - 0.36 * np.exp(-((x - 0.365) ** 2 / 0.22 + y * y / 0.24)))


def lut(p):
    return (
        np.rint(np.interp(np.arange(256), [0, 18, 40, 82, 130, 185, 225, 249, 255], p))
        .clip(0, 255)
        .astype(int)
        .tolist()
    )


looks = {
    "early": [
        [3, 13, 35, 80, 133, 194, 236, 251, 255],
        [6, 18, 40, 84, 133, 188, 225, 246, 253],
        [10, 23, 48, 89, 136, 188, 222, 239, 247],
    ],
    "blue": [
        [2, 11, 30, 70, 126, 189, 233, 251, 255],
        [5, 16, 40, 84, 139, 195, 231, 247, 252],
        [9, 22, 47, 89, 140, 192, 226, 242, 249],
    ],
    "gold": [
        [4, 14, 35, 85, 139, 195, 233, 252, 255],
        [6, 17, 40, 84, 134, 189, 226, 246, 253],
        [10, 21, 45, 87, 134, 186, 222, 242, 249],
    ],
    "last": [
        [4, 15, 37, 83, 136, 194, 231, 251, 255],
        [6, 18, 41, 85, 135, 192, 229, 248, 255],
        [10, 24, 49, 89, 137, 191, 228, 246, 252],
    ],
}
grades = {
    k: functools.reduce(operator.iadd, [lut(p) for p in v], [])
    for k, v in looks.items()
}
grades["sun"] = functools.reduce(
    operator.iadd,
    [
        lut(p)
        for p in [
            [5, 17, 40, 82, 135, 194, 228, 248, 255],
            [7, 17, 38, 78, 125, 179, 211, 235, 244],
            [14, 24, 44, 80, 123, 171, 197, 216, 226],
        ]
    ],
    [],
)
grades["cloud"] = functools.reduce(
    operator.iadd,
    [
        lut(p)
        for p in [
            [4, 14, 34, 81, 138, 195, 231, 247, 254],
            [6, 17, 38, 82, 135, 188, 220, 241, 248],
            [11, 22, 44, 88, 137, 188, 216, 233, 241],
        ]
    ],
    [],
)
black = Image.new("RGB", (W, H), (0, 0, 0))


def grade(im, folder, shot, i, moon=None):
    last = shot == "sunset"
    if last:
        if 83 < i < 144:
            im = Image.blend(im, moon, fade(i, 83, 143))
        grade = "last"
    elif folder == "dawn":
        grade = "early"
    elif folder in ("sport", "gold"):
        grade = "gold"
    elif folder == "firstlight":
        grade = "sun"
    elif folder == "lift5":
        grade = "cloud"
    else:
        grade = "blue"
    im = im.point(grades[grade])
    if grade == "blue":
        im = ImageEnhance.Color(im).enhance(1.14)
    if grade == "cloud":
        im = ImageEnhance.Color(im).enhance(1.13)
    im = ImageChops.multiply(im, glass)
    if last and i > 93:
        im = Image.blend(im, ImageChops.multiply(im, shade), fade(i, 93, 126))
        if i > 184:
            im = Image.blend(im, black, fade(i, 184, 207))
        im = sign(im, i)
        if i > 195:
            im = Image.blend(im, black, fade(i, 195, 208))
    if shot == "mirror" and i < 14:
        im = Image.blend(black, im, fade(i, 0, 8))
    return im
