import sys, glob, re, collections
for p in sys.argv[1:]:
    tot = collections.Counter(); n = 0
    for f in sorted(glob.glob(f"runs/h8-{p}-*/HumanizedPlanLog.csv")):
        n += 1
        rows = [l.split(", ", 5) for l in open(f, errors="replace") if l.split(", ")[1:2] == ["1"] and ", mode, " in l]
        for i, r in enumerate(rows):
            t = int(r[0])
            if t >= 100 or "-> develop" not in r[4]: continue
            e = min(100, int(rows[i + 1][0]) if i + 1 < len(rows) else 100)
            why = r[5]
            if "targets 0" in why:
                k = "targets 0"
            else:
                rs = re.findall(r"(treasury|no rally|force limit|failed gap|no city can build)", why)
                k = "targets>0: " + ",".join(sorted(set(rs)))
            tot[k] += e - t
    print(p, "develop turns before T100 per game by reason:", ", ".join(f"{k} {v/n:.1f}" for k, v in tot.most_common()))
