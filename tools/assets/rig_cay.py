"""Bind the four published Saltwind Cay 172 levels to the matching Quench flight channels."""
import json
import struct
from pathlib import Path

root = Path(__file__).resolve().parents[2] / "assets_src/aircraft"

# src/sections/CayRig.h repeats this order and checks it against the cooked model.
AIRFRAME = ["Aileron L", "Aileron R", "Inboard flap L", "Inboard flap R", "Elevator L", "Elevator R",
            "Rudder", "Propeller blades", "Water rudder L", "Water rudder R"]
# The outboard fittings share the skin's bend at their own stations. Only the nearest cut has tie-downs.
WING = ["Wing L", "Wing R", "Wing tip L", "Wing tip R", "Wingtip fairing L", "Wingtip fairing R",
        "Position L", "Position R", "Strobe L", "Strobe R", "Landing", "Taxi", "Approach fairing", "Pitot"]
# Both wheels are one object. Each turns about its own shaft: x, y and z of the hub.
YOKES = [("Yoke0", (-.238, 1.572, .498)), ("Yoke1", (.238, 1.572, .498))]
# Upper posts turn with the rudders but never fold. The horn and cable eyes are separate pivots.
STEERING = ["Water post L", "Water post R", "Rudder tie bar", "Steering lead L", "Steering lead R",
            "Lift pendant L", "Lift pendant R"]
PANEL = ["Compass card", "Throttle", "Mixture", "Ignition key", "Flap lever", "Pedals L", "Pedals R",
         "Water rudder lever", "Attitude ring", "Attitude ball", "Heading card", "Turn aircraft", "Slip ball",
         "Hand airspeed", "Hand hundreds", "Hand thousands", "Hand climb", "Hand tachometer", "Hand bearing",
         "Hand hour", "Hand minute", "Hand second", "Hand suction", "Hand ammeter", "Hand carburettor",
         "Hand left", "Hand right", "Hand oil temperature", "Hand oil pressure"]
# The far levels leave these out. They keep the joints, so every level takes the same palette.
OPTIONAL = set(PANEL)


def read(suffix):
    source = (root / f"Cay172{suffix}.glb").read_bytes()
    length, = struct.unpack_from("<I", source, 12)
    return json.loads(source[20:20+length]), bytearray(source[28+length:])


def pivots():
    """Rest positions of the nearest level, in the frame of the aircraft."""
    doc, _ = read("")
    return {n["name"]: tuple(n.get("translation", (0., 0., 0.))) for n in doc["nodes"]}


def rig(suffix, pivot):
    doc, data = read(suffix)
    nodes = doc["nodes"]
    scene = doc["scenes"][doc.get("scene", 0)]["nodes"]
    objects = {n["name"]: n for n in nodes}
    joints, bind = [], []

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

    def joint(name, at):
        x, y, z = at
        joints.append(len(nodes))
        scene.append(len(nodes))
        nodes.append(dict(name="Cay_" + name.replace(" ", "_"), translation=[x, y, z]))
        bind.append(struct.pack("<16f", 1,0,0,0, 0,1,0,0, 0,0,1,0, -x,-y,-z,1))
        return len(joints)-1

    def skin(name, pick, bend=None):
        """One joint per rigid part. Blend three across the wing and its aileron."""
        node = objects[name]
        assert not any(key in node for key in ("rotation", "matrix", "scale", "children"))
        shift = node.pop("translation", [0., 0., 0.])
        node["skin"] = 0
        for prim in doc["meshes"][node["mesh"]]["primitives"]:
            attrs = prim["attributes"]
            a = doc["accessors"][attrs["POSITION"]]
            view = doc["bufferViews"][a["bufferView"]]
            assert a["componentType"] == 5126 and a["type"] == "VEC3"
            positions, indices, weights = [], bytearray(), bytearray()
            for v in range(a["count"]):
                start = view.get("byteOffset",0)+a.get("byteOffset",0)+v*view.get("byteStride",12)
                x,y,z = struct.unpack_from("<3f", data, start)
                positions.append((x+shift[0], y+shift[1], z+shift[2]))
                if bend:
                    # Measure in the bind frame, including the aileron's translation.
                    # Keep the strut and the flap fixed. Match the CPU blend at the lights and water probes.
                    span = x + shift[0]
                    side = int(span < 0)
                    t = min(1., max(0., (abs(span) - 3.) / 2.43))
                    indices.extend((pick(x), bend[0][side], bend[1][side], 0))
                    weights.extend(struct.pack("<4f", (1-t)**2, 2*t*(1-t), t*t, 0))
                else:
                    indices.extend((pick(x),0,0,0))
                    weights.extend(struct.pack("<4f",1,0,0,0))
            count = len(positions)
            p = accessor(b"".join(struct.pack("<3f",*v) for v in positions),"VEC3",5126,count)
            doc["accessors"][p].update(min=list(map(min, zip(*positions))), max=list(map(max, zip(*positions))))
            attrs.update(POSITION=p, JOINTS_0=accessor(indices,"VEC4",5121,count),
                         WEIGHTS_0=accessor(weights,"VEC4",5126,count))

    absent, parts = [], []
    def part(name):
        index = joint(name, pivot[name])
        if name not in objects:
            assert name in OPTIONAL and suffix in ("-lod2", "-lod3"), f"{name} is missing from Cay172{suffix}"
            absent.append(name)
            return
        rest = objects[name].get("translation", (0., 0., 0.))
        assert max(abs(a-b) for a, b in zip(rest, pivot[name])) < 1e-4, f"{name} hangs elsewhere in Cay172{suffix}"
        parts.append((name, index))

    for name in AIRFRAME:
        part(name)
    wheels = [joint(*yoke) for yoke in YOKES]
    skin("Yokes", lambda x: wheels[int(x > 0)])
    for name in STEERING + PANEL:
        part(name)

    # These matrices are applied in the aircraft frame after the hinge rotations.
    def pair(name):
        return [joint(name + " " + side, (0, 0, 0)) for side in ("L", "R")]

    root_joint = joint("Wing root", (0, 0, 0))
    wing = pair("Wing middle"), pair("Wing outer")
    aileron = pair("Aileron middle"), pair("Aileron outer")
    for name, index in parts:
        skin(name, lambda x: index, aileron if name in AIRFRAME[:2] else None)
    for name in WING + ([] if suffix else ["Wing tie-downs"]):
        skin(name, lambda x: root_joint, wing)

    doc["skins"] = [dict(name="Cay172", joints=joints,
                         inverseBindMatrices=accessor(b"".join(bind),"MAT4",5126,len(bind)))]
    doc["buffers"][0]["byteLength"] = len(data)
    meta = json.dumps(doc, separators=(",",":")).encode()
    meta += b" " * (-len(meta)%4)
    data.extend(bytes(-len(data) % 4))
    out = struct.pack("<4s4I", b"glTF", 2, 28+len(meta)+len(data), len(meta), 0x4e4f534a)
    (root/f"Cay172Flight{suffix}.glb").write_bytes(out+meta+struct.pack("<II",len(data),0x004e4942)+data)
    print(f"Cay172Flight{suffix}: {len(joints)} flight joints, {len(absent)} without geometry")


if __name__ == "__main__":
    rest = pivots()
    for level in ("", "-lod1", "-lod2", "-lod3"):
        rig(level, rest)
