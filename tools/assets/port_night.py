"""Bake the steady lamps of the port into one field of light.

From the game root run
    uv run --python 3.12 --with embreex --with numpy --with scipy --with pillow python -B tools/assets/port_night.py assets_src/port [--check]

The folder holds the plan (port.txt), its lamps (port-lights.txt) and the exported models, named like the folder itself.
import_port.py calls this after every export that has lamps. The result is port.light. src/sections/PortNight.h reads it and describes the format,
shaders/PortNight.hlsli lights the finishes of the port with it.

The field knows six irradiances for every point near a surface, one for each way that a face can look, and how yellow the light is.
They are worked out on the faces of the models themselves, each lamp with the beam of Saltwind's Library/port_lights.py and a shadow
ray, and then fitted to a grid of one metre as the shader will read it. So no value comes from inside a wall, and none leaks through
one: the two sides of a wall look two ways. What the faces give back falls on the others once.

The file also says what falls on the land around, and which lamps the game lights itself: the small ones while the eye is near, for
their highlights and shadows, and for boats, ships and the sea each mast as one light that looks out over the edge of the quay.
"""

import argparse
import io
import json
import struct
import time
import zlib
from concurrent.futures import ProcessPoolExecutor
from multiprocessing import get_context
from pathlib import Path

import numpy as np
from embreex.mesh_construction import TriangleMesh
from embreex.rtcore_scene import EmbreeScene
from PIL import Image
from scipy import ndimage
from scipy.sparse import csr_matrix
from scipy.sparse.csgraph import connected_components

ASSETS = Path(__file__).resolve().parents[2] / "assets_src"
LUMA = np.array((.2126, .7152, .0722))
AXES = np.array(((1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1)), "f")

VERSION = 2 # of the calculation: count up when it changes

# What the shader and the game read the same way (PortNight.h).
OFFSET = .3            # metres from a face to the place where it asks for its light
BASE, STEP = .2, 1.3   # metres over the water of the lowest layer, and up to the next one
LAYERS = 14
TILE = 16              # cells of a metre on a side
MOST = 400.            # lux at 255
LEAST = .05            # lux, what a single lamp has to bring to count
COOL, SODIUM = (c / (c @ LUMA) for c in (np.array((.69, .86, 1.)), np.array((1., .47, .13))))
MAGIC = b"LIGHTS03"
STEPS = np.array((255,) * 6 + (31,) * 2, "f") # of the irradiances, and of the two shares, which nobody sees as finely
DENSITY = 6.           # samples on a square metre of the models
SEEN, MISSED = .02, .01 # by how much a light has to change for an eye, and how much beyond that a column of tiles may (seen)

# The lamps that the game lights itself, estimates all of them. Below LOW metres over the water a lamp is a small one. What hangs
# higher and has HIGH lumens belongs to a mast or a crane.
LOW, HIGH = 12.5, 10000.
NEAR, MOST_NEAR = 60., 16 # metres from the eye at the most, and how many of the small lamps may burn at a time
SEA_REACH, SEA_LUX = 150., 4. # a mast lights the water and what floats on it so many metres far, and no farther than it brings so many lux
IMAGES = 26               # lamps with a mirror image in the water


def layer(y):
    """Number of a height: a step at the bottom is 1.3 m, from the seventh on 2.6, then 5.2 and 10.4."""
    t = (y - BASE) / STEP
    return np.clip(np.minimum(np.minimum(t, 3 + t / 2), np.minimum(6 + t / 4, 9 + t / 8)), 0, LAYERS - 1)


def height(k):
    """Of a layer."""
    return BASE + STEP * np.maximum(np.maximum(k, 2. * (k - 3)), np.maximum(4. * (k - 6), 8. * (k - 9)))


# ------------------------------------------------------------------- the models
def glb(path):
    raw = path.read_bytes()
    size, = struct.unpack_from("<I", raw, 12)
    return json.loads(raw[20:20 + size]), memoryview(raw)[28 + size:]


def column(gltf, body, number):
    entry = gltf["accessors"][number]
    view = gltf["bufferViews"][entry["bufferView"]]
    wide = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}[entry["type"]]
    kind = np.dtype({5121: "u1", 5123: "<u2", 5125: "<u4", 5126: "<f4"}[entry["componentType"]])
    out = np.ndarray((entry["count"], wide), kind, body, view.get("byteOffset", 0) + entry.get("byteOffset", 0),
                     (view.get("byteStride", kind.itemsize * wide), kind.itemsize))
    return out / np.iinfo(kind).max if entry.get("normalized") else out


class Colours:
    """Mean colour of a finish, linear."""

    def __init__(self):
        self.seen = {}

    def __call__(self, gltf, body, folder, material):
        pbr = material.get("pbrMetallicRoughness", {})
        tone = np.array(pbr.get("baseColorFactor", (1, 1, 1, 1))[:3])
        if "baseColorTexture" not in pbr:
            return tone
        image = gltf["images"][gltf["textures"][pbr["baseColorTexture"]["index"]]["source"]]
        if "uri" in image:
            key, source = folder / image["uri"], folder / image["uri"]
        else:
            view = gltf["bufferViews"][image["bufferView"]]
            data = bytes(body[view["byteOffset"]:view["byteOffset"] + view["byteLength"]])
            key, source = hash(data), io.BytesIO(data)
        if key not in self.seen:
            picture = Image.open(source)
            picture.draft("RGB", (128, 128))
            texels = np.asarray(picture.convert("RGBA").resize((64, 64), Image.Resampling.BOX)) / 255.
            share = texels[..., 3:]
            linear = np.where(texels[..., :3] <= .04045, texels[..., :3] / 12.92, ((texels[..., :3] + .055) / 1.055) ** 2.4)
            self.seen[key] = (linear * share).sum((0, 1)) / max(share.sum(), 1e-6)
        return tone * self.seen[key]


