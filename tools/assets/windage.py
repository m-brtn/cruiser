#!/usr/bin/env python3
"""Measures how much of each boat stands in the wind, for the table in src/sections/HullWind.h.

It takes the outline of the exported model above the design waterline, from abeam and from ahead, on a grid of 2 cm:
rails and rigging count with their own width, and what stands behind something else counts once. The sails of the
Sloop 22 and the Tiki 26 are left out, since BoatDynamics gives them their own wind.

python3 -B tools/assets/windage.py [--check]     (needs numpy)
"""
import json
from pathlib import Path
import re
import struct
import sys

import numpy as np

root = Path(__file__).resolve().parents[2]
vessels = root / 'assets_src/vessels'
header = root / 'src/sections/HullWind.h'
STEP = .02  # m

# Per boat the members and where each one's origin lies in the frame of the game: x starboard, y up from the design
# waterline, z aft. A member may stand there more than once. The places repeat CockpitWater.h, Rib.h, Bowrider.h and
# FleetBoat.h.
squall, angler, wing = (0, -.560415, -.777732), (0, -.914, .449702), (0, -.731, 4.807)
sport, jet, tiki, sloop = (0, -1.04, .227551), (0, -.34, 0), (0, -.40, 0), (0, -1.52, .3221)
gale, thunder, launch = (0, -1.30, 0), (0, -.58, 0), (0, -.385, .019442)
engines = [(x, -.810719, 4.010895) for x in (-.335, .335)]
boats = {
    'squall': [('squall-33-*', [squall]), ('saltwind-400-*', engines)],
    'angler': [('angler*', [angler], 'angler-drive', 'angler-prop'),
               ('angler-drive', [(x, *wing[1:]) for x in (-.625, .625)])],
    'pilot': [('pilot-boat*', [gale])],
    'jet': [('jet-190-*', [jet])],
    'spark': [('spark-*', [(0, -.24, 0)])],
    'thunder': [('thunder-*', [thunder])],
    'sloop': [('sloop-22*', [sloop], 'sloop-22-main', 'sloop-22-jib', 'sloop-22-mount', 'sloop-22-drive',
               'sloop-22-prop')],
    'tiki': [('tiki-*', [tiki], 'tiki-main', 'tiki-jib', 'tiki-mount', 'tiki-drive', 'tiki-prop')],
    'bowrider': [('bowrider-*', [launch], 'bowrider-drive', 'bowrider-prop', 'bowrider-mount', 'bowrider-tilt',
                  'bowrider-harness'), ('bowrider-drive', [(0, -.737, 3.375716)])],
    'sport': [('sport-cruiser*', [sport])],
}


def triangles(path):
    raw = path.read_bytes()
    size = struct.unpack_from('<I', raw, 12)[0]
    doc, data = json.loads(raw[20:20 + size]), raw[28 + size:]

    def read(index):
        a = doc['accessors'][index]
        view = doc['bufferViews'][a['bufferView']]
        kind = np.dtype({5121: 'u1', 5123: '<u2', 5125: '<u4', 5126: '<f4'}[a['componentType']])
        n = {'SCALAR': 1, 'VEC3': 3}[a['type']]
        step = view.get('byteStride', kind.itemsize * n)
        at = view.get('byteOffset', 0) + a.get('byteOffset', 0)
        return np.ndarray((a['count'], n), kind, data, at, (step, kind.itemsize)).copy()

    def place(node):
        if 'matrix' in node:
            return np.array(node['matrix'], float).reshape(4, 4).T
        x, y, z, w = node.get('rotation', (0, 0, 0, 1))
        m = np.eye(4)
        m[:3, :3] = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                              [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                              [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]) * node.get(
                                  'scale', (1, 1, 1))
        m[:3, 3] = node.get('translation', (0, 0, 0))
        return m

    out = []

    def walk(index, above):
        node = doc['nodes'][index]
        at = above @ place(node)
        if 'mesh' in node:
            for part in doc['meshes'][node['mesh']]['primitives']:
                v = read(part['attributes']['POSITION']).astype(float)
                if 'skin' not in node:
                    v = v @ at[:3, :3].T + at[:3, 3]
                out.append(v[read(part['indices']).reshape(-1, 3).astype(int)])
        for child in node.get('children', []):
            walk(child, at)

    for index in doc['scenes'][doc.get('scene', 0)]['nodes']:
        walk(index, np.eye(4))
    return np.concatenate(out)


def outline(tris):
    """Fills triangles (n, 3, 2) of an upright plane. Returns area, middle and the ends along x, all above y = 0."""
    lo = np.array([tris[..., 0].min() - STEP, 0.])
    cells = np.ceil((tris.reshape(-1, 2).max(0) - lo) / STEP).astype(int) + 2
    grid = np.zeros(cells, bool)
    t = (tris - lo) / STEP
    first = np.floor(t.min(1)).astype(int)
    span = (np.ceil(t.max(1)).astype(int) - first).max(1) + 1
    for size in 2 ** np.arange(1, 13):
        some = np.flatnonzero((span <= size) & (span > size // 2))
        for start in range(0, len(some), max(1, 4_000_000 // int(size * size))):
            pick = some[start:start + max(1, 4_000_000 // int(size * size))]
            q = np.stack(np.meshgrid(np.arange(size), np.arange(size), indexing='ij'), -1).reshape(-1, 2)
            p = first[pick][:, None] + q[None]
            a, b, c = (t[pick][:, None, i] for i in range(3))
            side = lambda u, v: (v[..., 0] - u[..., 0]) * (p[..., 1] + .5 - u[..., 1]) - (v[..., 1] - u[..., 1]) * (
                p[..., 0] + .5 - u[..., 0])
            s = np.stack([side(a, b), side(b, c), side(c, a)])
            hit = ((s >= 0).all(0) | (s <= 0).all(0)) & (p >= 0).all(-1) & (p < cells).all(-1)
            grid[tuple(p[hit].T)] = True
    x, y = np.nonzero(grid)
    return len(x) * STEP**2, lo + (np.array([x.mean(), y.mean()]) + .5) * STEP, (lo[0] + x.min() * STEP,
                                                                                 lo[0] + (x.max() + 1) * STEP)


def measure(tris):
    side, middle, (bow, stern) = outline(tris[..., [2, 1]])
    front, _, _ = outline(tris[..., [0, 1]])
    # Side and front (m2), length (m), how far the middle of the side lies aft of the body's origin and above the water.
    return side, front, stern - bow, *middle


def boat(name):
    out = []
    for pattern, places, *without in boats[name]:
        for path in sorted(vessels.glob(pattern + '-lod1.glb')):
            if path.name.removesuffix('-lod1.glb') in without:
                continue
            t = triangles(path)
            out += [t + np.array(at) for at in places]
    return np.concatenate(out)


def main():
    text, wrong = header.read_text() if header.exists() else '', 0
    for name in boats:
        got = measure(boat(name))
        row = '{' + ', '.join(f'{v:.2f}f' for v in got) + '}'
        print(f'{name:9s} {row}')
        if '--check' not in sys.argv:
            continue
        found = re.search(rf'\b{name}\{{([^}}]*)\}}', text)
        have = [float(v.strip().rstrip('f')) for v in found[1].split(',')] if found else []
        if len(have) != len(got) or any(abs(a - b) > max(.05, .02 * abs(b)) for a, b in zip(have, got)):
            wrong += 1
            print(f'  {header.name} has {have or "no such row"}')
    sys.exit(wrong > 0)


if __name__ == '__main__':
    main()
