import sys, os, re
sys.path.insert(0, os.path.dirname(__file__))
import c5s

def sections(line):
    out = []
    for m in re.finditer(r'(\w+)=(\d+)', line):
        out.append((m.group(1), int(m.group(2))))
    return out

def split(body, secs):
    res = {}
    pos = 0
    for name, n in secs:
        res[name] = body[pos:pos + n]
        pos += n
    return res, pos

def main():
    fa, la, fb, lb = sys.argv[1:5]
    ba = c5s.split(fa)[2]; bb = c5s.split(fb)[2]
    sa = sections(la); sb = sections(lb)
    ra, ea = split(ba, sa); rb, eb = split(bb, sb)
    print('A body', len(ba), 'sections end', ea, '| B body', len(bb), 'sections end', eb)
    same = []
    for name, n in sa:
        x = ra[name]; y = rb.get(name, b'')
        if x == y:
            same.append(name)
            continue
        m = min(len(x), len(y))
        d = next((i for i in range(m) if x[i] != y[i]), m)
        print('%-8s A %8d B %8d first diff %8d  A:%s B:%s' % (name, len(x), len(y), d, x[d:d + 12].hex(), y[d:d + 12].hex()))
    print('same:', ' '.join(same))

main()
