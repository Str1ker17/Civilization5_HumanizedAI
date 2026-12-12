import json, os, re, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from summaries import S
from newrules import NEW, UPDATE
from scope import NARROW, CHECK

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = '/projects/personal/civ5_humanized_ai'
SRC = REPO + '/CvGameCoreDLL_Expansion2'
OLDREV = 'a7a9331'
BAD = ('\u2014', '\u2013', '\u2212')

d = json.load(open(os.path.join(HERE, 'old.json'), encoding='utf-8'))
head = subprocess.check_output(['git', '-C', REPO, 'rev-parse', '--short', 'HEAD'], text=True).strip()

src = open(SRC + '/HumanizedEconomy.cpp', encoding='utf-8', errors='replace').read()
blk = src[src.index('aszDefaultOn[] ='):src.index('};', src.index('aszDefaultOn[] ='))]
DEFAULT = set(re.findall(r'GAMEOPTION_HUMANIZED_[A-Z_]+', blk))

cache = {}


def text(name, old):
    key = (name, old)
    if key not in cache:
        try:
            if old:
                t = subprocess.check_output(['git', '-C', REPO, 'show', '%s:CvGameCoreDLL_Expansion2/%s' % (OLDREV, name)], text=True, stderr=subprocess.DEVNULL, errors='replace')
            else:
                t = open(os.path.join(SRC, name), encoding='utf-8', errors='replace').read()
            cache[key] = t.split('\n')
        except Exception:
            cache[key] = None
    return cache[key]


def definition(name, func, old=False):
    lines = text(name, old)
    if lines is None:
        return None
    short = func.split('::')[-1]
    pat = re.compile(r'^[A-Za-z].*\b%s\s*\(' % re.escape(func if '::' in func else short))
    for i, l in enumerate(lines):
        if pat.match(l) and not l.rstrip().endswith(';'):
            return i + 1
    pat = re.compile(r'\b%s\b' % re.escape(short))
    for i, l in enumerate(lines):
        if pat.search(l):
            return i + 1
    return None


def refresh(code):
    def fix(m):
        name, num, func = m.group(1), int(m.group(2)), m.group(3)
        at = definition(name, func)
        was = definition(name, func, True)
        if at and was and 0 <= num - was <= 400:
            at += num - was
        return '%s:%s %s' % (name, at if at else num, func)
    code = (code or '').replace(' (незакоммичено)', '')
    code = re.sub(r'(Humanized\w+\.(?:cpp|h)):(\d+) ([A-Za-z_][A-Za-z0-9_:]*)', fix, code or '')
    parts = re.split(r'(,\s*|;\s*)', code)
    last = None
    out = []
    for p in parts:
        m = re.match(r'(Humanized\w+\.(?:cpp|h)):', p)
        if m:
            last = m.group(1)
        m2 = re.match(r':?(\d+) ([A-Za-z_][A-Za-z0-9_:]*)$', p)
        if m2 and last:
            p = fix(re.match(r'(.*):(\d+) (.*)', '%s:%s %s' % (last, m2.group(1), m2.group(2))))
        elif re.match(r':?\d+$', p):
            if out and re.match(r',\s*$', out[-1]):
                out.pop()
            continue
        out.append(p)
    return ''.join(out)


def newref(code):
    out = []
    for part in [p.strip() for p in (code or '').split(';') if p.strip()]:
        m = re.match(r'(\w+\.(?:cpp|h)) (.*)$', part)
        if not m:
            out.append(part)
            continue
        name, funcs = m.group(1), [f.strip() for f in m.group(2).split(',')]
        refs = []
        for f in funcs:
            at = definition(name, f) if name.startswith('Humanized') else None
            refs.append('%s:%d %s' % (name, at, f) if at else '%s %s' % (name, f))
        out.append(', '.join(refs))
    return '; '.join(out)


STATE_ORDER = {'active': 0, 'test': 1, 'off': 2, 'tool': 3, 'planned': 4}
chapters = d['chapters']
chapters.append(dict(id='X', name='HumanizedExplore', short='Разведка', title='Глава 5. Разведка',
                     about='Кто ведёт разведчиков. Сейчас это стоковый ИИ мирного времени; свой модуль HumanizedExplore выключен, потому что на войне он хуже стока. Связанные правила в других главах: разведчик из столицы (E6), сухопутный разведчик для войны (W51), раненый разведчик в безопасность (T99).',
                     rules=[]))
byid = {c['id']: c for c in chapters}
maxid = {c['id']: max([int(re.sub(r'\D', '', r['id'])) for r in c['rules']] or [0]) for c in chapters}

