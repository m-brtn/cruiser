"""Export a built place of the bay: Saltwind's plan and every model that it places, at all four levels.

    python3 -B tools/assets/import_port.py ../saltmarsh/Library [--place harbour] [--check]

The Port of Great Bay is the place without an option: its plan is saltbay-port-plan/port.txt, and it goes to assets_src/port.
The yard's harbour has the plan saltwind-harbour/yard-harbour.txt and goes to assets_src/harbour as harbour.txt. Parts of it
that the yard has already (yard-gangway, its floats) are not exported again: the game takes them from assets_src/yard. Other
models may come from any pack, so the harbour can use a lamp of the port. A plan that places nothing yet gives the ground
alone. --packs, --plan and --dest try out another export without touching the installed one: configure the game with
-DCRUISER_PORT=<the folder above --dest>.

The lamps that burn all night stand in a file of their own beside the plan (port-lights.txt). Where it exists, port_night.py
bakes them into one field of light after every change of the lamps, the plan or the models. That takes a minute and needs uv.
"""

import argparse
import json
import os
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
# As SitePlan::places: where Saltwind keeps the plan, which script writes it and how the models of its own begin.
PLACES = {
    "port": ("saltbay-port-plan/port.txt", "port_plan.py", ("port-", "feeder-landed-", "yard-harbour-")),  # hatch covers of a ship on the quay, a bench of the harbour
    "harbour": ("saltwind-harbour/yard-harbour.txt", "yard_harbour_plan.py", ("yard-harbour-", "port-")),
}


def placed(layout, name):
    """The models that a plan names: its parts and the far models of its zones."""
    names = set()
    for number, row in enumerate(layout.splitlines(), 1):
        word = row.split()
        if word[:1] == ["part"]:
            if len(word) not in (13, 16):
                raise SystemExit(f"{name} line {number}: a part has 12 or 15 values")
            names.add(word[1])
        elif word[:1] == ["zone"]:
            if len(word) != 8:
                raise SystemExit(f"{name} line {number}: a zone has 7 values")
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


def light(folder, check):
    """The steady lamps of the place, baked into one field."""
    bake = ["uv", "run", "--python", "3.12", *(word for name in ("embreex", "numpy", "scipy", "pillow") for word in ("--with", name)),
            "python", "-B", str(ROOT / "tools/assets/port_night.py"), str(folder)]
    try:
        if subprocess.run([*bake, "--check"], stderr=None if check else subprocess.DEVNULL).returncode and (check or subprocess.run(bake).returncode):
            raise SystemExit("The light of the lamps is not up to date")
    except FileNotFoundError:
        raise SystemExit("The light of the lamps needs uv (https://docs.astral.sh/uv)") from None


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("library", nargs="?", type=Path, default=ROOT.parent / "saltmarsh/Library")
    parser.add_argument("--packs", type=Path, help="another folder of packs, for a trial")
    parser.add_argument("--plan", type=Path, help="another plan, for a trial")
    parser.add_argument("--dest", type=Path, help="assets_src/<place> unless given")
    parser.add_argument("--place", choices=PLACES, default="port")
    parser.add_argument("--check", action="store_true", help="compare the installed files and change nothing")
    args = parser.parse_args()
    library, place = args.library.resolve(), args.place
    dest = (args.dest or ROOT / "assets_src" / place).resolve()
    kept = {"CREDITS.md", f"{place}.txt", "models.cmake"}  # the importer never deletes these
    if not (library / "serve.py").is_file():
        raise SystemExit(f"{library} is not Saltwind's Library")
    packs = (args.packs or library / "packs").resolve()
    file, writer, prefixes = PLACES[place]
    plan = args.plan or packs / file
    if not plan.is_file():
        raise SystemExit(f"No plan at {plan}. Write it with Library/{writer}. Nothing has changed here")
    layout = plan.read_bytes()
    keys = placed(layout.decode(), plan.name)
    # SitePlan::Part::borrowed(): models that the game has from the yard.
    borrowed = [key for key in keys if key.startswith("yard-") and not key.startswith("yard-harbour-")]
    keys = [key for key in keys if key not in borrowed]

    os.environ["SALTWIND_PACKS"] = str(packs)
    sys.path[:0] = [str(library), str(ROOT / "tools/assets")]
    import serve
    from import_yard import share_maps

    # Look at the whole plan before the first file changes.
    faults = [f"{key} is not in assets_src/yard" for key in borrowed
              if not all((ROOT / f"assets_src/yard/{key}-lod{lod}.glb").is_file() for lod in range(4))]
    for key in keys:
        if key not in serve.items:
            faults.append(f"{key} is in no pack")
        elif len(levels := serve.items[key]["triangles"]) != 4 or not all(levels):
            faults.append(f"{key} has levels of {levels} triangles, wanted four")
        elif not key.startswith(prefixes):
            faults.append(f"{key} does not begin with {' or '.join(prefixes)}")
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

    publish(f"{place}.txt", layout)
    lamps = plan.with_name(f"{plan.stem}-lights.txt")
    if lamps.is_file():
        publish(f"{place}-lights.txt", lamps.read_bytes())
    paths = []
    for key in keys:
        for lod in range(4):
            file = f"{key}-lod{lod}.glb"
            publish(file, share_maps(installed(serve.glb(key, lod), key.endswith("-glow")), publish))
            paths.append(f"    {place}/{file}")
    manifest = f"# From tools/assets/import_port.py\nset({place}_models" + "".join("\n" + p for p in paths) + ")\n"
    publish("models.cmake", manifest.encode())
    # What the plan does not place any more would still be in the repository.
    stale = sorted(f.name for f in dest.glob("*") if f.name not in current | kept and f.suffix in (".glb", ".png", ".jpg"))
    if args.check:
        if differs or stale:
            raise SystemExit("Differs from Saltwind. Refresh with tools/assets/import_port.py:\n  "
                             + "\n  ".join(differs + [f"{name} is placed no more" for name in stale]))
    else:
        for name in stale:
            (dest / name).unlink()
    if lamps.is_file():
        light(dest, args.check)
    maps = sum(name.endswith((".png", ".jpg")) for name in current)
    size = sum((dest / name).stat().st_size for name in current) / 1e6
    print(f"{4 * len(keys)} levels of {len(keys)} models and {maps} maps {'verified' if args.check else 'exported'}, {size:.1f} MB")


if __name__ == "__main__":
    main()
