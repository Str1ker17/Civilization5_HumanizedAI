import sys, os, struct
sys.path.insert(0, os.path.dirname(__file__))
import c5s, c5head

def parts(path):
    d = open(path, 'rb').read()
    h = c5head.parse(d)
    s = c5s.find_body(d)
    head, comp, body, o = c5s.split(path)
    pre = d[h['pregame_at']:s - 4]
    return d, h, pre, body, comp

a = parts(sys.argv[1]); b = parts(sys.argv[2])
for k in a[1]:
    if a[1][k] != b[1][k]:
        print('header field', k, repr(a[1][k])[:100], '|', repr(b[1][k])[:100])
print('header bytes equal', a[0][:a[1]['pregame_at']] == b[0][:b[1]['pregame_at']])
print('pregame', len(a[2]), len(b[2]), 'equal', a[2] == b[2])
if a[2] != b[2]:
    n = next(i for i in range(min(len(a[2]), len(b[2]))) if a[2][i] != b[2][i]) if any(a[2][i] != b[2][i] for i in range(min(len(a[2]), len(b[2])))) else min(len(a[2]), len(b[2]))
    print('  first pregame diff at', n, a[2][n-16:n+16].hex(), b[2][n-16:n+16].hex())
print('body', len(a[3]), len(b[3]), 'equal', a[3] == b[3])
m = min(len(a[3]), len(b[3]))
diffs = [i for i in range(0, m, 1) if a[3][i] != b[3][i]] if a[3] != b[3] and m < 50000000 else []
if diffs:
    print('  body diffs', len(diffs), 'first', diffs[0], 'last', diffs[-1])
print('compressed', len(a[4]), len(b[4]), 'equal', a[4] == b[4])
