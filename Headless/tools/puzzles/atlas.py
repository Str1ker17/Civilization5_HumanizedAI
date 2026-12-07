import json, os, sqlite3, sys
from PIL import Image

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
DB = os.environ.get('DBDIR', os.path.join(ROOT, 'runs', 'headless', 'db'))


def build(PNG, OUT):
    os.makedirs(OUT, exist_ok=True)
    db = sqlite3.connect(os.path.join(DB, 'Civ5DebugDatabase.db'))
    sv = {tag: asset.lower()[:-4] for tag, asset in db.execute('select StrategicViewType, Asset from ArtDefine_StrategicView')}

    maps = {'terrain': {}, 'feature': {}, 'improvement': {}, 'unit': {}}
    for typ, tag in db.execute('select Type, ArtDefineTag from Terrains'):
        if tag in sv:
            maps['terrain'][typ] = sv[tag]
    for typ, tag in db.execute('select Type, ArtDefineTag from Features'):
        if tag in sv:
            maps['feature'][typ] = sv[tag]
    maps['feature']['FEATURE_FOREST_PLAINS'] = 'sv_forest_on_plains'
    for typ, tag in db.execute('select Type, ArtDefineTag from Improvements'):
        if tag in sv:
            maps['improvement'][typ] = sv[tag]
    for typ, tag in db.execute('select Type, UnitArtInfo from Units'):
        if tag in sv:
            maps['unit'][typ] = sv[tag]

    sizes = {}
    for name in maps['terrain'].values():
        sizes[name] = 128
    for name in list(maps['feature'].values()) + ['sv_hills', 'sv_hills_on_snow', 'sv_hills_on_tundra', 'sv_mountains', 'sv_mountains_on_snow']:
        sizes[name] = 128
    for name in maps['improvement'].values():
        sizes[name] = 96
    for name in maps['unit'].values():
        sizes[name] = 96
    for name in ('sv_ancient_africa_small_city', 'sv_ancient_africa_medium_city', 'sv_ancient_africa_large_city'):
        sizes[name] = 128
    for name in ('sv_movementnodeattack', 'sv_movementnodeoneturn', 'sv_movementnodetwoturns', 'sv_movementnodeinaccessible', 'sv_selectedhex', 'sv_unitmilitary', 'sv_unitcitizen', 'sv_unittrade', 'sv_unitfortify', 'sv_unitembark', 'sv_unit'):
        sizes[name] = 96

    images = []
    missing = []
    for name, size in sorted(sizes.items(), key=lambda kv: (-kv[1], kv[0])):
        path = os.path.join(PNG, name + '.png')
        if not os.path.exists(path):
            missing.append(name)
            continue
        im = Image.open(path).convert('RGBA')
        im = im.resize((size, size), Image.LANCZOS)
        images.append((name, im))

    width = 2048
    x = y = row = 0
    rects = {}
    for name, im in images:
        w, h = im.size
        if x + w > width:
            x, y, row = 0, y + row, 0
        rects[name] = [x, y, w, h]
        x += w
        row = max(row, h)
    height = y + row
    atlas = Image.new('RGBA', (width, height), (0, 0, 0, 0))
    for name, im in images:
        atlas.paste(im, tuple(rects[name][:2]))
    atlas.save(os.path.join(OUT, 'atlas.png'), optimize=True)
    with open(os.path.join(OUT, 'atlas.json'), 'w') as f:
        json.dump({'rects': rects, 'maps': maps}, f, separators=(',', ':'))
    print('atlas', width, height, len(rects), 'missing', missing, os.path.getsize(os.path.join(OUT, 'atlas.png')))


if __name__ == '__main__':
    build(sys.argv[1], sys.argv[2])
