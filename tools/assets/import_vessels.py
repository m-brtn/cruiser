"""Publish Saltwind's member meshes at their original waterline and LOD.

Run with python3 tools/assets/import_vessels.py [path/to/Saltwind/Library].
Use --traffic bay-sunreach [--check] to export or compare one traffic ship.
SceneAssets transforms a model as a unit. Export each moving member with
the catalog's own writer, preserving the common origin of its whole boat.
"""
import argparse
import json
from pathlib import Path
import sys
from copy import deepcopy

from traffic_lights import TRAFFIC, export_lights

from rig_vessels import LUFFS, bind_bimini, bind_cord, bind_gate, bind_harness, bind_helm, bind_lanyard, bind_lashings, bind_rode, bind_sail, bind_tilt, bind_whips, bind_wipers, lead_with

ROOT = Path(__file__).resolve().parents[2]
DEST = ROOT / "assets_src/vessels"
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("library", type=Path, nargs="?", default=ROOT.parent / "saltmarsh/Library")
parser.add_argument("--traffic", choices=TRAFFIC, help="only export this ship")
parser.add_argument("--check", action="store_true", help="compare all four traffic GLBs without writing")
args = parser.parse_args()
if args.check and not args.traffic:
    parser.error("--check needs --traffic and a catalog ID")
CATALOG = args.library
sys.path.insert(0, str(CATALOG.resolve()))
import serve


def traffic_files(key, check=False):
    # One rigid instance per ship. Keep all nodes in the catalog GLB, including
    # the housed anchor and any parked wipers, at their original offsets.
    folder, _ = serve.archives[key]
    with (folder / "meshes.bin").open("rb") as package:
        if package.readline(80).startswith(b"version https://git-lfs.github.com/spec/"):
            raise SystemExit(f"{folder}/meshes.bin is a Git LFS pointer. Run git lfs pull in Saltwind.")
    if key == "bay-sunreach" and "bay-24-housed" not in serve.items[key]["members"]:
        raise SystemExit(f"{folder} lacks Daybreak's housed anchor. Update the Saltwind checkout before importing.")
    paths = []
    for lod in range(4):
        path = DEST / f"{key}-lod{lod}.glb"
        data = serve.glb(key, lod)
        if not path.exists() or path.read_bytes() != data:
            if check:
                raise SystemExit(f"{path.name} differs from {folder}")
            path.write_bytes(data)
        paths.append(path.relative_to(DEST.parent))
    print(key, serve.items[key]["triangles"], folder)
    return paths


if args.traffic:
    traffic_files(args.traffic, args.check)
    if not args.check:
        export_lights(DEST)
    sys.exit(0)


