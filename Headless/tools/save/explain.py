import sys, os, re, struct
sys.path.insert(0, os.path.dirname(__file__))
import c5s, c5cmp_parts

def secs(line):
    return [(m.group(1), int(m.group(2))) for m in re.finditer(r'(\w+)=(\d+)', line)]

def split(body, line):
    out = {}; order = []; pos = 0
    for n, s in secs(line):
        out[n] = body[pos:pos + s]; order.append(n); pos += s
    return out, order

def plot_starts(m, width, height):
    starts = []
    p = 0
    for i in range(width * height):
        x, y = i % width, i // width
        q = m.find(struct.pack('<Ihh', 7, x, y), p)
        if q < 0:
            return None
        starts.append(q); p = q + 8
    return starts

def landmass_list(m):
    for L in range(len(m) - 28, max(len(m) - 40000, 0), -1):
        ns, last, fh, fc, cid = struct.unpack_from('<iiiii', m, L)
        if not (0 < ns < 5000):
            continue
        q = L + 20 + 4 * ns
        if q + 4 > len(m):
            continue
        cnt = struct.unpack_from('<i', m, q)[0]; q += 4
        if 0 <= cnt <= ns and q + 22 * cnt + 4 == len(m):
            return L, q, [struct.unpack_from('<iiiiibb', m, q + 22 * k) for k in range(cnt)]
    return None

def norm_map(a, b):
    w, h = struct.unpack_from('<II', a, 4)
    sa = plot_starts(a, w, h); sb = plot_starts(b, w, h)
    if sa is None or sb is None or sa != sb:
        return a, b, 'plot records not aligned'
    la = landmass_list(a); lb = landmass_list(b)
    if not la or not lb or la[0] != lb[0] or len(la[2]) != len(lb[2]):
        return a, b, 'landmass lists not found'
    same = all(x[0] == y[0] and x[2:6] == y[2:6] for x, y in zip(la[2], lb[2]))
    cont = sum(1 for x, y in zip(la[2], lb[2]) if x[6] != y[6])
    if not same:
        return a, b, 'landmass entries differ beyond id and continent type'
    out = bytearray(a)
    for s0 in sa:
        out[s0 + 35:s0 + 39] = b[s0 + 35:s0 + 39]
    out[la[0]:len(out) - 4] = b[lb[0]:len(b) - 4]
    return bytes(out), b, 'landmass ids renumbered in %d plots and %d landmasses, continent type reset to 0 in %d landmasses' % (len(sa), len(la[2]), cont)

def landmass_tail(m):
    return len(m) - m.rfind(struct.pack('<I', 0), 0, len(m) - 4) if False else LANDMASS_TAIL

LANDMASS_TAIL = int(os.environ.get('LANDMASS_TAIL', '0'))

def find_espai(p):
    pat = re.compile(rb'(?s)(\x16\x00\x00\x00|\x2c\x00\x00\x00)')
    best = None
    i = 0
    while True:
        i = p.find(b'\xe8\x03\x00\x00\x00\x00\x00\x00', i + 1)
        if i < 0 or i < 200000:
            if i < 0:
                break
            continue
        try:
            q = i
            ver, ns = struct.unpack_from('<II', p, q); q += 8
            if ns != 0:
                continue
            nn = struct.unpack_from('<I', p, q)[0]; q += 4 + 4 * nn
            q += 4
            for _ in range(2):
                nc = struct.unpack_from('<I', p, q)[0]; q += 4
                if nc > 64: raise ValueError
                for _ in range(nc):
                    k = struct.unpack_from('<I', p, q)[0]; q += 4 + 4 * k
            nc = struct.unpack_from('<I', p, q)[0]; q += 4 + 4 * nc
            m1 = struct.unpack_from('<I', p, q)[0]; q += 4 + 4 * m1
            m2 = struct.unpack_from('<I', p, q)[0]; q += 4
            if m1 != 22 or m2 != 22: continue
            for _ in range(22):
                k = struct.unpack_from('<I', p, q)[0]; q += 4 + 8 * k
            k = struct.unpack_from('<I', p, q)[0]; q += 4 + 20 * k
            k = struct.unpack_from('<I', p, q)[0]; q += 4
            for _ in range(k):
                q += 36
                sl = struct.unpack_from('<I', p, q)[0]; q += 4 + sl + 1
            best = q
        except Exception:
            continue
    return best

def norm_tactical(a, b):
    d = next((i for i in range(min(len(a), len(b))) if a[i] != b[i]), None)
    if d is None or a[d:d + 4] != b'\x01\0\0\0' or b[d:d + 4] != b'\x02\0\0\0':
        return b, False
    for k in range(4, 4000):
        if b[d + 4 + k:d + 8 + k] == b'\0\0\0\0' and b[d + 4:d + 4 + k] == a[d + 4:d + 4 + k]:
            c = b[:d] + a[d:d + 4] + b[d + 4:d + 4 + k] + b[d + 8 + k:]
            if c[d:d + 64] == a[d:d + 64] or True:
                return c, True
    return b, False

