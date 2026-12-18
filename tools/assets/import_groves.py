"""Pack existing Saltwind Vegetation meshes, retaining the original ground pivots.

Run with python3 -B tools/assets/import_groves.py [path/to/saltmarsh/Library] [rebaked pack].
Only the combined GLB is needed to build Cruiser.
"""
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
LIBRARY = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT.parent / "saltmarsh/Library"
sys.path.insert(0, str(LIBRARY))
import serve

SELECTION = {
    "fan-palm": (1, 3),
    "date-palm": (2, 4),
    "island-tree": (1, 9, 11, 21),
    "mangrove": (3, 11, 12, 16),
}


def export():
    catalog = LIBRARY / "packs/vegetation"
    pack = Path(sys.argv[2]) if len(sys.argv) > 2 else catalog
    data = json.loads((pack / "index.json").read_text())
    members = []
    # The cooker batches by material. Give each independently placeable
    # primitive its own key, retaining shared texture and image references.
    for family, ids in SELECTION.items():
        for number in ids:
            key = f"{family}-{number}"
            for lod in (1, 3):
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
                assert len(parts) == 2, (member, len(parts))
                data["meshes"][member] = parts
                members.append(member)

    serve.items["groves"] = dict(title="Island groves", source="Vegetation", origin=[0, 0, 0], members=members)
    serve.archives["groves"] = (pack, data)
    dest = ROOT / "assets_src/vegetation"
    (dest / "groves.glb").write_bytes(serve.glb("groves", 0))
    (dest / "CREDITS.md").write_bytes((catalog / "CREDITS.md").read_bytes())


if __name__ == "__main__":
    export()