def shared_graphics(key, folder, archive):
    """Bind each physical print once across all boats and LODs."""
    index = deepcopy(archive)
    surfaces = {"Helm / Graphics": "marine_bridge.png", "Helm / Wheelhouse": "marine_wheelhouse.png"}
    if key == "angler-drive":
        surfaces = {"Saltwind / Offshore": "marine_outboard.png"}
    if key == "bowrider-drive":
        surfaces = {"Rivaro / Enamel": "marine_rivaro.png"}
    if key in ("sloop-22-drive", "tiki-drive"):
        surfaces = {"Rivaro / Sail": "marine_rivaro_sail.png"}
    if key in ("bowrider", "jet-190"):
        # Both Bluefin boats use the same ignition legend and enamel key badge.
        surfaces = {"Cruiser / Squall dials": "marine_squall_faces_a.png", "Cruiser / Lounge trim": "marine_lounge_a.png"}
        if key == "bowrider":
            for label in ("Cruiser / Lounge dials", "Cruiser / Lounge display"):
                surfaces[label] = "marine_lounge_dials.png"
            previews = {"Cruiser / Vinyl", "Cruiser / Lounge grip", "Cruiser / Cordage"}
        else:
            previews = {"Cruiser / Jet canvas"}
        for label in previews:
            slot, = (m for m in index["materials"] if m.get("name") == label)
            slot.pop("normalTexture", None)
            slot["pbrMetallicRoughness"].pop("baseColorTexture")
    if key == "angler":
        surfaces["Pilot / Radio"] = "marine_pilot_chart.png"
        surfaces["Angler / Cove"] = "marine_angler.png"
        surfaces["Angler / Saddle"] = "marine_saddle.png"
        surfaces["Saltwind / Offshore"] = "marine_outboard.png"
    if key in ("squall-33", "saltwind-400", "pilot-boat"):
        return own_sheets(folder, index, key)
    if key == "sport-cruiser":
        surfaces["Locker / Teak"] = "marine_step_a.png"
        # The complete express hull now comes from the catalogue. It shares
        # the same named coatings as the locker, bridge and deck. Bind the
        # title's 4K marine finishes once instead of packing the preview
        # normals into each distance cut again.
        for mat in index["materials"]:
            if mat.get("name") in {"Cruiser / Enamel", "Cruiser / Teak", "Cruiser / Vinyl",
                                  "Cruiser / Stainless", "Locker / Lid"}:
                mat.pop("normalTexture", None)
                pbr = mat["pbrMetallicRoughness"]
                pbr.pop("metallicRoughnessTexture", None)
                pbr.pop("baseColorTexture", None)
    with (folder / "meshes.bin").open("rb") as package:
        for label, path in surfaces.items():
            slot, = (m for m in index["materials"] if m.get("name") == label)
            texture = slot["pbrMetallicRoughness"].pop("baseColorTexture")
            if label in ("Helm / Graphics", "Cruiser / Lounge trim"):
                # The game loads the relief of the wheel leather and the enamel with the sheets.
                slot.pop("normalTexture", None)
            start, size = index["images"][index["textures"][texture["index"]]["source"]]["slice"]
            original = CATALOG.parent / "Detail/Surfaces/Marine" / path
            package.seek(start)
            if package.read(size) != original.read_bytes():
                raise ValueError(f"{key} uses a different {label} sheet. Re-export its Saltwind pack.")
    return folder, index


def own_sheets(folder, index, key):
    """Keep the original sheets once across members. The game binds them by material name.

    Vinyl and teak travel with reduced previews. The other sheets are the title's own files.
    """
    surfaces = CATALOG.parent / "Detail/Surfaces"
    profile = json.loads((surfaces / "Marine/profile.json").read_text())
    tiles = {name: [*profile["tiles"][tile], profile.get("responses", {}).get(tile)]
             for name, tile in profile["boats"][key].items()}
    used = {p["material"] for parts in index["meshes"].values() for p in parts}
    with (folder / "meshes.bin").open("rb") as package:
        for i, mat in enumerate(index["materials"]):
            pbr = mat.get("pbrMetallicRoughness", {})
            maps = [pbr.pop("baseColorTexture", None), mat.pop("normalTexture", None)]
            if mat["name"] in tiles and tiles[mat["name"]][2]:
                maps.append(pbr.pop("metallicRoughnessTexture", None))
            if i not in used or not any(maps):
                continue
            name = mat["name"]
            for texture, source in zip(maps, tiles[name]):
                if texture is None:
                    continue
                start, size = index["images"][index["textures"][texture["index"]]["source"]]["slice"]
                package.seek(start)
                if package.read(size) != (surfaces / source).read_bytes() and name not in ("Cruiser / Vinyl",
                                                                                           "Cruiser / Teak"):
                    raise ValueError(f"{key} uses a different {name} sheet. Re-export its Saltwind pack.")
    return folder, index


