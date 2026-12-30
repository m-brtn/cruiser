"""Keep the lamps that burn at anchor. The model cooker omits glTF extras."""

import json
import struct
from pathlib import Path


def fittings(path):
    with path.open("rb") as source:
        size = struct.unpack_from("<I", source.read(20), 12)[0]
        model = json.loads(source.read(size))
    node, = (n for n in model["nodes"] if "mesh" in n)
    if "rotation" in node or "scale" in node or "matrix" in node:
        raise ValueError(f"Expected a translation only in {path}")
    for material in model["materials"]:
        extras = material.get("extras", {})
        circuit = extras.get("circuit")
        if circuit not in ("anchor", "passage", "saloon", "step"):
            continue
        for lamp in extras["lenses"].values():
            # SceneAssets applies the node translation to the vertices at cook time.
            point = [a + b for a, b in zip(lamp["position"], node["translation"])]
            aim = lamp.get("direction", (0, -1, 0))
            # Saltwind's traffic_blend.luminaires defaults, in degrees across the whole beam.
            spread = lamp.get("arc", lamp.get("spread", 120 if circuit == "saloon" else 104))
            values = [*point, *aim, lamp["radius"], lamp.get("watts", 0), spread]
            yield circuit + " " + " ".join(f"{round(v, 6) or 0:.8g}" for v in values)


def export_lights(folder):
    rows = ["# Model, circuit, centre (m), direction, radius (m), watts, spread (degrees)"]
    for key in ("bay-sunreach", "ro-ro-channel"):
        cuts = [list(fittings(folder / f"{key}-lod{lod}.glb")) for lod in range(4)]
        if not cuts[0] or any(cut != cuts[0] for cut in cuts[1:]):
            raise ValueError(f"Missing or inconsistent lamp positions on {key}")
        rows.extend(f"{key} {row}" for row in cuts[0])
    (folder / "traffic-lights.txt").write_text("\n".join(rows) + "\n")


if __name__ == "__main__":
    export_lights(Path(__file__).resolve().parents[2] / "assets_src/vessels")
