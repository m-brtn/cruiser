"""Bind Saltwind cloth, outboard sleeves and tagged helm controls, preserving all authored LODs."""

import json
import math
import re
import struct
from pathlib import Path

# Foot, head in the catalog's Y-up frame. The luff is the hinge line.
LUFFS = {
    "sloop-22-main": ((1.96, -.392), (8.533, -.392)),
    "sloop-22-jib": ((.976, -3.09), (8.325, -.57)),
    "tiki-main": ((1.697, -.360), (7.818, -.360)),
    "tiki-jib": ((1.04, -3.48), (8.15, -.552)),
}
ROWS, COLUMNS = 9, 4
SLEEVE = 17  # joints along a rigging sleeve
GEAR = "Swivel", "Cylinder", "Rod", "Trim"
# The outboards whose sleeves or tilt gear a member holds.
ENGINES = {
    "angler-harness": ("Port", "Centre", "Starboard"),
    "angler-tilt": ("Port", "Centre", "Starboard"),
    "bowrider-harness": ("Rivaro",),
    "bowrider-tilt": ("Rivaro",),
    "squall-33-harness-port": ("Port",),
    "squall-33-harness-stbd": ("Starboard",),
}


def weights(x, y, z, foot, head):
    # Interpolate rotations by height and the vertex's existing camber angle.
    # This includes the sewn-on trim. Keep the bolt rope on its stay.
    dy, dz = head[0] - foot[0], head[1] - foot[1]
    height = (y - foot[0]) / dy
    reach = (z - foot[1] - height * dz) * dy / math.hypot(dy, dz)
    if reach <= .035:
        return (0, 0, 0, 0), (1., 0., 0., 0.)
    row = min(ROWS - 1, max(0., height * (ROWS - 1)))
    col = min(COLUMNS - 1, max(0., math.atan2(x, reach) / .16))
    j, i = min(ROWS - 2, int(row)), min(COLUMNS - 2, int(col))
    a, b = row - j, col - i
    k = 1 + j * COLUMNS + i
    return ((k, k+1, k+COLUMNS, k+COLUMNS+1),
            ((1-a)*(1-b), (1-a)*b, a*(1-b), a*b))


def bind_sail(blob, member):
    names = [f"Cloth{i}" for i in range(1 + ROWS * COLUMNS)]
    identity = [float(i % 5 == 0) for i in range(16)]
    return skin(blob, member, [dict(name=n) for n in names], [identity] * len(names))


def bind_lashings(blob, member, archive, lod):
    """Preserve the two vertex groups of each Tiki rudder crossing.

    The hinge and the hull share the cordage material. Its printed UV stays
    independent of the weights exported from the Blender vertex groups.
    """
    folder, index = archive
    source, = (p["lods"][lod] for p in index["meshes"][member] if p["lods"][lod] is not None)
    offset, size = source["lashing"]
    if size != source["v"][1] // 4:
        raise ValueError(f"{member} LOD {lod}: invalid lashing stream size")
    with (folder / "meshes.bin").open("rb") as file:
        file.seek(offset)
        groups = list(struct.iter_unpack("<2f", file.read(size)))
    if {(side, w) for side, w in groups} != {(s, t) for s in (1, 2) for t in (0., .5, 1.)}:
        raise ValueError(f"{member} LOD {lod}: incomplete port or starboard binding")
    bones = [dict(name=n) for n in ("Sternpost", "Port", "Starboard")]
    identity = [float(i % 5 == 0) for i in range(16)]
    return skin(blob, member, bones, [identity] * len(bones), lashings=groups)


def bind_harness(blob, member):
    """Lay the rigging sleeves of the outboards on their joints, evenly spaced from the hull to the cowl.

    Saltwind stores the share of the way along a sleeve in UV0. Library/tilt_motion.py says where its joints go.
    """
    bones = [dict(name=f"{side}{i}") for side in ENGINES[member] for i in range(SLEEVE)]
    identity = [float(i % 5 == 0) for i in range(16)]
    return skin(blob, member, bones, [identity] * len(bones), harness=True)


