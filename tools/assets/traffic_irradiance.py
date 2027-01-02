"""Bake two diffuse bounces of the traffic ships' saloon and bridge lights.

From the game root, after import_ships.py, run
    uv run --python 3.12 --with embreex --with numpy --with pillow python -B tools/assets/traffic_irradiance.py
Append --check to compare the decoded data with a fresh bake without writing files.

The rooms, their lamps and the models around them come from ships.txt. Each field belongs to
a hull and is baked from the sister in its name.

Each PNG is a linear data texture for ships.hlsl. The first 128 scanlines store
irradiance / pi for normals +X, +Y, +Z in RGB. The next 128 hold -X, -Y, -Z.
Each block of 32 columns along X is one horizontal slice, lowest first.
For a room marked daylight another pair of blocks stores the fraction of diffuse
light admitted by the windows, including two reflections in the room.
"""

import argparse
import io
import json
from itertools import chain
from pathlib import Path

import numpy as np
from embreex.mesh_construction import TriangleMesh
from embreex.rtcore_scene import EmbreeScene
from PIL import Image

ASSETS = Path(__file__).resolve().parents[2] / "assets_src"


def rooms():
    """Per ship, keep one scene and one or more rooms with their own bounds and lighting circuits.

    Two rooms either side of a solid core (Ro-Ro 67) keep to separate halves of the texture."""
    found, hull, ship = {}, None, None
    hulls = {}
    for line in (ASSETS / "ships/ships.txt").read_text().splitlines():
        kind, *row = line.split() or [""]
        if kind == "hull":
            hull = hulls[row[0]] = {"rooms": [], "lamps": {"saloon": [], "bridge": []}, "parts": []}
            ship = None
        elif kind == "room":
            low, high = [float(v) for v in row[2:5]], [float(v) for v in row[5:8]]
            banks = [(-high[0], -low[0]), (low[0], high[0])] if row[1] == "1" else [(low[0], high[0])]
            switch = row[9] if len(row) > 9 else "saloon"
            bounds = banks, (low[1], high[1]), (low[2], high[2])
            name = Path(row[0]).name.removeprefix("traffic-")
            hull["rooms"].append((name, bounds, switch, "daylight" in row[8:]))
        elif kind == "lamp" and row[0] in hull["lamps"] and row[10] == "beam":
            at, radius, beam = row[3:6], row[9], row[11:]
            hull["lamps"][row[0]].append([float(v) for v in [*at, *beam[:3], radius, *beam[3:]]])
        elif kind == "part":
            places = [float(v) for v in row[14:]]
            part = row[0], [places[k:k + 5] for k in range(0, len(places), 5)]
            (ship["parts"] if ship else hull["parts"]).append(part)
        elif kind == "ship":
            ship = {"parts": []}
            owner = hulls[row[1]]
            if any(name == row[0] for name, *_ in owner["rooms"]):
                found[row[0]] = owner, ship["parts"]
    return {key: (h["rooms"], h["lamps"], h["parts"] + own) for key, (h, own) in found.items()}


