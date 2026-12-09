import sys, glob, os, re, collections
runs = os.environ.get("RUNS", "runs")
for p in sys.argv[1:]:
    tot = collections.Counter(); n = 0; fp = []; fl = []; ri = []; aborted = collections.Counter()
    for d in sorted(glob.glob(f"{runs}/h8-{p}-*")):
        f = f"{d}/HumanizedPlanLog.csv"
        if not os.path.exists(f): continue
        n += 1; mode = "develop"; last = 1; p1 = l1 = None
        for line in open(f, errors="replace"):
            parts = [x.strip() for x in line.split(",")]
            if len(parts) < 5 or parts[1] != "1": continue
            t = int(parts[0]); ev = parts[3]
            if ev == "mode":
                m = re.match(r"(\w+) -> (\w+)", parts[4])
                if m:
                    e = min(t, 100)
                    if e > last: tot[mode] += e - last
                    last = max(last, e); mode = m.group(2)
                    if m.group(2) == "campaign" and l1 is None: l1 = t
            elif ev == "prepare started" and p1 is None:
                p1 = t; mm = re.search(r"ready in (\d+)", parts[4]); ri.append(int(mm.group(1)) if mm else 0)
            elif ev.startswith("prepare") and ev not in ("prepare started", "prepare progress"):
                aborted[ev + " " + re.sub(r"[0-9]+", "N", parts[4])[:40]] += 1
        if last < 100: tot[mode] += 100 - last
        fp.append(p1); fl.append(l1)
    a = lambda v: f"{sum(x for x in v if x)/max(1,len([x for x in v if x])):.0f}({len([x for x in v if x])})"
    print(f"{p}: turns to T100 " + " ".join(f"{k} {v/n:.0f}" for k, v in tot.most_common()) + f" | first prepare {a(fp)} ready-in {a(ri)} first campaign {a(fl)}")
    for k, v in aborted.most_common(5): print(f"    {v} {k}")
