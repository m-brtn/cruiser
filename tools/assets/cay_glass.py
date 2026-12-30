#!/usr/bin/env python3
"""Writes src/sections/CayGlassTable.inc: where the glass of the Cay 172 lies, for the water that runs on it.

The panes are cut out of the exported model in rows of points, in whole millimetres and in the frame of the cabin
(PilotHead::cabin): x to starboard, y up from the keels, z to the tail. src/sections/CayGlass.h unrolls them. The
unit test cay_glass compares the result with the game's models at every level.

python3 -B tools/assets/cay_glass.py [--check]
"""
import json
import math
from pathlib import Path
import struct
import sys

root = Path(__file__).resolve().parents[2]
source = root / 'assets_src/aircraft/Cay172Flight.glb'
target = root / 'src/sections/CayGlassTable.inc'


def triangles(name):
    raw = source.read_bytes()
    size = struct.unpack_from('<I', raw, 12)[0]
    doc, data = json.loads(raw[20:20 + size]), raw[28 + size:]

    def read(index):
        a = doc['accessors'][index]
        view = doc['bufferViews'][a['bufferView']]
        kind, n = {5123: ('H', 1), 5125: ('I', 1), 5126: ('f', 3)}[a['componentType']]
        step = view.get('byteStride', struct.calcsize(kind) * n)
        at = view.get('byteOffset', 0) + a.get('byteOffset', 0)
        return [struct.unpack_from(f'<{n}{kind}', data, at + i * step) for i in range(a['count'])]

    out = []
    for node in doc['nodes']:
        if node.get('name') != name:
            continue
        off = node.get('translation', (0, 0, 0))
        for part in doc['meshes'][node['mesh']]['primitives']:
            if doc['materials'][part['material']]['name'] != '07 | Sea glass':
                continue
            points = [(-p[0] - off[0], p[1] + off[1], -p[2] - off[2]) for p in read(part['attributes']['POSITION'])]
            refs = [i for i, in read(part['indices'])]
            out += [tuple(points[i] for i in refs[k:k + 3]) for k in range(0, len(refs), 3)]
    return out


def cut(faces, height, order):
    """The line on which `height` is 0, as points sorted by `order`."""
    found = []
    for face in faces:
        h = [height(p) for p in face]
        for i in range(3):
            a, b, u, v = face[i], face[(i + 1) % 3], h[i], h[(i + 1) % 3]
            if (u < 0) != (v < 0):
                t = u / (u - v)
                found.append(tuple(p + (q - p) * t for p, q in zip(a, b)))
    found.sort(key=order)
    line = [found[0]]
    for p in found:
        if math.dist(p, line[-1]) > 2e-4:
            line.append(p)
    return line


def spaced(line, count, bend=0.):
    """`count` points along a line, closer together where it turns: a radian counts as `bend` metres."""
    marks = [0.]
    for i in range(1, len(line)):
        turn = 0.
        for k in (i - 1, i):
            if 0 < k < len(line) - 1:
                a = [q - p for p, q in zip(line[k - 1], line[k])]
                b = [q - p for p, q in zip(line[k], line[k + 1])]
                c = sum(x * y for x, y in zip(a, b)) / math.hypot(*a) / math.hypot(*b)
                turn += .5 * math.acos(max(-1., min(1., c)))
        marks.append(marks[-1] + math.dist(line[i - 1], line[i]) + bend * turn)
    out, k = [], 0
    for i in range(count):
        at = marks[-1] * i / (count - 1)
        while k < len(line) - 2 and marks[k + 1] < at:
            k += 1
        t = min(1., (at - marks[k]) / (marks[k + 1] - marks[k]))
        out.append(tuple(p + (q - p) * t for p, q in zip(line[k], line[k + 1])))
    return out


def panes():
    round_ = lambda p: math.atan2(p[0], p[1] - 1.55)
    # To starboard from the middle line, from the lower edge of the screen to its upper one.
    front = [f for f in triangles('Windscreen')]
    rows = []
    for s in (0, .25, .5, .75, 1):
        z = -1.2765 + s * (1.2765 - .6805)
        rows.append(spaced([p for p in cut(front, lambda p: p[2] - z, round_) if p[0] > -1e-4], 14, .30))
    yield 'screen', 14, rows
    rear = [f for f in triangles('Rear screen')]
    rows = []
    for s in (1, .95, .87, .75, .5, .25, .13, 0):
        lean = .103 * (1 - s)
        z = .9500 + s * (1.4595 - .9500)
        rows.append(spaced([p for p in cut(rear, lambda p: p[2] - z - lean * (2.3315 - p[1]), round_) if p[0] > -1e-4], 10, .30))
    yield 'rear', 10, rows
    # To starboard, from the lower edge to the upper one, from the tail forward. The columns crowd where the outline turns.
    for name, ahead, shares in (
            ('front', True, (.998, .985, .95, .8, .5, .2, .075, .045, .02, .004)),
            ('quarter', False, (.998, .985, .96, .9, .78, .6, .3, .08, .03, .004))):
        door = [f for f in triangles('Door windows R') if (sum(p[2] for p in f) / 3 < .3) == ahead]
        low, high = min(p[2] for f in door for p in f), max(p[2] for f in door for p in f)
        columns = [spaced(cut(door, lambda p: p[2] - low - s * (high - low), lambda p: p[1]), 4) for s in shares]
        yield name, len(shares), [[c[y] for c in columns] for y in range(4)]
    lens = [f for f in triangles('Roof lenses') if f[0][0] > 0]
    low, high = min(p[2] for f in lens for p in f), max(p[2] for f in lens for p in f)
    rows = []
    for s in (.99, .93, .8, .5, .2, .07, .01):
        z = low + s * (high - low)
        rows.append(spaced(cut(lens, lambda p: p[2] - z, lambda p: p[0]), 5))
    yield 'lens', 5, rows


def written():
    text = ['// Written by tools/assets/cay_glass.py from Cay172Flight.glb. Millimetres.\n']
    for name, wide, rows in panes():
        text.append(f'static constexpr std::array<Point, {wide * len(rows)}> {name}{{{{\n')
        for row in rows:
            line = '   '
            for p in row:
                item = ' {' + ', '.join(str(round(1e3 * v)) for v in p) + '},'
                if len(line) + len(item) > 120:
                    text.append(line + '\n')
                    line = '   '
                line += item
            text.append(line + '\n')
        text.append('}};\n')
    return ''.join(text)


new = written()
if '--check' in sys.argv:
    if target.read_text() != new:
        sys.exit(f'{target.name} does not match the model: run tools/assets/cay_glass.py')
    print('The table matches the model.')
else:
    target.write_text(new)
    print(f'{target.relative_to(root)}: {new.count("{") - 11} points')