def turned(points, at, angle, pitch):
    """As Site::draw: the angle turns X to the land, a pitch lowers the front."""
    a, p = np.radians((angle, pitch))
    x, y, z = np.moveaxis(points, -1, 0)
    y, z = np.cos(p) * y - np.sin(p) * z, np.sin(p) * y + np.cos(p) * z
    return np.stack((at[0] + np.cos(a) * x + np.sin(a) * z, at[1] + y, at[2] - np.sin(a) * x + np.cos(a) * z), -1).astype("f")


def plan_of(folder):
    """The rows of the plan. What a ship brings along stands between "call <berth>" and "call -" and gets a star here: it takes the
    light of the field and throws no shadow into it. Its lamps stay lights of the game."""
    rows, star = [], ""
    for line in beside(folder, ".txt").read_text().splitlines():
        if line.strip() and not line.startswith("#"):
            word, *values = line.split()
            if word == "call":
                star = "" if values[0] == "-" else "*"
            rows.append([word + star, *values])
    return rows


def plan_rows(plan, word):
    return [list(map(float, row[1:])) for row in plan if row[0] == word]


class Land:
    """The survey of the bay under the plan."""

    def __init__(self, plan):
        (self.x, self.z, turn), = plan_rows(plan, "site")
        self.c, self.s = np.cos(np.radians(turn)), np.sin(np.radians(turn))
        raw = (ASSETS / "strand/great-bay.survey").read_bytes()
        self.size, self.half, self.west, self.north, self.cell, unit = struct.unpack_from("<iiffff", raw, 8)
        self.heights = np.frombuffer(raw, "<i2", self.size ** 2, 32).reshape(self.size, self.size) * unit

    def world(self, x, z):
        """Frame::world of the plan."""
        return self.x + self.s * z + self.c * x, self.z + self.c * z - self.s * x

    def local(self, x, z):
        return self.turned(x - self.x, z - self.z)

    def turned(self, x, z):
        """A direction of the world in the plan."""
        return self.c * x - self.s * z, self.s * x + self.c * z

    def height(self, x, z):
        """Of places in the world. The samples of the survey lie in the middle of their cells."""
        return ndimage.map_coordinates(self.heights, ((z - self.north) / self.cell - .5, (x - self.west) / self.cell - .5), order=1)


def stand(folder, plan):
    """Every part of the plan at its third level: faces, how much light each gives back, and whether it throws a shadow."""
    models, colours, faces, tones, solid = {}, Colours(), [], [], []
    for row in plan:
        if row[0].rstrip("*") != "part" or row[1].endswith(("-glow", "-flag")):
            continue
        name, values = row[1], list(map(float, row[2:10] + row[13:16]))
        if name not in models:
            file = folder / f"{name}-lod2.glb"
            file = file if file.is_file() else ASSETS / "yard" / file.name
            gltf, body = glb(file)
            models[name] = [], [], []
            for p in (p for mesh in gltf["meshes"] for p in mesh["primitives"]):
                material = gltf["materials"][p["material"]]
                clear = material.get("alphaMode", "OPAQUE")
                # Glass lets the light pass, and a lens stands in the way of its own lamp.
                if clear == "BLEND" or material["name"] in ("Port / Lamp lens", "Port / Flood glass", "Port / Glare"):
                    continue
                corners = column(gltf, body, p["indices"]).reshape(-1, 3)
                tint = column(gltf, body, p["attributes"]["COLOR_0"])[:, :3][corners].mean(1) if "COLOR_0" in p["attributes"] else 1.
                models[name][0].append(column(gltf, body, p["attributes"]["POSITION"])[corners])
                models[name][1].append(np.broadcast_to(tint * colours(gltf, body, file.parent, material), (len(corners), 3)))
                models[name][2].append(np.full(len(corners), clear == "OPAQUE"))
        if not models[name][0]:
            continue
        faces.append(turned(np.concatenate(models[name][0]), values[:3], values[3], values[7]))
        tones.append(np.concatenate(models[name][1]) @ LUMA * (np.array(values[8:11]) @ LUMA if len(values) == 11 else 1.))
        solid.append(np.concatenate(models[name][2]) & (row[0] == "part"))
    return np.concatenate(faces), np.concatenate(tones).astype("f"), np.concatenate(solid)


def spread(faces, density, seed=5):
    """Points on the faces, evenly within each: their face, place and the normal. Small faces get theirs by lot."""
    edge = np.cross(faces[:, 1] - faces[:, 0], faces[:, 2] - faces[:, 0])
    size = np.linalg.norm(edge, axis=1)
    lot = np.random.default_rng(seed)
    count = np.floor(.5 * size * density + lot.random(len(faces))).astype(int)
    face = np.repeat(np.arange(len(faces)), count)
    turn = np.arange(len(face)) - np.repeat(np.cumsum(count) - count, count)
    u, v = (lot.random(len(faces))[face] + turn * .7548776662) % 1, (lot.random(len(faces))[face] + turn * .5698402910) % 1
    over = u + v > 1
    u[over], v[over] = 1 - u[over], 1 - v[over]
    a, b, c = np.moveaxis(faces[face], 1, 0)
    return face, (a + u[:, None] * (b - a) + v[:, None] * (c - a)).astype("f"), (edge[face] / np.maximum(size[face], 1e-9)[:, None]).astype("f")


