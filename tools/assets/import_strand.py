"""Mirror Strand Key directly from the Saltwind pack. No mesh processing."""
import argparse
from pathlib import Path
import sys

game = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser()
parser.add_argument('--check', action='store_true')
parser.add_argument('--library', type=Path, default=game.parent/'saltmarsh'/'Library')
args = parser.parse_args()
sys.path.insert(0, str(args.library))
from serve import glb

target = game/'assets_src'/'strand'
files = {'placement.txt': (args.library/'packs/strand/placement.txt').read_bytes()}
for key in ['strand-key', 'strand-grass', 'strand-daisies', 'strand-branch']:
    for level in ([0, 3] if key in ['strand-grass', 'strand-daisies'] else [0]):
        files[f'{key}-lod{level}.glb'] = glb(key, level)
for name, data in files.items():
    path = target/name
    if args.check:
        if path.read_bytes() != data:
            sys.exit(f'Update {name} from Saltwind')
    else:
        target.mkdir(exist_ok=True)
        path.write_bytes(data)
print('Verified' if args.check else 'Copied', len(files), 'Strand Key files')
