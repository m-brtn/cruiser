"""Export the large ships of Great Bay: the models of every ship and ships.txt, which tells the game how they make her.

    python3 -B tools/assets/import_ships.py [../saltmarsh/Library/packs/bay-traffic ...] [--check]

A pack holds ships if a file ships.json lies beside its index.json. bay-traffic is older than that file, and HULLS below says
what it does not. Any number of packs or folders of packs can be named. Without one it is bay-traffic, which the game installs.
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
# In the order of src/sections/ShipLamps.h. The first seven are seen within a sector, the others throw light.
CIRCUITS = ["masthead", "port", "starboard", "stern", "towing", "anchor", "signal", "cabin", "saloon", "bridge", "passage", "step", "funnel",
            "deck", "cargo", "gangway", "search"]
ROUND = CIRCUITS[:7]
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

    def read(self, slice_):
        self.file.seek(slice_[0])
        return self.file.read(slice_[1])


LENS = -1  # all lenses of a model make one finish


class Model:
    """Slices of a pack that the game draws as one: (number of the finish, one cut for each level)."""

    def __init__(self, pack, slices):
        self.pack, self.slices = pack, slices

    def finish(self, material):
        """Lenses are told apart by their texture coordinates and not by nine finishes, each with a draw call of its own."""
        entry = self.pack.index["materials"][material]
        return LENS if entry.get("extras", {}).get("lenses") and "Texture" not in json.dumps(entry.get("pbrMetallicRoughness", {})) else material

    @staticmethod
    def of(pack, members):
        return Model(pack, [(p["material"], p["lods"]) for member in members for p in pack.index["meshes"][member]])

    def finishes(self, lod):
        return sorted({self.finish(m) for m, lods in self.slices if lods[lod]})

    def triangles(self, lod):
        return sum(lods[lod]["i"][1] // 12 for _, lods in self.slices if lods[lod])

    def bounds(self):
        cuts = [lods[lod] for _, lods in self.slices for lod in range(4) if lods[lod]]
        return [min(c["lo"][k] for c in cuts) for k in range(3)], [max(c["hi"][k] for c in cuts) for k in range(3)]

    def lamps(self):
        """The lenses of its finishes, in its own frame."""
        found = {}
        for material, _ in self.slices:
            extras = self.pack.index["materials"][material].get("extras", {})
            for name, lamp in extras.get("lenses", {}).items():
                found[name] = dict(lamp, circuit=lamp.get("circuit", extras.get("circuit")))
        return [found[name] for name in sorted(found)]

    def glb(self, name, lod, publish):
        """One primitive for each finish, so that the gear of a hull costs no draw call of its own. The maps lie beside the file."""
        index, pack = self.pack.index, self.pack
        doc = dict(asset=dict(version="2.0", generator="import_ships.py"), scene=0, scenes=[dict(nodes=[0])], nodes=[dict(name=name, mesh=0)],
                   meshes=[dict(name=name, primitives=[])], materials=[], textures=[], images=[], bufferViews=[], accessors=[])
        body, maps, used = bytearray(), {}, set()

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

        def coded(material, vertices):
            """The circuit, the sector and the bearing of its middle in place of the texture coordinates (ships.hlsl)."""
            extras, values = index["materials"][material]["extras"], array("f", vertices)
            for at in range(0, len(values), 8):
                lens = min(extras["lenses"].values(), key=lambda l: math.dist(l["position"], values[at:at + 3]))
                values[at + 6] = CIRCUITS.index(lens.get("circuit", extras.get("circuit"))) + lens.get("arc", 360) / 400
                values[at + 7] = lens.get("bearing", 0)
            return values.tobytes()

        def lettered(entry):
            return any(word in entry["name"] for word in ("Livery", "Lettering", "Names", "Print", "Sign", "Marks", "Flag", "flag"))

        # The largest sheet with lettering is map 0 of its model, where TextureSizes.h finds it.
        prints = {entry["pbrMetallicRoughness"]["baseColorTexture"]["index"] for entry in index["materials"]
                  if lettered(entry) and "baseColorTexture" in entry.get("pbrMetallicRoughness", {})}
        used_here = {index["materials"][number].get("pbrMetallicRoughness", {}).get("baseColorTexture", {}).get("index")
                     for number in self.finishes(lod) if number != LENS}
        for number in sorted(prints & used_here, key=lambda n: -index["images"][index["textures"][n]["source"]]["slice"][1]):
            texture(number, True)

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
            doc["materials"].append(entry)
            return len(doc["materials"]) - 1

        for number in self.finishes(lod):
            cuts = [(m, lods[lod]) for m, lods in self.slices if self.finish(m) == number and lods[lod]]
            coloured = any("rgb" in c for _, c in cuts)
            vertices, colours, indices, count = bytearray(), bytearray(), array("I"), 0
            for material, c in cuts:
                here = c["v"][1] // 32
                vertices += coded(material, pack.read(c["v"])) if number == LENS else pack.read(c["v"])
                if coloured:
                    colours += pack.read(c["rgb"]) if "rgb" in c else array("f", [1.0]) * (3 * here)
                corners = array("I", pack.read(c["i"]))
                indices.extend(corners if not count else array("I", [i + count for i in corners]))
                count += here
            v = view(bytes(vertices), 34962, 32)
            attributes = dict(POSITION=accessor(v, 0, count, "VEC3", min=[min(c["lo"][k] for _, c in cuts) for k in range(3)],
                                                max=[max(c["hi"][k] for _, c in cuts) for k in range(3)]),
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


def digits(v):
    return f"{round(float(v), 5) or 0:.8g}"


def numbers(values):
    return " ".join(digits(v) for v in values)


def letters(when, fault, what):
    """The states as s, p and a."""
    when = STATES if when is None else when
    if not when or any(w not in STATES for w in when):
        fault(f"{what}: `when` holds {when}, wanted any of {', '.join(STATES)}")
        return "spa"
    return "".join(s[0] for s in STATES if s in when)


def linear(srgb):
    def channel(v):
        v /= 255
        return v / 12.92 if v <= .04045 else ((v + .055) / 1.055) ** 2.4
    return [channel(int(srgb[k:k + 2], 16)) for k in (0, 2, 4)]


def spread_by_size(largest):
    detail = min(max((largest / 25) ** .6, .14), 1.7)
    return [round(d * detail, 1) for d in (27, 95, 310)]


class Fleet:
    def __init__(self):
        self.models, self.hulls, self.ships = {}, [], []  # hull rows, then (id, name, hull, parts, far)
        self.faults, self.remarks = [], []

    def fault(self, text):
        self.faults.append(text)

    # ---- reading

    def add(self, folder):
        pack = Pack(folder)
        if (folder / "ships.json").is_file():
            self.described(pack, json.loads((folder / "ships.json").read_text())["ships"])
        else:
            self.traffic(pack, json.loads((folder / "catalog.json").read_text()))

    def traffic(self, pack, catalog):
        """The ships of a pack without ships.json: one model each, members as the catalogue has them."""
        families = {}
        for entry in catalog if isinstance(catalog, list) else catalog["items"]:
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

    def described(self, pack, ships):
        entries = {}
        for key, entry in ships.items():
            entries[key] = {**ships[entry["like"]], **entry} if "like" in entry else entry
        groups = []
        own = ("name", "parts", "far", "like", "models", "flag")
        for key, entry in entries.items():
            shape = json.dumps({k: v for k, v in entry.items() if k not in own}, sort_keys=True)
            layout = json.dumps([{k: v for k, v in p.items() if k != "model"} for p in entry["parts"]], sort_keys=True)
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
                for model in [p["model"] for p in entry["parts"]] + [entry.get("far")]:
                    if model is None or model in self.models:
                        continue
                    if model not in pack.index["meshes"]:
                        catalog = json.loads((pack.folder / "catalog.json").read_text())
                        row = next((e for e in (catalog if isinstance(catalog, list) else catalog["items"]) if e["id"] == model), None)
                        if not row:
                            self.fault(f"{key}: {model} is no model of {pack.folder.name}")
                            continue
                        self.models[model] = Model.of(pack, row["members"])
                    else:
                        self.models[model] = Model.of(pack, [model])
            first, entry = members[0]
            self.hull(first if len(members) == 1 else first + "-hull", entry, [(key, e["name"], e["parts"], e.get("far")) for key, e in members])

    def hull(self, id_, entry, ships):
        """Equal slices of sisters go into models of the hull."""
        common = []
        for k in range(len(ships[0][2])):
            used = [parts[k]["model"] for _, _, parts, _ in ships]
            if len(ships) == 1 or len(set(used)) == 1:
                common.append(ships[0][2][k])
                for _, _, parts, _ in ships:
                    parts[k] = None
                continue
            if any(name not in self.models for name in used):
                continue
            rows = [{(m, json.dumps(lods)) for m, lods in self.models[name].slices} for name in used]
            same = set.intersection(*rows)
            if not same:
                continue
            shared = id_ if k == 0 else f"{id_}-{k}"
            first = self.models[used[0]]
            # Hull and paint change their level in the same frame: the game joins parts with the same place, box and distances.
            whole = [self.models[name].bounds() for name in used]
            box = [min(lo[i] for lo, _ in whole) for i in range(3)], [max(hi[i] for _, hi in whole) for i in range(3)]
            self.models[shared] = Model(first.pack, [s for s in first.slices if (s[0], json.dumps(s[1])) in same])
            common.append(dict(ships[0][2][k], model=shared, bounds=box))
            for (_, _, parts, _), name in zip(ships, used):
                parts[k] = dict(parts[k], bounds=box)
                model = self.models[name]
                self.models[name] = Model(model.pack, [s for s in model.slices if (s[0], json.dumps(s[1])) not in same])
        self.hulls.append((id_, entry, common))
        for key, name, parts, far in ships:
            self.ships.append((key, name, id_, [p for p in parts if p], far))

    # ---- rows of ships.txt

    def part(self, part, joints, owner):
        model = self.models.get(part["model"])
        if not model or not model.slices:
            self.fault(f"{owner}: {part['model']} has no mesh")
            return ""
        missing = [lod for lod in range(4) if not model.finishes(lod)]
        if missing:
            # The coaming of a sister may be gone from afar. Her other finishes are not.
            self.fault(f"{owner}: {part['model']} is empty at level {missing}")
        lo, hi = part.get("bounds") or model.bounds()
        levels = part.get("levels") or spread_by_size(max(h - l for l, h in zip(lo, hi)))
        if len(levels) != 3 or not 0 < levels[0] < levels[1] < levels[2]:
            self.fault(f"{owner}: {part['model']} has the distances {levels}, wanted three that grow")
        joint = part.get("joint", "-")
        if joint != "-" and joint not in joints:
            self.fault(f"{owner}: {part['model']} hangs on the joint {joint}, which is not there")
        row = f"part {part['model']} {letters(part.get('when'), self.fault, owner)} {joint} {numbers(levels)} {numbers(lo + hi)}"
        for place in self.places(part):
            row += "  " + numbers(place)
        return row

    @staticmethod
    def places(part):
        if "places" in part:
            return [[*p, 0][:4] if len(p) == 3 else p for p in part["places"]]
        return [[*part.get("at", (0, 0, 0)), part.get("yaw", 0)]]

    def lamp(self, lamp, place, joint, owner):
        circuit = lamp.get("circuit")
        if circuit not in CIRCUITS:
            self.fault(f"{owner}: a lamp of the circuit {circuit}")
            return None
        x, y, z, yaw = place
        c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
        px, py, pz = lamp["position"]
        at = [x + c * px + s * pz, y + py, z - s * px + c * pz]
        colour = linear(lamp.get("srgb", "ffffff"))
        head = f"{circuit} {joint} {numbers(at)} {numbers(colour)} {digits(lamp['radius'])}"
        if "arc" in lamp:
            if circuit not in ROUND and circuit != "search":
                self.fault(f"{owner}: a {circuit} lamp throws light, it needs a direction and watts")
            # Bearings count from ahead to starboard, a yaw turns the other way.
            return f"lamp {head} round {digits((lamp.get('bearing', 0) - yaw + 180) % 360 - 180)} {digits(lamp['arc'])}"
        if "direction" not in lamp:
            self.fault(f"{owner}: a {circuit} lamp has neither an arc nor a direction")
            return None
        dx, dy, dz = lamp["direction"]
        aim = [c * dx + s * dz, dy, -s * dx + c * dz]
        return f"lamp {head} beam {numbers(aim)} {digits(lamp.get('watts', 0))} {digits(lamp.get('spread', 120 if circuit == 'saloon' else 104))}"

    def rows(self):
        out = ["# The ships of Great Bay. Written by tools/assets/import_ships.py, never by hand.",
               "# Metres and degrees in the frame of each ship: X to starboard, Y up from the mean water, Z aft, the origin amidships."]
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
                turn = "slide" if j.get("slide") else "turn"
                out.append(f"joint {name} {j.get('parent', '-')} {turn} {numbers(j['pivot'])} {numbers(j['axis'])} {digits(j.get('spin', 0))} "
                           f"{numbers([j.get('sea', 0), j.get('port', 0), j.get('anchor', j.get('sea', 0))])}")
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
                out.append(f"room materials/marine/{field} {int(twin)} {numbers(low + high)}")
            lamps = [self.lamp(l, place, p.get("joint", "-"), id_) for p in parts if p["model"] in self.models
                     for place in self.places(p) for l in self.models[p["model"]].lamps()]
            lamps += [self.lamp(l, [0, 0, 0, 0], l.get("joint", "-"), id_) for l in h.get("lamps", [])]
            out += [l for l in lamps if l]
            lit[id_] = [l.split()[1] for l in lamps if l]
            needed = {"masthead", "port", "starboard", "stern", "anchor"} - set(lit[id_])
            if needed and kind not in ("barge", "boat"):
                self.remarks.append(f"{id_}: no lens for {', '.join(sorted(needed))}")
        for key, name, id_, parts, far in self.ships:
            hull, h, shared = next(r for r in self.hulls if r[0] == id_)
            count = sum(len(self.places(p)) for p in shared + parts)
            if count > 5 and not far:
                self.fault(f"{key} has {count} placed models and no far model")
            if far and far in self.models:
                model = self.models[far]
                if model.triangles(0) > 4000 or len(model.finishes(0)) > 6:
                    self.fault(f"{far} has {model.triangles(0)} triangles and {len(model.finishes(0))} finishes, a far model has at most 4000 and 6")
            out += ["", f"ship {key} {id_} {far or '-'} {name}"]
            out += [self.part(p, h.get("joints", {}), key) for p in parts]
            if far and far in self.models:
                lo, hi = self.models[far].bounds()
                out.append(f"far {numbers(lo + hi)}")
            tall = [sum(self.models[p["model"]].triangles(lod) * len(self.places(p)) for p in shared + parts if p["model"] in self.models) for lod in range(4)]
            draws = [sum(len(self.models[p["model"]].finishes(lod)) for p in {q["model"]: q for q in shared + parts}.values() if p["model"] in self.models) for lod in range(4)]
            names = {}
            for c in lit[id_]:
                names[c] = names.get(c, 0) + 1
            print(f"{key:20} {name:18} {h['length']:6.1f} x {h['beam']:4.1f} m, {count:4} places of {len({p['model'] for p in shared + parts}):2} models, triangles "
                  f"{'/'.join(str(t) for t in tall)}, finishes {'/'.join(str(d) for d in draws)}, lamps " + ", ".join(f"{n} {c}" for c, n in sorted(names.items())))
        return out

    def placed(self):
        names = []
        for _, _, parts in self.hulls:
            names += [p["model"] for p in parts]
        for *_, parts, far in self.ships:
            names += [p["model"] for p in parts] + ([far] if far else [])
        return list(dict.fromkeys(n for n in names if n in self.models))


def folders(paths):
    """Packs under the paths: a pack itself, or the packs of a folder that hold ships."""
    for path in paths:
        if (path / "index.json").is_file():
            yield path
            continue
        found = sorted(p for p in path.glob("*") if (p / "ships.json").is_file() or p.name == "bay-traffic")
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
    for folder in folders([p.resolve() for p in args.packs + args.more] or [(ROOT.parent / "saltmarsh/Library/packs/bay-traffic").resolve()]):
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
