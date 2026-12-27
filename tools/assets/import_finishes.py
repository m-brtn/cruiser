"""Publish Saltwind's shared marine swatches. Run after import_vessels.py."""
import json
from pathlib import Path
import shutil
import struct
import sys

ROOT = Path(__file__).resolve().parents[2]
ASSETS = ROOT / 'assets_src'
LIBRARY = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT.parent / 'saltmarsh' / 'Library'
SURFACES = LIBRARY.parent / 'Detail' / 'Surfaces'
OUTPUT = ASSETS / 'materials' / 'marine'


def slots(path):
    with path.open('rb') as f:
        header = f.read(20)
        size, kind = struct.unpack_from('<I4s', header, 12)
        assert header[:4] == b'glTF' and kind == b'JSON', path
        model = json.loads(f.read(size))
    return {model['materials'][p['material']]['name']
            for mesh in model['meshes'] for p in mesh['primitives'] if 'material' in p}


def publish():
    doc = json.loads((SURFACES / 'Marine' / 'profile.json').read_text())
    assert doc['id'] == 'marine-finishes-4k'
    OUTPUT.mkdir(exist_ok=True)
    maps = {}
    for key, sources in doc['tiles'].items():
        pair = []
        for source in sources:
            if source is None:
                pair.append('-')
                continue
            # Keep the existing direct lookup for Sport Cruiser's two paint islands.
            dst = (OUTPUT.parent if key == 'enamel' else OUTPUT) / Path(source).name.lower().replace(' ', '_')
            if not dst.exists() or dst.read_bytes() != (SURFACES / source).read_bytes():
                shutil.copyfile(SURFACES / source, dst)
            pair.append(dst.relative_to(ASSETS).with_suffix('.ktx2').as_posix())
        maps[key] = ' '.join(pair)
    bindings = []
    unit = doc['outboard']
    doc['boats'][unit['drive']] = {unit['material']: unit['texture']}
    for key in ('spark', 'jet-190', 'sloop-22', 'sloop-22-drive', 'tiki-26', 'tiki-drive', 'thunder',
                unit['drive'], 'angler', 'bowrider', 'bowrider-drive', 'sport-cruiser', 'motor-yacht'):
        catalog = json.loads((LIBRARY / 'packs' / key / 'catalog.json').read_text())
        record = next(entry for entry in catalog if entry['id'] == key)
        # Legacy shell materials are applied at runtime. The raked door
        # keeps its original baked enamel sheet in the catalogue GLB.
        helm = key in ('sport-cruiser', 'motor-yacht')
        assignment = doc['boats'][key]
        if key == 'angler':
            assignment = {**assignment, unit['material']: unit['texture']}
        if helm:
            assignment = {k: v for k, v in assignment.items() if k.startswith('Helm / ') or k == 'Locker / Teak'}
        assigned = set()
        for part in record['members']:
            # The unprinted harness and tilt gear use UV0 for their joints.
            if (helm and part == key) or part in ('angler', 'angler-outboards', 'angler-wing-props', 'angler-harness',
                                                  'angler-tilt'):
                continue
            for lod in range(4):
                glb = Path('vessels') / f'{part}-lod{lod}.glb'
                materials = slots(ASSETS / glb)
                for slot, tile in assignment.items():
                    if slot in materials:
                        model = glb.with_suffix('.qmodel').as_posix()
                        bindings.append(f'{model} "{slot}" {maps[tile]}')
                        assigned.add(slot)
        if assigned != set(assignment):
            raise ValueError(f'Unmatched Saltwind material for {key}')
    # Keep the dock and the boats on the same pair of GPU textures.
    # The yard GLBs still carry the original UVs, tint and relief scale.
    for lod in range(4):
        pier = Path('yard') / f'yard-pier-lod{lod}.glb'
        if 'Yard / Pier boards' not in slots(ASSETS / pier):
            raise ValueError(f'Missing deck finish in {pier}')
        bindings.append(f'{pier.with_suffix(".qmodel").as_posix()} "Yard / Pier boards" {maps["timber"]}')
    (OUTPUT / 'bindings.txt').write_text('\n'.join(sorted(bindings)) + '\n')
    print(len(bindings), 'assignments,', len(maps), 'shared materials')


if __name__ == '__main__':
    publish()
