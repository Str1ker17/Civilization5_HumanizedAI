import collections, glob, os, re, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
R = os.path.join(ROOT, 'runs')
CAP = re.compile(r'^(\d+), 1, tactics, capture civilian, (UNIT_\w+) (\d+) from \d+:\d+ to (\d+):(\d+), ')
LEAVE = re.compile(r'^(\d+), 1, tactics, capture leave, (UNIT_\w+) (\d+) from ')


def game(d):
    first, last, pos = {}, {}, {}
    end = 0
    for l in open(d + '/HumanizedUnitLog.csv', encoding='utf-8', errors='replace'):
        p = l.split(', ')
        if len(p) < 8 or p[2] != '1':
            continue
        t = int(p[0]); end = max(end, t)
        if p[4] != 'UNIT_WORKER':
            continue
        uid = p[3]
        if uid not in first:
            first[uid] = (t, int(p[6]), int(p[7]))
        last[uid] = t
    caps, leaves = [], set()
    f = d + '/HumanizedTacticsLog.csv'
    if os.path.exists(f):
        for l in open(f, encoding='utf-8', errors='replace'):
            m = CAP.match(l)
            if m:
                caps.append((int(m.group(1)), m.group(3), int(m.group(4)), int(m.group(5))))
            m = LEAVE.match(l)
            if m:
                leaves.add((int(m.group(1)), m.group(3)))
    lost = [u for u in first if last[u] < end - 1]
    got = []
    used = set()
    for (t, cid, x, y) in caps:
        w = next((u for u, (ft, fx, fy) in first.items() if u not in used and ft in (t, t + 1) and (fx, fy) == (x, y)), None)
        if w:
            used.add(w)
            got.append((t, w, (t, cid) in leaves))
    return len(first), len(lost), got, last, end


def main(pre):
    c = collections.Counter()
    ds = sorted(glob.glob(R + '/h8-%s-*' % pre))
    for d in ds:
        n, lost, got, last, end = game(d)
        c['workers'] += n
        c['lost'] += lost
        c['captures'] += len(got)
        for (t, w, leave) in got:
            k = 'leave' if leave else 'stay'
            c['cap ' + k] += 1
            gone = last[w] < end - 1
            if gone and last[w] - t <= 2:
                c['recaptured in 2 ' + k] += 1
            if gone:
                c['lost later ' + k] += 1
    g = len(ds)
    print('%s games %d | our workers %.2f, lost %.2f per game | captured by us %.2f (stay %.2f, leave %.2f) | lost within 2 turns: stay %d of %d, leave %d of %d | lost by game end: stay %d, leave %d' % (
        pre, g, c['workers'] / g, c['lost'] / g, c['captures'] / g, c['cap stay'] / g, c['cap leave'] / g,
        c['recaptured in 2 stay'], c['cap stay'], c['recaptured in 2 leave'], c['cap leave'], c['lost later stay'], c['lost later leave']))


for pre in sys.argv[1:]:
    main(pre)
