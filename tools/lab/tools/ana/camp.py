import sys, glob, os, re, collections
runs = os.environ.get("RUNS", "runs")
for p in sys.argv[1:]:
    c = collections.Counter(); first = []; ends = collections.Counter(); n = 0
    for d in sorted(glob.glob(f"{runs}/h8-{p}-*")):
        f = f"{d}/HumanizedWarLog.csv"
        if not os.path.exists(f): continue
        n += 1; fl = None
        for line in open(f, errors="replace"):
            parts = [x.strip() for x in line.split(",")]
            if len(parts) < 4 or parts[1] != "1": continue
            ev = parts[3]
            if not ev.startswith("campaign"): continue
            k = ev.split()[1]
            c[k] += 1
            if k == "launched" and fl is None: fl = int(parts[0])
            if k in ("ended", "aborted", "abort", "failed", "lost"):
                ends[re.sub(r"[0-9]+", "N", ",".join(parts[4:5]))[:50]] += 1
        first.append(fl)
    f2 = [x for x in first if x is not None]
    print(f"{p}: runs {n} " + " ".join(f"{k} {v}" for k, v in sorted(c.items())) + f" | first launch {sum(f2)/len(f2) if f2 else 0:.0f} in {len(f2)} runs")
    for k, v in ends.most_common(6): print(f"    {v} {k}")
