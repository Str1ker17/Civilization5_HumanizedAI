import pickle, json, collections, csv, os
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
R = os.path.join(ROOT, 'runs', '')
GAMES = {
    'england-1': R + 'mp-england-1/logs/', 'egypt-1': R + 'mp-egypt-1/logs/', 'germany-1': R + 'mp-germany-1/logs/',
    'babylon-1': R + 'mp-babylon-1/logs/', 'assyria-2': R + 'mp-assyria-2/logs/', 'france-2': R + 'mp-france-2/', 'persia-1': R + 'mp-persia-1/'}
HERE = os.path.dirname(os.path.abspath(__file__))
DB = json.load(open(os.path.join(HERE, 'db.json')))
LUX = {'WHALE','PEARLS','GOLD','SILVER','GEMS','MARBLE','IVORY','FUR','DYE','SPICES','SILK','SUGAR','COTTON','WINE','INCENSE','JEWELRY','PORCELAIN','COPPER','SALT','CRAB','TRUFFLES','CITRUS','NUTMEG','CLOVES','PEPPER','COCOA'}
FOODRES = {'WHEAT','COW','SHEEP','DEER','BANANA','FISH','BISON'}
TER = 'GRASS,PLAINS,DESERT,TUNDRA,SNOW,COAST,OCEAN,MOUNTAIN,HILL'.split(',')

def load(g):
    return pickle.load(open(os.path.join(HERE, g + '.pkl'), 'rb'))

class G:
    def __init__(self, g):
        self.name = g
        self.D = D = load(g)
        self.W, self.H = D['grid']
        L = D['legend']
        self.RES = L.get('resource', {}); self.IMP = L.get('improvement', {}); self.FEAT = L.get('feature', {})
        self.turns = sorted(D['map'])
        self.majors = sorted(k for k, v in D['slots'].items() if v['minor'] == 'false' and v['civ'] not in ('BARBARIAN',))
        self.civ = {k: D['slots'][k]['civ'] for k in self.majors}
        self.cities = collections.defaultdict(dict)
        for t, cs in D['city'].items():
            for c in cs:
                self.cities[t][(int(c['owner']), c['id'])] = c
        self.bld = collections.defaultdict(dict)
        for t, lst in D['buildings'].items():
            for o, cid, b in lst:
                self.bld[t][(o, str(cid))] = set(b)
        self.units = collections.defaultdict(list)
        for t, lst in D['units'].items():
            for u in lst:
                self.units[t].append(u)
        self.lastturn = max(self.turns)

    def st(self, idx):
        return self.D['static'][idx]
    def xy(self, idx):
        return idx % self.W, idx // self.W
    def idx(self, x, y):
        return y * self.W + x
    def dist(self, x1, y1, x2, y2):
        dx = x2 - x1
        if dx > self.W // 2: dx -= self.W
        if dx < -self.W // 2: dx += self.W
        dy = y2 - y1
        hdx = dx - (y2 >> 1) + (y1 >> 1)
        if (hdx >= 0) == (dy >= 0):
            return abs(hdx) + abs(dy)
        return max(abs(hdx), abs(dy))
    def ring(self, x, y, r):
        out = []
        for yy in range(max(0, y - r), min(self.H, y + r + 1)):
            for xx in range(self.W):
                d = self.dist(x, y, xx, yy)
                if d <= r: out.append((self.idx(xx, yy), d))
        return out
    def is_water(self, idx):
        return self.st(idx)[1] == '3'
    def resname(self, idx):
        r = self.st(idx)[4]
        return self.RES.get(int(r)) if r.lstrip('-').isdigit() and int(r) >= 0 else None
    def nt(self, t):
        ts = [x for x in self.turns if x <= t]
        return ts[-1] if ts else self.turns[0]
    def pl(self, t, p):
        return self.D['player'].get((self.nt(t), p))
    def own_cities(self, t, p):
        return [c for (o, cid), c in self.cities.get(self.nt(t), {}).items() if o == p]

def expend(g):
    path = GAMES[g] + 'ExpenditureLog.csv'
    rows = []
    with open(path, encoding='utf-8', errors='replace') as f:
        r = csv.reader(f)
        h = next(r)
        for row in r:
            if len(row) < 18 or not row[1].strip().isdigit(): continue
            rows.append(dict(zip([x.strip() for x in h], [x.strip() for x in row])))
    return rows
