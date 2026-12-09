import json, os
SITE = os.path.join(os.environ.get('CIV5_WORK', os.path.expanduser('~/tmp/claude/civ5')), 'puzzles', 'civart-old', 'site')
A = os.path.join(os.environ.get('CIV5_WORK', os.path.expanduser('~/tmp/claude/civ5')), 'answers-backup-2026-12-06', 'pack6-analysis', 'answers')
idx = json.load(open(SITE + '/index7.json'))
def nm(t): return (t or '').replace('UNIT_', '').lower()
for n, it in enumerate(idx, 1):
    pz = json.load(open(SITE + '/puzzles/' + it['id'] + '.json'))
    s = pz['snapshot']
    f = os.path.join(A, it['id'] + '.json')
    a = json.load(open(f)) if os.path.exists(f) else None
    print('=' * 100)
    print('6.%d %s | %s' % (n, it['title'], it['id']))
    if not a:
        print('  НЕТ ОТВЕТА'); continue
    print('  done', a.get('done'), 'result', a.get('result'))
    if a.get('comment'): print('  КОММЕНТАРИЙ:', a['comment'])
    for x in a.get('actions', []):
        t = x['t']
        desc = '%s %s %s->%s' % (t, nm(x.get('type')), x.get('from'), x.get('to'))
        if t == 'attack': desc += ' target %s dealt %s taken %s%s%s' % (x.get('target'), x.get('dealt'), x.get('taken'), ' DIED' if x.get('died') else '', ' CAPTURE' if x.get('capture') else '')
        if t == 'hold': desc += ' ' + x.get('kind', '')
        if t == 'swap': desc += ' with ' + nm(x.get('otherType'))
        if t == 'citystrike': desc = 'citystrike %s -> %s dealt %s' % (x.get('name'), x.get('target'), x.get('dealt'))
        print('   U:', desc, ('| ' + x['note']) if x.get('note') else '')
    tgt = tuple(s['target'])
    cdmg = udmg = 0
    for x in pz.get('ai') or []:
        if not x.get('to'): continue
        print('   AI: %s %s %s->%s dealt %s %s' % (x.get('kind'), nm(x.get('type')), x.get('from'), x.get('to'), x.get('dealt'), x.get('taken', '')))
        if x.get('dealt') is not None:
            if tuple(x['to']) == tgt: cdmg += x['dealt']
            else: udmg += x['dealt']
    print('  AI totals: target dmg %d, other dmg %d, after %s' % (cdmg, udmg, json.dumps(pz.get('after'), ensure_ascii=False)))
