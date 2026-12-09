import collections, glob, math, os, sys
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'puzzles'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'bench'))
import journal, lossrecords
from extract import puzzles

RUNS = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
CATS = ['стоял на месте', 'вне тактики', 'разведка (сухопутная)', 'разведка (морская)', 'отход', 'атака: ближний бой', 'атака: выстрел', 'атака: последний удар', 'расстановка', 'марш к цели']
NAMES = ['enemy units we killed', 'killed in combat', 'attacks by units with HP<=50', 'those attackers killed the same turn', 'melee/ram city hits, no fall that turn or next', 'HP lost in those hits',
         'killed by unseen ranged unit inside a city'] + ['loss: ' + c for c in CATS]


def one(run):
    attacks = []
    deaths = {}
    killed = 0
    ours = 0
    falls = {}
    cityhits = []
    kills = []
    for kind, ints, blob in journal.parse(journal.load(run + '/journal.hj.gz')):
        if kind != 12:
            continue
        c = dict(zip(journal.COMBAT_FIELDS, ints))
        if c['attacker'] == 1 and c['defender'] != 1 and c['defender_unit'] >= 0 and c['defender_final'] >= c['defender_max']:
            ours += 1
        if c['attacker'] == 1 and c['attacker_unit'] >= 0:
            attacks.append((c['turn'], c['attacker_id'], c['attacker_max'] - c['attacker_damage']))
            if c['attacker_final'] >= c['attacker_max']:
                killed += 1
                deaths[c['attacker_id']] = c['turn']
        if c['defender'] == 1 and c['defender_id'] >= 0 and c['defender_unit'] >= 0 and c['defender_final'] >= c['defender_max']:
            killed += 1
            deaths[c['defender_id']] = c['turn']
            kills.append((c['turn'], c['attacker'], c['attacker_id'], c['attacker_unit']))
        if c['defender_unit'] == -1 and c['attacker'] == 1 and c['attacker_unit'] >= 0:
            city = (c['defender'], c['plot'])
            if c['defender_final'] >= c['defender_max'] and city not in falls:
                falls[city] = c['turn']
            took = c['attacker_final'] - c['attacker_damage']
            if took > 0:
                cityhits.append((c['turn'], city, took))
    w = [a for a in attacks if a[2] <= 50]
    wdied = sum(1 for a in w if deaths.get(a[1]) == a[0])
    wasted = [h for h in cityhits if not (h[1] in falls and h[0] <= falls[h[1]] <= h[0] + 1)]
    hidden = 0
    need = {t for t, o, a, u in kills if u >= 0}
    if need:
        snaps = {}
        try:
            for s in puzzles(run, 1):
                if s['turn'] in need:
                    snaps[s['turn']] = s['snapshot']
        except Exception:
            pass
        for t, o, a, u in kills:
            s = snaps.get(t)
            if u < 0 or s is None:
                continue
            cities = {(ci['x'], ci['y']) for ci in s['cities']}
            k = next((x for x in s['units'] if x['owner'] == o and x['id'] == a), None)
            if k and (k['x'], k['y']) in cities and not k['seen'] and k.get('ranged'):
                hidden += 1
    cats = collections.Counter(r['cat'] for r in lossrecords.game(run) if r.get('kturn', 1))
    return [ours, killed, len(w), wdied, len(wasted), sum(h[2] for h in wasted), hidden] + [cats[c] for c in CATS]


def stat(rb, ra, i):
    d = [a[i] - b[i] for b, a in zip(rb, ra)]
    m = sum(d) / len(d)
    sd = math.sqrt(sum((x - m) ** 2 for x in d) / (len(d) - 1)) if len(d) > 1 else 0
    return sum(b[i] for b in rb) / len(rb), sum(a[i] for a in ra) / len(ra), m, sd / math.sqrt(len(d))


def pairs(base, arm):
    games = sorted(os.path.basename(d)[len('h8-' + arm) + 1:] for d in glob.glob(RUNS + '/h8-' + arm + '-*'))
    return [g for g in games if os.path.exists(RUNS + '/h8-%s-%s/journal.hj.gz' % (base, g)) and os.path.exists(RUNS + '/h8-%s-%s/journal.hj.gz' % (arm, g))]


if __name__ == '__main__':
    rb, ra, n = [], [], 0
    for spec in sys.argv[1:]:
        base, arm = spec.split(':')
        games = pairs(base, arm)
        with Pool(12) as p:
            rb += p.map(one, [RUNS + '/h8-%s-%s' % (base, g) for g in games])
            ra += p.map(one, [RUNS + '/h8-%s-%s' % (arm, g) for g in games])
        n += len(games)
    print('%s, %d pairs' % (' + '.join(sys.argv[1:]), n))
    for i, name in enumerate(NAMES):
        print('  %-50s %6.2f %6.2f %+.2f +- %.2f' % ((name,) + stat(rb, ra, i)))
