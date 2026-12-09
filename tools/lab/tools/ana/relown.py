import sys, glob, re, collections, sqlite3, os
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
loc = dict(sqlite3.connect(os.path.join(ROOT, 'runs', 'headless', 'db', 'Localization-Merged.db')).execute("select Tag, Text from LocalizedText where Language='ru_RU' and Tag like 'TXT_KEY_CITY_NAME_%'"))
tot = collections.Counter()
for d in sys.argv[1:]:
    try:
        rel = open(d + "/ReligionLog.csv", encoding="utf-8", errors="replace").read().replace("\r", "").splitlines()
        eco = open(d + "/HumanizedEconomyLog.csv", encoding="utf-8", errors="replace").read().replace("\r", "").splitlines()
    except OSError:
        continue
    owner = {}
    last = 0
    for l in eco:
        p = l.split(", ")
        if len(p) > 4 and p[2] == "city":
            t = int(p[0])
            name = p[4].split(" pop ")[0]
            name = loc.get(name, name).split("|")[0]
            owner[name] = (int(p[1]), t)
            last = max(last, t)
    owner = {k: v[0] for k, v in owner.items() if v[1] == last}
    founder = {}
    holy = {}
    major = {}
    for l in rel:
        p = l.split(", ")
        if len(p) < 4:
            continue
        if p[3] == "RELIGION FOUNDED" and len(p) >= 6:
            holy[p[5]] = p[4]
        m = re.search(r"Majority: ([^(]+)\(", l)
        if p[3] not in ("RELIGION FOUNDED", "PANTHEON FOUNDED", "CHOSEN", "RELIGION ENHANCED", "PROPHET SPAWNED", "FAITH BUILDING PURCHASE", "Belief"):
            major[p[2]] = m.group(1) if m else "-"
    for r, hc in holy.items():
        if hc not in owner:
            continue
        pl = owner[hc]
        cities = [c for c, o in owner.items() if o == pl]
        ok = sum(1 for c in cities if major.get(c) == r)
        tot["players"] += 1
        tot["cities"] += len(cities)
        tot["ours"] += ok
        tot["pantheon"] += sum(1 for c in cities if major.get(c) == "Пантеон")
        tot["other"] += sum(1 for c in cities if major.get(c) not in (r, "Пантеон"))
print(dict(tot), "share %.2f" % (tot["ours"] / max(1, tot["cities"])))
