"""Export the large ships of Great Bay: the models of every ship and ships.txt, which tells the game how they make her.

    python3 -B tools/assets/import_ships.py [../saltmarsh/Library/packs ...] [--check]

A pack holds ships if a file ships.json lies beside its index.json. Two kinds of packs say it in words of their own, and the importer
translates: bay-traffic is older than that file (HULLS below), the packs saltbay-ships-* have the tables `ships` and `rig` in their index
(from_tables). Any number of packs or folders of packs can be named.
Without one it is every pack with ships that Saltwind has published, and the game installs them all.
--packs and --dest try out others without touching the installed ones: configure the game with -DCRUISER_SHIPS=<the folder
above --dest>. --dry looks at the packs and writes nothing. --check compares the installed files.

Sisters share what is the same in both: equal slices of mesh and finish go into one model of the hull, and a ship keeps a small
model of her own paint. Maps are written once. The pivot of a model stays where the generator put it, at the mean water.
"""

import argparse
import hashlib
import json
import math
import struct
import sys
from array import array
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
STATES = ("sea", "port", "anchor")
# In the order of src/sections/ShipLamps.h. Up to `signal` they are seen within a sector, the others throw light.
CIRCUITS = ["masthead", "port", "starboard", "stern", "towing", "towmast", "anchor", "signal", "cabin", "saloon", "bridge", "passage", "step",
            "funnel", "deck", "cargo", "gangway", "search"]
ROUND = CIRCUITS[:CIRCUITS.index("signal") + 1]
SIDES, USES = {"port", "starboard", "bow", "stern"}, {"head", "breast", "spring", "stern", "any"}
KINDS = {"feeder", "coaster", "liner", "ferry", "catamaran", "tug", "pilot", "barge", "landing craft", "fishing boat", "boat"}

# What bay-traffic leaves out. Fairleads from Saltwind's traffic_ferry.py (bulwarks) and traffic_tour.py (mooring_lead, bitts),
# boxes measured on its meshes. Mass: length, beam and draught with a block coefficient of .60 for the ferry. The metacentric
# height of the ferry and the periods of the catamaran, which the rule of the IMO does not cover, are estimates. The saloons: the map
# of their light (traffic_irradiance.py), whether there is one on each side, and the low and the high corner of the one to starboard.
LEADS_67 = [(7.703, 6.93, -23.4, 1, 0, -.12, "spring"), (7.308, 6.93, -26.25, .981, 0, -.19, "breast"), (6.723, 6.93, -28.6, .955, 0, -.30, "head"),
            (6.013, 6.93, -30.48, .902, 0, -.43, "head"), (5.218, 6.93, -31.79, .786, 0, -.62, "head"), (7.9, 6.985, 29.15, 1, 0, 0, "stern")]
LEADS_24 = [(3.70, 1.893, -9.43, .97, 0, -.24, "any"), (3.72, 2.12, 11.38, 1, 0, 0, "any")]


def both_sides(leads, lines):
    return [dict(at=[s * x, y, z], out=[s * ox, oy, oz], side="starboard" if s > 0 else "port", use=use, lines=lines)
            for x, y, z, ox, oy, oz, use in leads for s in (-1, 1)]


HULLS = {
    "Ro-Ro 67": dict(
        id="ro-ro-67", kind="ferry", length=67.03, beam=16.34, draught=3.3, top=25.36, mass=2050, gm=2.6, rope=.044, levels=[110, 340, 840],
        boxes=[dict(at=[0, 2.05, 5], size=[16.34, 10.7, 56]), dict(at=[0, 2.05, 31.9], size=[15.6, 10.7, 3.6]), dict(at=[0, 2.05, -24.4], size=[15.0, 10.7, 3.2]),
               dict(at=[0, 2.05, -27.6], size=[13.0, 10.7, 3.4]), dict(at=[0, 2.05, -31.3], size=[9.2, 10.7, 4.2]), dict(at=[0, 10.2, -1.5], size=[16, 5.6, 40.6]),
               dict(at=[0, 11.5, 24.0], size=[16, 3.4, 5.8]), dict(at=[0, 14.5, -16.5], size=[15.6, 3.2, 10.8]), dict(at=[0, 18.6, -18.0], size=[3.5, 6.6, 4.0]),
               dict(at=[0, 19.2, 18.2], size=[2.8, 12.4, 2.8])],
        room=("traffic-ro-ro-channel", True, [4.342, 6.60, -21.5772], [7.93, 8.838, 18.0828]), fairleads=both_sides(LEADS_67, 2)),
    "Bay 24": dict(
        id="bay-24", kind="catamaran", length=23.91, beam=7.92, draught=.85, top=9.63, mass=58, periods=dict(roll=2.7, pitch=3.0, heave=2.5), rope=.024,
        levels=[42, 122, 300],
        boxes=[dict(at=[0, .6, .5], size=[7.64, 2.9, 20.4]), dict(at=[0, .6, -10.8], size=[7.2, 2.9, 2.2]), dict(at=[0, .6, 11.35], size=[7.64, 2.9, 1.2]),
               dict(at=[0, 3.5, 2.0], size=[7.5, 2.9, 15.6]), dict(at=[0, 5.9, -2.7], size=[4.4, 1.4, 3.5])],
        room=("traffic-bay-sunreach", False, [-3.59, 1.30, -6.41367], [3.59, 3.58, 6.61633]), fairleads=both_sides(LEADS_24, 2)),
}


class Pack:
    def __init__(self, folder):
        self.folder, self.index = folder, json.loads((folder / "index.json").read_text())
        self.data = folder / "meshes.bin"
        with self.data.open("rb") as file:
            if file.readline(80).startswith(b"version https://git-lfs.github.com/spec/"):
                raise SystemExit(f"{self.data} is a Git LFS pointer. Run git lfs pull in Saltwind")
        self.file = self.data.open("rb")
        self.keys = {}

    def read(self, slice_):
        self.file.seek(slice_[0])
        return self.file.read(slice_[1])

    def key(self, lods):
        """The same for two slices that hold the same, wherever they stand in the pack."""
        text = json.dumps([lods and {k: lods[k] for k in ("v", "rgb", "i") if k in lods} for lods in lods])
        if text not in self.keys:
            total = hashlib.sha256()
            for cut in lods:
                for k in ("v", "rgb", "i") if cut else ():
                    total.update(self.read(cut[k]) if k in cut else b"-")
                total.update(b"|")
            self.keys[text] = total.hexdigest()
        return self.keys[text]


LENS = -1  # all lenses of a model make one finish


