"""Bind the four Saltwind sail members without changing the cloth or its trim."""

import json
import math
import struct

# Foot, head in the catalog's Y-up frame. The luff is the hinge line.
LUFFS = {
    "sloop-22-main": ((1.96, -.434), (8.533, -.434)),
    "sloop-22-jib": ((.976, -3.09), (8.325, -.57)),
    "tiki-main": ((1.697, -.375), (7.818, -.375)),
    "tiki-jib": ((1.04, -3.48), (8.15, -.552)),
}
ROWS, COLUMNS = 9, 4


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
    size, = struct.unpack_from("<I", blob, 12)
    doc = json.loads(blob[20:20+size])
    data = bytearray(blob[28+size:])
    node, = (n for n in doc["nodes"] if n["name"] == member)
    assert "skin" not in node and "rotation" not in node and "matrix" not in node
    shift = node.pop("translation")
    node["skin"] = 0

    def append(raw, count, kind, component=5126):
        data.extend(bytes(-len(data) % 4))
        doc["bufferViews"].append(dict(buffer=0, byteLength=len(raw), byteOffset=len(data)))
        data.extend(raw)
        doc["accessors"].append(dict(bufferView=len(doc["bufferViews"])-1, count=count,
                                     type=kind, componentType=component))
        return len(doc["accessors"])-1

    for prim in doc["meshes"][node["mesh"]]["primitives"]:
        attrs = prim["attributes"]
        pos = doc["accessors"][attrs["POSITION"]]
        view = doc["bufferViews"][pos["bufferView"]]
        assert pos["type"] == "VEC3" and pos["componentType"] == 5126
        start = view.get("byteOffset", 0) + pos.get("byteOffset", 0)
        count = pos["count"]
        indices, factors = bytearray(), bytearray()
        for v in range(count):
            at = start + v * view.get("byteStride", 12)
            p = struct.unpack_from("<3f", data, at)
            joints, blend = weights(*p, *LUFFS[member])
            indices.extend(joints)
            factors.extend(struct.pack("<4f", *blend))
            # glTF ignores the transform of a skinned node. Bake only the
            # original catalog translation, identical at every detail level.
            struct.pack_into("<3f", data, at, *(a+b for a, b in zip(p, shift)))
        for key in ("min", "max"):
            pos[key] = [a+b for a, b in zip(pos[key], shift)]
        attrs.update(JOINTS_0=append(indices, count, "VEC4", 5121),
                     WEIGHTS_0=append(factors, count, "VEC4"))

    count = 1 + ROWS * COLUMNS
    first = len(doc["nodes"])
    joints = list(range(first, first+count))
    doc["nodes"].extend(dict(name=f"Cloth{i}") for i in range(count))
    doc["scenes"][0]["nodes"].extend(joints)
    identity = struct.pack("<16f", *[float(i % 5 == 0) for i in range(16)])
    doc["skins"] = [dict(name=member, joints=joints, inverseBindMatrices=append(identity*count, count, "MAT4"))]
    doc["buffers"][0]["byteLength"] = len(data)
    meta = json.dumps(doc, separators=(",", ":")).encode()
    meta += b" " * (-len(meta) % 4)
    header = struct.pack("<4sIII4s", b"glTF", 2, 28+len(meta)+len(data), len(meta), b"JSON")
    return header + meta + struct.pack("<I4s", len(data), b"BIN\0") + data
