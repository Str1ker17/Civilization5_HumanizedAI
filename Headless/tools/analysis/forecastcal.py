import collections, glob, os, re, sys
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
import journal
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
LINE = re.compile(r'^(\d+), 1, (\d+), (\S+), (\d+), (\d+), hp (\d+), worst (\d+), focus (\d+), killed (\d), death (\d+), threat (\d+), strikers(.*)$')
STRIKER = re.compile(r'([ucg])(\d+):(\d+):(\d+)')


def window(c):
    return c['turn'] if c['attacker'] > 1 else c['turn'] - 1


def one(run):
    path = run + '/HumanizedForecastLog.csv'
    if not os.path.exists(path):
        return None
    fc = {}
    for l in open(path, encoding='utf-8', errors='replace'):
        m = LINE.match(l.rstrip('\n'))
        if not m:
            continue
        strikers = {}
        for k, owner, ident, hit in STRIKER.findall(m.group(12)):
            strikers[(k, int(owner), int(ident))] = int(hit)
        fc[(int(m.group(1)), int(m.group(2)))] = dict(typ=m.group(3), hp=int(m.group(6)), worst=int(m.group(7)), focus=int(m.group(8)), killed=int(m.group(9)), death=int(m.group(10)), threat=int(m.group(11)), strikers=strikers)
    hits = collections.defaultdict(list)
    for kind, ints, blob in journal.parse(journal.load(run + '/journal.hj.gz')):
        if kind != 12:
            continue
        c = dict(zip(journal.COMBAT_FIELDS, ints))
        if c['defender'] != 1 or c['attacker'] == 1 or c['defender_unit'] < 0:
            continue
        hits[(window(c), c['defender_id'])].append(c)
    out = []
    for key, f in fc.items():
        got = hits.get(key, [])
        dmg = sum(c['defender_final'] - c['defender_damage'] for c in got)
        died = any(c['defender_final'] >= c['defender_max'] for c in got)
        att = []
        for c in got:
            k = ('u' if c['attacker_unit'] >= 0 else 'c', c['attacker'], c['attacker_id'])
            pred = f['strikers'].get(k)
            if pred is None and k[0] == 'c':
                pred = f['strikers'].get(('g',) + k[1:])
            att.append((k[0], pred, c['defender_final'] - c['defender_damage']))
        out.append(dict(f, key=key, dmg=dmg, died=died, att=att))
    for key, got in hits.items():
        if key not in fc:
            died = any(c['defender_final'] >= c['defender_max'] for c in got)
            out.append(dict(key=key, missing=True, died=died, dmg=sum(c['defender_final'] - c['defender_damage'] for c in got)))
    return out


def pct(a, b):
    return 100.0 * a / max(1, b)


if __name__ == '__main__':
    runs = [d for pre in sys.argv[1:] for d in sorted(glob.glob(R + '/h8-%s-*' % pre))]
    with Pool(12) as p:
        res = [r for r in p.map(one, runs) if r is not None]
    n = len(res)
    rows = [x for r in res for x in r]
    fc = [x for x in rows if not x.get('missing')]
    miss = [x for x in rows if x.get('missing')]
    print('%d games, forecast lines %.1f per game, hit units outside the forecast %.2f per game (died %.2f)' % (n, len(fc) / n, len(miss) / n, sum(x['died'] for x in miss) / n))
    print('\nforecast lines by worst/hp, died share and mean damage/hp')
    bins = collections.defaultdict(lambda: [0, 0, 0, 0])
    for x in fc:
        b = min(x['worst'] * 100 // max(1, x['hp']) // 25 * 25, 200)
        bins[b][0] += 1
        bins[b][1] += x['died']
        bins[b][2] += x['dmg'] * 100 // max(1, x['hp'])
        bins[b][3] += x['killed']
    for b in sorted(bins):
        v = bins[b]
        print('  worst %3d%%+  lines %6.1f/game  died %5.1f%%  dmg %4d%% of hp  focus says killed %5.1f%%' % (b, v[0] / n, pct(v[1], v[0]), v[2] // max(1, v[0]), pct(v[3], v[0])))
    print('\ndeaths by forecast')
    dead = [x for x in fc if x['died']]
    c = collections.Counter()
    for x in dead:
        if x['killed']:
            c['focus said killed'] += 1
            continue
        unseen = any(a[1] is None for a in x['att'])
        under = sum(a[2] for a in x['att'] if a[1] is not None) > sum(a[1] for a in x['att'] if a[1] is not None)
        if unseen:
            c['not expected: attacker not in strikers'] += 1
        elif x['worst'] >= x['hp']:
            c['not expected: worst said deadly, focus spread the strikers' + (' (hit above forecast)' if under else '')] += 1
        else:
            c['not expected: worst below hp' + (', hit above forecast' if under else '')] += 1
    for k, v in c.most_common():
        print('  %-70s %.2f' % (k, v / n))
    print('\nper attack: forecast hit vs real hit (attacks on forecast units)')
    ratio = collections.Counter()
    for x in fc:
        for k, pred, real in x['att']:
            if pred is None:
                ratio[k + ' unseen'] += 1
            elif real > pred * 11 // 10 + 1:
                ratio[k + ' above'] += 1
            elif real * 11 // 10 + 1 < pred:
                ratio[k + ' below'] += 1
            else:
                ratio[k + ' match'] += 1
    for k, v in sorted(ratio.items()):
        print('  %-12s %.2f' % (k, v / n))
    print('\nstrikers used: listed strikers that attacked this unit')
    used = sum(sum(1 for a in x['att'] if a[1] is not None) for x in fc)
    listed = sum(len(x['strikers']) for x in fc)
    print('  listed %.1f per game, attacked %.1f per game (%.0f%%)' % (listed / n, used / n, pct(used, listed)))