def bind_tilt(blob, member, lod):
    """Carry the moving parts of the power trim and tilt. Saltwind stores the joint of each vertex in UV0."""
    engines = ENGINES[member]
    bones = [dict(name=f"{side} {part}") for side in engines for part in GEAR]
    identity = [float(i % 5 == 0) for i in range(16)]
    found = set()

    def carrier(i, p, uv):
        # The Rivaro's gear samples the white band at the left edge of its paint sheet.
        k = 3 * (64 * uv[0] - .5) if len(engines) == 1 else 16 * uv[0] - .5
        joint = round(k)
        if abs(k - joint) > 1e-3 or not 0 <= joint < len(bones):
            raise ValueError(f"{member} LOD {lod}: invalid joint {k:.3f}")
        found.add(joint)
        return joint

    blob = skin(blob, member, bones, [identity] * len(bones), carrier=carrier)
    # The farthest cut leaves out the short trim rods between the brackets.
    if found != {k for k in range(len(bones)) if lod < 3 or GEAR[k % len(GEAR)] != "Trim"}:
        raise ValueError(f"{member} LOD {lod}: a part of the tilt gear is missing, only {sorted(found)} found")
    return blob


def bind_bimini(blob, member, index, lod):
    """Carry the canvas of the Jet 190's top on its rows and the furled part of it on the roll.

    Each vertex follows one row. Between rows the cloth is straight, as in Saltwind's own check of the way it unfolds.
    """
    rows = index["bimini"]["rows"]
    parts = [p.get("control") for p in index["meshes"][member] if p["lods"][lod] is not None]
    if set(parts) != {None, "roll"}:
        raise ValueError(f"{member} LOD {lod}: invalid canvas parts {parts}")

    def carrier(i, p, uv):
        if parts[i] == "roll":
            return len(rows)
        # The catalog's Y-up frame: height is Y and the bow is -Z.
        k, gap = min(((k, math.hypot(p[1]-z, p[2]+y)) for k, (y, z, _) in enumerate(rows)), key=lambda v: v[1])
        if gap > .012:
            raise ValueError(f"{member} LOD {lod}: a vertex lies {1000*gap:.0f} mm off the cloth's rows")
        return k

    bones = [dict(name=f"Row{i}") for i in range(len(rows))] + [dict(name="Roll")]
    identity = [float(i % 5 == 0) for i in range(16)]
    return skin(blob, member, bones, [identity] * len(bones), carrier=carrier)


def bind_gate(blob, member, index, lod):
    """Carry the walk-through gate of a windscreen: the pane on its hinges, each latch on its own hub.

    The far cuts have no latches. src/sections/ScreenGate.h turns the joints as Saltwind's Library/gate_motion.py does.
    """
    names = [None] + [k for k, spec in index["controls"].items() if spec.get("member") == member]
    parts = [p.get("control") for p in index["meshes"][member] if p["lods"][lod] is not None]
    joints = [j["name"] for j in index["gate"]["joints"]]
    if set(parts) != set(names if lod < 2 else names[:1]) or joints != ["pane", "low", "high"]:
        raise ValueError(f"{member} LOD {lod}: invalid gate parts {parts}")
    bones = [dict(name=name.capitalize()) for name in joints]
    identity = [float(i % 5 == 0) for i in range(16)]
    return skin(blob, member, bones, [identity] * len(bones), carrier=lambda i, p, uv: names.index(parts[i]))


WIPER = "Lever", "Arm", "Crank", "Link", "Yoke", "Middle", "Lower", "Upper"


def bind_wipers(blob, member, lod):
    """Carry the parts of both wipers of the Sport Cruiser, the starboard ones first.

    Saltwind adds ten times the number of the part to the first texture coordinate. That goes out again here.
    src/sections/ExpressScreen.h moves the joints as Saltwind's Library/express_motion.py does.
    """
    size, = struct.unpack_from("<I", blob, 12)
    doc, data = json.loads(blob[20:20+size]), bytearray(blob[28+size:])
    node, = (n for n in doc["nodes"] if n["name"] == member)
    joints = []
    for prim in doc["meshes"][node["mesh"]]["primitives"]:
        rows = []
        for name in ("POSITION", "TEXCOORD_0"):
            a = doc["accessors"][prim["attributes"][name]]
            view = doc["bufferViews"][a["bufferView"]]
            step = view.get("byteStride", 12 if name == "POSITION" else 8)
            rows.append([view.get("byteOffset", 0) + a.get("byteOffset", 0) + i*step for i in range(a["count"])])
        for p, uv in zip(*rows, strict=True):
            (x,), (u,) = struct.unpack_from("<f", data, p), struct.unpack_from("<f", data, uv)
            part = math.floor(u/10 + .5) - 1
            if not 0 <= part < len(WIPER) or x == 0:
                raise ValueError(f"{member} LOD {lod}: invalid part {part} at {x}")
            struct.pack_into("<f", data, uv, u - 10*(part + 1))
            joints.append(part + (len(WIPER) if x < 0 else 0))
    want = {"Arm", "Middle", "Lower", "Upper"} | (set() if lod > 2 else {"Link", "Yoke"}) | (set() if lod > 1 else {"Lever", "Crank"})
    if set(joints) != {i + side for i, name in enumerate(WIPER) if name in want for side in (0, len(WIPER))}:
        raise ValueError(f"{member} LOD {lod}: only the parts {sorted(set(joints))}")
    bones = [dict(name=f"{side} {part}") for side in ("Starboard", "Port") for part in WIPER]
    identity = [float(i % 5 == 0) for i in range(16)]
    each = iter(joints)
    return skin(blob[:28+size] + bytes(data), member, bones, [identity] * len(bones), carrier=lambda i, p, uv: next(each))