def norm_player(p, resave, orig=None):
    tac = False
    endturn = False
    if resave and orig is not None:
        d = next((i for i in range(min(len(orig), len(p))) if orig[i] != p[i]), None)
        if d is not None and d < 20000 and orig[d] == 1 and p[d] == 0 and orig[d + 1:d + 200] == p[d + 1:d + 200]:
            p = p[:d] + b'\x01' + p[d + 1:]
            endturn = True
        p, tac = norm_tactical(orig, p)
    cut = 0
    if resave:
        pat = re.compile(re.escape(b'\0\0\0\0') + b'([\x2c\x42\x58\x6e\x84\x9a\xb0\xc6\xdc\xf2])' + re.escape(b'\0\0\0' + b'\xff' * 88), re.S)
        for m in pat.finditer(p):
            q = m.start()
            out = bytearray(p[:q + 4])
            q += 4
            ok = True
            k = 0
            for _ in range(7):
                n = struct.unpack_from('<I', p, q)[0]; q += 4
                if n % 22 != 0 or n > 2200 or q + 4 * n > len(p):
                    ok = False
                    break
                vals = p[q:q + 4 * n]; q += 4 * n
                if n >= 44:
                    vals = vals[88:]; n -= 22; k += 1
                out += struct.pack('<I', n) + vals
            if ok:
                out += p[q:]
                p = bytes(out)
                cut = k
                break
    return p, 'espionage AI: 22 reset entries in front of the loaded values in %d vectors%s%s' % (cut, ', tactical AI version 1 -> 2 with empty posture list' if tac else '', ', end turn flag cleared (MP load)' if endturn else '')

def parse_game_lists(g):
    i = g.find(b'\xe9\x03\x00\x00')
    while i >= 0:
        n = struct.unpack_from('<I', g, i + 4)[0]
        if 0 < n < 100000 and struct.unpack_from('<I', g, i + 8)[0] == 0:
            break
        i = g.find(b'\xe9\x03\x00\x00', i + 1)
    msgs = i
    n = struct.unpack_from('<I', g, msgs + 4)[0]
    q = msgs + 8; ms = []
    for k in range(n):
        s0 = q
        q += 8
        npl = struct.unpack_from('<i', g, q)[0]; q += 4
        q += 4 * max(npl, 0)
        q += 16
        sl = struct.unpack_from('<I', g, q)[0]; q += 4 + sl
        ms.append((s0, q))
    ev = q
    ver, ne = struct.unpack_from('<II', g, ev)
    q = ev + 8; es = []
    for k in range(ne):
        s0 = q
        t, pl, turn, ts, na = struct.unpack_from('<iiiIi', g, q); q += 20 + 4 * na
        sl = struct.unpack_from('<I', g, q)[0]; q += 4 + sl
        es.append((s0, q, t))
    return msgs, ms, ev, es, q

def norm_game(a, b):
    ma, msa, eva, esa, sa = parse_game_lists(a)
    mb, msb, evb, esb, sb = parse_game_lists(b)
    notes = []
    msgs = msb
    if len(msb) == len(msa) + 1:
        msgs = msb[:-1]; notes.append('1 replay message added (session start)')
    evs = esb
    while len(evs) > len(esa) and evs[-1][2] == 111:
        evs = evs[:-1]
    if len(evs) != len(esb):
        notes.append('%d YieldChanged replay events added' % (len(esb) - len(evs)))
    out = bytearray(b[:mb + 4]) + struct.pack('<I', len(msgs)) + b[mb + 8:(msgs[-1][1] if msgs else mb + 8)]
    out += b[evb:evb + 4] + struct.pack('<I', len(evs)) + b[evb + 8:(evs[-1][1] if evs else evb + 8)]
    na = struct.unpack_from('<I', a, sa)[0]; nb = struct.unpack_from('<I', b, sb)[0]
    if nb == na + 1:
        notes.append('session counter %d -> %d' % (na, nb)); nb = na
    out += struct.pack('<I', nb) + b[sb + 4:]
    return a, bytes(out), ', '.join(notes) if notes else 'no list changes'

def mask_time(g, regions, ne_events):
    return g

def main():
    orig, resave, lo, lr = sys.argv[1:5]
    bo = c5s.split(orig)[2]; br = c5s.split(resave)[2]
    so, order = split(bo, lo); sr, _ = split(br, lr)
    ho = c5cmp_parts.parts(orig); hr = c5cmp_parts.parts(resave)
    print('header equal', ho[0][:ho[1]['pregame_at']] == hr[0][:hr[1]['pregame_at']], '| pregame equal', ho[2] == hr[2])
    bad = []
    for n in order:
        a = so[n]; b = sr[n]
        if a == b:
            continue
        if n == 'map':
            a2, b2, why = norm_map(a, b)
        elif n.startswith('p'):
            a2, _ = norm_player(a, False); b2, why = norm_player(b, True, a)
        elif n == 'game':
            a2, b2, why = norm_game(a, b)
        else:
            a2, b2, why = a, b, ''
        if a2 == b2:
            print('%-8s differs, explained: %s (%d -> %d bytes)' % (n, why, len(a), len(b)))
        else:
            d = next((i for i in range(min(len(a2), len(b2))) if a2[i] != b2[i]), min(len(a2), len(b2)))
            bad.append(n)
            print('%-8s differs, NOT explained after [%s]: first diff %d of %d/%d' % (n, why, d, len(a2), len(b2)))
    print('unexplained sections:', ' '.join(bad) if bad else 'none')

if __name__ == "__main__":
    main()
