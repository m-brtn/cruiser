"""Make the game copy of Saltwind from the full-size Blender export on macOS.
Usage: python3 saltmarsh.py input.glb output.glb path/to/reduce.dylib
Compile reduce.cpp with clang++ -O3 -std=c++17 -dynamiclib -I<meshoptimizer/src>
    reduce.cpp <quench-build>/libquench_meshoptimizer.a -o reduce.dylib
"""
import concurrent.futures
import ctypes as c
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

source, dest, lib = map(Path, sys.argv[1:])
assert source.resolve() != dest.resolve()
reduce = c.CDLL(str(lib.resolve())).reduceMesh
reduce.argtypes = [c.c_char_p, c.c_int, c.c_size_t, c.c_char_p, c.c_char_p, c.c_char_p, c.c_size_t,
                   c.c_float, c.c_float, c.c_void_p, c.c_void_p, c.c_void_p, c.c_void_p]
reduce.restype = c.c_size_t
f = source.open('rb')
assert f.read(4) == b'glTF'
f.seek(12)
s = json.loads(f.read(struct.unpack('<II', f.read(8))[0]))
base = f.tell() + 8
views, accessors = s['bufferViews'], s['accessors']
s['bufferViews'], s['accessors'] = [], []
data = bytearray()

def read(i):
    v = views[i]
    assert not v.get('byteStride') and v['buffer'] == 0
    return os.pread(f.fileno(), v['byteLength'], base + v.get('byteOffset', 0))

def raw(a):
    assert not a.get('byteOffset')
    return read(a['bufferView'])

def add(blob, **args):
    data.extend(bytes(-len(data) % 4))
    s['bufferViews'].append(dict(buffer=0, byteOffset=len(data), byteLength=len(blob), **args))
    data.extend(blob)
    return len(s['bufferViews']) - 1

def attr(view, count, kind, offset=0, **extra):
    s['accessors'].append(dict(bufferView=view, count=count, type=kind, byteOffset=offset,
                               componentType=5125 if kind == 'SCALAR' else 5126, **extra))
    return len(s['accessors']) - 1

def simplify(prim, ratio, error):
    pos, norm, uv = [accessors[prim['attributes'][k]] for k in ('POSITION', 'NORMAL', 'TEXCOORD_0')]
    n = pos['count']
    assert all(a['count'] == n and a['componentType'] == 5126 for a in (pos,norm,uv))
    idx = accessors[prim['indices']]
    count = idx['count']
    indices, packed = c.create_string_buffer(4*count), c.create_string_buffer(32*n)
    used, bounds = c.c_size_t(), (c.c_float*6)()
    length = reduce(raw(idx), {5121:8,5123:16,5125:32}[idx['componentType']], count,
                    raw(pos), raw(norm), raw(uv), n, ratio, error, indices, packed, c.byref(used), bounds)
    if length:
        v = add(packed[:32*used.value], byteStride=32, target=34962)
        prim['attributes'] = dict(POSITION=attr(v, used.value, 'VEC3', min=bounds[:3], max=bounds[3:]),
                                  NORMAL=attr(v, used.value, 'VEC3', 12), TEXCOORD_0=attr(v, used.value, 'VEC2', 24))
        prim['indices'] = attr(add(indices[:4*length], target=34963), length, 'SCALAR')
    return length // 3

def texture(pair):
    i,img = pair
    with tempfile.TemporaryDirectory() as td:
        src = Path(td)/'source'
        src.write_bytes(read(img['bufferView']))
        size = 512
        if i in (0,3,4,9,10,12,13,14,15,18,19,21,30,31,33,34): size = 1024
        if i in (10,13,34): size = 2048
        if i >= 36 and i not in (39,46,60,65,68): size = 256
        fmt = 'png' if i in (65,68) else 'jpeg'
        out = Path(td)/('scaled.' + fmt)
        opts = ['-s','formatOptions','92'] if fmt == 'jpeg' else []
        subprocess.run(['sips','-Z',str(size),'-s','format',fmt,*opts,src,'--out',out],
                       check=True, stdout=subprocess.DEVNULL)
        return out.read_bytes(), 'image/'+fmt

assert len(s['meshes']) == 104 and len(s['images']) == 70
with concurrent.futures.ThreadPoolExecutor(4) as pool:
    textures = pool.map(texture, enumerate(s['images']))
    total = 0
    for i,m in enumerate(s['meshes']):
        ratio,error = (0.046,0.016) if i < 15 else (0.035,0.010)
        # Thin painted boards lose their hard bevel normals before losing their outline.
        if i == 3: ratio,error = 0.11,0.004
        if i == 8: ratio,error = 0.062,0.009
        if i >= 97: ratio,error = 0.32,0.005
        amounts = [simplify(p,ratio,error) for p in m['primitives']]
        m['primitives'] = [p for p,t in zip(m['primitives'],amounts) if t]
        assert m['primitives'], m['name']
        total += sum(amounts)
        print(i, sum(amounts), m['name'], flush=True)
    for img,(blob,mime) in zip(s['images'], textures):
        img.update(bufferView=add(blob), mimeType=mime)
for m in s['materials']:
    m.pop('extensions',None)
s.pop('extensionsUsed',None)
s['buffers'] = [dict(byteLength=len(data))]
data.extend(bytes(-len(data)%4))
j = json.dumps(s, separators=(',',':')).encode()
j += b' ' * (-len(j)%4)
with dest.open('wb') as out:
    out.write(struct.pack('<4sIII4s',b'glTF',2,28+len(j)+len(data),len(j),b'JSON'))
    out.write(j)
    out.write(struct.pack('<I4s',len(data),b'BIN\0'))
    out.write(data)
print('Triangles:', total, 'Bytes:',dest.stat().st_size)