def lead_with(blob, label):
    """Put the finish `label` first in the list of materials. The cooker orders the parts of a model by it, rigid ones
    first, and the game finds the displays of the Squall there."""
    size = struct.unpack_from("<I", blob, 12)[0]
    doc = json.loads(blob[20:20+size])
    where, = (i for i, slot in enumerate(doc["materials"]) if slot["name"] == label)
    doc["materials"].insert(0, doc["materials"].pop(where))
    for mesh in doc["meshes"]:
        for part in mesh["primitives"]:
            old = part["material"]
            part["material"] = 0 if old == where else old + (old < where)
    text = json.dumps(doc, separators=(",", ":")).encode()
    text += b" " * (-len(text) % 4)
    rest = blob[20+size:]
    return struct.pack("<4sIIII", b"glTF", 2, 20 + len(text) + len(rest), len(text), 0x4E4F534A) + text + rest


def bind_lanyard(blob, member, index, lod):
    """Hang the lanyard of a stop switch on its joints: upper ferrule, coil, lower ferrule and snap hook.

    Saltwind builds it plumb, so the height of a vertex tells its joints. src/sections/Lanyard.h swings them.
    """
    table = index["lanyard"]
    x, y, z = table["eye"]
    drops, spans = table["drops"], table["spans"]
    if len(drops) != spans + 3:
        raise ValueError(f"{member}: invalid joints of the lanyard")
    # The game swings the same joints. Its header repeats the table.
    header = (Path(__file__).parents[2]/"src/sections/Lanyard.h").read_text()
    for v in [x, z, y, *drops, table["neck"], table["solid"], table["radius"], table["hook"], *table["mass"].values()]:
        if f"{v:.6f}".strip("0") + "f" not in header:
            raise ValueError(f"{member}: src/sections/Lanyard.h lacks {v} of Saltwind's table")
    coil, foot = drops[:spans+1], drops[spans+1]
    parts = [index["materials"][p["material"]]["name"] for p in index["meshes"][member] if p["lods"][lod] is not None]
    if parts[0] != "Cruiser / Cordage" or len(parts) != (3, 2, 1, 1)[lod]:
        raise ValueError(f"{member} LOD {lod}: invalid parts {parts}")
    used = set()

    def carrier(i, p, uv):
        # The catalog's Y-up frame: height is Y and the bow is -Z.
        down = z - p[1]
        if math.hypot(p[0]-x, p[2]+y) > .02 or not -.01 < down < foot + table["hook"] + .002:
            raise ValueError(f"{member} LOD {lod}: a vertex lies off the hanging cord")
        if parts[i] != "Cruiser / Cordage" and down > foot - .004:
            pair = (spans + 1, spans + 1), 0.
        elif down <= coil[0]:
            pair = (0, 0), 0.
        elif down >= coil[-1]:
            pair = (spans, spans), 0.
        else:
            k = max(k for k in range(spans) if coil[k] <= down)
            pair = (k, k + 1), (down - coil[k]) / (coil[k+1] - coil[k])
        used.update(pair[0])
        return pair

    names = ["Upper"] + [f"Coil{i}" for i in range(1, spans)] + ["Lower", "Hook"]
    identity = [float(i % 5 == 0) for i in range(16)]
    blob = skin(blob, member, [dict(name=n) for n in names], [identity] * len(names), carrier=carrier)
    if not used >= {0, spans} or (lod < 2) != (spans + 1 in used):
        raise ValueError(f"{member} LOD {lod}: only joints {sorted(used)} carry something")
    return blob


