import json, os, re, sys, glob
from collections import defaultdict
from multiprocessing import Pool

R = os.environ.get('RUNS') or os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', 'runs')
ME = 1


def snap_ranges(path):
    p = json.load(open(path))
    s = p['snapshot']
    W, wrap = s['width'], s.get('wrapx', 0)
    out = []
    for c in s['cities']:
        best = c['range']
        if os.environ.get('ZONE') == 'units':
            for u in s['units']:
                if u['owner'] == c['owner'] and u.get('ranged') and u.get('range'):
                    d = hexdist((u['x'], u['y']), (c['x'], c['y']), W, wrap)
                    if d <= 1:
                        best = max(best, d + u['range'])
        out.append((c['x'], c['y'], c['owner'], best))
    return p['game'], s['turn'], out


def hexdist(a, b, W, wrap):
    x1, y1 = a
    x2, y2 = b
    if wrap:
        d = x2 - x1
        if d > W / 2:
            x2 -= W
        elif d < -W / 2:
            x2 += W
    hx1, hx2 = x1 - (y1 >> 1), x2 - (y2 >> 1)
    dx, dy = hx2 - hx1, y2 - y1
    return abs(dx) + abs(dy) if (dx >= 0) == (dy >= 0) else max(abs(dx), abs(dy))


def campaigns(d):
    out = []
    cur = None
    if not os.path.exists(os.path.join(d, 'HumanizedWarLog.csv')):
        return out
    for l in open(os.path.join(d, 'HumanizedWarLog.csv'), encoding='utf-8', errors='replace'):
        m = re.match(r'^(\d+), 1, war, campaign (\w+), (.*)$', l)
        if not m:
            continue
        t, kind, rest = int(m.group(1)), m.group(2), m.group(3)
        if kind == 'launched':
            xy = re.search(r' at (\d+):(\d+) ', rest)
            cur = {'start': t, 'target': (int(xy.group(1)), int(xy.group(2))), 'events': [(t, 1, (int(xy.group(1)), int(xy.group(2))))], 'end': None, 'won': False}
            out.append(cur)
        elif cur is None or cur['end'] is not None:
            continue
        elif kind == 'stage':
            cur['events'].append((t, 2, None))
        elif kind == 'assault':
            cur['events'].append((t, 3, None))
        elif kind == 'regroup':
            cur['events'].append((t, 2, None))
            cur['regroups'] = cur.get('regroups', 0) + 1
        elif kind == 'retarget':
            xy = re.search(r' at (\d+):(\d+) ', rest)
            cur['events'].append((t, None, (int(xy.group(1)), int(xy.group(2)))))
        elif kind in ('won', 'ended'):
            cur['end'] = t
            cur['won'] = kind == 'won'
    return out


def timeline(c, last):
    stage, target = 0, None
    by = {}
    ev = sorted(c['events'], key=lambda e: e[0])
    j = 0
    for t in range(c['start'], (c['end'] or last) + 1):
        while j < len(ev) and ev[j][0] <= t:
            if ev[j][1] is not None:
                stage = ev[j][1]
            if ev[j][2] is not None:
                target = ev[j][2]
            j += 1
        by[t] = (stage, target)
    return by


def units(d):
    pos = defaultdict(dict)
    hp_end = defaultdict(dict)
    hp_barb = defaultdict(dict)
    typ = {}
    for l in open(os.path.join(d, 'HumanizedUnitLog.csv'), encoding='utf-8', errors='replace'):
        f = l.split(', ')
        if len(f) < 9 or f[2] != str(ME):
            continue
        if 'combat=1' not in l:
            continue
        t, ph, uid = int(f[0]), f[1], int(f[3])
        hp = int(re.search(r'hp=(\d+)/', l).group(1))
        typ[uid] = f[4]
        if ph == 'end':
            pos[uid][t] = (int(f[6]), int(f[7]))
            hp_end[uid][t] = hp
        elif ph == 'barb':
            hp_barb[uid][t] = hp
    return pos, hp_end, hp_barb, typ


