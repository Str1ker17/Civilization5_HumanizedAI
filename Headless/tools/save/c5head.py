import struct, sys, hashlib
sys.path.insert(0, __import__('os').path.dirname(__file__))
import c5s

class R:
    def __init__(self, d, p=0):
        self.d = d; self.p = p
    def u32(self):
        v = struct.unpack_from('<I', self.d, self.p)[0]; self.p += 4; return v
    def u8(self):
        v = self.d[self.p]; self.p += 1; return v
    def s(self):
        n = self.u32(); v = self.d[self.p:self.p + n]; self.p += n; return v
    def raw(self, n):
        v = self.d[self.p:self.p + n]; self.p += n; return v

def parse(d):
    r = R(d)
    h = {}
    h['magic'] = r.raw(4)
    h['ver'] = r.u32()
    h['gamever'] = r.s(); h['build'] = r.s()
    h['turn'] = r.u32(); h['gametype'] = r.u8()
    for k in ['civ', 'handicap', 'era1', 'era2', 'speed', 'size', 'map']:
        h[k] = r.s()
    n = r.u32(); h['dlc'] = []
    for i in range(n):
        g = r.raw(16); e = r.u32(); nm = r.s(); h['dlc'].append((g.hex(), e, nm))
    n = r.u32(); h['mods'] = []
    for i in range(n):
        mid = r.s(); mv = r.u32(); nm = r.s(); h['mods'].append((mid, mv, nm))
    h['s30'] = r.s(); h['s34'] = r.s(); h['color'] = r.s()
    h['dllguid'] = r.raw(16).hex(); h['dllver'] = r.s(); h['guid2'] = r.raw(16).hex(); h['x60'] = r.u32()
    h['pregame_at'] = r.p
    return h

if __name__ == '__main__':
    for f in sys.argv[1:]:
        d = open(f, 'rb').read()
        h = parse(d)
        dl = hashlib.md5(repr(h['dlc']).encode()).hexdigest()[:8]
        print(f.split('/')[-1][:40], h['ver'], h['gamever'], h['turn'], h['gametype'], h['civ'], h['handicap'], h['era1'], h['era2'], h['speed'], h['size'], h['map'], 'dlc', len(h['dlc']), dl, 'mods', h['mods'], h['s30'], h['s34'], h['color'], h['dllguid'][:8], h['dllver'], h['guid2'][:8], h['x60'], h['pregame_at'])