def bind_cord(blob, member, index, lod):
    """Hang a radio's coiled lead on the joints of its table.

    Saltwind builds it at rest between the boots at the microphone and at the radio. A vertex follows the two joints beside
    the nearest place of the line through them. src/sections/RadioCord.h swings them.
    """
    table = index["radio_cord"]
    # The catalog's Y-up frame: height is Y and the bow is -Z.
    line = [(x, z, -y) for x, y, z in table["joints"]]
    header = (Path(__file__).parents[2]/"src/sections/RadioCord.h").read_text()
    ways = [(x, z, -y) for x, y, z in table["ways"]]
    # A sign error, a transposed pair or a value from the other boat can
    # pass a plain text search. Compare both ordered paths in their own frames.
    def vector(source):
        return tuple(float(c.strip().removesuffix("f")) for c in source.split(","))

    def match(actual, expected, what):
        if len(actual) != len(expected) or any(math.dist(a, b) > 1.e-6 for a, b in zip(actual, expected)):
            raise ValueError(f"{member}: {what} differs from Saltwind's table")

    layout = {"pilot-boat-radio-cord": "PilotRadio", "squall-33-radio-cord": "SquallRadio",
              "angler-radio-cord": "AnglerRadio"}[member]
    block = header.split("struct " + layout + " :")[1].split("\n};")[0]
    match([vector(s) for s in re.findall(r"\bV\(([^()]*)\)", block.split("};")[0])], line, "joints")
    match([vector(re.search(key + r"\{([^}]+)\}", block)[1]) for key in ("fromMicrophone", "fromRadio")],
          ways, "boot directions")
    if table["pins"] != [0, len(line) - 1]:
        raise ValueError(f"{member}: the boots must hold both ends")
    for k in ("solid", "rate", "bend", "mass", "radius"):
        value = float(re.search(r"\b" + k + r"\s*=\s*([.\d]+)f", header)[1])
        if abs(value - table[k]) > 1.e-6:
            raise ValueError(f"{member}: RadioCord.h disagrees with Saltwind on {k}")
    if "mount" in table:
        # Pilot reuses one member at both helms. Its joint table is in
        # console space. Vertices are supplied at the lower helm.
        boat = (Path(__file__).parents[2]/"src/sections/HarbourBoat.h").read_text()
        match([vector(re.search(key + r"\{([^}]+)\}", boat)[1]) for key in ("pilotStation", "pilotBridge")],
              [table["mount"], table["upper"]], "station datums")
        line = [tuple(a+b for a, b in zip(point, table["mount"])) for point in line]
    spans = len(line) - 1
    used, worst = set(), 0.

    def carrier(i, p, uv):
        nonlocal worst
        best = None
        for k, (a, b) in enumerate(zip(line, line[1:])):
            d = [q-r for q, r in zip(b, a)]
            t = min(1., max(0., sum(q*(r-s) for q, r, s in zip(d, p, a)) / sum(q*q for q in d)))
            gap = math.dist(p, [r+t*q for q, r in zip(d, a)])
            if best is None or gap < best[0]:
                best = gap, k, t
        gap, k, t = best
        worst = max(worst, gap)
        used.update((k, k+1))
        return (k, k+1), t

    identity = [float(i % 5 == 0) for i in range(16)]
    blob = skin(blob, member, [dict(name=f"Cord{i}") for i in range(spans+1)], [identity] * (spans+1), carrier=carrier)
    # Both ends run on for a few centimetres to the boots of the instruments.
    if len(used) != spans + 1 or worst > .05:
        raise ValueError(f"{member} LOD {lod}: joints {sorted(used)}, a vertex {1000*worst:.0f} mm off the cord")
    return blob


RODE = 20           # links of a piece of the Squall's anchor chain
RODE_PITCH = .024   # m


