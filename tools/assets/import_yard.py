"""Export the published Saltwind yard plan and each named asset at all four levels."""

import argparse
import hashlib
import json
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def share_maps(glb, publish):
    """Keep the original image bytes once across all members and distances."""
    (length,) = struct.unpack_from("<I", glb, 12)
    model = json.loads(glb[20 : 20 + length])
    if not model.get("images"):
        return glb
    body = memoryview(glb)[28 + length :]
    views = model["bufferViews"]
    images = {}
    for image in model["images"]:
        slot = image.pop("bufferView")
        entry = views[slot]
        at = entry["byteOffset"]
        data = body[at : at + entry["byteLength"]]
        suffix = {"image/png": "png", "image/jpeg": "jpg"}[image["mimeType"]]
        image["uri"] = f"{hashlib.sha256(data).hexdigest()[:20]}.{suffix}"
        images[slot] = image["uri"]
        publish(image["uri"], data)

    remap, packed, binary = {}, [], bytearray()
    for i, entry in enumerate(views):
        if i in images:
            continue
        remap[i] = len(packed)
        packed.append(dict(entry, byteOffset=len(binary)))
        at = entry["byteOffset"]
        binary.extend(body[at : at + entry["byteLength"]])
        binary.extend(bytes(-len(binary) % 4))
    for acc in model["accessors"]:
        acc["bufferView"] = remap[acc["bufferView"]]
    model["bufferViews"] = packed
    model["buffers"][0]["byteLength"] = len(binary)
    doc = json.dumps(model, separators=(",", ":"), ensure_ascii=False).encode()
    doc += b" " * (-len(doc) % 4)
    header = struct.pack("<4sIII4s", b"glTF", 2, 28 + len(doc) + len(binary), len(doc), b"JSON")
    return header + doc + struct.pack("<I4s", len(binary), b"BIN\0") + binary


def openings(layout):
    """Keep shelter and contact lighting registered to the published geometry."""
    header = ["// Workshop openings and fuel mountings from Saltwind's yard.txt. Metres from the quay."]
    lines = layout.decode().splitlines()
    rooms = [line.split()[1:] for line in lines if line.startswith("workshop ")]
    if len(rooms) != 3:
        raise ValueError("Expected the joinery, assembly and outfitting sheds")
    for label, row in zip(("joinery", "assembly", "outfitting"), rooms, strict=True):
        x, eave, z, width, depth, opening, lintel, rise, base = map(float, row)
        if not (0 < opening < width and base <= lintel <= eave and depth > 0 and rise > 0):
            raise ValueError(f"Bad opening in {label}")
        values = (z, base, -x, width * .5, depth, eave - base, rise, opening * .5, lintel - base)
        numbers = ", ".join(str(round(v, 5)) for v in values)
        header.append(f"static const YardRoom {label} = {{ {numbers} }};")
    # The seal belongs to the cabinet. The sump is a separate fitting.
    pumps = [row.split() for row in lines if row.startswith(("part yard-dispenser ", "part yard-dispenser-high "))]
    mounts = [row.split() for row in lines if row.startswith("part yard-dispenser-mount ")]
    posts = [row.split() for row in lines if row.startswith("part yard-shore-service ")]
    if len(pumps) != 1 or len(mounts) != 1 or len(posts) != 6:
        raise ValueError("Expected one dual dispenser, its sump and six shore connections")
    if pumps[0][5] != mounts[0][5]:
        raise ValueError("The fuel frame and its sump must face the same berth")
    if any(row.startswith("part yard-shore-power ") for row in lines):
        raise ValueError("The wooden piers should be clear of service posts")

    def seat(part):
        x, y, z, width, depth, radius = map(float, part[10:])
        if float(part[5]) != -90 or float(part[9]) or not 0 < 2 * radius < min(width, depth):
            raise ValueError(f"Bad mounting plane at {part[1]}")
        values = (z, y, -x, width * .5, depth * .5, radius)
        return "{ " + ", ".join(str(round(v, 5)) for v in values) + " }"

    # Check the bearings, not the model bounds which include taps and hinges.
    fingers = sorted(float(row.split()[2]) for row in lines if row.startswith("part yard-float-finger"))
    posts.sort(key=lambda part: (float(part[10]), float(part[12])))
    for axis, near, far in zip(fingers, posts[::2], posts[1::2], strict=True):
        if not (float(pumps[0][10]) < float(near[10]) < axis
                and axis - float(near[10]) < 0.5 and near[10:12] == far[10:12]
                and float(near[12]) < float(pumps[0][12]) < float(far[12])):
            raise ValueError(f"Expected two service posts beside the slip at {axis}")
    header.append(f"static const YardSeat fuelSeat = {seat(pumps[0])};")
    header.append("static const YardSeat serviceSeats[] = {")
    header.extend("    " + seat(post) + "," for post in posts)
    header.append("};")
    return ("\n".join(header) + "\n").encode()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", nargs="?", type=Path, default=ROOT.parent / "saltmarsh/Library")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    library = args.library.resolve()
    sys.path.insert(0, str(library))
    import serve

    dest = ROOT / "assets_src/yard"
    if not args.check:
        dest.mkdir(exist_ok=True)

    def publish(name, data):
        file = dest / name
        if file.exists() and file.read_bytes() == data:
            return
        if args.check:
            raise SystemExit(f"{name} differs from Saltwind. Refresh with tools/assets/import_yard.py")
        file.write_bytes(data)

    layout = (library / "packs/saltwind-yard/yard.txt").read_bytes()
    publish("yard.txt", layout)
    publish("openings.hlsli", openings(layout))
    installed = {row.split()[1] for row in layout.decode().splitlines() if row.startswith(("part ", "rig ", "eye "))}
    # Keep both F2 exports in sync for the side-by-side photographs. Only
    # the cabinet fitted to the pier belongs in the runtime model list.
    keys = sorted(installed | {"yard-dispenser", "yard-dispenser-high"})
    paths = []
    for key in keys:
        for lod in range(4):
            if not serve.items[key]["triangles"][lod]:
                raise ValueError(f"{key} has no level {lod}")
            file = f"{key}-lod{lod}.glb"
            publish(file, share_maps(serve.glb(key, lod), publish))
            if key in installed:
                paths.append("    yard/" + file)
    manifest = "# From tools/assets/import_yard.py\nset(yard_models\n" + "\n".join(paths) + ")\n"
    publish("models.cmake", manifest.encode())
    print(f"{4 * len(keys)} levels of {len(keys)} models {'verified' if args.check else 'exported'}, "
          f"{len(installed)} models in the game")


if __name__ == "__main__":
    main()