class Model:
    """Slices of a pack that the game draws as one: (number of the finish, one cut for each level). `lights` are its lamps if the
    finishes of the lenses do not say them."""

    def __init__(self, pack, slices, lights=None):
        self.pack, self.slices, self.lights = pack, slices, lights or {}

    def finish(self, material):
        """Lenses are told apart by their texture coordinates and not by nine finishes, each with a draw call of its own."""
        entry = self.pack.index["materials"][material]
        plain = "Texture" not in json.dumps(entry.get("pbrMetallicRoughness", {}))
        return LENS if plain and (entry.get("extras", {}).get("lenses") or entry["name"].lower().endswith("lens")) else material

    def cuts(self, lod):
        """(number of the finish, cut, how it stands in the model: None, or the model that it belongs to, its place, tint and number)."""
        return [(m, lods[lod], None) for m, lods in self.slices if lods[lod]]

    @staticmethod
    def of(pack, members, lights=None):
        return Model(pack, [(p["material"], p["lods"]) for member in members for p in pack.index["meshes"][member]], lights)

    def rows(self):
        """What two models share is found by these."""
        return {(m, self.pack.key(lods)) for m, lods in self.slices}

    def only(self, rows, wanted):
        return Model(self.pack, [s for s in self.slices if ((s[0], self.pack.key(s[1])) in rows) == wanted], self.lights if wanted else None)

    def finishes(self, lod):
        return sorted({self.finish(m) for m, _, _ in self.cuts(lod)})

    def triangles(self, lod):
        return sum(c["i"][1] // 12 for _, c, _ in self.cuts(lod))

    def bounds(self):
        cuts = [lods[lod] for _, lods in self.slices for lod in range(4) if lods[lod]]
        return [min(c["lo"][k] for c in cuts) for k in range(3)], [max(c["hi"][k] for c in cuts) for k in range(3)]

    def lamps(self):
        """The lenses of its finishes, in its own frame."""
        found = {name: self.named(lamp) for name, lamp in self.lights.items()}
        for material, _ in self.slices:
            extras = self.pack.index["materials"][material].get("extras", {})
            for name, lamp in extras.get("lenses", {}).items():
                found[name] = self.named(dict(lamp, circuit=lamp.get("circuit", extras.get("circuit"))))
        return [found[name] for name in sorted(found)]

    @staticmethod
    def named(lamp):
        return dict(lamp, circuit={"towing masthead": "towmast", "long tow masthead": "signal", "searchlight": "search"}.get(lamp["circuit"], lamp["circuit"]))

    def coded(self, material, vertices):
        """The circuit, the sector and the bearing of its middle in place of the texture coordinates (ships.hlsl)."""
        entry, values = self.pack.index["materials"][material], array("f", vertices)
        extras = entry.get("extras", {})
        # A finish that is named for its circuit tells two lamps apart that stand side by side.
        own = self.named(dict(circuit=extras.get("circuit") or entry["name"].split("/")[-1].strip().lower().removesuffix("lens").strip()))["circuit"]
        lenses = [self.named(dict(l, circuit=l.get("circuit", own))) for l in (extras.get("lenses") or self.lights).values()]
        lenses = [l for l in lenses if l["circuit"] == own] or lenses or [dict(circuit=own, position=(0, 0, 0))]
        for at in range(0, len(values), 8):
            lens = min(lenses, key=lambda l: math.dist(l["position"], values[at:at + 3]))
            values[at + 6] = CIRCUITS.index(lens["circuit"]) + lens.get("arc", 360) / 400
            values[at + 7] = lens.get("bearing", 0)
        return values.tobytes()

    def glb(self, name, lod, publish):
        """One primitive for each finish, so that the gear of a hull costs no draw call of its own. The maps lie beside the file."""
        index, pack = self.pack.index, self.pack
        doc = dict(asset=dict(version="2.0", generator="import_ships.py"), scene=0, scenes=[dict(nodes=[0])], nodes=[dict(name=name, mesh=0)],
                   meshes=[dict(name=name, primitives=[])], materials=[], textures=[], images=[], bufferViews=[], accessors=[])
        body, maps, used, glass = bytearray(), {}, set(), {}

        def view(raw, target, stride=None):
            doc["bufferViews"].append(dict(buffer=0, byteOffset=len(body), byteLength=len(raw), target=target, **({"byteStride": stride} if stride else {})))
            body.extend(raw)
            body.extend(bytes(-len(body) % 4))
            return len(doc["bufferViews"]) - 1

        def accessor(view_, offset, count, kind, component=5126, **extra):
            doc["accessors"].append(dict(bufferView=view_, byteOffset=offset, componentType=component, count=count, type=kind, **extra))
            return len(doc["accessors"]) - 1

        def texture(number, lettered):
            image = index["images"][index["textures"][number]["source"]]
            if image["name"] not in maps:
                raw = pack.read(image["slice"])
                stem, suffix = Path(image["name"]).stem.replace(" ", "-").lower(), {"image/png": "png", "image/jpeg": "jpg"}[image["mimeType"]]
                file = f"{'print-' if lettered else ''}{stem}-{hashlib.sha256(raw).hexdigest()[:8]}.{suffix}"
                publish(file, raw)
                doc["images"].append(dict(uri=file, mimeType=image["mimeType"]))
                doc["textures"].append(dict(source=len(doc["images"]) - 1))
                maps[image["name"]] = len(doc["textures"]) - 1
            return maps[image["name"]]

        def lettered(entry):
            return any(word in entry["name"] for word in ("Livery", "Lettering", "Names", "Print", "Sign", "Marks", "Flag", "flag",
                                                          "Bridge LCD", "Bridge keys", "Helm order", "Thrust meters", "Liner / Colours"))

        # The largest sheet with lettering is map 0 of its model, where TextureSizes.h finds it.
        prints = {entry["pbrMetallicRoughness"]["baseColorTexture"]["index"] for entry in index["materials"]
                  if lettered(entry) and "baseColorTexture" in entry.get("pbrMetallicRoughness", {})}
        used_here = {index["materials"][number].get("pbrMetallicRoughness", {}).get("baseColorTexture", {}).get("index")
                     for number in self.finishes(lod) if number != LENS}
        for number in sorted(prints & used_here, key=lambda n: -index["images"][index["textures"][n]["source"]]["slice"][1]):
            texture(number, True)

        # Both faces and the emission map of the control legends need the same lower size limit.
        for number in self.finishes(lod):
            if number != LENS and index["materials"][number]["name"] in ("Liner / Bridge keys", "Liner / Helm order", "Liner / Thrust meters"):
                texture(index["materials"][number]["emissiveTexture"]["index"], True)

        def finish(number):
            if number == LENS:
                doc["materials"].append(dict(name="Ships / Lens", pbrMetallicRoughness=dict(roughnessFactor=.18, metallicFactor=.04), doubleSided=True))
                return len(doc["materials"]) - 1
            entry = json.loads(json.dumps(index["materials"][number]))
            entry.pop("extras", None)

            def walk(node, key=""):
                for field, value in node.items():
                    if field == "extensions":
                        used.update(value)
                    if field.endswith("Texture") and isinstance(value, dict):
                        value["index"] = texture(value["index"], lettered(entry) and field in ("baseColorTexture", "emissiveTexture"))
                    elif isinstance(value, dict):
                        walk(value, field)

            walk(entry)
            if glass.get(number):
                entry["pbrMetallicRoughness"].setdefault("baseColorFactor", [*glass[number], 1])
            doc["materials"].append(entry)
            return len(doc["materials"]) - 1

        for number in self.finishes(lod):
            cuts = [c for c in self.cuts(lod) if self.finish(c[0]) == number]
            coloured = any("rgb" in c or how and how[2] for _, c, how in cuts)
            vertices, colours, indices, count, low, high = bytearray(), bytearray(), array("I"), 0, [math.inf] * 3, [-math.inf] * 3
            for material, c, how in cuts:
                here = c["v"][1] // 32
                raw = (how[0] if how else self).coded(material, pack.read(c["v"])) if number == LENS else pack.read(c["v"])
                rgb = (pack.read(c["rgb"]) if "rgb" in c else array("f", [1.0]) * (3 * here)) if coloured else b""
                pane = index["materials"][material]["name"].lower().endswith("window")
                if pane and "Texture" not in json.dumps(index["materials"][material]):
                    raw = framed(raw, array("I", pack.read(c["i"])))
                if rgb and pane:
                    rgb, glass[number] = rooms(raw, rgb, array("I", pack.read(c["i"])))
                lo, hi = c["lo"], c["hi"]
                if how:
                    raw, lo, hi = placed(raw, how[1], lo, hi)
                    rgb = painted(rgb, how[2], how[3] if pane else 0)
                low, high = [min(a, b) for a, b in zip(low, lo)], [max(a, b) for a, b in zip(high, hi)]
                vertices += raw
                colours += rgb
                corners = array("I", pack.read(c["i"]))
                indices.extend(corners if not count else array("I", [i + count for i in corners]))
                count += here
            v = view(bytes(vertices), 34962, 32)
            attributes = dict(POSITION=accessor(v, 0, count, "VEC3", min=low, max=high),
                              NORMAL=accessor(v, 12, count, "VEC3"), TEXCOORD_0=accessor(v, 24, count, "VEC2"))
            if coloured:
                attributes["COLOR_0"] = accessor(view(bytes(colours), 34962), 0, count, "VEC3")
            corners = accessor(view(indices.tobytes(), 34963), 0, len(indices), "SCALAR", 5125)
            doc["meshes"][0]["primitives"].append(dict(attributes=attributes, indices=corners, material=finish(number)))
        for table in ("images", "textures"):
            if not doc[table]:
                del doc[table]
        if used:
            doc["extensionsUsed"] = sorted(used)
        doc["buffers"] = [dict(byteLength=len(body))]
        text = json.dumps(doc, separators=(",", ":"), ensure_ascii=False).encode()
        text += b" " * (-len(text) % 4)
        return (struct.pack("<4sIII4s", b"glTF", 2, 28 + len(text) + len(body), len(text), b"JSON") + text
                + struct.pack("<I4s", len(body), b"BIN\0") + bytes(body))


def turned(place):
    """How a model lies at its place, as rows of a matrix: tipped about X first, then turned about Y."""
    c, s = math.cos(math.radians(place[3])), math.sin(math.radians(place[3]))
    a, b = math.cos(math.radians(place[4])), math.sin(math.radians(place[4]))
    return (c, s * b, s * a), (0, a, -b), (-s, c * b, c * a)


def placed(raw, place, low, high):
    if not any(place):
        return raw, low, high
    values, m = array("f", raw), turned(place)
    low, high = [math.inf] * 3, [-math.inf] * 3
    for at in range(0, len(values), 8):
        for first, shift in ((at, place), (at + 3, (0, 0, 0))):
            x, y, z = values[first:first + 3]
            for k in range(3):
                values[first + k] = m[k][0] * x + m[k][1] * y + m[k][2] * z + shift[k]
        low, high = [min(a, b) for a, b in zip(low, values[at:at + 3])], [max(a, b) for a, b in zip(high, values[at:at + 3])]
    return values.tobytes(), low, high


def panes(raw, corners):
    """The vertices of each pane of a finish. What touches is one pane, also where the triangles share no corner."""
    values, pane = array("f", raw), list(range(len(raw) // 32))

    def root(v):
        while pane[v] != v:
            pane[v] = v = pane[pane[v]]
        return v

    here = {}
    for v in range(len(pane)):
        pane[root(v)] = root(here.setdefault(tuple(round(x, 3) for x in values[8 * v:8 * v + 3]), v))
    for at in range(0, len(corners), 3):
        a, b, c = corners[at:at + 3]
        pane[root(b)] = root(a)
        pane[root(c)] = root(a)
    out = {}
    for v in range(len(pane)):
        out.setdefault(root(v), []).append(v)
    return list(out.values())


def framed(raw, corners):
    """The place within her pane as the texture coordinates of each vertex, -1 to 1 along and up, by which ships.hlsl draws the cabin and its
    curtains. A pane that goes round a corner has no sides."""
    values = array("f", raw)
    for pane in panes(raw, corners):
        n = [sum(values[8 * v + 3 + k] for v in pane) for k in range(3)]
        size = math.hypot(*n) or 1
        n = [x / size for x in n]
        flat = math.hypot(n[0], n[2])
        along = (-n[2] / flat, 0, n[0] / flat) if flat > .05 else (1, 0, 0)
        up = (along[1] * n[2] - along[2] * n[1], along[2] * n[0] - along[0] * n[2], along[0] * n[1] - along[1] * n[0])
        bent = any(sum(values[8 * v + 3 + k] * n[k] for k in range(3)) < .97 for v in pane)
        for slot, way in ((6, along), (7, up)):
            at = [sum(values[8 * v + k] * way[k] for k in range(3)) for v in pane]
            low, wide = min(at), max(max(at) - min(at), 1e-3)
            for v, a in zip(pane, at):
                values[8 * v + slot] = 0 if bent and slot == 6 else 2 * (a - low) / wide - 1
    return values.tobytes()


def rooms(raw, rgb, corners):
    """Where a maker has one colour on all panes of a finish, it is the colour of the glass, and these are the windows that burn. Each gets a
    room of its own by its place, so that every level has the same ones: red the chance that she is lit, green how warm, blue her number."""
    colours = array("f", rgb)
    if any(abs(colours[at + k] - colours[k]) > .002 for at in range(0, len(colours), 3) for k in range(3)):
        return rgb, None
    glass, values = [round(v, 4) for v in colours[:3]], array("f", raw)
    for pane in panes(raw, corners):
        place = [round(min(values[8 * v + k] for v in pane) + max(values[8 * v + k] for v in pane)) for k in range(3)]  # the middle, to half a metre
        seed = hashlib.sha256(repr(place).encode()).digest()
        warm = .3 if seed[0] < 32 else .74 + .26 * seed[3] / 255  # a galley or an office has tubes, a cabin has a lamp at the bed
        for v in pane:
            colours[3 * v:3 * v + 3] = array("f", [1, warm, int.from_bytes(seed[1:3], "big") / 65536])
    return colours.tobytes(), glass


def painted(raw, tint, number):
    """The tint of a place, and for the panes of rooms its number, as the vertex colours have them."""
    if not raw or not tint and not number:
        return raw
    values = array("f", raw)
    for at in range(0, len(values), 3):
        for k in range(3) if tint else ():
            values[at + k] *= tint[k]
        values[at + 2] = (values[at + 2] + .618034 * number) % 1 if number else values[at + 2]
    return values.tobytes()


class Joined(Model):
    """All of a ship that keeps still, from afar: levels 2 and 3 of her own models in one, so that she costs one draw call for each finish
    and not one for each part. No triangle is new. A model that her maker made for her from afar takes over at level 2."""

    def __init__(self, pack, members, last):
        super().__init__(pack, [])
        self.members, self.last = members, last  # (model, place, tint, number)

    def cuts(self, lod):
        if lod > 1:
            return self.last.cuts(3 * (lod - 2)) if self.last else []
        out = []
        for model, place, tint, number in self.members:
            out += [(m, c, (model, place, tint, number)) for m, c, _ in model.cuts(min(lod + 2, 3))]
        return out

    def bounds(self):
        low, high = [math.inf] * 3, [-math.inf] * 3
        for model, place, _, _ in self.members:
            (a, b), m = model.bounds(), turned(place)
            middle, half = [(u + v) / 2 for u, v in zip(a, b)], [(v - u) / 2 for u, v in zip(a, b)]
            for k in range(3):
                at, reach = sum(m[k][i] * middle[i] for i in range(3)) + place[k], sum(abs(m[k][i]) * half[i] for i in range(3))
                low[k], high[k] = min(low[k], at - reach), max(high[k], at + reach)
        return low, high


def digits(v):
    return f"{round(float(v), 5) or 0:.8g}"


def numbers(values):
    return " ".join(digits(v) for v in values)


def letters(when, fault, what):
    """The states as s, p and a, with d for what shows by day only and n for what shows at night."""
    when = STATES if when is None else when
    if not when or any(w not in (*STATES, "day", "night") for w in when):
        fault(f"{what}: `when` holds {when}, wanted any of {', '.join(STATES)}, with day or night")
        return "spa"
    return ("".join(s[0] for s in STATES if s in when) or "spa") + "".join(t[0] for t in ("day", "night") if t in when)


def linear(srgb):
    def channel(v):
        v /= 255
        return v / 12.92 if v <= .04045 else ((v + .055) / 1.055) ** 2.4
    return [channel(int(srgb[k:k + 2], 16)) for k in (0, 2, 4)]


def spread_by_size(largest):
    detail = min(max((largest / 25) ** .6, .14), 1.7)
    return [round(d * detail, 1) for d in (27, 95, 310)]


def slug(name):
    return "-".join(name.lower().replace("/", " ").split())


# ---- packs that say it in words of their own

def box_along(axes, half):
    """A beam that lies at any angle, as a box whose Z runs along it. What it turns about itself is lost: it is as high as wide."""
    (x, y, z), (a, b, c) = axes[0], half
    return dict(size=[2 * c, 2 * b, 2 * a], yaw=math.degrees(math.atan2(x, z)), pitch=-math.degrees(math.asin(max(-1, min(1, y)))))


def over_the_bulwark(pack, members, at):
    """Where a line from the bitts at a place leaves her: on the capping of the bulwark abreast of them."""
    hand, near = math.copysign(1, at[0]), []
    for slices in (pack.index["meshes"][m] for m in members):
        for lods in (s["lods"][0] for s in slices if s["lods"][0]):
            v = array("f", pack.read(lods["v"]))
            near += [(hand * v[k], v[k + 1]) for k in range(0, len(v), 8) if abs(v[k + 2] - at[2]) < .5 and at[1] < v[k + 1] < at[1] + 2]
    wide = max(x for x, _ in near)
    x, y = max((n for n in near if n[0] > wide - .8), key=lambda n: n[1])
    return [hand * (x + .02), y + .02, at[2]]


def sections(pack, members):
    """A long ship in the pieces that her maker cut her into, so that her stern is a coarse one while the eye stands at her bow. What is no
    piece goes with the one that it stands on."""
    spans = {}
    for member in members:
        boxes = [c for p in pack.index["meshes"][member] for c in p["lods"] if c]
        spans[member] = min(c["lo"][2] for c in boxes), max(c["hi"][2] for c in boxes)
    cuts = {}
    for member in members:
        word = next((w for w in ("fore", "middle", "aft") if w in member.split("-")), None)
        if word:
            low, high = cuts.get(word, (math.inf, -math.inf))
            cuts[word] = min(low, spans[member][0]), max(high, spans[member][1])
    if len(cuts) < 2:
        return {"": members}
    out = {word: [] for word in cuts}
    for member in members:
        at = sum(spans[member]) / 2
        out[min(cuts, key=lambda w: (w not in member.split("-"), max(cuts[w][0] - at, at - cuts[w][1], 0), abs(sum(cuts[w]) / 2 - at)))].append(member)
    return out


def from_tables(pack, catalog):
    """The packs saltbay-ships-*. Each ship has an entry of the catalogue at sea and one in port. What both have is her hull. What only
    one has is stowed for sea or works in port: she lies at anchor as she sails, with her fins folded."""
    out = {}
    for table, data in pack.index["ships"].items():
        entries = {}
        for e in catalog:
            if e.get("ship") == table and e.get("state") and e.get("name"):
                entries.setdefault(e["name"], {})[e["state"]] = e
        rig, facts = pack.index["rig"][table], data["data"]
        fact = lambda *names: next((facts[n][0] for n in names if n in facts), 0)
        speed = fact("service speed", "speed ahead")
        # What moves by itself: one or more members that are the same in every state. The rest waits in its place for a ship that works.
        joints, hangs = {}, {}
        for name, r in rig.items():
            own = "rpm" in r or "rudder" in name or "stroke" in r or "cover" in r or "control" in r
            if not own and all(other.get("parent") != name or "rpm" not in other for other in rig.values()):
                continue
            j = dict(pivot=r["pivot"], axis=r["axis"])
            if "parent" in r:
                j["parent"] = slug(r["parent"])
            if "control" in r:
                helm = r["control"]
                j.update(way="control", levels=r["levels"], reads="-" if helm == "speed" else slug(helm),
                         drive=[r["range"][1], r["detent"], speed if helm == "speed" else r["full"], r["rate"], r["reach"]])
            elif "stroke" in r:
                j.update(way="wipe", drive=[r[k] for k in ("stroke", "speed", "ramp", "reach")], levels=r["levels"])
            elif "cover" in r:
                j.update(way="cover", drive=[r[k] for k in ("cover", "duration", "ramp", "reach")], levels=r["levels"])
            elif r.get("motor") in ("scanner", "cups", "vane"):
                j.update(way=r["motor"], spin=r["rpm"], drive=[r[k] for k in ("runUp", "coast", "threshold", "reach")],
                         levels=r["levels"], bounds=r.get("bounds"))
            elif "scanner" in name:
                j["spin"] = r["rpm"]
            elif "rpm" in r:
                j.update(way="shaft", spin=r["rpm"] / speed)
            elif "rudder" in name:
                j.update(way="helm", spin=r["range"][1])
                if "rate" in r:
                    j["drive"] = [r["rate"]]
            joints[slug(name)] = j
            for member in r["members"]:
                hangs[member] = slug(name)  # the last one is the nearest: a propeller hangs on its thruster, which comes first
        beam, length, levels = fact("beam", "beam over the fenders"), fact("length over all"), data.get("levels", {})
        below = {m for m in hangs if max(c["hi"][1] for p in pack.index["meshes"][m] for c in p["lods"] if c) < 0}
        leads = []
        for f in data["fairleads"]:
            if "towline" in f["kind"] or "winch" in f["kind"]:
                continue
            leads.append(dict(at=f["at"], out=f["out"], side="port" if "port" in f["name"].split() else "starboard", use="any", lines=2))
        bitts, over = {b["name"]: b["at"] for b in data["bitts"]}, "over the bulwark from the bitts "
        for row in data["lines"] if not leads else ():  # a tug
            place, use = row["fairlead"].removeprefix(over).rsplit(" ", 1)[0], row["name"].split()[0]
            for side in ("port", "starboard"):
                at = over_the_bulwark(pack, next(iter(entries.values()))["sea"]["members"], bitts[f"{place} {side}"])
                leads.append(dict(at=at, out=[math.copysign(1, at[0]), 0, 0], side=side, use={"bow": "head"}.get(use, use), lines=row["count"]))
        stowed = lambda name: ["sea"] if "fin" in name.split("-") else ["sea", "anchor"]
        boxes = []
        for state, rows in ((None, data["boxes"]), ("sea", data["boxes_of_state"].get("sea", [])), ("port", data["boxes_of_state"].get("port", []))):
            for b in rows:
                shape = box_along(b["axes"], b["half"]) if "axes" in b else dict(size=[2 * h for h in b["half"]])
                boxes.append(dict(shape, at=b["centre"], when=stowed(slug(b["name"])) if state == "sea" else state and [state]))
        for name, states in entries.items():
            sea, port = states["sea"], states["port"]
            both = [m for m in sea["members"] if m in port["members"] and m not in hangs]
            light = lambda e, k: pack.index["fittings"][e["fittings"][k]]["lights"] if len(e.get("fittings", [])) > k else {}
            key, near, parts = "ship-" + slug(name), dict(levels=levels["near"]) if levels else {}, []
            room = data.get("room")
            # Enclosed rooms carry their own irradiance. Open deck fittings can be instanced.
            separate = ([room] if room else []) + data.get("fields", []) + data.get("furniture", [])
            separate.extend(data.get("indicators", []))
            separate.extend(data.get("equipment", []))
            for item in separate:
                for member in item.get("members") or [item["member"]]:
                    both.remove(member)
            cuts = sections(pack, both) if length > 200 else {"": both}
            for word, members in cuts.items():
                parts.append(dict(model=f"{key}-{word}" if word else key, members=members, lights={} if parts else light(sea, 0), **near))
            for item in separate:
                if item.get("instances"):
                    # Use the same local meshes and poses as the library downloads and Blender.
                    item = item | dict(pieces={m: pack.index["instances"][m] for m in item["members"]})
                if "pieces" not in item:
                    parts.append(dict(model="ship-" + item["member"], members=[item["member"]], reach=item["reach"], levels=item["levels"],
                                      bounds=item.get("bounds")))
                    continue
                # Saltwind gives both the whole deck and the corresponding meshes in their own frames.
                # A row contains a pose and optionally an RGB tint that belongs to this part alone.
                for member, rows in item["pieces"].items():
                    groups = {}
                    for row in rows:
                        if len(row) not in (5, 8):
                            raise ValueError(f"{member} needs a pose in metres and degrees and an optional tint")
                        groups.setdefault(tuple(row[5:]), []).append(row[:5])
                    for colour, places in groups.items():
                        parts.append(dict(model="ship-" + member, members=[member], reach=item["reach"], levels=item["levels"],
                                          places=places, bounds=item.get("bounds"), tint=colour or None))
            for end, e, other in (("sea", sea, port), ("port", port, sea)):
                groups = {}
                for m in e["members"]:
                    if m not in other["members"]:
                        groups.setdefault(tuple(stowed(m) if end == "sea" else ["port"]), []).append(m)
                for when, own in groups.items():
                    word = "working" if end == "port" else "stowed" if len(when) > 1 else "at-sea"
                    parts.append(dict(model=f"{key}-{word}", members=own, lights=light(e, 1), when=list(when), **near))
            for member, joint in hangs.items():
                motion = joints[joint]
                if motion.get("way") in ("wipe", "cover", "scanner", "cups", "vane", "control"):
                    parts.append(dict(model="ship-" + member, members=[member], joint=joint, reach=motion["drive"][-1], levels=motion["levels"],
                                      bounds=motion.get("bounds")))
                    continue
                largest = max(c["hi"][k] - c["lo"][k] for p in pack.index["meshes"][member] for c in p["lods"] if c for k in range(3))
                parts.append(dict(model="ship-" + member, members=[member], joint=joint, reach=70 if member in below else round(200 * largest)))
            # What the maker gives by itself: bridges to the quay, her flags by day, a chain of lights on a night in port.
            for row in data.get("bridges", {}).values():
                parts.append(dict(model=row["model"].replace("<name>", slug(name)), places=[[*row["at"], row["angle"], 0]], when=["port"], reach=330))
            if data.get("flags"):
                parts.append(dict(model=f"{key}-flag", places=[[*f["at"], 0, 0] for f in data["flags"]], when=[*STATES, "day"], reach=700))
            festoon = next((e for e in catalog if e["id"] == f"ship-{table}-lights"), None)
            if festoon:
                parts.append(dict(model=festoon["id"], lights=light(festoon, 0), when=["port", "anchor", "night"], levels=[3 * d for d in (27, 95, 310)], reach=6000))
            out[key] = dict(name=name, kind=table, length=length, beam=beam, draught=fact("draught as modelled", "draught aft"),
                            top=fact("air draught"), mass=fact("displacement as modelled", "displacement"), gm=fact("metacentric height"),
                            periods={k: fact(f"period of {k}") for k in ("roll", "pitch") if fact(f"period of {k}")},
                            rope={"feeder": .064, "tug": .044, "liner": .072}.get(table, .05), parts=parts, joints=joints, boxes=boxes, fairleads=leads)
            if room:
                out[key]["room"] = ("traffic-" + room["sister"], False, *room["bounds"])
                out[key]["daylight"] = room.get("daylight", False)
                out[key]["fields"] = data.get("fields", [])
            if sea.get("far"):  # as good as level 2 of all her parts together, so it takes over where they would come to that
                out[key]["far"] = dict(model=sea["far"], after=levels["near"][1], levels=levels["far"])
    return out


class Fleet:
    def __init__(self):
        self.models, self.hulls, self.ships = {}, [], []  # hull rows, then (id, name, hull, parts, far)
        self.faults, self.remarks = [], []

    def fault(self, text):
        self.faults.append(text)

    # ---- reading

    def add(self, folder):
        pack = Pack(folder)
        catalog = json.loads((folder / "catalog.json").read_text())
        catalog = catalog if isinstance(catalog, list) else catalog["items"]
        if (folder / "ships.json").is_file():
            self.described(pack, json.loads((folder / "ships.json").read_text())["ships"], catalog)
        elif "rig" in pack.index and "ships" in pack.index:
            self.described(pack, from_tables(pack, catalog), catalog)
        else:
            self.traffic(pack, catalog)

    def traffic(self, pack, catalog):
        """The ships of a pack without ships.json: one model each, members as the catalogue has them."""
        families = {}
        for entry in catalog:
            if entry.get("source") in HULLS:
                families.setdefault(entry["source"], []).append(entry)
        if not families:
            self.fault(f"{pack.folder} has neither ships.json nor a hull that import_ships.py knows")
        for source, entries in families.items():
            hull = HULLS[source]
            horns = pack.index["fittings"][source]["horns"]
            ships = []
            for entry in sorted(entries, key=lambda e: e["id"]):
                self.models[entry["id"]] = Model.of(pack, entry["members"])
                ships.append((entry["id"], entry["title"].split("–")[-1].strip(), [dict(model=entry["id"], levels=hull["levels"])], None))
            self.hull(hull["id"], dict(hull, horns=horns, joints={}), ships)

    def described(self, pack, ships, catalog):
        entries = {}
        for key, entry in ships.items():
            entries[key] = {**ships[entry["like"]], **entry} if "like" in entry else entry
        groups = []
        own, paint = ("name", "parts", "far", "like"), ("model", "members", "lights", "tint")
        for key, entry in entries.items():
            shape = json.dumps({k: v for k, v in entry.items() if k not in own}, sort_keys=True)
            layout = json.dumps([{k: v for k, v in p.items() if k not in paint} for p in entry["parts"]], sort_keys=True)
            for group in groups:
                if group[0] == (shape, layout):
                    group[1].append((key, entry))
                    break
            else:
                groups.append(((shape, layout), [(key, entry)]))
        for _, members in groups:
            for key, entry in members:
                if not key.startswith("ship-"):
                    self.fault(f"{key} does not begin with ship-")
                if isinstance(entry.get("far"), str):
                    entry["far"] = dict(model=entry["far"])
                if entry.get("far") and entry["far"]["model"] not in pack.index["meshes"] and all(e["id"] != entry["far"]["model"] for e in catalog):
                    self.remarks.append(f"{key}: the far model {entry['far']['model']} is not in {pack.folder.name} yet")
                    entry["far"] = None
                for part in [*entry["parts"], *([entry["far"]] if entry.get("far") else [])]:
                    model = part["model"]
                    if model in self.models:
                        continue
                    row = next((e["members"] for e in catalog if e["id"] == model), None)
                    meshes = part.get("members") or ([model] if model in pack.index["meshes"] else row)
                    if not meshes or any(m not in pack.index["meshes"] for m in meshes):
                        self.fault(f"{key}: {model} is no model of {pack.folder.name}")
                        continue
                    self.models[model] = Model.of(pack, meshes, part.get("lights"))
            first, entry = members[0]
            self.hull(first if len(members) == 1 else first + "-hull", entry, [(key, e["name"], e["parts"], e.get("far")) for key, e in members])

    def hull(self, id_, entry, ships):
        """Equal slices of sisters go into models of the hull."""
        common = []
        for k in range(len(ships[0][2])):
            used = [parts[k]["model"] for _, _, parts, _ in ships]
            if len(ships) == 1 or len({(parts[k]["model"], str(parts[k].get("tint"))) for _, _, parts, _ in ships}) == 1:
                common.append(ships[0][2][k])
                for _, _, parts, _ in ships:
                    parts[k] = None
                continue
            if any(name not in self.models for name in used) or len(set(used)) == 1:
                continue
            same = set.intersection(*[self.models[name].rows() for name in used])
            if not same:
                continue
            shared = id_ + (used[0].removeprefix(ships[0][0]) if used[0].startswith(ships[0][0]) else f"-{k}" if k else "")
            first = self.models[used[0]]
            # Hull and paint change their level in the same frame: the game joins parts with the same place, box and distances.
            whole = [self.models[name].bounds() for name in used]
            box = [min(lo[i] for lo, _ in whole) for i in range(3)], [max(hi[i] for _, hi in whole) for i in range(3)]
            self.models[shared] = first.only(same, True)
            common.append(dict(ships[0][2][k], model=shared, bounds=box))
            for (_, _, parts, _), name in zip(ships, used):
                parts[k] = dict(parts[k], bounds=box)
                self.models[name] = self.models[name].only(same, False)
        self.hulls.append((id_, entry, common))
        for key, name, parts, far in ships:
            own = [p for p in parts if p and self.models[p["model"]].slices]
            self.ships.append((key, name, id_, own, self.join(key, entry, common, own, far)))

    def join(self, key, hull, common, own, far):
        """What stands for a ship from afar, in each of her states: (model, states, from there on, the distances of its levels)."""
        last, length = self.models.get((far or {}).get("model")), hull["length"]
        still = [p for p in common + own if p.get("joint", "-") == "-" and not p["model"].endswith("-flag")]
        if last and "after" in far:
            return [(far["model"], None, far["after"], far["levels"])]
        if len(still) < 3:
            return [(far["model"], None, 6.25 * length, [12 * length, 25 * length, 50 * length])] if last else []
        number, count = {}, 0
        for p in common + own:  # as Ships::load counts them: the paint of a sister goes with the hull that it lies on
            twin = next((q for q in common if q is not p and p in own and p.get("bounds") and q.get("bounds") == p["bounds"] and q.get("when") == p.get("when")), None)
            number[id(p)] = number[id(twin)] if twin else count
            count += 0 if twin else len(self.places(p))
        out = []
        for name, when in (("sea", ["sea", "anchor"]), ("port", ["port"])) if any(p.get("when") for p in still) else (("afar", None),):
            shown = [p for p in still if not when or not p.get("when") or any(w in p["when"] for w in when)]
            levels = [p.get("levels") or spread_by_size(max(h - l for l, h in zip(*(p.get("bounds") or self.models[p["model"]].bounds())))) for p in shown]
            members = [(self.models[p["model"]], place, p.get("tint") if p.get("tint") and min(p["tint"]) < 1 else None, number[id(p)] + k)
                       for p in shown if p.get("reach", 0) == 0 or p["reach"] >= 900 for k, place in enumerate(self.places(p))]
            self.models[f"{key}-{name}"] = Joined(members[0][0].pack, members, last)
            last_two = [6.25 * length, 12.5 * length] if last else [1e5, 1e6]
            out.append((f"{key}-{name}", when, max(l[1] for l in levels), [max(l[2] for l in levels), *last_two]))
        return out

    # ---- rows of ships.txt

    def part(self, part, joints, owner):
        model = self.models.get(part["model"])
        if not model or not model.slices:
            self.fault(f"{owner}: {part['model']} has no mesh")
            return ""
        missing = [lod for lod in range(4) if not model.finishes(lod)]
        lo, hi = part.get("bounds") or model.bounds()
        levels = part.get("levels") or spread_by_size(max(h - l for l, h in zip(lo, hi)))
        reach = part.get("reach", 0)
        if missing:  # a lens that is gone from afar
            if missing != list(range(missing[0], 4)) or not missing[0]:
                self.fault(f"{owner}: {part['model']} is empty at level {missing}")
                return ""
            reach = min(reach or 1e9, round(.9 * levels[missing[0] - 1], 1))
        if len(levels) != 3 or not 0 < levels[0] < levels[1] < levels[2]:
            self.fault(f"{owner}: {part['model']} has the distances {levels}, wanted three that grow")
        joint = part.get("joint", "-")
        if joint != "-" and joint not in joints:
            self.fault(f"{owner}: {part['model']} hangs on the joint {joint}, which is not there")
        tint = part.get("tint")
        tint = "-" if not tint or min(tint) == max(tint) == 1 else ",".join(digits(v) for v in tint)
        row = f"part {part['model']} {letters(part.get('when'), self.fault, owner)} {joint} {tint} {numbers(levels)} {digits(reach)} {numbers(lo + hi)}"
        for place in self.places(part):
            row += "  " + numbers(place)
        return row

    @staticmethod
    def places(part):
        """x, y, z, the angle and what the model is tipped by."""
        if "places" in part:
            return [[*p, 0, 0][:5] for p in part["places"]]
        return [[*part.get("at", (0, 0, 0)), part.get("yaw", 0), 0]]

    def lamp(self, lamp, place, joint, owner, when=None):
        circuit = lamp.get("circuit")
        if circuit not in CIRCUITS:
            self.fault(f"{owner}: a lamp of the circuit {circuit}")
            return None
        m = turned(place)
        carried = lambda v: [sum(a * b for a, b in zip(row, v)) for row in m]
        at = [a + b for a, b in zip(place, carried(lamp["position"]))]
        colour = linear(lamp.get("srgb", "ffffff"))
        head = f"{circuit} {letters(when, self.fault, owner)} {joint} {numbers(at)} {numbers(colour)} {digits(lamp['radius'])}"
        if lamp.get("glow"):
            if circuit in ROUND or lamp.get("watts", 0) <= 0 or "arc" in lamp:
                self.fault(f"{owner}: a decorative globe needs positive watts and no sector")
                return None
            return f"lamp {head} glow {digits(lamp['watts'])}"
        if "arc" in lamp:
            if circuit not in ROUND and circuit != "search":
                self.fault(f"{owner}: a {circuit} lamp throws light, it needs a direction and watts")
            # Bearings count from ahead to starboard, a yaw turns the other way.
            return f"lamp {head} round {digits((lamp.get('bearing', 0) - place[3] + 180) % 360 - 180)} {digits(lamp['arc'])}"
        if "direction" not in lamp:
            self.fault(f"{owner}: a {circuit} lamp has neither an arc nor a direction")
            return None
        return f"lamp {head} beam {numbers(carried(lamp['direction']))} {digits(lamp.get('watts', 0))} {digits(lamp.get('spread', 120 if circuit == 'saloon' else 104))}"

    def relief(self):
        """How strong the normal maps are, by the name of the finish: the cooker of the engine leaves glTF's normalTexture.scale out. The
        ferries and the catamarans were approved at the full one."""
        found = {}
        for model in self.models.values():
            for entry in (model.pack.index["materials"][m] for m in {m for m, _ in model.slices}):
                if "normalTexture" not in entry or model.pack.folder.name == "bay-traffic":
                    continue
                scale = max(.01, round(entry["normalTexture"].get("scale", 1), 3))
                if found.setdefault(entry["name"], scale) != scale:
                    self.fault(f"{entry['name']} has two scales of its normal map. Give one of them another name")
        return [f"relief {digits(scale)} {name}" for name, scale in sorted(found.items()) if scale != 1]

    def rows(self):
        out = ["# The ships of Great Bay. Written by tools/assets/import_ships.py, never by hand.",
               "# Metres and degrees in the frame of each ship: X to starboard, Y up from the mean water, Z aft, the origin amidships.", *self.relief()]
        lit = {}
        for id_, h, parts in self.hulls:
            kind = h.get("kind")
            if kind not in KINDS:
                self.fault(f"{id_}: unknown kind {kind}")
            for key in ("length", "beam", "draught", "top"):
                if not h.get(key, 0) > 0:
                    self.fault(f"{id_}: no {key}")
                    return []
            periods = h.get("periods", {})
            out += ["", f"hull {id_} {str(kind).replace(' ', '-')} {numbers([h['length'], h['beam'], h['draught'], h['top'], h.get('mass', 0), h.get('gm', 0)])} "
                        f"{numbers([periods.get(k, 0) for k in ('roll', 'pitch', 'heave')])} {digits(h.get('rope', 0))}"]
            joints = h.get("joints", {})
            for name, j in joints.items():
                if j.get("parent", name) not in joints:
                    self.fault(f"{id_}: the joint {name} hangs on {j['parent']}, which is not there")
                turn = "slide" if j.get("slide") else j.get("way", "turn")
                out.append(f"joint {name} {j.get('parent', '-')} {turn} {numbers(j['pivot'])} {numbers(j['axis'])} {digits(j.get('spin', 0))} "
                           f"{numbers([j.get('sea', 0), j.get('port', 0), j.get('anchor', j.get('sea', 0))])}")
                if "drive" in j:
                    out[-1] += " " + numbers(j["drive"])
                if "reads" in j:
                    out[-1] += " " + j["reads"]
            out += [self.part(p, joints, id_) for p in parts]
            if not h.get("boxes"):
                self.fault(f"{id_}: no contact boxes")
            for b in h.get("boxes", []):
                if min(b["size"]) < .3:
                    self.fault(f"{id_}: a box of {b['size']} is thinner than 0.3 m")
                out.append(f"box {numbers(b['at'])} {numbers(b['size'])} {digits(b.get('yaw', 0))} {digits(b.get('pitch', 0))} {letters(b.get('when'), self.fault, id_)}")
            for f in h.get("fairleads", []):
                if f.get("side") not in SIDES or f.get("use", "any") not in USES:
                    self.fault(f"{id_}: a fairlead to {f.get('side')} for {f.get('use')}")
                out.append(f"lead {numbers(f['at'])} {numbers(f['out'])} {f['side']} {f.get('use', 'any')} {int(f.get('lines', 1))}")
            if not h.get("fairleads"):
                self.remarks.append(f"{id_}: no fairleads, so nobody can make her fast")
            for horn in h.get("horns", []):
                out.append(f"horn {numbers(horn['mouth'])} {numbers(horn['axis'])} {digits(horn.get('radius', .1))} {digits(horn.get('hz', 0))} {horn.get('profile', '-')}")
            if "room" in h:
                field, twin, low, high = h["room"]
                sky = " daylight" if h.get("daylight") else ""
                out.append(f"room materials/marine/{field} {int(twin)} {numbers(low + high)}{sky}")
                for r in h.get("fields", []):
                    # Resolve the Saltwind member after sister ships have pooled their common parts.
                    models = [p["model"] for p in parts if r["member"] in p.get("members", [])]
                    if len(models) != 1 or r["circuit"] not in ("saloon", "bridge"):
                        self.fault(f"{id_}: no unique model or unknown lamp for {r['member']}")
                        continue
                    lo, hi = r["bounds"]
                    out.append(f"room materials/marine/{field}-{r['id']} 0 {numbers(lo + hi)} daylight {r['circuit']} {models[0]}")
                    if panel := r.get("display"):
                        out.append(f"display {models[0]} {slug(panel['scanner'])} {digits(panel['bearing'])} "
                                   f"{slug(panel['shaft'])} {slug(panel['rudder'])}")
                        if "meters" in panel:
                            panels = [p["model"] for p in parts if panel["meters"] in p.get("members", [])]
                            if len(panels) != 1:
                                self.fault(f"{id_}: expected one model for {panel['meters']}")
                            else:
                                out.append(f"meters {panels[0]} {slug(panel['bow'])} {slug(panel['stern'])}")
            lamps = [self.lamp(l, place, p.get("joint", "-"), id_, p.get("when")) for p in parts if p["model"] in self.models
                     for place in self.places(p) for l in self.models[p["model"]].lamps()]
            lamps += [self.lamp(l, [0, 0, 0, 0, 0], l.get("joint", "-"), id_, l.get("when")) for l in h.get("lamps", [])]
            out += [l for l in lamps if l]
            lit[id_] = [l.split()[1] for l in lamps if l]
            needed = {"masthead", "port", "starboard", "stern", "anchor"} - set(lit[id_])
            if needed and kind not in ("barge", "boat"):
                self.remarks.append(f"{id_}: no lens for {', '.join(sorted(needed))}")
        for key, name, id_, parts, far in self.ships:
            hull, h, shared = next(r for r in self.hulls if r[0] == id_)
            count = sum(len(self.places(p)) for p in shared + parts)
            for model in {f: self.models[f] for f, *_ in far}.values():
                last = model.last if isinstance(model, Joined) else model
                most = 4000 if isinstance(model, Joined) else 12000
                if last and (last.triangles(0) > most or len(last.finishes(0)) > 6):
                    self.fault(f"{key}: her far model has {last.triangles(0)} triangles and {len(last.finishes(0))} finishes, {most} and 6 are the most")
            out += ["", f"ship {key} {id_} {name}"]
            out += [self.part(p, h.get("joints", {}), key) for p in parts]
            for model, when, start, levels in far:
                lo, hi = self.models[model].bounds()
                out.append(f"far {model} {letters(when, self.fault, key)} {digits(start)} {numbers(levels)} {numbers(lo + hi)}")
            tall = [sum(self.models[p["model"]].triangles(lod) * len(self.places(p)) for p in shared + parts if p["model"] in self.models) for lod in range(4)]
            draws = [sum(len(self.models[p["model"]].finishes(lod)) for p in {q["model"]: q for q in shared + parts}.values() if p["model"] in self.models) for lod in range(4)]
            names = {}
            for c in lit[id_]:
                names[c] = names.get(c, 0) + 1
            print(f"{key:20} {name:18} {h['length']:6.1f} x {h['beam']:4.1f} m, {count:4} places of {len({p['model'] for p in shared + parts}):2} models, triangles "
                  f"{'/'.join(str(t) for t in tall)}, finishes {'/'.join(str(d) for d in draws)}, lamps " + ", ".join(f"{n} {c}" for c, n in sorted(names.items()))
                  + "".join(f". From {start:.0f} m {'/'.join(str(self.models[m].triangles(lod)) for lod in range(4))} and {'/'.join(str(len(self.models[m].finishes(lod))) for lod in range(4))} as {m}"
                            for m, _, start, _ in far))
        return out

    def placed(self):
        names = []
        for _, _, parts in self.hulls:
            names += [p["model"] for p in parts]
        for *_, parts, far in self.ships:
            names += [p["model"] for p in parts] + [f for f, *_ in far]
        return list(dict.fromkeys(n for n in names if n in self.models))


def folders(paths):
    """Packs under the paths: a pack itself, or the packs of a folder that hold ships."""
    for path in paths:
        if (path / "index.json").is_file():
            yield path
            continue
        found = sorted(p for p in path.glob("*") if p.name == "bay-traffic" or p.name.startswith("saltbay-ships-") or (p / "ships.json").is_file())
        if not found:
            raise SystemExit(f"{path} holds no pack with ships")
        yield from found


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("packs", nargs="*", type=Path, help="packs or folders of packs")
    parser.add_argument("--packs", dest="more", nargs="+", type=Path, default=[], help="the same, for a trial")
    parser.add_argument("--dest", type=Path, default=ROOT / "assets_src/ships")
    parser.add_argument("--dry", action="store_true", help="look at the packs and write nothing")
    parser.add_argument("--check", action="store_true", help="compare the installed files and change nothing")
    args = parser.parse_args()
    fleet = Fleet()
    for folder in folders([p.resolve() for p in args.packs + args.more] or [(ROOT.parent / "saltmarsh/Library/packs").resolve()]):
        fleet.add(folder)
    rows = fleet.rows()
    for remark in fleet.remarks:
        print("  note:", remark)
    if fleet.faults:
        raise SystemExit("The ships cannot be exported:\n  " + "\n  ".join(dict.fromkeys(fleet.faults)))
    if args.dry:
        return

    dest, differs, current = args.dest.resolve(), [], set()

    def publish(name, data):
        if name in current:
            return
        current.add(name)
        file = dest / name
        if file.exists() and file.read_bytes() == data:
            return
        differs.append(name)
        if not args.check:
            dest.mkdir(parents=True, exist_ok=True)
            file.write_bytes(data)

    publish("ships.txt", ("\n".join(rows) + "\n").encode())
    paths = []
    for name in fleet.placed():
        for lod in range(4):
            if fleet.models[name].finishes(lod):
                publish(f"{name}-lod{lod}.glb", fleet.models[name].glb(name, lod, publish))
                paths.append(f"    ships/{name}-lod{lod}.glb")
    publish("models.cmake", ("# From tools/assets/import_ships.py\nset(ship_models" + "".join("\n" + p for p in paths) + ")\n").encode())
    stale = sorted(f.name for f in dest.glob("*") if f.name not in current and f.suffix in (".glb", ".png", ".jpg")) if dest.is_dir() else []
    if args.check:
        if differs or stale:
            raise SystemExit("Differs from Saltwind. Refresh with tools/assets/import_ships.py:\n  " + "\n  ".join(differs + [f"{n} is used no more" for n in stale]))
    else:
        for name in stale:
            (dest / name).unlink()
    maps = sum(name.endswith((".png", ".jpg")) for name in current)
    size = sum((dest / name).stat().st_size for name in current) / 1e6
    print(f"{len(fleet.ships)} ships of {len(fleet.hulls)} hulls: {len(paths)} levels and {maps} maps {'verified' if args.check else 'exported'}, {size:.1f} MB")


if __name__ == "__main__":
    sys.exit(main())