def game(args):
    d, ranges, W, wrap = args
    name = os.path.basename(d)[3:]
    cs = campaigns(d)
    pos, hp_end, hp_barb, typ = units(d)
    last = max((t for u in pos.values() for t in u), default=0)
    res = []
    for c in cs:
        tl = timeline(c, last)
        st = {'game': name, 'start': c['start'], 'won': c['won'], 'regroups': c.get('regroups', 0), 'zone_turns': 0, 'entries': 0, 'lone': 0, 'pair': 0, 'crowd': 0, 'reentries': 0,
              'dmg': [0, 0, 0], 'turns': [0, 0, 0], 'deaths': [0, 0, 0], 'ranges': set(), 'assault_spread': [], 'cal': 0,
              'lone_new': 0, 'lone_new_dmg': 0, 'lone_new_death': 0, 'lone_old': 0, 'lone_old_dmg': 0, 'lone_old_death': 0}
        seen_in = set()
        prev_in = set()
        prev_target = None
        for t in sorted(tl):
            stage, target = tl[t]
            if target is None or stage < 2:
                prev_in = set()
                prev_target = target
                continue
            rr = ranges.get((target[0], target[1], t))
            if rr is None:
                prev_in = set()
                continue
            rng, owner = rr
            if owner == ME:
                prev_in = set()
                continue
            st['ranges'].add(rng)
            if target != prev_target:
                prev_in = set()
                seen_in = set()
            prev_target = target
            inside = set(u for u in pos if t in pos[u] and hexdist(pos[u][t], target, W, wrap) <= rng)
            enter = inside - prev_in
            stay = inside & prev_in
            if enter:
                st['entries'] += len(enter)
                st['reentries'] += len(enter & seen_in)
                k = len(enter) + len(stay)
                for u in enter:
                    if k == 1:
                        st['lone'] += 1
                    elif k == 2:
                        st['pair'] += 1
                    else:
                        st['crowd'] += 1
            seen_in |= inside
            n = len(inside)
            b = 0 if n <= 1 else 1 if n == 2 else 2
            if n:
                st['cal'] += 1
            if n == 1:
                u = next(iter(inside))
                kind = 'lone_new' if u in enter else 'lone_old'
                st[kind] += 1
                if t in hp_barb[u]:
                    st[kind + '_dmg'] += max(0, hp_end[u][t] - hp_barb[u][t])
                elif t < last and max(pos[u]) == t:
                    st[kind + '_death'] += 1
            for u in inside:
                st['zone_turns'] += 1
                st['turns'][b] += 1
                if t in hp_barb[u]:
                    st['dmg'][b] += max(0, hp_end[u][t] - hp_barb[u][t])
                elif t < last and max(pos[u]) == t:
                    st['deaths'][b] += 1
                    st['dmg'][b] += hp_end[u][t]
            prev_in = inside
        for t in sorted(tl):
            if tl[t][0] == 3 and (t - 1 not in tl or tl[t - 1][0] != 3):
                target = tl[t][1]
                rr = ranges.get((target[0], target[1], t))
                if not rr:
                    continue
                rng = rr[0]
                first = {}
                near = [u for u in pos if t in pos[u] and hexdist(pos[u][t], target, W, wrap) <= rng + 3]
                for u in near:
                    for k in range(0, 8):
                        q = pos[u].get(t + k)
                        if q is None:
                            break
                        if hexdist(q, target, W, wrap) <= rng:
                            first[u] = k
                            break
                if len(first) >= 2:
                    st['assault_spread'].append(max(first.values()) - min(first.values()))
        res.append(st)
    return res


