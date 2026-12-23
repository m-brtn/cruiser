"""Sea Trials EN V7 titles and instruments, drawn at master resolution."""

import operator
from functools import lru_cache, reduce

import numpy as np
from PIL import Image, ImageDraw, ImageEnhance, ImageFont

W, H = 3840, 1728
white = (250, 253, 255)
silver = (220, 235, 243)
mint = (107, 250, 222)
orange = (255, 171, 104)
blue = (115, 199, 255)
navy = (5, 18, 31)


def ease(x):
    x = min(1.0, max(0.0, x))
    return x * x * (3 - 2 * x)


def lut(a):
    return (
        np.rint(np.interp(np.arange(256), [0, 18, 40, 82, 130, 185, 225, 249, 255], a))
        .clip(0, 255)
        .astype(int)
        .tolist()
    )


grades = {
    "sea": reduce(
        operator.iadd,
        [
            lut(p)
            for p in [
                [2, 11, 30, 70, 126, 189, 233, 251, 255],
                [5, 16, 40, 84, 139, 195, 231, 247, 252],
                [9, 22, 47, 89, 140, 192, 226, 242, 249],
            ]
        ],
        [],
    ),
    "sun": reduce(
        operator.iadd,
        [
            lut(p)
            for p in [
                [4, 15, 37, 83, 136, 194, 231, 251, 255],
                [6, 18, 41, 85, 135, 192, 229, 248, 255],
                [10, 24, 49, 89, 137, 191, 228, 246, 252],
            ]
        ],
        [],
    ),
}


def masks():
    y, x = np.ogrid[0:1:1728j, 0:1:3840j]

    def mask(a):
        return Image.fromarray((a * 255).clip(0, 255).astype("uint8"))

    v = 0.06 * ((x * 2 - 1) ** 2 + 0.75 * (y * 2 - 1) ** 2) ** 1.55

    def s(z):
        r = np.clip(z, 0, 1)
        return r * r * (3 - 2 * r)

    return {
        "sea": mask(
            v
            + 0.83 * s((y - 0.608) / 0.35)
            + 0.73
            * s((0.221 - y) / 0.225)
            * (0.58 + 0.42 * s((abs(x - 0.5) - 0.12) / 0.28))
        ),
        "intro": mask(v * 0.59 + 0.72 * s((0.62 - x) / 0.379)),
        "end": mask(v + 0.36 * s((y - 0.50) / 0.49)),
    }


shades = masks()


@lru_cache(None)
def font(px, face=2, family="Avenir Next"):
    return ImageFont.truetype(
        "/System/Library/Fonts/" + family + ".ttc", int(px), index=face
    )


def letters(d, x, y, msg, px=45, fill=white, face=2, spacing=4):
    ft = font(px, face)
    for c in msg:
        d.text((round(x), y), c, font=ft, anchor="ls", fill=fill)
        x += ft.getlength(c) + spacing
    return x


def word(d, x, y, msg, px=56, fill=white, face=2, anchor="ls"):
    ft = font(px, face)
    d.text((int(x), int(y)), msg, font=ft, anchor=anchor, fill=fill)
    return ft.getlength(msg)


def mark(d, x, y, k=1):
    for color, points in [
        (mint, [(0, 51), (72, -14), (42, 51)]),
        (white, [(53, 51), (83, -12), (94, 51)]),
        (white, [(0, 61), (104, 61), (87, 73), (13, 73)]),
    ]:
        d.polygon([(x + int(u * k), y + int(v * k)) for u, v in points], fill=color)


def opening(im, i):
    a = ease((i + 2) / 16) * ease((90 - i) / 11)

    lay = im.crop((0, 520, 2070, 1300))
    d = ImageDraw.Draw(lay)
    x = 204
    mark(d, x + 7, 49, 0.92)
    letters(d, x + 147, 99, "CRUISER: SALTMARSH", 63, mint, 0, 13)
    shift = int(50 * (1 - a))
    word(d, x, 423 + shift, "Sea Trials", 289, white, 0)
    line = int(ease((i - 6) / 17) * 164)
    d.line((x + 10, 538, x + 10 + line, 538), mint, width=8)
    letters(
        d,
        x + 218,
        556,
        "DISPLACEMENT   /   PLANING   /   TACKING   /   TAKEOFF",
        43,
        silver,
        2,
        4,
    )
    im.paste(Image.blend(im.crop((0, 520, 2070, 1300)), lay, a), (0, 520))
    return im