DEST.mkdir(exist_ok=True)
outputs = []
drives = {"sloop-22": "sloop-22-drive", "tiki-26": "tiki-drive", "bowrider": "bowrider-drive"}
for key in ("sloop-22", "sloop-22-drive", "tiki-26", "tiki-drive", "jet-190", "spark", "thunder", "angler",
            "angler-drive", "sport-cruiser", "motor-yacht", "bowrider", "bowrider-drive", "pilot-boat",
            "squall-33", "saltwind-400", *TRAFFIC):
    if key in TRAFFIC:
        outputs.extend(traffic_files(key))
        continue
    record = serve.items[key]
    members = record["members"]
    catalog_origin = record["origin"]
    print(key, record["origin"], record["triangles"], members)
    assert len(record["triangles"]) == 4 and len(members) == len(set(members))
    base = serve.archives[key]
    if key == "pilot-boat":
        # Retain Saltwind's spindle and contact frames with the parked members.
        mounts = base[1]["wipers"]
        assert all(mount["pane"] in members for mount in mounts.values())
        (DEST / "pilot-boat-wipers.json").write_text(json.dumps(mounts, indent=2) + "\n")
        # Leave the door and both hatches dogged. Keep each glass light
        # paired with its frame and the measured joint used for inspection.
        access = base[1]["access"]
        for leaf in access["leaves"]:
            assert leaf["leaf"] in members and (not leaf["pane"] or leaf["pane"] in members)
        (DEST / "pilot-boat-access.json").write_text(json.dumps(access, indent=2) + "\n")
    try:
        if key == "pilot-boat":
            # The catalogue preview centres the whole envelope, including
            # the projecting recovery lift. The helm, shafts, wet hull and
            # animation pivots share Saltwind's moulded midships datum.
            # In Blender Y runs forward and Z up from the waterline.
            record["origin"] = [0., 0., catalog_origin[2]]
        if key in drives.values() or key in ("sport-cruiser", "motor-yacht", "angler", "angler-drive", "pilot-boat",
                                             "bowrider", "jet-190", "squall-33", "saltwind-400"):
            serve.archives[key] = shared_graphics(key, *base)
        for member in members:
            # Use each Rivaro's own pack origin for the mount, motor and propeller.
            if key in drives and member in serve.items[drives[key]]["members"]:
                continue
            # The game uses selected hull assemblies and two instances of
            # angler-drive in place of the joined outboards. All three
            # propellers instance the centre rotor on their own drives.
            if member in ("angler-outboards", "angler-wing-props",
                          "motor-yacht", "bowrider"):
                # All additional assemblies use the catalogue's independent cuts.
                continue
            record["members"] = [member]
            for lod in range(4):
                # Keys and the radio's cord are too small for the farthest cut.
                if all(p["lods"][lod] is None for p in base[1]["meshes"][member]):
                    continue
                path = DEST / f"{member}-lod{lod}.glb"
                blob = serve.glb(key, lod)
                if member in LUFFS:
                    blob = bind_sail(blob, member)
                elif member == "tiki-hinges":
                    blob = bind_lashings(blob, member, base, lod)
                elif member in ("angler-harness", "bowrider-harness", "squall-33-harness-port",
                                "squall-33-harness-stbd"):
                    blob = bind_harness(blob, member)
                elif member in ("angler-deck", "sport-cruiser-rig", "pilot-boat-deck"):
                    blob = bind_whips(blob, member)
                elif member == "squall-33-hull":
                    blob = lead_with(bind_whips(blob, member), "Cruiser / Squall display")
                elif member in ("squall-33-radio-cord", "pilot-boat-radio-cord", "angler-radio-cord"):
                    blob = bind_cord(blob, member, base[1], lod)
                elif member == "squall-33-rode":
                    blob = bind_rode(blob, member, lod)
                elif member in ("angler-tilt", "bowrider-tilt"):
                    blob = bind_tilt(blob, member, lod)
                elif member == "jet-190-bimini-top":
                    blob = bind_bimini(blob, member, serve.archives[key][1], lod)
                elif member in ("bowrider-gate", "jet-190-gate"):
                    blob = bind_gate(blob, member, serve.archives[key][1], lod)
                elif member == "sport-cruiser-wipers":
                    blob = bind_wipers(blob, member, lod)
                elif member == "bowrider-lanyard":
                    blob = bind_lanyard(blob, member, serve.archives[key][1], lod)
                elif member in ("jet-190-hull", "bowrider-hull"):
                    blob = bind_helm(blob, member, serve.archives[key][1], lod, record["origin"])
                if not path.exists() or path.read_bytes() != blob:
                    path.write_bytes(blob)
                outputs.append(path.relative_to(DEST.parent))
    finally:
        serve.archives[key] = base
        record["members"] = members
        record["origin"] = catalog_origin
export_lights(DEST)
manifest = "# Generated by tools/assets/import_vessels.py\nset(cruiser_vessels\n"
manifest += "".join(f"    {path}\n" for path in outputs)
(DEST / "models.cmake").write_text(manifest + ")\n")
