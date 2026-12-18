"""Pack existing Saltwind Vegetation meshes, retaining the original ground pivots.

Run with python3 -B tools/assets/import_groves.py [path/to/saltmarsh/Library] [--check].
The game uses the checked-in exports without the catalog checkout.
"""
import argparse
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
SELECTION = {
    "coconut-palm": (1, 2, 3, 5, 6, 9),
    "rosette-palm": (1, 3),
    "street-tree": (1, 3, 4),
    "fan-palm": (1, 2, 3),
    "date-palm": (2, 4),
    "island-tree": (1, 7, 9, 11, 17, 21, 22),
    "mangrove": (3, 11, 12, 16),
}


def export():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", nargs="?", type=Path, default=ROOT.parent / "saltmarsh/Library")
    parser.add_argument("--check", action="store_true", help="Compare the game files without writing them")
    args = parser.parse_args()
    library = args.library.resolve()
    pack = library / "packs/vegetation"
    if not (pack / "index.json").is_file():
        parser.error(f"Missing Saltwind vegetation catalog in {pack}")
    sys.path.insert(0, str(library))
    import serve

    data = json.loads((pack / "index.json").read_text())
    members = []
    detail = []
    # The cooker batches by material. Give each independently placeable
    # primitive its own key, retaining shared texture and image references.
    for family, ids in SELECTION.items():
        for number in ids:
            key = f"{family}-{number}"
            # Free cruise shares the LOD 1 materials with the streamed close pair.
            for part in data["meshes"][key]:
                if family != "mangrove" and bool(part["lods"][0]) != bool(part["lods"][1]):
                    raise ValueError(f"{key} needs separate LOD 0 materials")
            for lod in ((1, 3) if family == "mangrove" else (0, 1, 3)):
                member = f"{key}/lod{lod}"
                parts = []
                for part in data["meshes"][key]:
                    geometry = part["lods"][lod]
                    if not geometry:
                        continue
                    source = data["materials"][part["material"]]
                    kind = "stem" if source["name"] in ("Palm bark", "Furrowed bark") else "crown"
                    parts.append(dict(material=len(data["materials"]), lods=[geometry]))
                    data["materials"].append(dict(source, name=f"{member}/{kind}"))
                kinds = {data["materials"][part["material"]]["name"].split("/")[-1] for part in parts}
                if len(parts) != 2 or kinds != {"stem", "crown"}:
                    raise ValueError(f"{member} requires a stem and a crown from Saltwind")
                data["meshes"][member] = parts
                (detail if lod == 0 else members).append(member)

    serve.items["groves"] = dict(title="Island groves", source="Vegetation", origin=[0, 0, 0], members=members)
    serve.archives["groves"] = (pack, data)
    serve.items["garden"] = dict(title="Garden detail", source="Vegetation", origin=[0, 0, 0], members=detail)
    serve.archives["garden"] = (pack, data)
    dest = ROOT / "assets_src/vegetation"
    files = {
        "garden.glb": serve.glb("garden", 0),
        "groves.glb": serve.glb("groves", 0),
        "CREDITS.md": (pack / "CREDITS.md").read_bytes(),
    }
    # Keep the catalog root at local zero just as for the trees. The viewer's
    # bounding-box offset would move the tuft sideways on a sloped bank.
    for number in (1, 2, 3):
        key = f"sea-oats-{number}"
        serve.items[key] = dict(serve.items[key], origin=[0, 0, 0])
        for lod in (0, 3):
            files[f"{key}-lod{lod}.glb"] = serve.glb(key, lod)
    for name, content in files.items():
        path = dest / name
        if args.check:
            if not path.is_file() or path.read_bytes() != content:
                raise SystemExit(f"{path} differs from Saltwind. Refresh with tools/assets/import_groves.py")
        else:
            path.write_bytes(content)
    print(f"{len(members) + len(detail)} tree and 6 sea oats meshes {'verified' if args.check else 'exported'}")



if __name__ == "__main__":
    export()
