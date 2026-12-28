"""Bind Saltwind cloth, outboard sleeves and tagged helm controls, preserving all authored LODs."""

import json
import math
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


def sort_lamps(blob, member):
    """Give the lamps of the Squall's roof the colours that shaders/BoatLamps.hlsli sorts its switches by.

    Saltwind made the lamp under the roof, the two floodlights over the cockpit and the staff light of one white, and
    only the last is a navigation light. The first goes with the cabin's lamps, the floodlights with the docking lights.
    """
    size = struct.unpack_from("<I", blob, 12)[0]
    doc = json.loads(blob[20:20+size])
    data = bytearray(blob)
    start = 28 + size
    kinds = {5126: ("f", 1.), 5123: ("H", 65535.), 5121: ("B", 255.)}

    def at(index):
        a = doc["accessors"][index]
        view = doc["bufferViews"][a["bufferView"]]
        code, one = kinds[a["componentType"]]
        code = "<" + {"VEC3": 3, "VEC4": 4}[a["type"]] * code
        step = view.get("byteStride") or struct.calcsize(code)
        first = start + view.get("byteOffset", 0) + a.get("byteOffset", 0)
        return [first + i * step for i in range(a["count"])], code, one

    found = set()
    for mesh in doc["meshes"]:
        for part in mesh["primitives"]:
            if doc["materials"][part["material"]]["name"] != "Cruiser / Lens":
                continue
            points, form, _ = at(part["attributes"]["POSITION"])
            tints, code, one = at(part["attributes"]["COLOR_0"])
            for p, c in zip(points, tints):
                x, y, z = struct.unpack_from(form, blob, p)
                tint = struct.unpack_from(code, blob, c)
                if min(tint[:3]) < .4 * one or not 1.9 < y < 2.05:
                    continue
                lamp = "flood" if abs(x) > .4 and z > 1.3 else "roof" if abs(x) < .2 and .8 < z < 1.2 else None
                if lamp is None:
                    raise ValueError(f"{member}: a white lens at {x:.3f}, {y:.3f}, {z:.3f}")
                found.add(lamp)
                new = (.86, .90, 1.) if lamp == "flood" else (1., .77, .50)
                struct.pack_into(code, data, c, *[v * one if one == 1. else round(v * one) for v in new], *tint[3:])
    if found != {"flood", "roof"}:
        raise ValueError(f"{member}: only the lamps {sorted(found)}")
    return bytes(data)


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
    """Hang the coiled lead of the Squall 33's radio on the joints of its table.

    Saltwind builds it at rest between three pins: microphone, hook and radio. A vertex follows the two joints beside the
    nearest place of the line through them. src/sections/RadioCord.h swings them.
    """
    table = index["radio_cord"]
    # The catalog's Y-up frame: height is Y and the bow is -Z.
    line = [(x, z, -y) for x, y, z in table["joints"]]
    header = (Path(__file__).parents[2]/"src/sections/RadioCord.h").read_text()
    for v in [c for p in line for c in p] + [table["solid"], table["rate"], table["mass"], table["radius"]]:
        if f"{abs(v):.6f}".strip("0") + "f" not in header:
            raise ValueError(f"{member}: src/sections/RadioCord.h lacks {v} of Saltwind's table")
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