def main():
    pref = sys.argv[1] if len(sys.argv) > 1 else 'hunU8'
    snaps = sys.argv[2] if len(sys.argv) > 2 else os.path.expanduser('~/tmp/claude/civ5/tools/cand6-U8')
    files = sorted(glob.glob(os.path.join(snaps, '*.json')))
    with Pool(12) as pool:
        rows = pool.map(snap_ranges, files, chunksize=50)
    raw = defaultdict(list)
    geo = {}
    for g, t, cities in rows:
        for x, y, owner, rng in cities:
            raw[(g, x, y)].append((t, rng, owner))
    dirs = sorted(glob.glob(os.path.join(R, 'h8-' + pref + '-*')))
    jobs = []
    for d in dirs:
        g = os.path.basename(d)[3:]
        one = next((f for f in files if os.path.basename(f).startswith(g + '-')), None)
        if not one:
            continue
        s = json.load(open(one))['snapshot']
        W, wrap = s['width'], s.get('wrapx', 0)
        ranges = {}
        for (gg, x, y), lst in raw.items():
            if gg != g:
                continue
            lst.sort()
            for t in range(0, 201):
                best = min(lst, key=lambda e: abs(e[0] - t))
                if abs(best[0] - t) <= 15:
                    ranges[(x, y, t)] = (best[1], best[2])
        jobs.append((d, ranges, W, wrap))
    with Pool(12) as pool:
        res = [c for r in pool.map(game, jobs) for c in r]
    res = [c for c in res if c['zone_turns']]
    games = len(jobs)
    tot = defaultdict(int)
    for c in res:
        for k in ('zone_turns', 'entries', 'lone', 'pair', 'crowd', 'reentries', 'regroups'):
            tot[k] += c[k]
    dmg = [sum(c['dmg'][i] for c in res) for i in range(3)]
    turns = [sum(c['turns'][i] for c in res) for i in range(3)]
    deaths = [sum(c['deaths'][i] for c in res) for i in range(3)]
    spread = [s for c in res for s in c['assault_spread']]
    print('games', games, 'campaigns with zone time', len(res), 'won', sum(c['won'] for c in res))
    print('city range seen', dict((r, sum(1 for c in res if r in c['ranges'])) for r in (2, 3, 4)))
    print('unit-turns in zone %d (%.1f per campaign), entries %d, re-entries %d (%.0f%%)' % (tot['zone_turns'], tot['zone_turns'] / len(res), tot['entries'], tot['reentries'], 100 * tot['reentries'] / max(1, tot['entries'])))
    print('entry: alone %d (%.0f%%), with one more %d (%.0f%%), with 2+ more %d (%.0f%%)' % (tot['lone'], 100 * tot['lone'] / tot['entries'], tot['pair'], 100 * tot['pair'] / tot['entries'], tot['crowd'], 100 * tot['crowd'] / tot['entries']))
    for i, lab in enumerate(['1 unit in zone', '2 units in zone', '3+ units in zone']):
        print('%-17s unit-turns %5d  enemy-turn dmg %6d (%.1f per unit-turn)  deaths %3d (%.1f%% per unit-turn)' % (lab, turns[i], dmg[i], dmg[i] / max(1, turns[i]), deaths[i], 100 * deaths[i] / max(1, turns[i])))
    print('regroups (assault back to approach) %d in %d campaigns' % (tot['regroups'], len(res)))
    if spread:
        spread.sort()
        print('assault start: turns between first and last unit entering the zone: n %d, median %d, mean %.1f, share >=2 turns %.0f%%' % (len(spread), spread[len(spread) // 2], sum(spread) / len(spread), 100 * sum(1 for s in spread if s >= 2) / len(spread)))
    for k, lab in (('lone_new', 'alone, just entered'), ('lone_old', 'alone, stayed (others left or died)')):
        n = sum(c[k] for c in res)
        print('%-36s unit-turns %4d  dmg %.1f per turn  deaths %.1f%%' % (lab, n, sum(c[k + '_dmg'] for c in res) / max(1, n), 100 * sum(c[k + '_death'] for c in res) / max(1, n)))
    for won in (True, False):
        sub = [c for c in res if c['won'] == won]
        if not sub:
            continue
        e = sum(c['entries'] for c in sub)
        print('%s: campaigns %d, turns with units in zone %.1f, unit-turns %.1f, entries alone %.0f%%, re-entries %.0f%%, regroups %.2f, deaths in zone %.2f per campaign' % ('won ' if won else 'lost', len(sub), sum(c['cal'] for c in sub) / len(sub), sum(c['zone_turns'] for c in sub) / len(sub), 100 * sum(c['lone'] for c in sub) / max(1, e), 100 * sum(c['reentries'] for c in sub) / max(1, e), sum(c['regroups'] for c in sub) / len(sub), sum(sum(c['deaths']) for c in sub) / len(sub)))
    print('per game: unit-turns in zone %.1f, deaths in zone %.2f, enemy-turn dmg in zone %.0f' % (tot['zone_turns'] / games, sum(deaths) / games, sum(dmg) / games))


if __name__ == '__main__':
    main()
