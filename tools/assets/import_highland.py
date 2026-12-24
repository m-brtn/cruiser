"""Pack the plants and rocks of the island around the great bay from Saltwind.

Run with python3 -B tools/assets/import_highland.py [path/to/saltmarsh/Library] [--check].
The list of plants is the one their distant pictures were taken from (Library/packs/highland/distant.txt). The game
stands detail levels 1 to 3 near the eye and draws the pictures further away. The hill grass and the floor of the woods
come with them in all four levels. The game builds without the catalog checkout.
"""
import argparse
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
STEMS = ("Palm bark", "Furrowed bark", "Fissured bark", "Weathered rock")
# Low plants around the eye. They have no picture for the distance and use all four levels.
GROUND = ("hill-grass-1", "hill-grass-2", "hill-grass-3", "wood-floor-1", "wood-floor-2", "wood-floor-3")
# Library path: file of the game
MAPS = {
    "packs/highland/great-bay.plants": "strand/great-bay.plants",
    "packs/highland/great-bay.survey": "strand/great-bay.survey",
    "../Detail/Surfaces/Great bay ground.png": "strand/great-bay-ground.png",
    "../Detail/Surfaces/Distant plants.png": "strand/great-bay-plants.png",
    "../Detail/Surfaces/Distant plants relief.png": "strand/great-bay-relief.png",
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", nargs="?", type=Path, default=ROOT.parent / "saltmarsh/Library")
    parser.add_argument("--check", action="store_true", help="Compare the game files without writing them")
    args = parser.parse_args()
    library = args.library.resolve()
    listing = library / "packs/highland/distant.txt"
    if not listing.is_file():
        parser.error(f"Missing {listing}")
    sys.path.insert(0, str(library))
    import serve

    keys = [line.split()[0] for line in listing.read_text().splitlines() if line.strip()]
    keys += GROUND
    packs = {}
    for key in keys:
        packs.setdefault(serve.archives[key][0], []).append(key)
    files = {}
    count = 0
    for pack, members in packs.items():
        data = json.loads((pack / "index.json").read_text())
        name = "highland" if pack.name == "highland" else f"highland-{pack.name}"
        listed = []
        for key in members:
            for lod in range(key not in GROUND, 4):
                parts = []
                for part in data["meshes"][key]:
                    geometry = part["lods"][lod]
                    if not geometry:
                        continue
                    source = data["materials"][part["material"]]
                    kind = "stem" if source["name"] in STEMS else "crown"
                    parts.append(dict(material=len(data["materials"]), lods=[geometry]))
                    data["materials"].append(dict(source, name=f"{key}/lod{lod}/{kind}"))
                if not parts:
                    raise ValueError(f"{key} has no level {lod}")
                data["meshes"][f"{key}/lod{lod}"] = parts
                listed.append(f"{key}/lod{lod}")
        serve.items[name] = dict(title="Great bay", source="Highland", origin=[0, 0, 0], members=listed)
        serve.archives[name] = (pack, data)
        files[f"vegetation/{name}.glb"] = serve.glb(name, 0)
        count += len(listed)
    for source, target in MAPS.items():
        if (library / source).is_file():
            files[target] = (library / source).read_bytes()
    for name, content in files.items():
        path = ROOT / "assets_src" / name
        if args.check:
            if not path.is_file() or path.read_bytes() != content:
                raise SystemExit(f"{path} differs from Saltwind. Refresh with tools/assets/import_highland.py")
        elif not path.is_file() or path.read_bytes() != content:
            path.write_bytes(content)
            print(f"{path.relative_to(ROOT)}: {len(content) / 1e6:.1f} MB")
    print(f"{count} levels of {len(keys)} models {'verified' if args.check else 'exported'}")


if __name__ == "__main__":
    main()
