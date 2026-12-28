"""Mirror Strand Key, Tern Spit and the reef gardens directly from Saltwind."""
import argparse
import json
from pathlib import Path
import sys

game = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser()
parser.add_argument('--check', action='store_true')
parser.add_argument('--library', type=Path, default=game.parent/'saltmarsh'/'Library')
args = parser.parse_args()
sys.path.insert(0, str(args.library))
import serve
from serve import glb


def coral_garden(output, source, selection=None):
    # Preserve the individual catalog IDs across the cooker's material batching,
    # sharing images across all four supplied meshes, just like the groves pack.
    pack = args.library/'packs'/source
    index = json.loads((pack/'index.json').read_text())
    members = []
    for asset in json.loads((pack/'catalog.json').read_text()):
        key = asset['id']
        if selection and key != selection:
            continue
        part, = index['meshes'][key]
        material = index['materials'][part['material']]
        if asset['origin'] != [0, 0, 0] or len(part['lods']) != 4 or not all(part['lods']):
            sys.exit(f'Incomplete Saltwind coral model {key}')
        for lod, geometry in enumerate(part['lods']):
            name = f'{key}/lod{lod}'
            index['meshes'][name] = [dict(material=len(index['materials']), lods=[geometry])]
            index['materials'].append(dict(material, name=name))
            members.append(name)
    if not members:
        sys.exit(f'Missing Saltwind reef {output}')
    serve.items[output] = dict(title=output, source=source, origin=[0, 0, 0], members=members)
    serve.archives[output] = (pack, index)
    return glb(output, 0)

target = game/'assets_src'/'strand'
files = {'placement.txt': (args.library/'packs/strand/placement.txt').read_bytes(),
         'corals.glb': coral_garden('corals', 'corals'),
         'reef-lagoon.glb': coral_garden('reef-lagoon', 'coral-spurs', 'reef-lagoon'),
         'reef-lip.glb': coral_garden('reef-lip', 'coral-spurs', 'reef-lip'),
         'lagoon-garden.txt': (args.library/'packs/corals/lagoon.txt').read_bytes(),
         'tern-garden.txt': (args.library/'packs/tern-spit/garden.txt').read_bytes(),
         'trial-ledge.txt': (args.library/'packs/tern-spit/trial-ledge.txt').read_bytes(),
         'tern-spit.txt': (args.library/'packs/tern-spit/planting.txt').read_bytes(),
         'tern-spit-lod0.glb': glb('tern-spit', 0)}
for key in ['strand-key', 'strand-grass', 'strand-daisies', 'strand-branch',
            'reef-cleft', 'reef-scarp', 'reef-spur',
            'eelgrass-1', 'eelgrass-2', 'eelgrass-3', 'eelgrass-4']:
    for level in range(1 if key in ("strand-key", "strand-branch") else 4):
        files[f'{key}-lod{level}.glb'] = glb(key, level)
for name, data in files.items():
    path = target/name
    if args.check:
        if not path.is_file() or path.read_bytes() != data:
            sys.exit(f'Update {name} from Saltwind')
    else:
        target.mkdir(exist_ok=True)
        if not path.exists() or path.read_bytes() != data:
            path.write_bytes(data)
print('Verified' if args.check else 'Copied', len(files), 'Saltwind coast files')