def bind_rode(blob, member, lod):
    """Give every link of the spare anchor chain a joint of its own, the foremost first.

    src/sections/AnchorGear.h lays the links along the chain that is out. The far levels are one bar from the first link
    to the last.
    """
    size, = struct.unpack_from("<I", blob, 12)
    doc, data = json.loads(blob[20:20+size]), blob[28+size:]

    def rows(index, form):
        a = doc["accessors"][index]
        view = doc["bufferViews"][a["bufferView"]]
        at, step = view.get("byteOffset", 0) + a.get("byteOffset", 0), view.get("byteStride", struct.calcsize(form))
        return [struct.unpack_from(form, data, at + i*step) for i in range(a["count"])]

    node, = (n for n in doc["nodes"] if n["name"] == member)
    root = {}

    def find(p):
        while root.setdefault(p, p) != p:
            root[p] = p = root[root[p]]
        return p

    for prim in doc["meshes"][node["mesh"]]["primitives"]:
        points = rows(prim["attributes"]["POSITION"], "<3f")
        corners = [i for i, in rows(prim["indices"], {5123: "<H", 5125: "<I"}[
            doc["accessors"][prim["indices"]]["componentType"]])]
        for a, b, c in zip(*[iter(corners)]*3):
            root[find(points[a])] = root[find(points[b])] = find(points[c])
    links = {}
    for p in root:
        links.setdefault(find(p), []).append(p)
    # Bow is -Z. The middle of a link is the middle of its extent.
    middle = {r: (min(z for *_, z in q) + max(z for *_, z in q)) / 2 for r, q in links.items()}
    order = sorted(links, key=middle.get)
    identity = [float(i % 5 == 0) for i in range(16)]
    bones = [dict(name=f"Link{i}") for i in range(RODE)], [identity] * RODE
    if lod >= 2:
        first, last = min(z for *_, z in root), max(z for *_, z in root)
        return skin(blob, member, *bones, carrier=lambda i, p, uv: ((0, RODE-1), (p[2]-first) / (last-first)))
    gaps = [middle[b] - middle[a] for a, b in zip(order, order[1:])]
    if len(order) != RODE or any(abs(g - RODE_PITCH) > 5e-4 for g in gaps):
        raise ValueError(f"{member} LOD {lod}: {len(order)} links with gaps {gaps}")
    joint = {r: k for k, r in enumerate(order)}
    return skin(blob, member, *bones, carrier=lambda i, p, uv: joint[find(p)])


WHIPS = {"pilot-boat-deck": "pilot", "angler-deck": "angler", "sport-cruiser-rig": "sport", "squall-33-hull": "squall"}
WHIP_JOINTS = 7


def whip_rods(boat):
    """Foot and tip of a boat's two whip aerials, port first, in the frame of the pack, as src/sections/Whips.h bends them."""
    header = (Path(__file__).parents[2]/"src/sections/Whips.h").read_text()
    if f"joints = {WHIP_JOINTS}, " not in header:
        raise ValueError("src/sections/Whips.h has another number of joints")
    table = re.search(rf"Pair {boat}\{{(.*?)\}};", header, re.S)[1]
    points = [[float(v.strip().rstrip("f")) for v in p.split(",")] for p in re.findall(r"V\(([^)]*)\)", table)]
    if len(points) != 4:
        raise ValueError(f"src/sections/Whips.h: {len(points)} points for the aerials of the {boat}")
    return (points[0], points[1]), (points[2], points[3])