def closing(im, i):
    k = ease((i - 48) / 25)
    if k:
        lay = im.crop((1050, 1240, 2790, 1700))
        d = ImageDraw.Draw(lay)
        # Center the wordmark optically.
        title = "CRUISER: SALTMARSH"
        ft = font(102, 8)
        size = sum(ft.getlength(c) for c in title) + 10 * (len(title) - 1) + 198
        x = (1740 - size) * 0.5
        mark(d, int(x), 148, 1.52)
        letters(d, x + 198, 230, title, 102, white, 8, 10)
        im.paste(Image.blend(im.crop((1050, 1240, 2790, 1700)), lay, k), (1050, 1240))
    return im


names = {
    "Sport": "SPORT CRUISER",
    "Jet": "JET 190",
    "Sail": "SLOOP 22",
    "Flight": "CAY 172",
}


def heading(d, tag, j, n):
    mark(d, 167, 90, 0.8)
    letters(d, 296, 140, names[tag], 64, white, 0, 5)
    a = list(names).index(tag)
    x = 2898
    letters(d, x, 137, "0" + str(a + 1), 57, mint, 0, 3)
    for m in range(len(names)):
        u = x + 112 + m * 172
        d.line((u, 116, u + 148, 116), fill=(*white, 105), width=7)
        if m <= a:
            d.line(
                (u, 116, u + 148 * (1 if m < a else j / (n - 1)), 116),
                fill=mint,
                width=7,
            )


def caption(d, a, b):
    px = 104
    while font(px, 0).getlength(a) > 1660:
        px -= 1
    word(d, 162, 1495, a, px, white, 0)
    px = 56
    while font(px, 5).getlength(b) > 1640:
        px -= 1
    word(d, 166, 1600, b, px, silver, 5)


def decimal(v):
    if abs(v) < 0.05:
        v = 0.0
    return f"{v:.1f}".replace("-", "−")


def instrument(d, x, title, number, unit, values, idx, bounds, tint):
    letters(d, x, 1399, title.upper(), 43, silver, 2, 2)
    ft = font(105, 10, "HelveticaNeue")
    d.text((x - 3, 1522), number, font=ft, anchor="ls", fill=white)
    pos = ft.getlength(number)
    if unit:
        if unit == "°":
            word(d, x + pos + 4, 1498, unit, 81, tint, 2)
        else:
            word(d, x + pos + 17, 1520, unit, 50, tint, 2)
    lo, hi = bounds

    def height(v):
        return round(1621 - 62 * min(1, max(0, (v - lo) / (hi - lo))))

    w = 463
    d.line((x, height(0), x + w, height(0)), fill=(*white, 95), width=3)
    for u in range(5):
        d.line(
            (x + u * w / 4, height(0) - 7, x + u * w / 4, height(0) + 7),
            fill=(*white, 90),
            width=2,
        )
    step = w / (len(values) - 1)
    pts = [(x + round(t * step), height(v)) for t, v in enumerate(values[: idx + 1])]
    if len(pts) > 1:
        d.line(pts, fill=tint, width=6, joint="curve")
    u, v = pts[-1]
    d.ellipse((u - 17, v - 17, u + 17, v + 17), fill=(*tint, 64))
    d.ellipse((u - 10, v - 10, u + 10, v + 10), fill=tint)


def speed(d, tag, data, i):
    v = np.maximum(data[:, 3], 0) * 1.94384449
    instrument(
        d,
        1930,
        "Speed",
        decimal(v[i]),
        "kn",
        v,
        i,
        (0, {"Sport": 30, "Jet": 38, "Sail": 5, "Flight": 82}[tag]),
        mint,
    )


