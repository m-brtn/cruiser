from functools import lru_cache

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont


def fade(n, a, b):
    u = max(0, min(1, (n - a) / (b - a)))
    return u * u * (3 - 2 * u)


def gradient(size, colors, stops=None):
    if stops is None:
        stops = np.linspace(0, 1, len(colors))
    y = np.linspace(0, 1, size[1])
    g = np.stack([np.interp(y, stops, c) for c in zip(*colors)], axis=1)
    return Image.fromarray(g[:, None, :].astype("uint8")).resize(size)


S = 2


@lru_cache(maxsize=1)
def title():
    face = ImageFont.truetype(
        "/System/Library/Fonts/HelveticaNeue.ttc", 371 * S, index=9
    )
    word = "CRUISER"
    dim = (1480 * S, 400 * S)
    letters = Image.new("L", dim)
    d = ImageDraw.Draw(letters)
    x = 110 * S
    for c in word:
        d.text((x, 332 * S), c, font=face, anchor="ls", fill=255)
        x += face.getlength(c) - 6 * S
    letters = letters.transform(
        dim,
        Image.Transform.AFFINE,
        (1, 0.19, -41 * S, 0, 1, 0),
        Image.Resampling.BICUBIC,
    )
    letters = letters.crop(letters.getbbox())
    letters = letters.resize((1316, 268), Image.Resampling.LANCZOS)
    mask = Image.new("L", (1540, 400))
    mask.paste(letters, (112, 53))
    layer = Image.new("RGBA", mask.size, (0, 0, 0, 0))
    spread = mask.filter(ImageFilter.MaxFilter(9))
    # Backlit sign, tinted edges and hard extrusion
    layer.paste(
        (255, 87, 105, 143),
        (0, 0, *layer.size),
        spread.filter(ImageFilter.GaussianBlur(34)),
    )
    for dx, dy, col in [
        (-8, 19, (56, 206, 214, 238)),
        (-7, 16, (14, 16, 43, 255)),
        (-5, 12, (37, 18, 57, 255)),
        (-2, 6, (78, 24, 76, 255)),
    ]:
        layer.paste(col, (dx, dy, dx + 1540, dy + 400), spread)
    layer.paste((255, 246, 219, 255), (0, 0, *layer.size), spread)
    g = gradient(
        mask.size,
        [
            (255, 255, 245),
            (255, 241, 185),
            (255, 170, 114),
            (252, 101, 135),
            (210, 93, 191),
        ],
        [0, 0.17, 0.46, 0.64, 0.82],
    )
    layer.paste(g, (0, 0), mask)
    lockup = Image.new("RGBA", (layer.width, 516))
    lockup.paste(layer)
    d = ImageDraw.Draw(lockup)
    subtitle = ImageFont.truetype("/System/Library/Fonts/HelveticaNeue.ttc", 108, index=1)
    subtitle_text = "SALTBAY"
    for i, letter in enumerate(subtitle_text):
        d.text((166 + i * 1208 / (len(subtitle_text) - 1), 420), letter, font=subtitle, anchor="mm",
               fill=(255, 246, 219), stroke_width=5, stroke_fill=(14, 16, 43))
    return lockup


@lru_cache(maxsize=1)
def sun():
    m = Image.new("L", (576, 334))
    d = ImageDraw.Draw(m)
    d.ellipse((36, 6, 540, 510), fill=255)
    for y, height in [(196, 6), (226, 10), (256, 14), (286, 18), (316, 24)]:
        d.rectangle((0, y, 576, y + height), fill=0)
    g = gradient(m.size, [(255, 251, 198), (255, 163, 88), (251, 88, 121)])
    g.putalpha(m)
    return g.resize((288, 167), Image.Resampling.LANCZOS)


def sign(im, i):
    if i <= 93:
        return im
    center = 2612

    def over(shape, x, y, alpha):
        m = shape.getchannel("A")
        if alpha < 1:
            m = m.point(lambda v: round(v * alpha))
        im.paste(shape, (x, y), m)

    e = fade(i, 94, 123)
    over(sun(), center - 144, round(573 + 98 * (1 - e)), e)
    if i >= 104:
        e = fade(i, 104, 128)
        f = 0.945 + 0.047 * e + 0.027 * fade(i, 120, 207)
        ww = round(1540 * f)
        hh = round(title().height * f)
        t = title().resize((ww, hh), Image.Resampling.LANCZOS)
        over(t, center - ww // 2, round(912 - 200 * f + (1 - e) * 42), e)
    return im
