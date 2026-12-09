import os, sys, glob, collections
R = os.path.join(os.environ.get('CIV5_WORK', os.path.expanduser('~/tmp/claude/civ5')), 'ruletest', 'runs')
TAG = sys.argv[1]
TESTS = [('13.5', 101, 'focus', [114694]), ('13.7', 72, 'focus', [106504]), ('13.20', 137, 'focus', [131081]), ('13.15', 146, 'focus', [278536]),
         ('13.15', 146, 'blocker', [278536]), ('13.1', 152, 'heal', [303118]), ('13.16', 93, 'heal', [57348]), ('13.5', 101, 'heal', [114694]),
         ('13.18', 184, 'avoid', [548876]), ('13.19', 165, 'avoid', [196611]), ('13.14', 165, 'pull', []), ('13.17', 138, 'lux', [237572])]
KEYS = {'focus': ('risk accepted',), 'heal': ('heal spot',), 'blocker': ('retarget minor', 'campaign retarget'), 'avoid': ('avoid minor',), 'pull': ('front pull',), 'lux': ('pillage minor luxury',)}


def rows(d, f):
    p = os.path.join(d, 'Logs', f)
    return [l.rstrip('\n') for l in open(p, encoding='utf-8', errors='replace')] if os.path.exists(p) else []


def turn(l):
    try:
        return int(l.split(',')[0])
    except ValueError:
        return -1


for test, t, rule, units in TESTS:
    print('\n=== %s %s (turn %d)' % (test, rule, t))
    for v in ('base', rule):
        d = os.path.join(R, '%s-%s-%s' % (TAG, test, v))
        if not os.path.isdir(d):
            print('  %-8s missing' % v)
            continue
        tac = [l for l in rows(d, 'HumanizedTacticsLog.csv') if turn(l) in (t, t + 1) and ', 1, ' in l[:8]]
        war = [l for l in rows(d, 'HumanizedWarLog.csv') if turn(l) >= t and ', 1, ' in l[:8]]
        keys = collections.Counter(k for l in tac + war for k in KEYS[rule] if ', %s,' % k in l)
        print('  %-8s rule lines %s' % (v, dict(keys)))
        for l in tac + war:
            if any(', %s,' % k in l for k in KEYS[rule]) and turn(l) == t:
                print('           ' + l[:170])
        for u in units:
            act = [l for l in tac if (' %d ' % u) in l and turn(l) == t]
            start = [l for l in rows(d, 'HumanizedUnitLog.csv') if turn(l) == t + 1 and l.split(', ')[1:4] == ['start', '1', str(u)]]
            for l in act:
                print('           ' + l[:170])
            print('           unit %d alive at start of %d: %s' % (u, t + 1, 'yes' if start else 'NO'))
