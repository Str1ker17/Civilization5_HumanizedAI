import os
import re
import sys

STAMP = re.compile(r'^\[\d+\.\d+\] ')
LEAD = re.compile(r'^(\d{3}),')


def is_dll_log(name):
    return name.endswith('.csv') or name == 'AStar_GC.log'


def load(path):
    if not os.path.isfile(path):
        return []
    out = []
    with open(path, encoding='utf-8', errors='replace') as f:
        for line in f:
            line = STAMP.sub('', line.rstrip('\r\n'))
            if line.strip():
                out.append(line)
    return out


def turn_column(lines):
    if not lines:
        return None
    head = [x.strip().lower() for x in lines[0].split(',')]
    for i, name in enumerate(head):
        if name in ('turn', 'game turn'):
            return i
    return None


def turn_of(line, col):
    m = LEAD.match(line)
    if m:
        return int(m.group(1))
    p = [x.strip() for x in line.split(',')]
    for i in ([col] if col is not None else []) + [1]:
        if i < len(p) and re.fullmatch(r'-?\d+', p[i]):
            return int(p[i])
    return None


def main():
    if len(sys.argv) < 3:
        print('usage: hostdiff.py REALDIR HOSTDIR [MAXTURN]')
        return 2
    a_dir, b_dir = sys.argv[1], sys.argv[2]
    maxturn = int(sys.argv[3]) if len(sys.argv) > 3 else None
    names = sorted(n for n in set(os.listdir(a_dir)) | set(os.listdir(b_dir)) if is_dll_log(n))
    diffs = []
    same = 0
    for name in names:
        a = load(os.path.join(a_dir, name))
        b = load(os.path.join(b_dir, name))
        col = turn_column(a) if a else turn_column(b)
        if maxturn is not None:
            a = [x for x in a if (turn_of(x, col) is None or turn_of(x, col) <= maxturn)]
            b = [x for x in b if (turn_of(x, col) is None or turn_of(x, col) <= maxturn)]
        n = min(len(a), len(b))
        d = next((i for i in range(n) if a[i] != b[i]), None)
        if d is None and len(a) == len(b):
            same += 1
            continue
        if d is None:
            d = n
        la = a[d] if d < len(a) else '<end of file>'
        lb = b[d] if d < len(b) else '<end of file>'
        ta = turn_of(la, col) if d < len(a) else None
        tb = turn_of(lb, col) if d < len(b) else None
        t = min(x for x in (ta, tb, 10 ** 6) if x is not None)
        diffs.append((t, name, d + 1, len(a), len(b), la, lb))
    if not diffs:
        print('identical: %d DLL logs' % same)
        return 0
    diffs.sort()
    t, name, line, na, nb, la, lb = diffs[0]
    print('FIRST DIFF turn %s in %s line %d' % (t if t < 10 ** 6 else '?', name, line))
    print('  real: %s' % la[:200])
    print('  host: %s' % lb[:200])
    print('%d of %d DLL logs differ:' % (len(diffs), len(diffs) + same))
    for t, name, line, na, nb, la, lb in diffs:
        print('  %-34s turn %-4s line %-6d (lines real %d host %d)' % (name, t if t < 10 ** 6 else '?', line, na, nb))
    return 1


if __name__ == '__main__':
    sys.exit(main())