for c in chapters:
    for r in c['rules']:
        u = UPDATE.get(r['id'])
        if u:
            strip = u.get('rule_strip')
            if strip and r['rule'].startswith(strip):
                r['rule'] = r['rule'][len(strip):]
            for k in ('impact', 'status'):
                if k in u:
                    r[k] = u[k]
        opt = r.get('option')
        if r['status'] == 'planned':
            state = 'planned'
        elif opt == 'GAMEOPTION_HUMANIZED_WAR_STOCK':
            state = 'tool'
        elif opt and opt != 'GAMEOPTION_HUMANIZED_STOCK_AI' and opt not in DEFAULT:
            state = 'off'
        else:
            state = 'active'
        r['state'] = state
        if r['rule'].startswith('Выключено, в проверке. ') and state == 'active':
            r['rule'] = r['rule'][len('Выключено, в проверке. '):]
        if u and 'verdict' in u:
            r['verdict'], r['summary'] = u['verdict'], u['summary']
        elif r['id'] in S:
            r['verdict'], r['summary'] = S[r['id']]
        elif state == 'planned':
            r['verdict'], r['summary'] = 'na', 'Не сделано, нет в коде.'
        elif state == 'tool':
            r['verdict'], r['summary'] = 'tool', 'Работает только со служебной опцией.'
        elif re.search(r'пакет|в пакете|набор', r.get('impact') or '', re.I) and not (r.get('impact') or '').startswith('в очереди'):
            r['verdict'], r['summary'] = 'pkg', 'Отдельно не измерялось, есть только итог пакета, куда входит правило.'
        else:
            r['verdict'], r['summary'] = 'na', 'Отдельно не измерялось.'
        if r['id'] not in S and not u and r.get('impact'):
            if re.fullmatch(r'\s*не измерено\.?\s*', r['impact'], re.I):
                r['impact'] = ''
            else:
                r['impact'] = 'Заметка из прошлой таблицы (gen77): ' + r['impact']
        if r['id'] == 'E102':
            r['why'] = 'Выключено решением игрока с gen76: на войну не влияет, сигналы слабые и не в пользу правила.'
        if r['id'] == 'E1':
            r['optnote'] = 'выключается опцией STOCK_AI'
        r['code'] = refresh(r.get('code'))

for n in NEW:
    c = byid[n['ch']]
    maxid[n['ch']] += 1
    rid = '%s%d' % (n['ch'], maxid[n['ch']])
    r = dict(key=n.get('key') or (('opt-' + n['option'].replace('GAMEOPTION_HUMANIZED_', '').lower().replace('_', '-')) if n['option'] else ('new-' + re.sub(r'[^a-z0-9]+', '-', n['section'].lower() + '-' + str(len(n['title']))))), id=rid, section=n['section'], title=n['title'], rule=n['rule'], code=newref(n['code']),
             option=n['option'], status='measured' if n['verdict'] not in ('na', 'tool', 'pending') else 'unmeasured',
             source=n['source'], impact=n['impact'], verdict=n['verdict'], summary=n['summary'], state=n['state'], except_=[])
    if n.get('why'):
        r['why'] = n['why']
    c['rules'].append(r)

for c in chapters:
    sec_order = list(dict.fromkeys(r['section'] for r in c['rules']))
    c['rules'].sort(key=lambda r: (sec_order.index(r['section']), STATE_ORDER[r['state']], int(re.sub(r'\D', '', r['id']))))
    for r in c['rules']:
        r.pop('except_', None)

for c in chapters:
    for r in c['rules']:
        r['scope'] = 'narrow' if r['id'] in NARROW else 'broad'
        if r['scope'] == 'narrow':
            st_, g, l = CHECK.get(r['id'], ('none', 'не измерено', 'не измерено'))
            r['check'] = dict(status=st_, glob=g, local=l)
unknown = (set(NARROW) | set(CHECK)) - {r['id'] for c in chapters for r in c['rules']}
assert not unknown, unknown
assert set(CHECK) <= set(NARROW), set(CHECK) - set(NARROW)
counts = {}
for c in chapters:
    for r in c['rules']:
        counts[r['state']] = counts.get(r['state'], 0) + 1
total = sum(counts.values())
d['note'] = ('Собрано из кода master %s (сборка gen106) и заметок о бенчах, 2026-12-10. Правил: %d; активных %d, в проверке %d, выключено и отклонено %d, служебных %d, в планах %d. '
             'Импакт: разница с базой в парах партий одного сида, «± X» это одна стандартная ошибка; SE в скобках означает, во сколько ошибок разница. Взятия, столицы, потери даны за партию.') % (
    head, total, counts.get('active', 0), counts.get('test', 0), counts.get('off', 0), counts.get('tool', 0), counts.get('planned', 0))
d.pop('issues', None)

blob = json.dumps(d, ensure_ascii=False, indent=0)
for b in BAD:
    blob = blob.replace(b, '-')
json.loads(blob)
keys = [r['key'] for c in chapters for r in c['rules']]
assert len(keys) == len(set(keys)), 'duplicate keys'
assert all(re.fullmatch(r'[A-Za-z0-9_-]+', k) for k in keys), 'bad key'
os.makedirs(os.path.join(HERE, 'site'), exist_ok=True)
open(os.path.join(HERE, 'site', 'rules.json'), 'w', encoding='utf-8').write(blob)
print(d['note'])
for c in chapters:
    st = {}
    for r in c['rules']:
        st[r['state']] = st.get(r['state'], 0) + 1
    print(c['id'], len(c['rules']), st)