def bind_whips(blob, member):
    """Hang the rods of the two whip aerials on seven joints each. The rest of the member stays rigid.

    The rods come as long cones. They are cut across at the joints, or a bent rod would stay a straight stick.
    """
    size, = struct.unpack_from("<I", blob, 12)
    doc = json.loads(blob[20:20+size])
    data = bytearray(blob[28+size:])
    node, = (n for n in doc["nodes"] if n["name"] == member)
    prims = doc["meshes"][node["mesh"]]["primitives"]
    rods = []
    for foot, tip in whip_rods(WHIPS[member]):
        reach = math.dist(foot, tip)
        rods.append((foot, [(b-a) / reach for a, b in zip(foot, tip)], reach))

    def along(rod, p):
        """The height of a point on the rod's line and how far it stands off that line."""
        foot, axis, _ = rod
        d = [a-b for a, b in zip(p, foot)]
        s = sum(a*b for a, b in zip(d, axis))
        return s, math.sqrt(max(0., sum(a*a for a in d) - s*s))

    def view(accessor):
        accessor = doc["accessors"][accessor]
        span = doc["bufferViews"][accessor["bufferView"]]
        return accessor, span.get("byteOffset", 0) + accessor.get("byteOffset", 0), span.get("byteStride")

    def append(raw, count, kind, component, **more):
        data.extend(bytes(-len(data) % 4))
        doc["bufferViews"].append(dict(buffer=0, byteLength=len(raw), byteOffset=len(data)))
        data.extend(raw)
        doc["accessors"].append(dict(bufferView=len(doc["bufferViews"])-1, count=count, type=kind,
                                     componentType=component, **more))
        return len(doc["accessors"])-1

    layout = dict(POSITION=3, NORMAL=3, TEXCOORD_0=2, COLOR_0=3)
    extra, highest = [], [0., 0.]
    for prim in prims:
        if set(prim["attributes"]) != set(layout):
            raise ValueError(f"{member}: a part has the attributes {sorted(prim['attributes'])}")
        fields = [(view(prim["attributes"][k]), n) for k, n in layout.items()]
        assert all(a["componentType"] == 5126 for (a, _, _), _ in fields)
        (accessor, first, stride), _ = fields[0]
        near = {}
        for v in range(accessor["count"]):
            p = struct.unpack_from("<3f", data, first + v * (stride or 12))
            for k, rod in enumerate(rods):
                s, off = along(rod, p)
                if off < .016 and -.4 < s < rod[2] + .04:
                    near[v] = k, s
        faces, start, _ = view(prim["indices"])
        assert faces["componentType"] == 5125
        index = struct.unpack_from(f"<{faces['count']}I", data, start)
        kept, moved = [], []
        for t in zip(*[iter(index)]*3):
            on = [near.get(v) for v in t]
            # What ends at the foot belongs to its mount.
            whole = all(on) and len({k for k, _ in on}) == 1 and max(s for _, s in on) > .02
            (moved if whole else kept).append(t)
        if not moved:
            continue

        def corner(v):
            out = []
            for (_, at, step), n in fields:
                out += struct.unpack_from(f"<{n}f", data, at + v * (step or 4*n))
            return out

        triangles = []
        for t in moved:
            k = near[t[0]][0]
            pieces = [[corner(v) for v in t]]
            for joint in range(WHIP_JOINTS - 1):
                level = rods[k][2] * joint / (WHIP_JOINTS - 1)
                cut = []
                for face in pieces:
                    side = [along(rods[k], c[:3])[0] - level for c in face]
                    if min(side) > -1e-5 or max(side) < 1e-5:
                        cut.append(face)
                        continue
                    below, above = [], []
                    for i, (a, p) in enumerate(zip(face, side)):
                        b, q = face[i-1], side[i-1]
                        if p * q < 0:
                            mix = [u + (w-u) * p / (p-q) for u, w in zip(a, b)]
                            length = math.hypot(*mix[3:6])
                            mix[3:6] = [u / length for u in mix[3:6]]
                            below.append(mix)
                            above.append(mix)
                        if p <= 0:
                            below.append(a)
                        if p >= 0:
                            above.append(a)
                    cut += below, above
                pieces = cut
            pieces = [[f[0], f[i], f[i+1]] for f in pieces for i in range(1, len(f)-1)]
            triangles += pieces
            highest[k] = max(highest[k], *(along(rods[k], c[:3])[0] for f in pieces for c in f))
        index, table = [], {}
        for face in triangles:
            for c in face:
                index.append(table.setdefault(tuple(round(v, 6) for v in c), len(table)))
        struct.pack_into(f"<{3*len(kept)}I", data, start, *(v for t in kept for v in t))
        faces["count"] = 3*len(kept)
        attributes, first = {}, 0
        for name, n in layout.items():
            columns = [c[first:first+n] for c in table]
            first += n
            bounds = dict(min=[min(c) for c in zip(*columns)], max=[max(c) for c in zip(*columns)])
            attributes[name] = append(struct.pack(f"<{n*len(columns)}f", *(v for c in columns for v in c)),
                                      len(columns), f"VEC{n}", 5126, **(bounds if name == "POSITION" else {}))
        extra.append(dict(attributes=attributes, material=prim["material"],
                          indices=append(struct.pack(f"<{len(index)}I", *index), len(index), "SCALAR", 5125)))
    if not extra or any(abs(h - rod[2]) > .04 for h, rod in zip(highest, rods)):
        raise ValueError(f"{member}: rods {highest} of the length {[r[2] for r in rods]}")
    if any(doc["accessors"][p["indices"]]["count"] == 0 for p in prims):
        raise ValueError(f"{member}: a finish holds nothing but the aerials")
    rigid = len(prims)
    prims += extra
    doc["buffers"][0]["byteLength"] = len(data)
    meta = json.dumps(doc, separators=(",", ":")).encode()
    meta += b" " * (-len(meta) % 4)
    blob = struct.pack("<4sIII4s", b"glTF", 2, 28+len(meta)+len(data), len(meta), b"JSON") + meta
    blob += struct.pack("<I4s", len(data), b"BIN\0") + data

    def carrier(i, p, uv):
        k = min(range(2), key=lambda k: along(rods[k], p)[1])
        f = min(1., max(0., along(rods[k], p)[0] / rods[k][2])) * (WHIP_JOINTS - 1)
        j = min(int(f), WHIP_JOINTS - 2)
        return (k*WHIP_JOINTS + j, k*WHIP_JOINTS + j + 1), f - j

    identity = [float(i % 5 == 0) for i in range(16)]
    names = [f"{side} whip {k}" for side in ("Port", "Starboard") for k in range(WHIP_JOINTS)]
    return skin(blob, member, [dict(name=n) for n in names], [identity] * len(names),
                [None] * rigid + [0] * len(extra), carrier=carrier)


