import json, os, re, subprocess, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(ROOT, 'CvGameCoreDLL_Expansion2')
OLD = os.path.join(HERE, 'rules-1796627712.json')
NEW = os.path.join(HERE, 'new-rules.json')
OUT = os.path.join(HERE, 'rules.json')
REMOVE_OPTIONS = {'GAMEOPTION_HUMANIZED_NO_TRADE_SOFT', 'GAMEOPTION_HUMANIZED_REGROUP_SUPPLY', 'GAMEOPTION_HUMANIZED_ZONE_EDGE'}
BAD = ('\u2014', '\u2013', '\u2212')

d = json.load(open(OLD, encoding='utf-8'))
new = json.load(open(NEW, encoding='utf-8'))
files = {}


def lines(name):
    if name not in files:
        path = os.path.join(SRC, name)
        files[name] = open(path, encoding='utf-8', errors='replace').read().split('\n') if os.path.exists(path) else None
    return files[name]


def definition(name, func):
    text = lines(name)
    if text is None:
        return None
    short = func.split('::')[-1]
    pat = re.compile(r'^[A-Za-z].*\b%s\s*\(' % re.escape(func if '::' in func else short))
    for i, l in enumerate(text):
        if pat.match(l) and not l.rstrip().endswith(';'):
            return i + 1
    pat = re.compile(r'\b%s\b' % re.escape(short))
    for i, l in enumerate(text):
        if pat.search(l):
            return i + 1
    return None


OLDSRC = os.path.join(HERE, 'gen36src', 'CvGameCoreDLL_Expansion2')


def old_definition(name, func):
    global SRC
    keep, SRC = SRC, OLDSRC
    key = name
    name = os.path.join(OLDSRC, name)
    saved = files.pop(key, None)
    try:
        at = definition(key, func)
    finally:
        files.pop(key, None)
        if saved is not None:
            files[key] = saved
        SRC = keep
    return at


def refresh(code):
    def fix(m):
        name, num, func = m.group(1), int(m.group(2)), m.group(3)
        at = definition(name, func)
        was = old_definition(name, func)
        if at and was and 0 <= num - was <= 400:
            at += num - was
        return '%s:%s %s' % (name, at if at else num, func)
    return re.sub(r'(Humanized\w+\.(?:cpp|h)):(\d+) ([A-Za-z_][A-Za-z0-9_:]*)', fix, code or '')


removed = []
for ch in d['chapters']:
    keep = []
    for r in ch['rules']:
        if r.get('option') in REMOVE_OPTIONS:
            removed.append('%s %s' % (r['id'], r['option'].replace('GAMEOPTION_HUMANIZED_', '')))
            continue
        if r['key'] in new.get('update', {}):
            r.update(new['update'][r['key']])
        keep.append(r)
    ch['rules'] = keep
byid = {ch['id']: ch for ch in d['chapters']}
for e in new.get('add', []):
    e = dict(e)
    ch = byid[e.pop('chapter')]
    e.setdefault('except', [])
    ch['rules'].append(e)
gone = [x.split()[0] for x in removed]
gone_opt = {x.split()[0]: x.split()[1] for x in removed}
for ch in d['chapters']:
    for r in ch['rules']:
        r['except'] = [x for x in r.get('except') or [] if x not in gone]
        for g in gone:
            r['rule'] = re.sub(r'(За исключением [^.]*?)\b%s, ' % g, r'\1', r['rule'])
            r['rule'] = re.sub(r'(За исключением [^.]*?), %s\b' % g, r'\1', r['rule'])
            r['rule'] = re.sub(r' За исключением %s\.' % g, '', r['rule'])
for i in d.get('issues', []):
    hit = [g for g in gone if re.search(r'\b%s\b' % g, i['text'])]
    if hit:
        i['text'] += ' (%s убрано из таблицы: опция %s выключена.)' % (', '.join(hit), ', '.join(gone_opt[g] for g in hit))
keys = [r['key'] for ch in d['chapters'] for r in ch['rules']]
ids = [r['id'] for ch in d['chapters'] for r in ch['rules']]
assert len(keys) == len(set(keys)), 'duplicate keys'
assert len(ids) == len(set(ids)), 'duplicate ids'
for ch in d['chapters']:
    for r in ch['rules']:
        r['code'] = refresh(r.get('code'))
head = subprocess.run(['git', '-C', SRC, 'rev-parse', '--short', 'HEAD'], capture_output=True, text=True).stdout.strip()
total = len(keys)
unmeasured = sum(1 for ch in d['chapters'] for r in ch['rules'] if r.get('status') != 'measured')
d['note'] = ('Собрано из кода рабочего дерева (master %s плюс незакоммиченные правки, сборка gen75) и заметок о бенчах, 2026-12-08. '
             'Правил: %d, не проверено: %d. Убраны выключенные опции: %s.' % (head, total, unmeasured, ', '.join(removed)))
text = json.dumps(d, ensure_ascii=False, indent=1)
for b in BAD:
    assert b not in text, 'forbidden dash %r' % b
open(OUT, 'w', encoding='utf-8').write(text)
print('rules', total, 'unmeasured', unmeasured, 'removed', removed, 'added', len(new.get('add', [])), 'updated', len(new.get('update', {})))