# ------------------------------------------------------------------- the lamps
class Flood:
    """A row of port-lights.txt. The formula is that of Saltwind's Library/port_lights.py."""

    def __init__(self, values):
        self.at, self.axis = np.array(values[:3]), np.array(values[3:6])
        self.h, self.v, self.lumen = values[6:9]
        self.colour = np.array(values[9:]) / (np.array(values[9:]) @ LUMA)
        # All light of the port lies on one line from cool LED to sodium. Warm white is two thirds of the way.
        line = SODIUM - COOL
        self.warmth = float(np.clip((self.colour - COOL) @ line / (line @ line), 0, 1))
        self.round = not self.axis.any()
        # No row names the size of a head. An estimate: some 0.3 m for the floodlight of a mast, 0.1 m for a lantern.
        self.radius = .06 + .1 * float(np.sqrt(self.lumen / 1e4))
        self.small = 0.
        if self.round:
            self.peak = self.lumen / (4 * np.pi)
            return
        b = self.axis / np.linalg.norm(self.axis)
        r = np.cross((0., 1., 0.), b)
        r = np.array((1., 0., 0.)) if np.linalg.norm(r) < np.sin(np.radians(1)) else r / np.linalg.norm(r)
        self.frame = np.stack((r, np.cross(b, r), b), 1).astype("f")
        t = np.linspace(-np.pi / 2, np.pi / 2, 2881)
        across, up = .5 ** ((np.degrees(t) / self.h) ** 2), .5 ** ((np.degrees(t) / self.v) ** 2) * np.cos(t)
        self.peak = self.lumen / float(np.trapezoid(across, t) * np.trapezoid(up, t))

    def candela(self, away):
        """Along unit vectors that leave the lamp."""
        if self.round:
            return np.full(len(away), self.peak, "f")
        r, u, b = (away @ self.frame).T
        a, e = np.degrees(np.arctan2(r, b)), np.degrees(np.arcsin(np.clip(u, -1, 1)))
        return np.where(b > 0, self.peak * np.exp2(-(a / self.h) ** 2 - (e / self.v) ** 2), 0).astype("f")


def floods(folder):
    """The lamps that burn all night."""
    lamps = []
    for number, line in enumerate(beside(folder, "-lights.txt").read_text().splitlines(), 1):
        if line.strip() and not line.startswith("#"):
            word, *values = line.split()
            if word != "flood" or len(values) != 12:
                raise SystemExit(f"Row {number} of the lamps: flood and twelve numbers are wanted")
            lamps.append(Flood(list(map(float, values))))
    return lamps


def together(lamps, reach):
    """Lamps of which each hangs within reach of another one."""
    if not lamps:
        return []
    at = np.array([lamp.at for lamp in lamps])
    near = np.linalg.norm(at[:, None, (0, 2)] - at[None, :, (0, 2)], axis=2) < reach
    count, number = connected_components(near)
    return [[lamp for lamp, n in zip(lamps, number) if n == k] for k in range(count)]


def mean_of(group, name):
    """Of a place, an axis or a colour, by the strength of the lamps."""
    return np.average([getattr(lamp, name) for lamp in group], 0, [lamp.peak for lamp in group])


def small_lamps(lamps):
    """Rows for the game: the lamps that burn in the scene while the eye is near, when their share of the light leaves the field."""
    rows = []
    for group in together([lamp for lamp in lamps if lamp.at[1] < LOW], 3.2):
        for lamp in group:
            lamp.small = 1.
        peak, axis = sum(lamp.peak for lamp in group), mean_of(group, "axis")
        # The beam of the engine is flat inside and falls to nothing. This one has as much light as the curve of the row.
        half = np.radians(.5 * (mean_of(group, "h") + mean_of(group, "v")))
        rows.append([*mean_of(group, "at"), *(axis / max(np.linalg.norm(axis), 1e-6)), peak, .68 * half, min(1.42 * half, 1.536),
                     float(np.clip(np.sqrt(peak / .6), 6, 26)), 0., .11, 0., 0., mean_of(group, "warmth")])
    at = np.array([row[:3] for row in rows])
    between = np.linalg.norm(at[:, None] - at[None], axis=2)
    reach = next((r for r in np.arange(NEAR, 20, -1.) if (between < r).sum(1).max() <= MOST_NEAR), 20.)
    for row in rows:
        row[10] = reach
    return rows, reach


def over_the_edge(plan, land, at):
    """From a mast to the next ship: where the paving ends on the way, the run of its edge and the way over it. None if that is far."""
    best = None
    for row in plan:
        if row[0] != "berth" or row[6] == "boat":
            continue
        x, z, bearing, length = map(float, row[2:6])
        along = np.array(land.turned(np.sin(np.radians(bearing)), -np.cos(np.radians(bearing)))) # a bearing on the compass
        off = np.array((x, z)) - at[[0, 2]]
        way = off - np.clip(off @ along, -.5 * length, .5 * length) * along
        if best is None or np.linalg.norm(way) < np.linalg.norm(best):
            best = way
    if best is None or np.linalg.norm(best) > 80:
        return None
    steps = at[[0, 2]] + np.linspace(0, 1, 400)[:, None] * best
    last = None
    for x, z, half_x, half_z, angle, deck in plan_rows(plan, "wharf"):
        c, s = np.cos(np.radians(angle)), np.sin(np.radians(angle))
        frame = np.array(((c, -s), (s, c)))
        inside = np.abs((steps - (x, z)) @ frame.T) <= (half_x, half_z)
        if (on := np.flatnonzero(inside.all(1))).size and (last is None or on[-1] > last[0]):
            side = 0 if on[-1] + 1 < 400 and not inside[on[-1] + 1, 0] else 1 # of the rectangle, where the way leaves it
            last = on[-1], frame[1 - side], deck
    if last is None:
        return None
    step, run, deck = last
    return np.array((steps[step, 0], deck, steps[step, 1])), np.array((run[0], 0, run[1])), best / np.linalg.norm(best)


