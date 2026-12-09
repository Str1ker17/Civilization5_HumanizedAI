import sys, glob, re, collections, sqlite3, os
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
loc = dict(sqlite3.connect(os.path.join(ROOT, 'runs', 'headless', 'db', 'Localization-Merged.db')).execute("select Tag, Text from LocalizedText where Language='ru_RU' and Tag like 'TXT_KEY_CITY_NAME_%'"))
for pat in sys.argv[1:]:
    c = collections.Counter()
    for d in sorted(glob.glob(pat)):
        try:
            rel = open(d + '/ReligionLog.csv', encoding='utf-8', errors='replace').read().replace('\r', '').splitlines()
            eco = open(d + '/HumanizedEconomyLog.csv', encoding='utf-8', errors='replace').read().replace('\r', '').splitlines()
        except OSError:
            continue
        owner = {}
        for l in eco:
            p = l.split(', ')
            if len(p) > 4 and p[2] == 'city':
                name = loc.get(p[4].split(' pop ')[0], p[4].split(' pop ')[0]).split('|')[0]
                owner[name] = int(p[1])
        civ_player = {}
        for l in rel:
            p = l.split(', ')
            if len(p) >= 5 and p[3] == 'RELIGION FOUNDED' and p[4] in owner:
                civ_player[p[2]] = owner[p[4]]
        for l in rel:
            p = l.split(', ')
            if len(p) >= 4 and p[3] == 'PROPHET SPAWNED':
                c['prophets'] += 1
            if len(p) >= 4 and p[3] == 'Missionary expended':
                m = re.search(r'Majority: ([^(]+)\(', l)
                o = owner.get(p[2])
                c['spreads'] += 1
                c['own' if o is not None and o < 8 else 'foreign_or_cs'] += 1
    print(pat, dict(c))