def stats(d, tag, j, data, shot, i):
    heading(d, tag, j, len(data))
    a, b = (0, None)
    if tag == "Sport":
        a, b = (0, 300) if j < 300 else (300, None)
    if tag == "Jet":
        a, b = (0, 135) if j < 135 else (135, None)
    speed(d, tag, data[a:b], j - a)
    t = data[j, 0]

    def metric(x, label, v, u, scale, c=orange, start=0, last=None, integer=False):
        instrument(
            d,
            x,
            label,
            str(round(v[j])) if integer else decimal(v[j]),
            u,
            v[start:last],
            j - start,
            scale,
            c,
        )

    if tag == "Sport":
        if j < 300:
            metric(2530, "Trim angle", data[:, 5], "°", (-0.4, 4.4), orange, 0, 300)
            metric(
                3130,
                "Dynamic lift",
                data[:, 16] * 100,
                "% of weight",
                (0, 60),
                blue,
                0,
                300,
                True,
            )
            if j < 59:
                caption(d, "Displacement", "The bow rises as speed builds")
            elif j < 140:
                caption(d, "Transition", "Bow-up trim reaches its peak")
            elif j < 225:
                caption(d, "On plane", "The hull lifts and the bow settles")
            else:
                caption(d, "Full throttle", "The hull rides high under power")
        else:
            metric(2530, "Heel", abs(data[:, 6]), "°", (0, 10), orange, 300)
            metric(
                3130,
                "Turn angle",
                data[:, 4] - data[300, 4],
                "°",
                (0, 220),
                blue,
                300,
                None,
                True,
            )
            if j < 384:
                caption(d, "Starboard turn", "The boat heels into the turn")
            elif j < 479:
                caption(d, "Sustained turn", "Speed drops even at full throttle")
            else:
                caption(d, "Straightening out", "The helm returns to center")
    elif tag == "Jet":
        metric(3130, "Jet thrust", data[:, 12] / 1000, "kN", (0, 7.3), blue, a, b)
        if j < 135:
            metric(2530, "Trim angle", data[:, 5], "°", (-2.2, 3.8), orange, 0, 135)
            if j < 68:
                caption(d, "Standing start", "The waterjet builds thrust")
            else:
                caption(d, "Getting on plane", "The bow lifts as the boat accelerates")
        else:
            roll = -data[:, 6]
            label = (
                "Heel"
                if abs(roll[j]) < 2
                else ("Heel to starboard" if roll[j] > 0 else "Heel to port")
            )
            instrument(
                d,
                2530,
                label,
                decimal(abs(roll[j])),
                "°",
                roll[135:],
                j - 135,
                (-20, 20),
                orange,
            )
            if j < 195:
                caption(d, "Starboard turn", "Deck view at full throttle")
            elif j < 291:
                caption(
                    d, "Reversing the turn", "The boat rolls from starboard to port"
                )
            elif j < 354:
                caption(d, "Port turn", "The wake curves back across the bay")
            else:
                caption(d, "Turn exit", "The hull levels out and speed builds")
    elif tag == "Flight":
        # First dry frame following rotation, using both the simulation and contacts.
        dry = np.where((data[:, 11] == 0) & (data[:, 15] == 0))[0][0]
        if j < 336:
            metric(2530, "Pitch", data[:, 5], "°", (-0.5, 4.5), orange, 0, 336)
            metric(
                3130, "Engine speed", data[:, 9], "rpm", (0, 2800), blue, 0, 336, True
            )
            if j < 76:
                caption(d, "Power up", "Engine speed rises from idle")
            elif j < 170:
                caption(d, "Takeoff run", "The floats rise as speed builds")
            elif j < 258:
                caption(d, "On the step", "Two narrow wakes trail the floats")
            else:
                caption(d, "Building lift", "The wings take more of the weight")
        else:
            gain = np.maximum(data[:, 7] - data[0, 7], 0) * 3.28084
            metric(2530, "Height gain", gain, "ft", (0, 120), orange, 336, None, True)
            metric(
                3130,
                "Climb rate",
                data[:, 8] * 196.850394,
                "ft/min",
                (0, 1550),
                blue,
                336,
                None,
                True,
            )
            if j < dry:
                caption(d, "Rotation", "The nose pitches up for liftoff")
            elif j < 462:
                caption(d, "Liftoff", "Both floats clear the water")
            else:
                caption(d, "Climb", "The aircraft gains height over the bay")
    else:
        metric(2530, "Motor thrust", data[:, 12], "N", (0, 750), orange, integer=True)
        metric(3130, "Sail force", data[:, 11], "N", (0, 750), blue, integer=True)
        if j < 105:
            caption(d, "Under power", "Sails down, outboard engaged")
        elif t < 8.95:
            caption(d, "Starboard tack", "The sails fill from starboard")
        elif t < 12.5:
            caption(d, "Under sail", "Motor thrust drops to zero")
        elif t < 15.58:
            caption(d, "Heading up", "The outboard helps the boat tack")
        elif t < 18.9:
            caption(d, "Into the wind", "The motor alone keeps the boat moving")
        elif t < 22.5:
            caption(d, "Coming about", "The bow crosses the wind")
        elif t < 27:
            caption(d, "Port tack", "The sails fill again on the new tack")
        else:
            caption(d, "Sail power", "The boat holds course under sail alone")


def grade(im, tag, shot, i, offset, data):
    im = im.point(grades["sun" if tag == "Sun" else "sea"])
    if tag != "Sun":
        im = ImageEnhance.Color(im).enhance(1.13)
    im.paste(navy, (0, 0, W, H), shades[shot if tag == "Sun" else "sea"])
    if shot == "intro":
        opening(im, i)
        if i < 11:
            im = im.point([round(x * ease((i + 1) / 12)) for x in range(256)] * 3)
    elif shot == "end":
        closing(im, i)
        if i > 122:
            im = im.point([round(x * ease((148 - i) / 26)) for x in range(256)] * 3)
    else:
        stats(ImageDraw.Draw(im, "RGBA"), tag, offset + i, data, shot, i)
    return im
