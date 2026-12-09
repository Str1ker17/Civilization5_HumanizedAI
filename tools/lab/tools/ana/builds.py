import csv, sys
d = sys.argv[1]; maxt = int(sys.argv[2])
rows = [r for r in csv.DictReader(open(d + '/cities.csv')) if r['player'] == '2' and int(r['turn']) <= maxt]
last = {}
for r in rows:
    k = r['city']; cur = r['item_type'].replace('UNIT_', 'u:').replace('BUILDING_', 'b:') or '-'
    if last.get(k) != cur:
        print('%3s %-16s pop %-2s food %-3s prod %-3s %s' % (r['turn'], r['name'][:16], r['pop'], r['food_diff'], r['production'], cur))
        last[k] = cur