def sea_lamps(plan, lamps, land, scene):
    """Rows for the game: each mast and crane as one light for what floats. Its cone is half of all directions, bounded by the plane
    through the lamps and the edge of the quay, so the deck keeps the light of the field alone. They and the strongest of the small
    lamps have a mirror image in the water, as bright as the sea sees them."""
    turn = np.radians(np.arange(0, 360, 5.))
    flat = np.stack((np.cos(turn), np.zeros_like(turn), np.sin(turn)), 1).astype("f")

    def shown(group):
        """Candela towards the open water, less what stands in the way."""
        total = np.zeros(len(turn))
        for lamp in group:
            sea = land.height(*land.world(lamp.at[0] + 300 * flat[:, 0], lamp.at[2] + 300 * flat[:, 2])) < -1
            clear = scene.run((lamp.at + 5 * lamp.radius * flat).astype("f"), flat, np.full(len(flat), 600, "f"), query="OCCLUDED") != 0
            # Glass and housing send a few per cent of the light where the beam does not go.
            total += (lamp.candela(flat - np.array((0, .03, 0), "f")) + .03 * lamp.peak) * clear * sea
        return float(np.sort(total)[-len(turn) // 4:].mean())

    rows = []
    for group in together([lamp for lamp in lamps if lamp.at[1] > LOW and lamp.lumen > HIGH], 12):
        at, warmth = mean_of(group, "at"), mean_of(group, "warmth")
        row = [*at, 0, 0, 0, 1., 0, 0, 1., 2600., .8, shown(group), 3000., warmth]
        if (edge := over_the_edge(plan, land, at)) is not None:
            place, run, out = edge
            normal = np.cross(run, place - at)
            normal *= np.sign(normal @ (out[0], .1, out[1])) / np.linalg.norm(normal)
            # The mean of its beams on the water and on the side of a ship. Each metre of its reach costs the renderer time.
            reach = float(np.clip(5 * np.hypot(*(place - at)[[0, 2]]), 60, SEA_REACH))
            first = np.hypot(*(place - at)[[0, 2]]) + 3
            ways = np.array([(d * (out[0] * np.cos(a) - out[1] * np.sin(a)), y - at[1], d * (out[1] * np.cos(a) + out[0] * np.sin(a)))
                             for a in np.radians(np.arange(-45, 46, 15)) for d in np.geomspace(first, reach, 8) for y in (0, 8)], "f")
            ways /= np.linalg.norm(ways, axis=1)[:, None]
            candela = float(sum(lamp.candela(ways) for lamp in group).mean())
            reach = min(reach, float(np.sqrt(candela / SEA_LUX)))
            if reach > 1.5 * np.linalg.norm(place - at):
                row[3:10] = *normal, candela, np.radians(88.2), np.radians(90), reach
        rows.append(row)
    # A lantern has a hundredth of the candela of a mast, but a streak that one sees beside it. By eye.
    low = [(200 * np.sqrt(shown(group)), group) for group in together([lamp for lamp in lamps if lamp.at[1] < LOW], 3.2)]
    for candela, group in sorted(low, key=lambda entry: -entry[0])[:max(IMAGES - len(rows), 0)]:
        rows.append([*mean_of(group, "at"), 0, 0, 0, 1., 0, 0, 1., 1300., .3, candela, 1500., mean_of(group, "warmth")])
    return rows


def shine(scene, lamps, points, normals, seed=11):
    """Light from the lamps on points of the faces: six ways of looking, the warm part of it and the part of the small lamps."""
    cube, warm, small = np.zeros((len(points), 6), "f"), np.zeros(len(points), "f"), np.zeros(len(points), "f")
    lot = np.random.default_rng(seed)
    order = np.argsort(points[:, 0], kind="stable")
    ranks = points[order, 0]
    for lamp in lamps:
        reach = float(np.sqrt(lamp.peak / LEAST))
        mine = order[np.searchsorted(ranks, lamp.at[0] - reach):np.searchsorted(ranks, lamp.at[0] + reach)]
        # Every point looks at a place of its own on the head, so the edge of a shadow is as soft as the head is wide.
        ways = lamp.at.astype("f") - points[mine]
        far2 = np.einsum("ij,ij->i", ways, ways)
        near = np.flatnonzero((far2 < reach * reach) & (np.einsum("ij,ij->i", ways, normals[mine]) > 0))
        mine, ways, far = mine[near], ways[near], np.sqrt(far2[near])
        ways /= far[:, None]
        light = lamp.candela(-ways) / np.maximum(far, .3) ** 2
        near = np.flatnonzero(light > LEAST)
        if not len(near):
            continue
        mine, ways, far, light = mine[near], ways[near], far[near], light[near]
        aim = ways * far[:, None] + lamp.radius * .7 * np.clip(lot.normal(size=ways.shape).astype("f"), -1.6, 1.6)
        size = np.linalg.norm(aim, axis=1)
        aim /= size[:, None]
        # The housing of a lamp may not shade it: the ray ends ahead of it.
        clear = scene.run(points[mine] + .03 * normals[mine], aim, np.maximum(size - 4 * lamp.radius, .05), query="OCCLUDED") != 0
        mine, ways, light = mine[clear], ways[clear], light[clear]
        for k in range(3):
            cube[mine, 2 * k] += light * np.maximum(ways[:, k], 0)
            cube[mine, 2 * k + 1] += light * np.maximum(-ways[:, k], 0)
        warm[mine] += light * lamp.warmth
        small[mine] += light * lamp.small
    return cube, warm, small


def facing(cube, normals):
    """Light on a face, as the shader has it: exact for one lamp, whichever way the face looks."""
    plus, minus = cube[:, ::2], cube[:, 1::2]
    return np.maximum(((plus - minus) * normals).sum(1), 0) + (normals ** 2 * np.minimum(plus, minus)).sum(1)


# ------------------------------------------------------------------- the grid
class Grid:
    """Cells of a metre that the faces near them fill. What a face reads is one linear row over eight of their corners."""

    def __init__(self, points, normals):
        place = points + OFFSET * normals
        self.low = np.floor(place[:, (0, 2)].min(0) / TILE - .01).astype(int) * TILE
        self.tiles = np.ceil((place[:, (0, 2)].max(0) - self.low) / TILE + .01).astype(int)
        self.shape = (LAYERS, *(self.tiles[::-1] * TILE + 1))
        self.rows = self.read(place)
        facing = np.maximum(normals @ AXES.T, 0) ** 2 + .03 # of a sample, for each of the six ways
        self.weight = facing.astype("f")

    def read(self, place):
        """Weights of the corners round places, as the texture unit takes them."""
        x, z = place[:, 0] - self.low[0], place[:, 2] - self.low[1]
        k = layer(place[:, 1])
        x0, z0, k0 = (np.minimum(np.floor(v), most - 2).astype(np.int64) for v, most in ((x, self.shape[2]), (z, self.shape[1]), (k, self.shape[0])))
        fx, fz, fk = x - x0, z - z0, k - k0
        nodes, shares = [], []
        for dk in (0, 1):
            for dz in (0, 1):
                for dx in (0, 1):
                    nodes.append(((k0 + dk) * self.shape[1] + z0 + dz) * self.shape[2] + x0 + dx)
                    shares.append((fk if dk else 1 - fk) * (fz if dz else 1 - fz) * (fx if dx else 1 - fx))
        shares = np.stack(shares, 1).astype("f").reshape(-1)
        return csr_matrix((shares, np.stack(nodes, 1).reshape(-1), np.arange(0, 8 * len(place) + 1, 8)), (len(place), int(np.prod(self.shape))))

    def used(self):
        """The corners that count, and the rows over them alone."""
        nodes, short = np.unique(self.rows.indices, return_inverse=True)
        rows = csr_matrix((self.rows.data, short.reshape(-1).astype(np.int32), self.rows.indptr), (self.rows.shape[0], len(nodes)))
        return nodes, rows, rows.T.tocsr()


def mean(up, weight, values):
    """What the samples round each corner say on average, and how much they weigh."""
    total = up @ weight
    return (up @ (weight * values)) / np.maximum(total, 1e-6), total


def fit(rows, up, weight, values, turns=14, hold=.04):
    """Corners from which the texture unit reads the values again as well as it can (conjugate gradients). `hold` keeps each corner near
    the mean of its samples: where few of them lie, a free fit would swing."""
    start, total = mean(up, weight, values)
    hold = hold * np.maximum(total, 1e-3)
    x = start.copy()
    r = up @ (weight * (values - rows @ x))
    d, size = r.copy(), float(r @ r)
    for _ in range(turns):
        if size < 1e-9:
            break
        along = up @ (weight * (rows @ d)) + hold * d
        step = size / float(d @ along)
        x += step * d
        r -= step * along
        size, before = float(r @ r), size
        d = r + size / before * d
    return np.clip(x, 0, 1), total


# ------------------------------------------------------------------- the work
STAGE = {}


def beside(folder, ending):
    """A file of the place: port.txt, port-lights.txt, port.light."""
    return folder / (folder.resolve().name + ending)


def inputs(folder):
    """Fingerprint of all that decides the field but the map, whose hills only catch a little of the light."""
    rows = [row for row in beside(folder, ".txt").read_text().splitlines() if row.startswith(("site", "part", "call", "wharf", "berth"))]
    names = sorted({row.split()[1] for row in rows if row.startswith("part")})
    sum32 = zlib.crc32("\n".join(rows).encode(), VERSION)
    for file in (beside(folder, "-lights.txt"), *(f for n in names if (f := folder / f"{n}-lod2.glb").is_file())):
        sum32 = zlib.crc32(file.read_bytes(), sum32)
    return sum32


def rise(folder):
    """Models, lamps and samples: the same in every process."""
    plan = plan_of(folder)
    faces, tones, solid = stand(folder, plan)
    scene = EmbreeScene()
    TriangleMesh(scene, faces[solid].astype("f"))
    _, points, normals = spread(faces, DENSITY)
    lamps = floods(folder)
    STAGE.update(plan=plan, scene=scene, tones=tones[solid], points=points, normals=normals, lamps=lamps, small=small_lamps(lamps))


def shone(share):
    """The light of every third lamp."""
    return shine(STAGE["scene"], STAGE["lamps"][share::3], STAGE["points"], STAGE["normals"], 11 + share)


def returned(task):
    """What the other faces give back: rays over the half space of every sixth sample, each of which finds a lit face or nothing."""
    share, low, shape, corners, rays = task
    points, normals = STAGE["points"][share::18], STAGE["normals"][share::18]
    lot = np.random.default_rng(50 + share)
    cube, warm = np.zeros((len(points), 6), "f"), np.zeros(len(points), "f")
    turn, lift = lot.random(len(points)), lot.random(len(points))
    for k in range(rays):
        up, a = 1 - 2 * ((k + lift) / rays), 2 * np.pi * (turn + k * .61803399)
        ring = np.sqrt(np.maximum(1 - up * up, 0))
        ways = np.stack((ring * np.cos(a), up, ring * np.sin(a)), 1).astype("f")
        ways *= np.where(np.einsum("ij,ij->i", ways, normals) < 0, -1, 1).astype("f")[:, None]
        hit = STAGE["scene"].run(points + .03 * normals, ways, np.full(len(points), 90, "f"), query="INTERSECT", output=1)
        seen = np.flatnonzero(hit["primID"] >= 0)
        face = hit["primID"][seen]
        out = hit["Ng"][seen]
        out = out / np.maximum(np.linalg.norm(out, axis=1), 1e-9)[:, None]
        out *= np.where(np.einsum("ij,ij->i", out, ways[seen]) > 0, -1, 1)[:, None]
        place = points[seen] + hit["tfar"][seen][:, None] * ways[seen] + OFFSET * out
        x, z = (np.rint(place[:, i] - low[j]).astype(int) for i, j in ((0, 0), (2, 1)))
        level = np.rint(layer(place[:, 1])).astype(int)
        fits = (x >= 0) & (x < shape[2]) & (z >= 0) & (z < shape[1])
        seen, face, out = seen[fits], face[fits], out[fits]
        light, hue = corners
        number = light["place"][(level[fits] * shape[1] + z[fits]) * shape[2] + x[fits]]
        glow = facing(light["cube"][number], out) * STAGE["tones"][face] * 2 / rays
        cube[seen] += np.repeat(glow[:, None], 6, 1) * np.maximum(ways[seen] @ AXES.T, 0)
        warm[seen] += glow * hue[number]
    return cube, warm


def blurred(values, weight, reach, close=1e-4):
    """Mean over the neighbours in a layer, and how much they weigh."""
    size = (0, reach, reach)
    total = ndimage.gaussian_filter(weight, size, truncate=2.5)
    return ndimage.gaussian_filter(values * weight, size, truncate=2.5) / np.maximum(total, close), total


def field(pool, say):
    """Six coded irradiances, the warm share and the share of the small lamps at every corner of the grid."""
    points, normals = STAGE["points"], STAGE["normals"]
    grid = Grid(points, normals)
    nodes, rows, up = grid.used()
    cube, warm, small = (sum(part) for part in zip(*pool.map(shone, range(3))))
    say(f"{len(points)} samples under {len(STAGE['lamps'])} lamps")

    # Once more from the faces. Their light is what the lamps alone have left at the next corner.
    light = np.stack([mean(up, grid.weight[:, i], cube[:, i])[0] for i in range(6)], 1)
    strength = np.linalg.norm(cube[:, ::2] + cube[:, 1::2], axis=1) + 1e-3 # of one lamp: its light on a face that looks at it
    hue = np.clip((up @ warm) / np.maximum(up @ strength, 1e-6), 0, 1)
    place = np.zeros(int(np.prod(grid.shape)), np.int32)
    place[nodes] = np.arange(len(nodes))
    tasks = [(share, grid.low, grid.shape, (dict(cube=light, place=place), hue), 32) for share in range(3)]
    some = np.concatenate([np.arange(len(points))[share::18] for share in range(3)])
    back, backwarm = (np.concatenate(part) for part in zip(*pool.map(returned, tasks)))
    short = rows[some]
    thin = short.T.tocsr()
    dense = np.zeros((2, *grid.shape), "f").reshape(2, -1)
    for i in range(7):
        weight = grid.weight[some, i] if i < 6 else np.full(len(some), 1, "f")
        value, total = mean(thin, weight, back[:, i] if i < 6 else backwarm)
        dense[:, nodes] = value, total
        value, _ = blurred(dense[0].reshape(grid.shape), dense[1].reshape(grid.shape), 1.3)
        value = rows @ value.reshape(-1)[nodes].astype("f")
        if i < 6:
            cube[:, i] += value
        else:
            warm += value
    say(f"bounce, {100 * facing(back, normals[some]).mean() / facing(cube, normals).mean():.0f} per cent of the light")

    # What the texture unit has to hold so that every face reads its own light again.
    out = np.zeros((8, int(np.prod(grid.shape))), "f")
    known = np.zeros(out.shape, "f")
    for i in range(6):
        out[i, nodes], known[i, nodes] = fit(rows, up, grid.weight[:, i], np.cbrt(np.minimum(cube[:, i], MOST) / MOST))
    strength = np.linalg.norm(cube[:, ::2] + cube[:, 1::2], axis=1) + 1e-3 # of one lamp: its light on a face that looks at it
    for i, part in ((6, warm), (7, small)):
        out[i, nodes], known[i, nodes] = mean(up, strength, np.clip(part / strength, 0, 1))
    # The other levels of a model lie a little beside this one and may ask a corner that no sample reached.
    out, known = out.reshape(8, *grid.shape), known.reshape(8, *grid.shape)
    for i in range(8):
        for reach in (.6, 1.1):
            wider, total = blurred(out[i], known[i], reach)
            bare = (known[i] <= 0) & (total > 1e-3)
            out[i][bare], known[i][bare] = wider[bare], total[bare]
    return grid, np.rint(out * STEPS[:, None, None, None]).astype(np.uint8)


def seen(lux):
    """Of a light, as far as an eye tells it from another: beside the moon a tenth of a lux is nothing."""
    return np.cbrt((lux + .3) / MOST)


def nearest(have):
    """The layer that serves each layer of a column: itself, or the nearest one that there is, of two the lower (PortNight::parse)."""
    at = np.where(have, np.arange(LAYERS)[:, None, None], -1)
    near = at.copy()
    for off in range(1, LAYERS):
        for down in (off, -off):
            other = np.full_like(at, -1)
            other[max(down, 0):LAYERS + min(down, 0)] = at[max(-down, 0):LAYERS - max(down, 0)]
            near = np.where(near < 0, other, near)
    return near


def tiles(grid, codes):
    """Numbers of the tiles that the game gets, and their corners.

    A tile costs as much room for the rung of one ladder as for the paving. Where a layer has none the game takes the nearest of the
    column, so those go that hardly a face misses: two in five, and the light changes on one square metre in six hundred.
    """
    some = slice(None, None, 4)
    normals, place = STAGE["normals"][some], STAGE["points"][some] + OFFSET * STAGE["normals"][some]
    place[:, (0, 2)] += np.random.default_rng(7).uniform(-.4, .4, (len(place), 2)) # the other levels of a model lie a little beside this one
    at = layer(place[:, 1]), place[:, 2] - grid.low[1], place[:, 0] - grid.low[0]
    k, z, x = whole = [np.clip(v.astype(int), 0, most - 2) for v, most in zip(at, grid.shape)]
    part = [np.clip(v - w, 0, 1) for v, w in zip(at, whole)]
    row, column = z // TILE, x // TILE

    def read(have):
        near, cube = nearest(have), np.zeros((len(k), 6), "f")
        for dk in (0, 1):
            level = near[k + dk, row, column]
            for dz, dx in ((0, 0), (0, 1), (1, 0), (1, 1)):
                share = abs(1 - dk - part[0]) * abs(1 - dz - part[1]) * abs(1 - dx - part[2]) * (level >= 0)
                cube += share[:, None] * codes[:6, level, z + dz, x + dx].T / 255
        return seen(facing(MOST * cube ** 3, normals))

    have = np.zeros((LAYERS, *grid.tiles[::-1]), bool)
    for level in (k, k + (part[0] > .001)):
        have[level, row, column] = True
    full = read(have)
    for level in (*range(LAYERS - 1, -1, -2), *range(LAYERS - 2, -1, -2)):
        less = have.copy()
        less[level] = False
        off = np.maximum(abs(read(less) - full) - SEEN, 0) ** 2 * (some.step / DENSITY) # square metres
        have[level] &= np.bincount(row * have.shape[2] + column, off, have[0].size).reshape(have[0].shape) > MISSED
    numbers = np.argwhere(have)
    return numbers, np.stack([codes[:, k, z * TILE:z * TILE + TILE + 1, x * TILE:x * TILE + TILE + 1] for k, z, x in numbers])


def squeeze(planes):
    """Bytes of pictures: each value less what its neighbours lead to expect, in Rice's code with a parameter for every row."""
    planes = planes.reshape(-1, *planes.shape[-2:]).astype(np.int16)
    a, b, c = np.zeros_like(planes), np.zeros_like(planes), np.zeros_like(planes)
    a[:, :, 1:], b[:, 1:], c[:, 1:, 1:] = planes[:, :, :-1], planes[:, :-1], planes[:, :-1, :-1]
    a[:, :, 0], b[:, 0], c[:, 1:, 0], c[:, 0] = b[:, :, 0], a[:, 0], b[:, 1:, 0], a[:, 0]
    guess = np.where(c >= np.maximum(a, b), np.minimum(a, b), np.where(c <= np.minimum(a, b), np.maximum(a, b), a + b - c))
    off = ((planes - guess + 128) & 255) - 128
    off = np.where(off < 0, -2 * off - 1, 2 * off).reshape(-1, planes.shape[-1])
    cost = np.stack([np.where(off >> k < 15, (off >> k) + 1 + k, 23).sum(1) for k in range(8)], 1)
    k = cost.argmin(1)[:, None]
    ones = np.minimum(off >> k, 15)
    tail = np.where(ones < 15, k, 8)                                   # bits behind the ones
    bits = np.where(ones < 15, off & ((1 << k) - 1), off)
    # Every row: 3 bits of k, then for each value its ones, a zero unless there are 15, and the tail.
    code = np.concatenate((k, ((1 << ones) - 1) << (tail + (ones < 15)) | bits), 1).reshape(-1)
    long = np.concatenate((np.full_like(k, 3), ones + (ones < 15) + tail), 1).reshape(-1)
    last = np.repeat(np.cumsum(long), long)
    return np.packbits((np.repeat(code, long) >> (last - 1 - np.arange(len(last)))) & 1).tobytes()


def soil(land):
    """Light on the land round the port and on what grows there, on the map of the plants: 8 m to a texel, in the world."""
    at = np.array([lamp.at for lamp in STAGE["lamps"]])
    x, z = land.world(at[:, 0], at[:, 2])
    wide = 2 * land.cell
    low = np.floor((np.array((x.min() - land.west, z.min() - land.north)) - 260) / wide).astype(int)
    size = np.ceil((np.array((x.max() - land.west, z.max() - land.north)) + 260) / wide).astype(int) - low
    points, normals = STAGE["points"], STAGE["normals"]
    flat = (normals[:, 1] > .9) & (points[:, 1] < 60)
    # The game raises the ground beside a paving to the paving (SiteGround).
    fine = 2
    cell = wide / fine
    paved = np.full(size[::-1] * fine, -99.)
    px, pz = land.world(points[flat, 0], points[flat, 2])
    at = [np.clip(((v - edge) / cell - k * fine).astype(int), 0, n * fine - 1) for v, edge, k, n in ((pz, land.north, low[1], size[1]), (px, land.west, low[0], size[0]))]
    np.maximum.at(paved, tuple(at), points[flat, 1])
    lowest = ndimage.minimum_filter(np.where(paved > -50, paved, 99.), 3) # not the roofs
    paved = np.where(lowest < 90, lowest, -99.)
    away, near = ndimage.distance_transform_edt(paved < -50, return_indices=True)
    z, x = np.mgrid[:size[1] * fine, :size[0] * fine] + .5
    x, z = land.west + wide * low[0] + cell * x, land.north + wide * low[1] + cell * z
    top = np.maximum(np.maximum(land.height(x, z), paved[tuple(near)] - .25 * cell * away), 0)
    rise, run = np.gradient(ndimage.gaussian_filter(top, 1.), cell)
    up = np.stack((-run, np.ones_like(top), -rise), -1)
    up = (up / np.linalg.norm(up, axis=-1)[..., None]).reshape(-1, 3)
    (x, z), (run, rise) = land.local(x, z), (land.c * up[:, 0] - land.s * up[:, 2], land.s * up[:, 0] + land.c * up[:, 2])
    up = np.stack((run, up[:, 1], rise), 1).astype("f")
    lot = np.random.default_rng(3)
    total = np.zeros(len(up))
    for turn in range(4):
        spot = np.stack((x, top + .7, z), -1).reshape(-1, 3) + np.array((cell, 0, cell)) * (lot.random((len(up), 3)) - .5)
        # Blades, bushes and crowns stand up in the light that the ground gets at a slant.
        cube = shine(STAGE["scene"], STAGE["lamps"], spot.astype("f"), up, 90 + turn)[0]
        total += (.6 * facing(cube, up) + .4 * np.linalg.norm(cube[:, (0, 4)] - cube[:, (1, 5)], axis=1)) / 4
    total = total.reshape(size[1], fine, size[0], fine).mean((1, 3))
    # Nothing ends with an edge of its own.
    z, x = np.mgrid[:size[1], :size[0]]
    total *= np.clip(np.minimum(np.minimum(x, size[0] - 1 - x), np.minimum(z, size[1] - 1 - z)) / 6, 0, 1)
    return low, np.rint(np.cbrt(np.minimum(total, MOST) / MOST) * 255).astype(np.uint8)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("folder", type=Path, help="holds port.txt, port-lights.txt and the models")
    parser.add_argument("--check", action="store_true", help="tell whether the installed field belongs to these files, and change nothing")
    args = parser.parse_args()
    began = time.monotonic()

    def say(text):
        print(f"{time.monotonic() - began:5.1f} s  {text}", flush=True)

    file, print32 = beside(args.folder, ".light"), inputs(args.folder)
    if args.check:
        if not file.is_file() or struct.unpack_from("<8sI", file.read_bytes()) != (MAGIC, print32):
            raise SystemExit(f"{file} belongs to another plan, other lamps or other models. Run tools/assets/port_night.py")
        print("The light of the port belongs to its plan, lamps and models")
        return
    rise(args.folder)
    at = np.array([lamp.at for lamp in STAGE["lamps"]])
    if alone := [row[:3] for row in plan_rows(STAGE["plan"], "lamp") if np.linalg.norm(at - row[:3], axis=1).min() > 3.2]:
        raise SystemExit(f"{len(alone)} lamp rows of the plan have no flood row, and the game leaves them out where a field lies: {alone[:4]}")
    with ProcessPoolExecutor(3, get_context("spawn"), initializer=rise, initargs=(args.folder,)) as pool:
        grid, codes = field(pool, say)
    numbers, corners = tiles(grid, codes)
    land = Land(STAGE["plan"])
    low, ground = soil(land)
    body, earth = squeeze(corners), squeeze(ground)
    (small, reach), sea = STAGE["small"], sea_lamps(STAGE["plan"], STAGE["lamps"], land, STAGE["scene"])
    rows = np.array(small + sea, "<f4")
    k, z, x = numbers.T
    data = struct.pack("<8sI6i", MAGIC, print32, *map(int, grid.low), *map(int, grid.tiles), LAYERS, len(numbers))
    data += struct.pack("<4i2Iif", *map(int, low), *ground.shape[::-1], len(body), len(earth), len(rows), reach)
    data += rows.tobytes() + ((k * grid.tiles[1] + z) * grid.tiles[0] + x).astype("<u4").tobytes() + body + earth
    file.write_bytes(data)
    say(f"{len(small)} small lamps within {reach:.0f} m of the eye, {len(sea)} with an image in the water, {sum(row[9] > 1 for row in sea)} over the edge of a quay")
    say(f"{len(numbers)} tiles, {len(numbers) * (TILE + 1) ** 2 * 8 / 2**20:.1f} MB in the game, {len(data) / 2**20:.2f} MB in the file")


if __name__ == "__main__":
    main()
