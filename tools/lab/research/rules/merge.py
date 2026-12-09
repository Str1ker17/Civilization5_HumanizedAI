import json, re, sys, os

D = os.path.dirname(os.path.abspath(__file__))
CH = [
    ('P', 'plan.json', 'HumanizedPlan', 'План', 'Глава 1. План'),
    ('E', 'economy.json', 'HumanizedEconomy', 'Экономика', 'Глава 2. Экономика'),
    ('W', 'war.json', 'HumanizedWar', 'Война', 'Глава 3. Война'),
    ('T', 'tactics.json', 'HumanizedTactics', 'Тактика', 'Глава 4. Тактика'),
]
about = json.load(open(os.path.join(D, 'about.json'), encoding='utf-8')) if os.path.exists(os.path.join(D, 'about.json')) else {}
out = {'chapters': [], 'note': ''}
ids, keys, problems = {}, set(), []
for cid, fn, name, short, title in CH:
    p = os.path.join(D, fn)
    rules = json.load(open(p, encoding='utf-8')) if os.path.exists(p) else []
    for r in rules:
        if not r['id'].startswith(cid):
            problems.append('prefix ' + r['id'] + ' in ' + fn)
        if r['id'] in ids:
            problems.append('dup id ' + r['id'])
        if r['key'] in keys:
            problems.append('dup key ' + r['key'])
        if r.get('status') not in ('measured', 'unmeasured', 'planned'):
            problems.append('status ' + r['id'] + ' ' + str(r.get('status')))
        ids[r['id']] = r
        keys.add(r['key'])
    out['chapters'].append({'id': cid, 'name': name, 'short': short, 'title': title, 'about': about.get(cid, ''), 'rules': rules})
for ch in out['chapters']:
    for r in ch['rules']:
        for x in r.get('except') or []:
            if x not in ids:
                problems.append('except ' + r['id'] + ' -> ' + x + ' missing')
        for fld in ('rule',):
            for m in re.findall(r'\b([PEWT]\d{1,3})\b', r.get(fld) or ''):
                if m not in ids:
                    problems.append('ref ' + r['id'] + '.' + fld + ' -> ' + m + ' missing')
        for fld, v in r.items():
            if isinstance(v, str) and re.search('[\u2014\u2013\u2212]', v):
                problems.append('dash ' + r['id'] + '.' + fld)
ip = os.path.join(D, 'issues.json')
out['issues'] = json.load(open(ip, encoding='utf-8')) if os.path.exists(ip) else []
for i in out['issues']:
    for m in re.findall(r'\b([PEWT]\d{1,3})\b', i['text']):
        if m not in ids:
            problems.append('issue ref -> ' + m + ' missing')
    if re.search('[\u2014\u2013\u2212]', i['text']):
        problems.append('dash in issue')
n = sum(len(c['rules']) for c in out['chapters'])
w = sum(1 for c in out['chapters'] for r in c['rules'] if r['status'] != 'measured')
out['note'] = 'Собрано из кода рабочего дерева (master 3329e41 плюс незакоммиченные правки, сборка gen36) и заметок о бенчах, 2026-12-07. Правил: %d, не проверено: %d.' % (n, w)
os.makedirs(os.path.join(D, 'site'), exist_ok=True)
json.dump(out, open(os.path.join(D, 'site', 'rules.json'), 'w', encoding='utf-8'), ensure_ascii=False, indent=0)
for c in out['chapters']:
    print(c['id'], len(c['rules']), 'unmeasured', sum(1 for r in c['rules'] if r['status'] != 'measured'))
print('problems', len(problems))
for p in problems:
    print(' ', p)
