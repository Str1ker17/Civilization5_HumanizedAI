import io, os, sys
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fpk import entries
import atlas
GAME = os.environ.get('CIV5', os.path.expanduser("~/snap/steam/common/.local/share/Steam/steamapps/common/Sid Meier's Civilization V"))
DX9 = os.path.join(GAME, 'Resource', 'DX9')
JPG = {'grass': 'euro_grassland_d', 'plains': 'euro_plain_d', 'desert': 'euro_desert_d', 'tundra': 'euro_tundra_d', 'snow': 'generic_snow_d', 'marsh': 'marsh_d', 'mountain': 'euro_mountain_base_d', 'peak': 'euro_mountain_top_d', 'shallow': 'euro_shallow_seas_d', 'oceanfloor': 'worl_ocean_floor_d', 'ice': 'ice_d'}
PNG = {'forest': 'forest_europe', 'jungle': 'jungle_europe'}

if __name__ == '__main__':
    work, site = sys.argv[1], sys.argv[2]
    icons = os.path.join(work, 'png')
    tex = os.path.join(site, 'tex')
    os.makedirs(icons, exist_ok=True)
    os.makedirs(tex, exist_ok=True)
    want = {n + '.dds' for n in list(JPG.values()) + list(PNG.values())}
    ground = {}
    for f in sorted(os.listdir(DX9)):
        if not f.lower().endswith('.fpk'):
            continue
        data, items = entries(os.path.join(DX9, f))
        for name, size, offset in items:
            base = os.path.basename(name).lower()
            if base.startswith('sv_') and base.endswith('.dds'):
                Image.open(io.BytesIO(data[offset:offset + size])).save(os.path.join(icons, base[:-4] + '.png'))
            elif base in want:
                ground[base[:-4]] = data[offset:offset + size]
    for k, n in JPG.items():
        Image.open(io.BytesIO(ground[n])).convert('RGB').save(os.path.join(tex, k + '.jpg'), quality=98, subsampling=0)
    for k, n in PNG.items():
        Image.open(io.BytesIO(ground[n])).convert('RGBA').save(os.path.join(tex, k + '.png'), optimize=True)
    atlas.build(icons, site)