def probes(banks, height, length):
    def centres(bounds, count):
        start, stop = bounds
        return start + (np.arange(count) + .5) * ((stop - start) / count)

    x = np.concatenate([centres(b, 32 // len(banks)) for b in banks])
    z, y, x = np.meshgrid(centres(length, 128), centres(height, 16), x, indexing="ij")
    return np.stack((x, y, z), axis=-1).reshape(-1, 3).astype("f")


def model(path):
    raw = path.read_bytes()
    size = int.from_bytes(raw[12:16], "little")
    glb = json.loads(raw[20:20 + size])
    binary = memoryview(raw)[28 + size:]

    def view(index):
        v = glb["bufferViews"][index]
        start = v.get("byteOffset", 0)
        return binary[start:start + v["byteLength"]]

    def array(index):
        a = glb["accessors"][index]
        stride = glb["bufferViews"][a["bufferView"]].get("byteStride")
        width = {"SCALAR": 1, "VEC3": 3}[a["type"]]
        dtype = {5125: "<u4", 5126: "<f4"}[a["componentType"]]
        return np.ndarray((a["count"], width), dtype, view(a["bufferView"]),
                          a.get("byteOffset", 0), (stride or width * 4, 4))

    def reflectance(material):
        # The shader tints the light. Estimate diffuse reflectance with linear
        # luminance and the mean of each fine-grained marine finish.
        pbr = material["pbrMetallicRoughness"]
        base = np.array(pbr.get("baseColorFactor", (1, 1, 1))[:3], dtype="f8")
        if "baseColorTexture" in pbr:
            image = glb["images"][glb["textures"][pbr["baseColorTexture"]["index"]]["source"]]
            data = (path.parent / image["uri"]).read_bytes() if "uri" in image else view(image["bufferView"])
            rgb = np.asarray(Image.open(io.BytesIO(data)).convert("RGB"), dtype="f") / 255
            linear = np.where(rgb < .04045, rgb / 12.92, ((rgb + .055) / 1.055) ** 2.4)
            base *= linear.mean(axis=(0, 1), dtype=np.float64)
        return (base * [.2126, .7152, .0722] * (1 - pbr.get("metallicFactor", 1))).astype("f")

    parts = (glb["meshes"][node["mesh"]]["primitives"] for node in glb["nodes"] if "mesh" in node)
    for part in chain.from_iterable(parts):
        material = glb["materials"][part["material"]]
        if material.get("alphaMode") == "BLEND":
            continue  # Escaping rays pass through the windows.
        triangles = array(part["indices"]).reshape(-1, 3)
        attr = part["attributes"]
        brightness = np.einsum("ij,j->i", array(attr["COLOR_0"]), reflectance(material))
        yield array(attr["POSITION"])[triangles], brightness[triangles], material["name"].endswith("/ Enamel")


def ship(parts):
    geometry, albedo, enamel = [], [], []
    for name, places in parts:
        for corners, brightness, painted in model(ASSETS / "ships" / f"{name}-lod0.glb"):
            for x, y, z, yaw, pitch in np.array(places) * (1, 1, 1, np.pi / 180, np.pi / 180):
                c, s, a, b = np.cos(yaw), np.sin(yaw), np.cos(pitch), np.sin(pitch)
                turn = np.array([[c, s * b, s * a], [0, a, -b], [-s, c * b, c * a]], dtype="f")
                geometry.append(corners @ turn.T + np.array([x, y, z], dtype="f"))
                albedo.append(brightness)
                enamel.append(np.full(len(corners), painted))
    scene = EmbreeScene()
    TriangleMesh(scene, np.concatenate(geometry).astype("f"))
    return scene, np.concatenate(albedo), np.concatenate(enamel)


def downlights(lamps, switch):
    # Match the beam power and range of Ships::light, including the dimmer bridge fittings.
    power, reach = (.30, 3.2) if switch == "bridge" else (.78, 3.6)
    for row in lamps:
        lamp = np.asarray(row, dtype="f")
        outer = np.radians(.5 * lamp[8])
        yield lamp[:3], lamp[3:6], power * lamp[7], np.cos(outer), np.cos(.55 * outer), reach


def dot(a, b):
    return np.einsum("ij,ij->i", a, b)


def surfaces(room, scene, albedo, enamel, origins, directions):
    hit = scene.run(origins, directions, output=1)
    valid = np.flatnonzero(hit["primID"] >= 0)
    rays = directions[valid]
    p = origins[valid] + rays * hit["tfar"][valid, None]
    n = hit["Ng"][valid]
    n /= np.sqrt(dot(n, n))[:, None]
    n[dot(n, rays) > 0] *= -1  # Saltwind surfaces are two-sided.
    faces = hit["primID"][valid]
    a, b, c = albedo[faces].T
    rho = a + hit["u"][valid] * (b - a) + hit["v"][valid] * (c - a)
    # Match the neutral underside of the catamaran's canopy in ships.hlsl.
    banks, height, length = room
    if len(banks) == 1:
        overhead = (enamel[faces] & (n[:, 1] < -.99) & (abs(p[:, 1] - height[1]) < .001) &
                    (abs(p[:, 0]) <= banks[0][1]) & (p[:, 2] >= length[0]) & (p[:, 2] <= length[1]))
        rho[overhead] = .73
    return valid, p, n, rho


def direct(scene, lamps, p, n):
    light = np.zeros(len(p), dtype="f")
    for centre, aim, intensity, outer, inner, reach in lamps:
        # Match Ships::light and Quench's inverse-square, range and cone falloff.
        ids = np.flatnonzero(abs(p[:, 2] - centre[2]) < reach)
        if not len(ids):
            continue
        d = centre - p[ids]
        d2 = np.maximum(dot(d, d), .0001)
        cosine = dot(n[ids], d)
        keep = (d2 < reach ** 2) & (cosine > 0)
        ids, d, d2 = ids[keep], d[keep], d2[keep]
        distance = np.sqrt(d2)
        direction = d / distance[:, None]
        cone = np.clip((-np.einsum("ij,j->i", direction, aim) - outer) / (inner - outer), 0, 1)
        lit = cone > 0
        if not np.any(lit):
            continue
        # Offset both ends away from the receiver and from the lamp's own lens.
        ray = direction[lit]
        start = p[ids[lit]] + ray * .001
        clear = scene.run(start, ray, query="DISTANCE") >= distance[lit] - .002
        window = 1 - (d2 / reach ** 2) ** 2
        e = intensity * (cone * window) ** 2 * cosine[keep] / (d2 * distance)
        light[ids[lit]] += e[lit] * clear
    return light / np.pi


def indirect(room, field, p, n):
    """Interpolate the first bounce on the lit side of each surface, as in saloonLight."""
    banks, height, length = room
    size = np.array([32 // len(banks), 16, 128], dtype="i")
    q = p + .075 * n
    light = np.zeros(len(p), dtype="f")
    for bank, width in enumerate(banks):
        low, high = np.array([width, height, length], dtype="f").T
        ids = np.flatnonzero(np.all((q >= low) & (q <= high), axis=1))
        # Clamp before adding the bank offset so light cannot cross the partition.
        coord = np.clip((q[ids] - low) / (high - low) * size - .5, 0, size - 1)
        cell = np.minimum(coord.astype("i"), size - 2)
        fx, fy, fz = (coord - cell).astype("f").T
        x, y, z = cell.T
        base = (z * 16 + y) * 32 + x + bank * size[0]
        lobes = np.zeros((len(ids), 6), dtype="f")
        for dz, wz in ((0, 1 - fz), (512, fz)):
            for dy, wy in ((0, 1 - fy), (32, fy)):
                a = base + dy + dz
                lobes += (wy * wz)[:, None] * (field[a] * (1 - fx[:, None]) + field[a + 1] * fx[:, None])
        normal = n[ids]
        light[ids] = dot(normal ** 2, np.where(normal >= 0, lobes[:, :3], lobes[:, 3:]))
    return light


def gather(room, mesh, points, samples, lighting=None):
    # Equal-area Fibonacci directions. Project the same rays onto all six
    # hemispheres, multiplying by 4 pi / samples for solid angle and dividing by pi.
    i = np.arange(samples)
    y = (i + .5) * (2 / samples) - 1
    r = np.sqrt(1 - y * y)
    angle = i * (np.pi * (3 - np.sqrt(5)))
    sphere = np.column_stack((r * np.cos(angle), y, r * np.sin(angle))).astype("f")
    weights = np.maximum(np.column_stack((sphere, -sphere)), 0) * (4 / samples)
    field = np.empty((len(points), 6), dtype="f")
    chunk = max(1, 131072 // samples)
    for begin in range(0, len(points), chunk):
        batch = points[begin:begin + chunk]
        origins = np.repeat(batch, samples, axis=0)
        valid, p, n, rho = surfaces(room, *mesh, origins, np.tile(sphere, (len(batch), 1)))
        if lighting is None:
            # Through the smoke glazing to the sky above and the bay below. Glass
            # transmission and the relative luminance of the water are estimates.
            radiance = np.tile(np.where(y > 0, .79, .235).astype("f"), len(batch))
            radiance[valid] = 0.
        else:
            radiance = np.zeros(len(origins), dtype="f")
            radiance[valid] = lighting(p, n) * rho
        field[begin:begin + len(batch)] = radiance.reshape(-1, samples) @ weights
    return field


def filter_field(room, field):
    # Suppress angular sampling noise on broad surfaces. A binomial filter
    # spans about 20 cm horizontally and 10 cm vertically. Pad each room
    # separately so no sample reaches across the ferry's service core.
    banks, _, length = room
    width = 32 // len(banks)
    volume = field.reshape(128, 16, len(banks), width, 6)
    pitch = (length[1] - length[0]) / 128
    for axis, passes in ((0, round(2 * (.20 / pitch) ** 2)), (1, 1), (3, 2)):
        rows = volume.swapaxes(0, axis)
        for _ in range(passes):
            extended = np.concatenate((rows[:1], rows, rows[-1:]))
            rows[:] = .25 * (extended[:-2] + 2 * rows + extended[2:])
    return field


def bake(name, room, lamps, switch, mesh, sky, samples, check):
    # Restrict the field to fittings inside the room. A liner also has outside passageways
    # on this circuit. The festoon has no local beam.
    banks, (floor, ceiling), (fore, aft) = room
    lamps = list(downlights([l for l in lamps if floor <= l[1] <= ceiling and fore <= l[2] <= aft and
                            any(x0 <= l[0] <= x1 for x0, x1 in banks)], switch))
    if not lamps:
        raise ValueError(f"No {switch} lamps on {name}")
    points = probes(*room)
    first = gather(room, mesh, points, samples, lambda p, n: direct(mesh[0], lamps, p, n))
    if not np.all(np.isfinite(first)) or not np.any(first > 0):
        raise ValueError(f"No reflected light from {switch} on {name}. Check the lamp positions against the diffusers.")
    second = gather(room, mesh, points, 128, lambda p, n: indirect(room, first, p, n))
    field = filter_field(room, first + second)
    blocks = [field[:, :3], field[:, 3:]]
    if sky:
        visible = gather(room, mesh, points, samples)
        reflected = gather(room, mesh, points, 128, lambda p, n: indirect(room, visible, p, n))
        again = gather(room, mesh, points, 128, lambda p, n: indirect(room, reflected, p, n))
        daylight = filter_field(room, visible + reflected + again)
        blocks.extend((daylight[:, :3], daylight[:, 3:]))
        print(f"{name}: daylight {visible.mean():.4f} + {reflected.mean():.4f} + {again.mean():.4f}, "
              f"peak {daylight.max():.4f}", flush=True)
    atlas = np.concatenate(blocks).reshape(-1, 512, 3)
    output = ASSETS / "materials/marine" / f"traffic-{name}.png"
    encoded = np.rint(255 * np.sqrt(np.clip(atlas / 2, 0, 1))).astype("u1")
    if check:
        with Image.open(output) as stored:
            off = np.abs(encoded.astype("i2") - np.asarray(stored).astype("i2"))
            if off.max() > 2:
                raise ValueError(f"{output} needs a fresh bake: {off.max()} of 255, {off.mean():.3f} on average")
    else:
        Image.fromarray(encoded).save(output)
    print(f"{name}: {len(lamps)} lights, mean {first.mean():.4f} + {second.mean():.4f} "
          f"= {field.mean():.4f}, peak {field.max():.4f}", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--samples", type=int, default=512)
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--ship", choices=rooms().keys(), help="Bake the rooms shared by this sister and her family.")
    args = parser.parse_args()
    if args.samples < 1:
        parser.error("--samples must be positive")
    for sister, (fields, lamps, parts) in rooms().items():
        if args.ship is None or sister == args.ship:
            mesh = ship(parts)
            for name, room, switch, sky in fields:
                bake(name, room, lamps[switch], switch, mesh, sky, args.samples, args.check)
            del mesh