def hinge(name, spec, shift):
    """Align the local Z of a joint with its Blender control axis."""
    x, y, z = spec["pivot"]
    pivot = [a+b for a, b in zip((x, z, -y), shift)]
    x, y, z = spec["axis"]
    length = math.hypot(x, y, z)
    x, y, z = x/length, z/length, -y/length
    # Shortest rotation from +Z. Both the lever and gauges face the upper hemisphere.
    assert z >= 0
    w = math.sqrt((1 + z) / 2)
    a, b = -y/(2*w), x/(2*w)
    rotation = [a, b, 0., w]
    # The inverse rigid transform in glTF column-major order.
    basis = [(1-2*b*b, 2*a*b, -x), (2*a*b, 1-2*a*a, -y), (x, y, z)]
    inverse = [v for col in zip(*basis) for v in (*col, 0.)]
    inverse.extend(-sum(q*p for q, p in zip(axis, pivot)) for axis in basis)
    inverse.append(1.)
    return dict(name=name, rotation=rotation, translation=pivot), inverse


def bind_helm(blob, member, index, lod, origin):
    parts = [p.get("control") for p in index["meshes"][member] if p["lods"][lod] is not None]
    controls = {k: spec for k, spec in index["controls"].items() if spec.get("member", member) == member}
    order = [name for name in controls if name in parts]
    # No substitute hands or low-detail lever. Reject a silently dropped part.
    expected = (list(controls), ["throttle"], [], [])[lod]
    if order != expected or set(parts).difference(controls, {None}):
        raise ValueError(f"{member} LOD {lod}: invalid control set {order}")
    if not order:
        return blob
    x, y, z = origin
    nodes, inverses = zip(*(hinge(k, controls[k], (-x, -z, y)) for k in order))
    assignments = [order.index(name) if name else None for name in parts]
    return skin(blob, member, nodes, inverses, assignments)


