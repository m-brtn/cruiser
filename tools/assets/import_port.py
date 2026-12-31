"""Export the Port of Great Bay: Saltwind's plan and every model that it places, at all four levels.

    python3 -B tools/assets/import_port.py ../saltmarsh/Library [--check]

The models come from all packs named saltbay-port-*, the plan from saltbay-port-plan/port.txt. A plan that places nothing
yet gives the ground alone. --packs and --dest try out another export without touching the installed one: configure the game
with -DCRUISER_PORT=<the folder above --dest>.
"""

import argparse
import json
import os
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PLAN = "saltbay-port-plan"
KEPT = {"CREDITS.md", "port.txt", "models.cmake"}  # the importer never deletes these


def placed(layout):
    """The models that a plan names: its parts and the far models of its zones."""
    names = set()
    for number, row in enumerate(layout.splitlines(), 1):
        word = row.split()
        if word[:1] == ["part"]:
            if len(word) not in (13, 16):
                raise SystemExit(f"port.txt line {number}: a part has 12 or 15 values")
            names.add(word[1])
        elif word[:1] == ["zone"]:
            if len(word) != 8:
                raise SystemExit(f"port.txt line {number}: a zone has 7 values")
            if word[7] != "-":
                names.add(word[7])
    return sorted(names)


def installed(glb, optics):
    """The model as the game wants it: its pivot where the generator put it, and without the glare cards of single lenses.

    The catalogue stands every model on its lowest point. A quay wall has its pivot at the water. port-glow holds the glare of
    all lenses, which has to outlast the models themselves by some kilometres.
    """
    (length,) = struct.unpack_from("<I", glb, 12)
    model, body = json.loads(glb[20:20 + length]), memoryview(glb)[28 + length:]
    for node in model["nodes"]:
        node.pop("translation", None)
    for mesh in model["meshes"]:
        mesh["primitives"] = [p for p in mesh["primitives"] if optics or model["materials"][p["material"]]["name"] != "Port / Glare"]
    renumbered = {}

    def keep(table, i, inner=lambda entry: entry):
        """Number of an entry among those still in use."""
        ids, kept = renumbered.setdefault(table, ({}, []))
        if i not in ids:
            ids[i] = len(kept)
            kept.append(None)
            kept[ids[i]] = inner(dict(model[table][i]))
        return ids[i]

    def accessor(entry):
        return dict(entry, bufferView=keep("bufferViews", entry["bufferView"]))

    def texture(entry):
        return dict(entry, source=keep("images", entry["source"], lambda image: dict(image, bufferView=keep("bufferViews", image["bufferView"]))))

    def material(entry):
        entry = json.loads(json.dumps(entry))
        for holder in (entry, entry.get("pbrMetallicRoughness", {})):
            for field, value in holder.items():
                if field.endswith("Texture"):
                    value["index"] = keep("textures", value["index"], texture)
        return entry

    for mesh in model["meshes"]:
        for p in mesh["primitives"]:
            p["attributes"] = {name: keep("accessors", i, accessor) for name, i in p["attributes"].items()}
            p["indices"] = keep("accessors", p["indices"], accessor)
            p["material"] = keep("materials", p["material"], material)
    for table in ("accessors", "materials", "textures", "images", "bufferViews"):
        model.pop(table, None)
        if table in renumbered:
            model[table] = renumbered[table][1]
    binary = bytearray()
    for view in model["bufferViews"]:
        at = view["byteOffset"]
        view["byteOffset"] = len(binary)
        binary.extend(body[at:at + view["byteLength"]])
        binary.extend(bytes(-len(binary) % 4))
    model["buffers"] = [dict(byteLength=len(binary))]
    doc = json.dumps(model, separators=(",", ":"), ensure_ascii=False).encode()
    doc += b" " * (-len(doc) % 4)
    return (struct.pack("<4sIII4s", b"glTF", 2, 28 + len(doc) + len(binary), len(doc), b"JSON") + doc
            + struct.pack("<I4s", len(binary), b"BIN\0") + bytes(binary))


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("library", nargs="?", type=Path, default=ROOT.parent / "saltmarsh/Library")
    parser.add_argument("--packs", type=Path, help="another folder of packs, for a trial")
    parser.add_argument("--dest", type=Path, default=ROOT / "assets_src/port")
    parser.add_argument("--check", action="store_true", help="compare the installed files and change nothing")
    args = parser.parse_args()
    library, dest = args.library.resolve(), args.dest.resolve()
    if not (library / "serve.py").is_file():
        raise SystemExit(f"{library} is not Saltwind's Library")
    packs = (args.packs or library / "packs").resolve()
    plan = packs / PLAN / "port.txt"
    if not plan.is_file():
        raise SystemExit(f"No plan at {plan}. Write it with Library/port_plan.py. Nothing has changed here")
    layout = plan.read_bytes()
    keys = placed(layout.decode())

    os.environ["SALTWIND_PACKS"] = str(packs)
    sys.path[:0] = [str(library), str(ROOT / "tools/assets")]
    import serve
    from import_yard import share_maps

    # Look at the whole plan before the first file changes.
    faults = []
    for key in keys:
        if key not in serve.items:
            faults.append(f"{key} is in no pack")
        elif len(levels := serve.items[key]["triangles"]) != 4 or not all(levels):
            faults.append(f"{key} has levels of {levels} triangles, wanted four")
        elif not key.startswith("port-"):
            faults.append(f"{key} does not begin with port-")
    if faults:
        raise SystemExit("The plan cannot be exported:\n  " + "\n  ".join(faults))

    differs, current = [], set()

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

    publish("port.txt", layout)
    paths = []
    for key in keys:
        for lod in range(4):
            file = f"{key}-lod{lod}.glb"
            publish(file, share_maps(installed(serve.glb(key, lod), key == "port-glow"), publish))
            paths.append("    port/" + file)
    manifest = "# From tools/assets/import_port.py\nset(port_models" + "".join("\n" + p for p in paths) + ")\n"
    publish("models.cmake", manifest.encode())
    # What the plan does not place any more would still be in the repository.
    stale = sorted(f.name for f in dest.glob("*") if f.name not in current | KEPT and f.suffix in (".glb", ".png", ".jpg"))
    if args.check:
        if differs or stale:
            raise SystemExit("Differs from Saltwind. Refresh with tools/assets/import_port.py:\n  "
                             + "\n  ".join(differs + [f"{name} is placed no more" for name in stale]))
    else:
        for name in stale:
            (dest / name).unlink()
    maps = sum(name.endswith((".png", ".jpg")) for name in current)
    size = sum((dest / name).stat().st_size for name in current) / 1e6
    print(f"{4 * len(keys)} levels of {len(keys)} models and {maps} maps {'verified' if args.check else 'exported'}, {size:.1f} MB")


if __name__ == "__main__":
    main()
