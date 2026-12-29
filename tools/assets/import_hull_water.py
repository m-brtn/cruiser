"""Export the approved hull and float water sounds from Saltwind."""

import argparse
import hashlib
import io
import json
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
COLLECTION = Path("sounds/hull-water")
# Each filename followed by the complete WAV, in filename order.
APPROVED = "f759b047f067ee46289aff387c0b9434f5072876cf3d809b05ecb497ef9679a4"


def export(library):
    source = library / COLLECTION
    catalog = json.loads((source / "sound.json").read_text(encoding="utf-8"))
    names = [take["file"] for clip in catalog["clips"] for take in clip["variants"]]
    paths = sorted(source.glob("*.wav"))
    if len(names) != 32 or sorted(names) != [path.name for path in paths]:
        raise SystemExit("Expected the 32 WAVs listed in Saltwind's hull-water collection")

    files = {}
    digest = hashlib.sha256()
    for path in paths:
        data = path.read_bytes()
        with wave.open(io.BytesIO(data)) as clip:
            if clip.getparams()[:3] != (1, 2, 48000):
                raise SystemExit(f"Expected mono PCM16 at 48 kHz in {path.name}")
        digest.update(path.name.encode())
        digest.update(data)
        files[path.name] = data
    if digest.hexdigest() != APPROVED:
        raise SystemExit("Saltwind's hull-water clips differ from the approved takes")
    return files


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", nargs="?", type=Path, default=ROOT.parent / "saltmarsh/Library")
    parser.add_argument("--check", action="store_true", help="compare the game files without writing")
    args = parser.parse_args()
    files = export(args.library)
    target = ROOT / "assets_src" / COLLECTION
    for path in target.glob("*.wav"):
        if path.name not in files:
            raise SystemExit(f"Unexpected clip in the game export: {path.relative_to(ROOT)}")
    for name, data in files.items():
        path = target / name
        if path.is_file() and path.read_bytes() == data:
            continue
        if args.check:
            raise SystemExit(f"{path.relative_to(ROOT)} differs from the Saltwind export")
        target.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
    print(len(files), "hull and float water clips", "verified" if args.check else "exported")


if __name__ == "__main__":
    main()