def skin(blob, member, bones, inverses, assignments=None, *, harness=False, lashings=None, carrier=None):
    size, = struct.unpack_from("<I", blob, 12)
    doc = json.loads(blob[20:20+size])
    data = bytearray(blob[28+size:])
    node, = (n for n in doc["nodes"] if n["name"] == member)
    assert "skin" not in node and "rotation" not in node and "matrix" not in node
    shift = node["translation"]
    if assignments is not None:
        # Keep the large rigid hull off the skinning path. Move only tagged
        # primitives, preserving their accessors, indices and material slots.
        mesh = doc["meshes"][node["mesh"]]
        groups = list(zip(mesh["primitives"], assignments, strict=True))
        mesh["primitives"] = [p for p, k in groups if k is None]
        moving = [p for p, k in groups if k is not None]
        assignments = [k for k in assignments if k is not None]
        name = member + "-controls"
        node = dict(name=name, mesh=len(doc["meshes"]), skin=0)
        doc["meshes"].append(dict(name=name, primitives=moving))
        doc["scenes"][0]["nodes"].append(len(doc["nodes"]))
        doc["nodes"].append(node)
    else:
        del node["translation"]
        node["skin"] = 0

    def append(raw, count, kind, component=5126):
        data.extend(bytes(-len(data) % 4))
        doc["bufferViews"].append(dict(buffer=0, byteLength=len(raw), byteOffset=len(data)))
        data.extend(raw)
        doc["accessors"].append(dict(bufferView=len(doc["bufferViews"])-1, count=count,
                                     type=kind, componentType=component))
        return len(doc["accessors"])-1

    for i, prim in enumerate(doc["meshes"][node["mesh"]]["primitives"]):
        attrs = prim["attributes"]
        pos = doc["accessors"][attrs["POSITION"]]
        view = doc["bufferViews"][pos["bufferView"]]
        assert pos["type"] == "VEC3" and pos["componentType"] == 5126
        start = view.get("byteOffset", 0) + pos.get("byteOffset", 0)
        count = pos["count"]
        if lashings is not None and (i != 0 or len(lashings) != count):
            raise ValueError(f"{member}: lashing weights do not match the mesh")
        if harness or carrier is not None:
            uv = doc["accessors"][attrs["TEXCOORD_0"]]
            uv_view = doc["bufferViews"][uv["bufferView"]]
            assert uv["type"] == "VEC2" and uv["componentType"] == 5126 and uv["count"] == count
            uv_first = uv_view.get("byteOffset", 0) + uv.get("byteOffset", 0)
        ends = set()
        indices, factors = bytearray(), bytearray()
        for v in range(count):
            at = start + v * view.get("byteStride", 12)
            p = struct.unpack_from("<3f", data, at)
            if harness or carrier is not None:
                u, t = struct.unpack_from("<2f", data, uv_first + v * uv_view.get("byteStride", 8))
            if harness:
                # The single Rivaro sleeve uses the white band of the shared
                # paint sheet. The three Angler sleeves have an unpainted UV,
                # and so do the hoses of Squall 33, one to a member.
                if member.startswith("squall-33"):
                    drive, t = 1, u
                elif len(ENGINES[member]) == 1:
                    drive, t = 1, 64 * u - .5
                else:
                    drive = round(4 * u)
                    if drive not in (1, 2, 3) or drive != 4 * u:
                        raise ValueError(f"{member} invalid drive at vertex {v}")
                if not 0 <= t <= 1:
                    raise ValueError(f"{member} invalid drive or weight at vertex {v}")
                k = min(int(t * (SLEEVE - 1)), SLEEVE - 2)
                f = t * (SLEEVE - 1) - k
                joints, blend = ((drive-1)*SLEEVE + k, (drive-1)*SLEEVE + k + 1, 0, 0), (1. - f, f, 0., 0.)
                if t in (0., 1.):
                    ends.add((drive, t))
            elif lashings is not None:
                side, t = lashings[v]
                joints, blend = (0, int(side), 0, 0), (1. - t, t, 0., 0.)
            elif carrier is not None:
                joint = carrier(i, p, (u, t))
                # One joint, or two and the share of the second.
                pair, f = joint if isinstance(joint, tuple) else ((joint, 0), 0.)
                joints, blend = (*pair, 0, 0), (1. - f, f, 0., 0.)
            elif assignments is None:
                joints, blend = weights(*p, *LUFFS[member])
            else:
                joints, blend = (assignments[i], 0, 0, 0), (1., 0., 0., 0.)
            indices.extend(joints)
            factors.extend(struct.pack("<4f", *blend))
            # glTF ignores the transform of a skinned node. Bake only the
            # original catalog translation, identical at every detail level.
            struct.pack_into("<3f", data, at, *(a+b for a, b in zip(p, shift)))
        if harness and len(ends) != 2 * len(ENGINES[member]):
            raise ValueError(f"{member} missing rigid socket at one or more ends")
        for key in ("min", "max"):
            pos[key] = [a+b for a, b in zip(pos[key], shift)]
        attrs.update(JOINTS_0=append(indices, count, "VEC4", 5121),
                     WEIGHTS_0=append(factors, count, "VEC4"))

    count = len(bones)
    first = len(doc["nodes"])
    joints = list(range(first, first+count))
    doc["nodes"].extend(bones)
    doc["scenes"][0]["nodes"].extend(joints)
    matrices = b"".join(struct.pack("<16f", *m) for m in inverses)
    doc["skins"] = [dict(name=member, joints=joints, inverseBindMatrices=append(matrices, count, "MAT4"))]
    doc["buffers"][0]["byteLength"] = len(data)
    meta = json.dumps(doc, separators=(",", ":")).encode()
    meta += b" " * (-len(meta) % 4)
    header = struct.pack("<4sIII4s", b"glTF", 2, 28+len(meta)+len(data), len(meta), b"JSON")
    return header + meta + struct.pack("<I4s", len(data), b"BIN\0") + data
