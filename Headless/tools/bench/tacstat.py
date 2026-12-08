import os
import re
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'journal'))
import journal

F_RANGED = 1
ACTION = re.compile(r'^tactics, (ranged|melee|city strike), (\S+) (-?\d+) from (\d+):(\d+) at (\d+):(\d+) dealt (-?\d+) taken (-?\d+), (-?\d+)$')


def main():
    if len(sys.argv) < 2:
        raise SystemExit('usage: tacstat.py RUNDIR...')
    total = {}
    for path in sys.argv[1:]:
        records = journal.parse(journal.load(os.path.join(path, 'journal.hj.gz')))
        combats = {}
        for kind, ints, _ in records:
            if kind == 12:
                c = dict(zip(journal.COMBAT_FIELDS, ints))
                combats.setdefault((c['turn'], c['attacker'], c['attacker_id']), []).append(c)
        for kind, ints, blob in records:
            if kind != 9:
                continue
            m = ACTION.match(blob.decode('utf-8', 'replace'))
            if not m:
                continue
            what = m.group(1)
            turn, player = ints[0], ints[1]
            uid = int(m.group(3))
            dealt, taken = int(m.group(8)), int(m.group(9))
            t = total.setdefault(what, {'n': 0, 'matched': 0, 'exact': 0, 'err': 0, 'taken_err': 0})
            t['n'] += 1
            if what == 'city strike':
                continue
            found = combats.get((turn, player, uid), [])
            if not found:
                continue
            c = found.pop(0)
            actual = max(0, c['defender_final'] - c['defender_damage'])
            actual_taken = 0 if c['flags'] & F_RANGED else max(0, c['attacker_final'] - c['attacker_damage'])
            t['matched'] += 1
            t['exact'] += 1 if actual == dealt and actual_taken == taken else 0
            t['err'] += abs(actual - dealt)
            t['taken_err'] += abs(actual_taken - taken)
    for what, t in sorted(total.items()):
        m = max(1, t['matched'])
        print('%-12s actions %5d matched %5d exact %5d mean error dealt %.1f taken %.1f' % (
            what, t['n'], t['matched'], t['exact'], t['err'] / m, t['taken_err'] / m))


if __name__ == '__main__':
    main()
