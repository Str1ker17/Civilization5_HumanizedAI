import sys, zlib, struct
sys.path.insert(0, '/projects/personal/civ5_humanized_ai/Headless/tools/puzzles')
import gr2

db = gr2.load(sys.argv[1]).root(raw_arrays=False)
strings = [list(x.values())[0] for x in list(db.values())[0]]
g = gr2.load(sys.argv[2])
seen = set()
for sec in g.secs:
    for o in range(0, len(sec) - 3, 4):
        seen.add(struct.unpack_from('<I', sec, o)[0])
print('strings', len(strings))


def fnv1a(b):
    h = 0x811c9dc5
    for c in b:
        h = ((h ^ c) * 0x01000193) & 0xffffffff
    return h


def djb2(b):
    h = 5381
    for c in b:
        h = (h * 33 + c) & 0xffffffff
    return h


cands = {
    'crc32': lambda s: zlib.crc32(s.encode('latin-1')),
    'crc32low': lambda s: zlib.crc32(s.lower().encode('latin-1')),
    'crc32z': lambda s: zlib.crc32(s.encode('latin-1') + b'\0'),
    'crc32inv': lambda s: zlib.crc32(s.encode('latin-1')) ^ 0xffffffff,
    'fnv1a': lambda s: fnv1a(s.encode('latin-1')),
    'djb2': lambda s: djb2(s.encode('latin-1')),
    'index': None,
}
for name, f in cands.items():
    if f is None:
        continue
    hits = sum(1 for s in strings if f(s) in seen)
    print(name, hits)
