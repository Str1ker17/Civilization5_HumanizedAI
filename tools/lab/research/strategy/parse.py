import re, sys, pickle, collections
out = sys.argv[1]
srcs = sys.argv[2:]
kv = re.compile(r'(\w+)=(\S*)')
D = {'map': {}, 'city': collections.defaultdict(list), 'player': {}, 'res': {}, 'minor': {}, 'policies': {}, 'buildings': collections.defaultdict(list), 'trade': {}, 'units': collections.defaultdict(list), 'techs': {}, 'static': {}, 'slots': {}, 'grid': None, 'legend': {}, 'replay': {}}
for src in srcs:
    for line in open(src, encoding='utf-8', errors='replace'):
        i = line.find('HumanizedDump: ')
        if i < 0: continue
        s = line[i + 15:].rstrip('\n')
        kind, _, rest = s.partition(' ')
        if kind == 'map':
            m = re.match(r'turn=(\d+) from=(\d+) (.*)', rest)
            t, base = int(m.group(1)), int(m.group(2))
            cells = m.group(3).rstrip(';').split(';')
            mp = D['map'].setdefault(t, {})
            for k, c in enumerate(cells):
                mp[base + k] = c.split(',')
        elif kind == 'static':
            m = re.match(r'from=(\d+) (.*)', rest)
            if not m: continue
            base = int(m.group(1))
            for k, c in enumerate(m.group(2).rstrip(';').split(';')):
                D['static'][base + k] = c.split(',')
        elif kind == 'state':
            m = re.search(r'grid=(\d+)x(\d+)', rest)
            if m: D['grid'] = (int(m.group(1)), int(m.group(2)))
        elif kind == 'slot':
            d = dict(kv.findall(rest)); D['slots'][int(d['id'])] = d
        elif kind == 'legend':
            name, _, v = rest.partition(' ')
            D['legend'][name] = {int(a): b for a, b in (x.split(':', 1) for x in v.split(',') if ':' in x)}
        elif kind == 'city':
            d = dict(kv.findall(rest))
            D['city'][int(d['turn'])].append(d)
        elif kind == 'player':
            d = dict(kv.findall(rest))
            D['player'][(int(d['turn']), int(d['id']))] = d
        elif kind == 'resources':
            m = re.match(r'turn=(\d+) id=(\d+) available/used/total ?(.*)', rest)
            items = {}
            for it in m.group(3).replace(',', ' ').split():
                name, _, v = it.partition(':')
                a, u, tt = (int(x) for x in v.split('/'))
                items[name] = (a, u, tt)
            D['res'][(int(m.group(1)), int(m.group(2)))] = items
        elif kind == 'minor':
            m = re.match(r'turn=(\d+) id=(\d+) friendship=(.*)', rest)
            fr = {}
            for it in m.group(3).split(','):
                a, _, b = it.partition(':')
                if a.lstrip('-').isdigit(): fr[int(a)] = int(b)
            D['minor'][(int(m.group(1)), int(m.group(2)))] = fr
        elif kind == 'policies':
            m = re.match(r'turn=(\d+) id=(\d+) ?(.*)', rest)
            D['policies'][(int(m.group(1)), int(m.group(2)))] = m.group(3).split(',') if m.group(3) else []
        elif kind == 'techs':
            m = re.match(r'turn=(\d+) id=(\d+) ?(.*)', rest)
            D['techs'][(int(m.group(1)), int(m.group(2)))] = m.group(3).split(',') if m.group(3) else []
        elif kind == 'buildings':
            m = re.match(r'turn=(\d+) owner=(\d+) id=(\d+) ?(.*)', rest)
            D['buildings'][int(m.group(1))].append((int(m.group(2)), int(m.group(3)), m.group(4).split(',') if m.group(4) else []))
        elif kind == 'trade':
            m = re.match(r'turn=(\d+) id=(\d+) ?(.*)', rest)
            D['trade'][(int(m.group(1)), int(m.group(2)))] = m.group(3)
        elif kind == 'unit':
            d = dict(kv.findall(rest))
            D['units'][int(d['turn'])].append(d)
        elif kind == 'replay':
            m = re.match(r'id=(\d+) set=(\S+) ?(.*)', rest)
            if m:
                vals = {}
                for it in m.group(3).split(','):
                    a, _, b = it.partition(':')
                    if a.isdigit() and b.lstrip('-').isdigit(): vals[int(a)] = int(b)
                D['replay'][(int(m.group(1)), m.group(2))] = vals
D['city'] = dict(D['city']); D['buildings'] = dict(D['buildings']); D['units'] = dict(D['units'])
pickle.dump(D, open(out, 'wb'))
print(out, 'turns map', len(D['map']), 'min/max', min(D['map']), max(D['map']), 'city turns', len(D['city']), 'grid', D['grid'])
