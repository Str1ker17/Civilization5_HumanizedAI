import sys, os, re

strip_ts = re.compile(r'^\[\d+\.\d+\] ')
header = re.compile(r'^(Civ Name,|\d+, Conquest, Spaceship, United Nations,)')

def lines(path):
    if not os.path.isfile(path):
        return None
    out = []
    with open(path, encoding='utf-8', errors='replace') as f:
        for x in f:
            x = strip_ts.sub('', x.rstrip('\r\n'))
            if x and not header.match(x):
                out.append(x)
    return out

def main():
    full, parts = sys.argv[1], sys.argv[2:]
    names = sorted(f for f in os.listdir(full) if f.endswith('.csv'))
    bad = 0
    for f in names:
        a = lines(os.path.join(full, f))
        b = []
        for i, p in enumerate(parts):
            x = lines(os.path.join(p, f))
            if x is None:
                x = []
            b += x
        if a == b:
            print('%-34s same (%d lines)' % (f, len(a)))
            continue
        bad += 1
        d = next((i for i in range(min(len(a), len(b))) if a[i] != b[i]), min(len(a), len(b)))
        print('%-34s DIFF at line %d of %d/%d' % (f, d, len(a), len(b)))
        print('    full : %s' % (a[d][:150] if d < len(a) else '<end>'))
        print('    split: %s' % (b[d][:150] if d < len(b) else '<end>'))
    print('files with differences: %d of %d' % (bad, len(names)))
    return 1 if bad else 0

sys.exit(main())
