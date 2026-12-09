import sys, glob, collections
for pat in sys.argv[1:]:
    n = enh = 0
    delay = []
    for d in sorted(glob.glob(pat)):
        try:
            lines = open(d + '/ReligionLog.csv', encoding='utf-8', errors='replace').read().replace('\r', '').splitlines()
        except OSError:
            continue
        found, enhanced = {}, {}
        for l in lines:
            p = l.split(', ')
            if len(p) >= 4 and p[3] == 'RELIGION FOUNDED':
                found.setdefault(p[2], int(p[0]))
            elif len(p) >= 4 and p[3] == 'RELIGION ENHANCED':
                enhanced.setdefault(p[2], int(p[0]))
        for civ, t in found.items():
            n += 1
            if civ in enhanced:
                enh += 1
                delay.append(enhanced[civ] - t)
    print(pat, 'founders', n, 'enhanced', enh, 'mean delay %.1f' % (sum(delay) / max(1, len(delay))))
