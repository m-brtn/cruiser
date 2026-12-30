"""Export the four Saltwind levels of each station on the Great Bay summits."""

import argparse
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
STATIONS = ("weather-radome", "summit-tower", "antenna-mast", "radar-compound", "mast-compound")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", nargs="?", type=Path, default=ROOT.parent / "saltmarsh/Library")
    parser.add_argument("--check", action="store_true", help="Compare the exports without writing them")
    args = parser.parse_args()
    library = args.library.resolve()
    pack = library / "packs/summit-stations"
    if not (pack / "catalog.json").is_file():
        parser.error(f"Missing Saltwind pack {pack}")
    sys.path.insert(0, str(library))
    import serve

    # Check every catalog level before replacing any of the game's copies.
    exports = {}
    for key in STATIONS:
        if key not in serve.items or serve.archives[key][0] != pack:
            parser.error(f"Missing {key} in {pack}")
        levels = serve.items[key]["triangles"]
        if len(levels) != 4 or not all(levels):
            parser.error(f"Expected four nonempty levels of {key}, found {levels}")
        for lod in range(4):
            exports[f"{key}-lod{lod}.glb"] = serve.glb(key, lod)

    for name, data in exports.items():
        path = ROOT / "assets_src/strand" / name
        if path.is_file() and path.read_bytes() == data:
            continue
        if args.check:
            raise SystemExit(f"{name} differs from Saltwind. Refresh with tools/assets/import_summits.py")
        path.write_bytes(data)
    print("Verified" if args.check else "Exported", len(exports), "Saltwind summit models")


if __name__ == "__main__":
    main()
