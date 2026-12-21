"""Bind the four published Saltwind Cay 172 levels to the matching Quench flight channels."""
import json
import math
import struct
from pathlib import Path

root = Path(__file__).resolve().parents[2] / "assets_src/aircraft"
def rig(suffix):
    source = (root / f"Cay172{suffix}.glb").read_bytes()
    length, = struct.unpack_from("<I", source, 12)
    doc = json.loads(source[20:20+length])
    data = bytearray(source[28+length:])
    nodes = doc["nodes"]
    scene = doc["scenes"][doc.get("scene", 0)]["nodes"]
    joints = []
    bind = []

    # The static asset shows all lamps lit. In flight the scene supplies the
    # flashing emitters, leaving the actual lenses visible between pulses.
    for material in doc["materials"]:
        if material["name"] in ("17 | Beacon", "18 | Strobe"):
            material.pop("emissiveFactor", None)
            material.get("extensions", {}).pop("KHR_materials_emissive_strength", None)
            if not material.get("extensions"):
                material.pop("extensions", None)


    def accessor(raw, kind, component, count):
        data.extend(bytes(-len(data) % 4))
        view = len(doc["bufferViews"])
        doc["bufferViews"].append(dict(buffer=0, byteLength=len(raw), byteOffset=len(data)))
        data.extend(raw)
        doc["accessors"].append(dict(bufferView=view, count=count, type=kind, componentType=component))
        return len(doc["accessors"]) - 1


    def joint(name, pivot):
        x, y, z = pivot
        joints.append(len(nodes))
        scene.append(len(nodes))
        nodes.append(dict(name="Cay_" + name, translation=pivot))
        bind.append(struct.pack("<16f", 1,0,0,0, 0,1,0,0, 0,0,1,0, -x,-y,-z,1))
        return len(joints)-1


    # Keep the fuselage rigid. Skin only the moving pieces, one joint per vertex.
    parts = ["Aileron L", "Aileron R", "Inboard flap L", "Inboard flap R", "Elevator L", "Elevator R",
             "Rudder", "Propeller blades", "Water rudder L", "Water rudder R"]
    objects = {n["name"]: n for n in nodes}
    # Preserve the original 25 joint slots. Upper posts turn with the
    # rudders but never fold. The horn and cable eyes are separate pivots.
    controls = ["Water post L", "Water post R", "Rudder tie bar",
                "Steering lead L", "Steering lead R", "Lift pendant L", "Lift pendant R",
                "Compass card"]
    for name in parts + ["Yokes", "Throttle", "Needles", "Gauge 09"] + controls:
        node = objects[name]
        assert not any(key in node for key in ("rotation", "matrix", "scale", "children"))
        shift = node.pop("translation", [0., 0., 0.])
        node["skin"] = 0
        if name == "Needles":
            centers = [(x, y, .717) for x in (-.396,-.284,-.172,.172,.284,.396) for y in (1.613,1.725)]
            ids = {i: joint("Dial%d" % i, p) for i, p in enumerate(centers) if i != 9}
        elif name == "Yokes":
            handles = [joint("Yoke%d" % i, [x, 1.518, .498]) for i, x in enumerate((-.267,.267))]
        else:
            pos = [.284, 1.725, .718] if name == "Gauge 09" else shift
            idx = joint(name.replace(" ", "_"), pos)
        for prim in doc["meshes"][node["mesh"]]["primitives"]:
            attrs = prim["attributes"]
            a = doc["accessors"][attrs["POSITION"]]
            view = doc["bufferViews"][a["bufferView"]]
            assert a["componentType"] == 5126 and a["type"] == "VEC3"
            positions, indices = [], bytearray()
            for v in range(a["count"]):
                start = view.get("byteOffset",0)+a.get("byteOffset",0)+v*view.get("byteStride",12)
                x,y,z = struct.unpack_from("<3f", data, start)
                if name == "Needles":
                    dial = min(ids, key=lambda i: math.hypot(x-centers[i][0],y-centers[i][1]))
                    idx = ids[dial]
                    # Remove the static preview angle. All hands rest at twelve o'clock.
                    cx,cy,_ = centers[dial]
                    angle = (.7 if cy < 1.7 else 1.4)*math.sin((dial//2)*3.93+cy)
                    s,c = math.sin(angle), math.cos(angle)
                    x,y = cx+(x-cx)*c-(y-cy)*s, cy+(x-cx)*s+(y-cy)*c
                elif name == "Yokes":
                    idx = handles[int(x>0)]
                positions.append((x+shift[0], y+shift[1], z+shift[2]))
                indices.extend((idx,0,0,0))
            count = len(positions)
            p = accessor(b"".join(struct.pack("<3f",*v) for v in positions),"VEC3",5126,count)
            doc["accessors"][p].update(min=list(map(min, zip(*positions))), max=list(map(max, zip(*positions))))
            attrs.update(POSITION=p, JOINTS_0=accessor(indices,"VEC4",5121,count),
                         WEIGHTS_0=accessor(struct.pack("<4f",1,0,0,0)*count,"VEC4",5126,count))

    doc["skins"] = [dict(name="Cay172", joints=joints,
                         inverseBindMatrices=accessor(b"".join(bind),"MAT4",5126,len(bind)))]
    doc["buffers"][0]["byteLength"] = len(data)
    meta = json.dumps(doc, separators=(",",":")).encode()
    meta += b" " * (-len(meta)%4)
    out = struct.pack("<4s4I", b"glTF", 2, 28+len(meta)+len(data), len(meta), 0x4e4f534a)
    (root/f"Cay172Flight{suffix}.glb").write_bytes(out+meta+struct.pack("<II",len(data),0x004e4942)+data)
    print(len(joints), "flight joints")


if __name__ == "__main__":
    for level in ("", "-lod1", "-lod2", "-lod3"):
        rig(level)
