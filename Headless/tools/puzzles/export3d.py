import base64, glob, io, json, os, re, struct, sys
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fpk import entries
import gr2, model3d

GAME = gr2.GAME
CULTURES = ['euro', 'asia', 'afri', 'amer', 'medit']
FOREST_CONT = {'euro': 'europe', 'asia': 'asia', 'afri': 'africa', 'amer': 'america'}


class Packs:
    def __init__(self):
        self.index = {}
        self.data = {}
        for f in sorted(glob.glob(os.path.join(GAME, 'Resource', '**', '*.fpk'), recursive=True)):
            if 'DX9_Low' in f:
                continue
            try:
                data, items = entries(f)
            except SystemExit:
                continue
            for n, s, o in items:
                self.index.setdefault(os.path.basename(n).lower(), (f, s, o))
        for f in sorted(glob.glob(os.path.join(GAME, 'Assets', 'DLC', 'Shared', '**', '*.*'), recursive=True)):
            self.index.setdefault(os.path.basename(f).lower(), (f, None, 0))

    def get(self, name):
        hit = self.index.get(os.path.basename(name).lower())
        if not hit:
            return None
        f, s, o = hit
        if s is None:
            return open(f, 'rb').read()
        if f not in self.data:
            self.data[f] = open(f, 'rb').read()
        return self.data[f][o:o + s]


def blocks(text, tag):
    return re.findall(r'<%s>(.*?)</%s>' % (tag, tag), text, re.S)


def field(block, tag):
    m = re.search(r'<%s>\s*(.*?)\s*</%s>' % (tag, tag), block, re.S)
    return m.group(1) if m else None


def xml_texts(packs, pattern, loose):
    out = []
    for f in sorted(glob.glob(os.path.join(GAME, 'Assets', '**', loose), recursive=True)):
        if '/Text/' in f or 'Tournament Mod' in f:
            continue
        out.append(open(f, encoding='utf-8', errors='replace').read())
    for name in sorted(packs.index):
        if re.fullmatch(pattern, name):
            out.append(packs.get(name).decode('utf-8', errors='replace'))
    return out


def unit_art(packs):
    arts = {}
    for t in xml_texts(packs, r'nomatch', 'CIV5Units*.xml'):
        for row in blocks(t, 'Row'):
            ty, art = field(row, 'Type'), field(row, 'UnitArtInfo')
            if ty and art:
                arts[ty] = art
    infos = {}
    for t in xml_texts(packs, r'civ5artdefines_.*units\.xml', 'Civ5ArtDefines_*Units.xml'):
        for b in blocks(t, 'UnitArtInfo'):
            members = [(field(m, 'MemberType'), int(field(m, 'MemberCount') or 1)) for m in blocks(b, 'UnitMemberArt')]
            infos[field(b, 'Type')] = {'formation': field(b, 'Formation'), 'members': members}
    members = {}
    for t in xml_texts(packs, r'civ5artdefines_.*unitmembers\.xml', 'Civ5ArtDefines_*UnitMembers.xml'):
        for b in blocks(t, 'UnitMemberArtInfo'):
            members[field(b, 'Type')] = {'scale': float(field(b, 'fScale') or 1), 'granny': field(b, 'Granny')}
    forms = {}
    ft = open(os.path.join(GAME, 'Assets', 'Units', 'UnitFormations.xml'), encoding='utf-8', errors='replace').read()
    for b in blocks(ft, 'Formation'):
        forms[field(b, 'Name')] = {k: float(field(b, k) or 0) for k in ('SpacingX', 'SpacingY', 'TotalWidth', 'Stagger', 'CenterWidth', 'UnitRandomness')}
    return arts, infos, members, forms


def to_three(p):
    return np.stack([p[:, 0], p[:, 2], -p[:, 1]], 1)


class Bundle:
    def __init__(self, out):
        self.out = out
        self.models = {}
        self.textures = {}
        self.images = {}
        self.tex_group = {}
        self.raw = {}
        os.makedirs(out, exist_ok=True)

    def texture(self, packs, name, group=None):
        raw = os.path.splitext(os.path.basename(name).lower())[0]
        key = raw.replace(' ', '_')
        if key in self.textures:
            if group and key not in self.tex_group and self.textures[key]:
                self.tex_group[key] = group
            return self.textures[key]
        data = packs.get(raw + '.dds')
        if data is None:
            self.textures[key] = None
            return None
        im = Image.open(io.BytesIO(data))
        im = im.convert('RGBA')
        a = np.asarray(im)[:, :, 3]
        if a.min() == 255:
            im = im.convert('RGB')
        self.images[key] = im
        if group:
            self.tex_group[key] = group
        self.textures[key] = {'file': key, 'w': im.width, 'h': im.height, 'alpha': im.mode == 'RGBA', 'afrac': round(float((a < 128).mean()), 3)}
        return self.textures[key]

    def add_raw(self, key, data, mime, w, h, group):
        self.raw[key] = {'data': data, 'mime': mime, 'w': w, 'h': h, 'g': group}
        return {'file': key, 'w': w, 'h': h}

    def add(self, name, parts, group):
        out = []
        lo, hi = np.full(3, 1e9), np.full(3, -1e9)
        for p in parts:
            pos = p['pos'].astype(np.float32)
            nrm = p['nrm'] if p['nrm'] is not None else np.tile([0, 1, 0], (len(pos), 1))
            nrm8 = np.clip(np.round(nrm * 127), -127, 127).astype(np.int8)
            nrm8 = np.c_[nrm8, np.zeros((len(pos), 1), np.int8)]
            uv = (p['uv'] if p['uv'] is not None else np.zeros((len(pos), 2))).astype(np.float32)
            idx = p['tris'].reshape(-1)
            idx = idx.astype(np.uint16 if len(pos) < 65536 else np.uint32)
            lo, hi = np.minimum(lo, pos.min(0)), np.maximum(hi, pos.max(0))
            out.append({'tex': p['tex'], 'kind': p.get('kind', 'solid'), 'n': len(pos), 'm': len(idx), 'i32': idx.dtype == np.uint32, 'arrays': (pos, nrm8, uv, idx)})
        self.models[name] = {'parts': out, 'g': group, 'lo': [round(float(x), 2) for x in lo], 'hi': [round(float(x), 2) for x in hi]}

    def save(self, extra, alpha_files=()):
        uses, first = {}, {}
        for mod in self.models.values():
            for part in mod['parts']:
                if part['tex']:
                    uses.setdefault(part['tex'], set()).add(part['kind'])
                    first.setdefault(part['tex'], mod['g'])
        blobs = {}
        texman = {}

        def put(g, data):
            b = blobs.setdefault(g, bytearray())
            while len(b) % 4:
                b.append(0)
            off = len(b)
            b += data
            return off
        for mod in self.models.values():
            for part in mod['parts']:
                pos, nrm8, uv, idx = part.pop('arrays')
                part['g'] = mod['g']
                part['pos'], part['nrm'], part['uv'], part['idx'] = put(mod['g'], pos.tobytes()), put(mod['g'], nrm8.tobytes()), put(mod['g'], uv.tobytes()), put(mod['g'], idx.tobytes())
        for key, info in self.textures.items():
            if not info or not (key in uses or key in self.tex_group):
                continue
            im = self.images[key]
            keep = im.mode == 'RGBA' and (key in alpha_files or uses.get(key, set()) - {'solid'})
            bio = io.BytesIO()
            if keep:
                im.save(bio, 'PNG', optimize=True)
                mime = 'image/png'
            else:
                im.convert('RGB').save(bio, 'JPEG', quality=98, subsampling=0)
                mime = 'image/jpeg'
            g = self.tex_group.get(key) or first.get(key) or 'misc'
            data = bio.getvalue()
            texman[key] = {'g': g, 'off': put(g, data), 'len': len(data), 'mime': mime, 'w': info['w'], 'h': info['h'], 'alpha': bool(keep), 'afrac': info['afrac']}
        for key, r in self.raw.items():
            texman[key] = {'g': r['g'], 'off': put(r['g'], r['data']), 'len': len(r['data']), 'mime': r['mime'], 'w': r['w'], 'h': r['h'], 'alpha': True}
        groups = {}
        for g, b in sorted(blobs.items()):
            fn = 'g-%s.b64.txt' % re.sub(r'[^a-z0-9]+', '-', g.lower()).strip('-')
            text = base64.b64encode(bytes(b)).decode()
            open(os.path.join(self.out, fn), 'w').write(text)
            groups[g] = {'file': fn, 'b64len': len(text), 'bytes': len(b)}
        man = dict(extra, models=self.models, groups=groups, textures=texman)
        json.dump(man, open(os.path.join(self.out, 'models.json'), 'w'), separators=(',', ':'))
        return sum(g['bytes'] for g in groups.values())


def fxs(packs, name):
    t = packs.get(name)
    if t is None:
        return None
    t = t.decode('utf-8', errors='replace')
    mesh = re.search(r'<Mesh file="([^"]+)"', t)
    anims = re.findall(r'<Animation file="([^"]+)"(?:\s+ec="(\d+)")?', t)
    texs = re.findall(r'<Texture file="([^"]+)"', t)
    idle = next((a for a, ec in anims if ec == '1000'), None) or next((a for a, ec in anims if 'idle' in a.lower()), None)
    return {'mesh': mesh.group(1) if mesh else None, 'idle': idle, 'textures': texs}


BASE_MAPS = ('Diffuse', 'BaseTextureMap', 'BaseSampler', 'DiffuseTextureMap')


def mesh_material(mraw, texs):
    for mb in mraw.get('MaterialBindings') or []:
        mt = mb.get('Material') or {}
        ext = (mt.get('ExtendedData') or {}).get('value') or {}
        shader = ext.get('ShaderSet') or ''
        kind = 'skip' if 'Stencil' in shader else 'decal' if shader.startswith('LandmarkShader') else 'cut' if shader == 'SimpleShader' else 'solid'
        for mp in mt.get('Maps') or []:
            t = ((mp.get('Map') or {}).get('Texture') or {}).get('FromFileName')
            if mp.get('Usage') in BASE_MAPS and isinstance(t, str) and not t.startswith('#'):
                return os.path.splitext(os.path.basename(t.replace('\\', '/')))[0], kind
        if kind == 'skip':
            return None, kind
    diffs = [t for t in texs if re.search(r'_(diff|d)\.dds$', t, re.I)]
    return (diffs[0] if diffs else None), 'solid'


BUILT = re.compile(r'^(pl|hb)_|pillag|construct|^char$', re.I)
PILLAGED = re.compile(r'^hb_|construct', re.I)
BARE = re.compile(BUILT.pattern + r'|pasture|stonewall|camp|boat|crate|pearlfarm', re.I)


def member_parts(packs, bundle, fx, scale, cutout=False, skip=None):
    data = packs.get(fx['mesh'])
    g = gr2.load(data)
    r = g.root()
    rv = list(r.values())
    g2, r2, ms = model3d.meshes(data)
    if rv[model3d.FILE_SKELETONS]:
        adata = packs.get(fx['idle']) if fx['idle'] else None
        ga = gr2.load(adata) if adata else None
        try:
            ms, err = model3d.pose_meshes(g2, r2, ms, ga, model3d.vals(ga.root()) if ga else None)
            if ga:
                ms = [dict(m, tris=m['tris'][m['pos'][m['tris']][:, :, 2].max(1) > -30]) for m in ms]
        except ValueError as e:
            print('pose skipped', fx['mesh'], e)
    parts = []
    for m, mraw in zip(ms, r['Meshes']):
        if re.search(r'lod[1-9]|_shadow|collision|tree ?cut', str(m['name']), re.I) or (skip and skip.search(str(m['name']))):
            continue
        tex, kind = mesh_material(mraw, fx['textures'])
        if kind == 'skip':
            continue
        info = bundle.texture(packs, tex) if tex else None
        if cutout and kind == 'solid' and info and info.get('afrac', 0) > .3:
            kind = 'cut'
        parts.append(dict(m, pos=to_three(m['pos'] * scale), nrm=None if m['nrm'] is None else to_three(m['nrm']), tex=info['file'] if info else None, kind=kind))
    parts.sort(key=lambda p: p['kind'] != 'decal')
    return parts


def export_units(packs, bundle, types):
    arts, infos, members, forms = unit_art(packs)
    units, done, missing = {}, set(), []
    for ty in sorted(types):
        art = arts.get(ty)
        info = infos.get(art)
        if not info:
            missing.append((ty, art))
            continue
        mem = []
        for mt, cnt in info['members']:
            m = members.get(mt)
            if not m or not m['granny']:
                continue
            key = mt.replace('ART_DEF_UNIT_MEMBER_', '').lower()
            if key not in done:
                fx = fxs(packs, m['granny'])
                if not fx or not fx['mesh'] or packs.get(fx['mesh']) is None:
                    missing.append((ty, mt))
                    continue
                parts = member_parts(packs, bundle, fx, m['scale'])
                if not parts:
                    missing.append((ty, mt))
                    continue
                bundle.add('u_' + key, parts, 'units')
                done.add(key)
            mem.append(['u_' + key, cnt])
        if mem:
            units[ty] = {'members': mem, 'formation': forms.get(info['formation']) or forms.get('DefaultMelee')}
    return units, missing


def gr2_models(packs, bundle, fname, prefix, group):
    data = packs.get(fname)
    if data is None:
        return []
    g = gr2.load(data)
    r = g.root()
    g2, r2, ms = model3d.meshes(data)
    byname = {m['name']: (m, mr) for m, mr in zip(ms, r['Meshes'])}
    names = []
    for mo in r['Models']:
        parts = []
        for mb in mo['MeshBindings']:
            m, mr = byname.get(mb['Mesh']['Name'], (None, None))
            if m is None:
                continue
            tex, kind = mesh_material(mr, [])
            if kind == 'skip':
                continue
            info = bundle.texture(packs, tex) if tex else None
            parts.append(dict(m, pos=to_three(m['pos']), nrm=None if m['nrm'] is None else to_three(m['nrm']), tex=info['file'] if info else None, kind=kind))
        if not parts:
            continue
        parts.sort(key=lambda p: p['kind'] != 'decal')
        name = prefix + mo['Name'].lower()
        bundle.add(name, parts, group)
        names.append(name)
    return names


CITY_ERAS = ['anc', 'ren', 'ind', 'mod']
CASTLES = {'euro': 'euro', 'asia': 'asian', 'afri': 'african', 'amer': 'american', 'medit': 'medit'}


def export_cities(packs, bundle):
    out = {}
    for c in CULTURES:
        for era in CITY_ERAS:
            names = gr2_models(packs, bundle, '%s_%s_city.gr2' % (c, era), 'c_', 'cities' if era == 'anc' else 'cities-' + era)
            if names:
                out[c if era == 'anc' else c + '_' + era] = names
    return out


def export_walls(packs, bundle):
    walls, castles = {}, {}
    for c in CULTURES:
        names = gr2_models(packs, bundle, '%s_walls.gr2' % c, 'w_', 'walls')
        kinds = {k: n for n in names for k in ('gate', 'wall', 'tower') if n.startswith('w_' + k)}
        if len(kinds) == 3:
            walls[c] = kinds
        names = gr2_models(packs, bundle, '%s_castle.gr2' % CASTLES[c], 'k_', 'walls')
        if names:
            castles[c] = names[0]
    return walls, castles


def civ_cultures(packs):
    suffix = {'_EURO': 'euro', '_ASIA': 'asia', '_AFRI': 'afri', '_AMER': 'amer', '_MED': 'medit'}
    out = {}
    for t in xml_texts(packs, r'nomatch', '*Civilization*.xml'):
        for row in blocks(t, 'Row'):
            ty, suf = field(row, 'Type'), field(row, 'ArtStyleSuffix')
            if ty and ty.startswith('CIVILIZATION_') and suf in suffix:
                out[ty] = suffix[suf]
    return out


def export_forests(packs, bundle):
    out = {'tiles': []}
    for i in range(1, 5):
        d = packs.get('forest_tile%d.dds' % i)
        if d is not None:
            a = np.asarray(Image.open(io.BytesIO(d)).convert('L').resize((64, 64), Image.BILINEAR), dtype=np.uint8)
            out['tiles'].append(base64.b64encode(a.tobytes()).decode())
    for cont, name in FOREST_CONT.items():
        entry = {}
        for kind in ('forest', 'jungle'):
            data = packs.get('%s_%s_2.gr2' % (kind, name))
            if data is None:
                continue
            g2, r2, ms = model3d.meshes(data)
            info = bundle.texture(packs, '%s_%s_2' % (kind, name), 'forest-' + cont)
            ov = bundle.texture(packs, '%s_overlay_%s_2' % (kind, name), 'forest-' + cont)
            names = []
            for i, m in enumerate(ms):
                nm = 't_%s_%s_%d' % (cont, kind, i)
                bundle.add(nm, [dict(m, pos=to_three(m['pos']), nrm=None if m['nrm'] is None else to_three(m['nrm']), tex=info['file'] if info else None, kind='cut')], 'forest-' + cont)
                names.append(nm)
            entry[kind] = {'models': names, 'overlay': ov['file'] if ov else None}
        out[cont] = entry
    return out


CONTINENTS = {'Europe': 'euro', 'Asia': 'asia', 'Africa': 'afri', 'America': 'amer'}
CONT_TEX = {'grass': '%s_grassland_d', 'plains': '%s_plain_d', 'desert': '%s_desert_d', 'tundra': '%s_tundra_d', 'marsh': '%s_marsh_d', 'hill': '%s_tundra_hill_d', 'rock': '%s_mountain_base_d', 'peak': '%s_mountain_top_d'}
PIECE_TYPES = {'Grass Hill': 'hill', 'Plains Hill': 'hill', 'Desert Hill': 'hill', 'Tundra Hill': 'hill', 'Snow Hill': 'hill', 'Mountain': 'mtn'}


def dds_array(path):
    d = open(path, 'rb').read()
    h, w = struct.unpack('<II', d[12:20])
    if d[84:88] == b'$\x00\x00\x00':
        return np.frombuffer(d, np.uint16, w * h * 4, 128).reshape(h, w, 4)
    return np.frombuffer(d, np.uint8, w * h * 4, 128).reshape(h, w, 4)


def export_pieces(size=64):
    root = os.path.join(GAME, 'Assets', 'terrain', 'pieces')
    out = {}
    for typ, kind in PIECE_TYPES.items():
        for cont, key in CONTINENTS.items():
            d = os.path.join(root, typ, cont)
            if not os.path.isdir(d):
                continue
            for f in sorted(os.listdir(d)):
                if not f.endswith('.csv'):
                    continue
                lines = [l.strip() for l in open(os.path.join(d, f)).read().split('\n')]
                dims = [l.replace(' ', '') for l in lines if re.fullmatch(r'\d+,\s*\d+', l)]
                base = f[:-4]
                hp = os.path.join(d, base + '_H.dds')
                if not dims or dims[0] != '4,4' or not os.path.exists(hp):
                    continue
                H = dds_array(hp)[:, :, 0].astype(np.float32)
                HB = dds_array(os.path.join(d, base + '_H_BLEND.dds'))[:, :, 2].astype(np.float32)
                TB = dds_array(os.path.join(d, base + '_T_BLEND.dds'))[:, :, 2].astype(np.float32)
                rel = H - min(15163.0, float(H.min()))
                top = float(rel.max())
                if top < 1000:
                    continue
                q = lambda a, k: np.asarray(Image.fromarray(a.astype(np.float32), 'F').resize((size, size), Image.BILINEAR)) / k
                hsz = 128 if H.shape[0] >= 128 else size
                hq = np.clip(np.round(np.asarray(Image.fromarray(rel.astype(np.float32), 'F').resize((hsz, hsz), Image.BILINEAR)) / top * 255), 0, 255).astype(np.uint8)
                bq = np.clip(np.round(q(HB, 1)), 0, 255).astype(np.uint8)
                tq = np.clip(np.round(q(TB, 1)), 0, 255).astype(np.uint8)
                out.setdefault(key, {}).setdefault(kind + ':' + typ, []).append({'name': base, 'n': size, 'top': round(top), 'h': base64.b64encode(hq.tobytes()).decode(), 'hb': base64.b64encode(bq.tobytes()).decode(), 'tb': base64.b64encode(tq.tobytes()).decode()})
    return out


TERRAIN = {'snow': 'generic_snow_d', 'marsh': 'marsh_d', 'beach': 'euro_coast_d', 'shallow': 'euro_shallow_seas_d', 'deep': 'worl_ocean_floor_d'}


H_FALLBACK = {'tundra_d': 'generic_tundra_h', 'tundra_hill_d': 'generic_tundra_hill_h', 'grassland_d': 'euro_grassland_h', 'plain_d': 'euro_plain_h', 'desert_d': 'euro_desert_h', 'marsh_d': 'marsh_h', 'mountain_top_d': 'euro_mountain_top_h', 'mountain_base_d': 'euro_mountain_base_h'}


def height_for(packs, name, size):
    data = packs.get(name[:-2] + '_h.dds')
    if data is None:
        fb = next((v for k, v in H_FALLBACK.items() if name.endswith(k)), None)
        data = packs.get(fb + '.dds') if fb else None
    if data is None:
        return None
    h = np.asarray(Image.open(io.BytesIO(data)).convert('RGBA'), dtype=np.float32)
    src = h[:, :, 3] if h[:, :, 3].std() > 8 else h[:, :, :3].mean(2)
    sd = float(src.std())
    if sd < .5:
        return None
    src = np.clip((src - src.mean()) / (3 * sd) * .5 + .5, 0, 1) * 255
    return Image.fromarray(src.astype(np.float32), 'F').resize(size, Image.BILINEAR)


def terrain_file(packs, bundle, name, key, group):
    data = packs.get(name + '.dds')
    if data is None:
        return None
    im = Image.open(io.BytesIO(data)).convert('RGB')
    hm = height_for(packs, name, im.size)
    if hm is None:
        hm = Image.fromarray(np.asarray(im.convert('L')))
    rgba = im.copy()
    rgba.putalpha(Image.fromarray(np.clip(np.round(np.asarray(hm, dtype=np.float32)), 0, 255).astype(np.uint8)))
    bio = io.BytesIO()
    rgba.save(bio, 'WEBP', quality=98, alpha_quality=100, method=4)
    return bundle.add_raw(key, bio.getvalue(), 'image/webp', im.width, im.height, group)


def export_clouds(packs, bundle):
    out = []
    for i in (1, 2, 3):
        data = packs.get('fogcloudtile_dif_%02d.dds' % i)
        if data is None:
            continue
        im = Image.open(io.BytesIO(data)).convert('RGBA')
        bio = io.BytesIO()
        im.save(bio, 'WEBP', quality=98, alpha_quality=100, method=4)
        out.append(bundle.add_raw('cloud_%d' % i, bio.getvalue(), 'image/webp', im.width, im.height, 'clouds'))
    return out


CUBES = {'cube': {'euro': 'sunlight_europe_terrain.dds', 'asia': 'sunlight_asia_terrain.dds', 'afri': 'sunlight_africa_terrain.dds', 'amer': 'sunlight_america_terrain.dds'},
         'cubeobj': {'euro': 'europe_cubelight.dds', 'asia': 'asia_cubelight.dds', 'afri': 'africa_cubelight.dds', 'amer': 'americas_cubelight.dds'}}
LUTS = {'lut_fow': 'TerrainFOW_Generic_ColorKey.tga', 'lut_shadow': 'TerrainShadow_Generic_ColorKey.tga'}


def dxt1(buf, w, h):
    bw, bh = w // 4, h // 4
    b = np.frombuffer(buf[:bw * bh * 8], np.uint8).reshape(bh, bw, 8)
    c0 = b[..., 0].astype(np.uint32) | b[..., 1].astype(np.uint32) << 8
    c1 = b[..., 2].astype(np.uint32) | b[..., 3].astype(np.uint32) << 8

    def rgb(c):
        return np.stack([(c >> 11 & 31) * 255.0 / 31, (c >> 5 & 63) * 255.0 / 63, (c & 31) * 255.0 / 31], -1)
    a, z = rgb(c0), rgb(c1)
    gt = (c0 > c1)[..., None]
    pal = np.stack([a, z, np.where(gt, (2 * a + z) / 3, (a + z) / 2), np.where(gt, (a + 2 * z) / 3, 0)], 2)
    bits = b[..., 4].astype(np.uint32) | b[..., 5].astype(np.uint32) << 8 | b[..., 6].astype(np.uint32) << 16 | b[..., 7].astype(np.uint32) << 24
    out = np.zeros((bh, 4, bw, 4, 3))
    for y in range(4):
        for x in range(4):
            k = bits >> (2 * (4 * y + x)) & 3
            out[:, y, :, x] = np.take_along_axis(pal, k[..., None, None].repeat(3, -1), 2)[:, :, 0]
    return out.reshape(h, w, 3)


def export_cubes(packs, bundle, res):
    for kind, cont, name in [(k, c, n) for k, m in CUBES.items() for c, n in m.items()]:
        data = packs.get(name)
        if data is None or data[84:88] != b'DXT1':
            continue
        h, w = struct.unpack_from('<II', data, 12)
        mips = max(1, struct.unpack_from('<I', data, 28)[0])
        face = sum(max(1, (w >> m) // 4) * max(1, (h >> m) // 4) * 8 for m in range(mips))
        faces = [dxt1(data[128 + f * face:], w, h) for f in range(6)]
        im = Image.fromarray(np.clip(np.round(np.concatenate(faces, 1)), 0, 255).astype(np.uint8), 'RGB')
        bio = io.BytesIO()
        im.save(bio, 'PNG', optimize=True)
        res[cont + '_' + kind] = bundle.add_raw('terrain_%s_%s' % (cont, kind), bio.getvalue(), 'image/png', im.width, im.height, 'terrain-' + cont)


def export_luts(bundle, res):
    for k, name in LUTS.items():
        path = os.path.join(GAME, 'Assets', 'colorkeys', name)
        if not os.path.exists(path):
            continue
        lut = np.asarray(Image.open(path).convert('RGB')).reshape(-1, 3)[:32768].reshape(32, 32, 32, 3)
        img = np.zeros((32, 1024, 3), np.uint8)
        for z in range(32):
            img[:, z * 32:(z + 1) * 32] = lut[z]
        bio = io.BytesIO()
        Image.fromarray(img, 'RGB').save(bio, 'PNG', optimize=True)
        res[k] = bundle.add_raw('terrain_' + k, bio.getvalue(), 'image/png', 1024, 32, 'terrain-common')


GAME_CONTS = ['euro', 'asia', 'afri', 'amer']


def export_game_atlas(packs, bundle, res):
    img = np.zeros((64 + 256 * len(GAME_CONTS), 1024, 3), np.uint8)
    for row, name in ((0, LUTS['lut_fow']), (32, LUTS['lut_shadow'])):
        path = os.path.join(GAME, 'Assets', 'colorkeys', name)
        if not os.path.exists(path):
            return
        lut = np.asarray(Image.open(path).convert('RGB')).reshape(-1, 3)[:32768].reshape(32, 32, 32, 3)
        for z in range(32):
            img[row:row + 32, z * 32:(z + 1) * 32] = lut[z]
    for k, (kind, cont) in enumerate([(kd, c) for kd in ('cube', 'cubeobj') for c in GAME_CONTS]):
        data = packs.get(CUBES[kind][cont])
        if data is None or data[84:88] != b'DXT1':
            return
        h, w = struct.unpack_from('<II', data, 12)
        mips = max(1, struct.unpack_from('<I', data, 28)[0])
        face = sum(max(1, (w >> m) // 4) * max(1, (h >> m) // 4) * 8 for m in range(mips))
        faces = np.concatenate([dxt1(data[128 + f * face:], w, h) for f in range(6)], 1)
        img[64 + 128 * k:64 + 128 * (k + 1), :6 * w] = np.clip(np.round(faces), 0, 255).astype(np.uint8)
    bio = io.BytesIO()
    Image.fromarray(img, 'RGB').save(bio, 'PNG', optimize=True)
    res['game'] = bundle.add_raw('terrain_game', bio.getvalue(), 'image/png', 1024, img.shape[0], 'terrain-common')


def export_terrain(packs, bundle):
    res = {}
    for k, name in TERRAIN.items():
        info = terrain_file(packs, bundle, name, 'terrain_' + k, 'terrain-common')
        if info:
            res[k] = info
    for cont in CONTINENTS.values():
        for k, pat in CONT_TEX.items():
            info = terrain_file(packs, bundle, pat % cont, 'terrain_%s_%s' % (cont, k), 'terrain-' + cont)
            if info:
                res[cont + '_' + k] = info
    data = packs.get('waterbumps.dds')
    if data is not None:
        h = np.asarray(Image.open(io.BytesIO(data)).convert('RGBA'), dtype=np.float32)[:, :, 3] / 255.0
        gx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * 4.0
        gy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * 4.0
        n = np.stack([-gx, -gy, np.ones_like(h)], 2)
        n /= np.linalg.norm(n, axis=2, keepdims=True)
        im = Image.fromarray(np.round((n * .5 + .5) * 255).astype(np.uint8), 'RGB')
        bio = io.BytesIO()
        im.save(bio, 'PNG', optimize=True)
        res['waternrm'] = bundle.add_raw('terrain_waternrm', bio.getvalue(), 'image/png', im.width, im.height, 'terrain-common')
    export_cubes(packs, bundle, res)
    export_luts(bundle, res)
    export_game_atlas(packs, bundle, res)
    return res


def export_crops(packs, bundle):
    out = {}
    for key, name in (('euro', 'europe'), ('asia', 'asia'), ('afri', 'africa'), ('amer', 'america')):
        files = [bundle.texture(packs, 'crops_%s_%02d_d' % (name, i), 'crops-' + key) for i in range(1, 9)]
        out[key] = [f['file'] for f in files if f]
    d = bundle.texture(packs, 'crops_destroyed_01_d', 'imp-IMPROVEMENT_FARM')
    out['pillaged'] = [d['file']] if d else []
    return out


ERA_PREF = ['Medieval', 'Ancient', 'Any', 'Classical', 'Renaissance', 'Industrial', 'Modern']


def landmark_rows(packs):
    rows = []
    for t in xml_texts(packs, r'civ5artdefines_landmarks.*\.xml', 'Civ5ArtDefines_Landmarks*.xml'):
        for b in blocks(t, 'LandmarkArtInfo'):
            rows.append({k: field(b, k) for k in ('Era', 'State', 'ImprovementType', 'ResourceType', 'LayoutHandler', 'fScale', 'bTerrainContour', 'FXSXML')})
    return rows


def art_tags(packs, pattern, prefix):
    tags = {}
    for t in xml_texts(packs, r'nomatch', pattern):
        for row in blocks(t, 'Row'):
            ty, art = field(row, 'Type'), field(row, 'ArtDefineTag')
            if ty and art and ty.startswith(prefix):
                tags[ty] = art
    return tags


def landmark_entry(packs, bundle, cand, generic, group, bare=False):
    def rank(r):
        res = r['ResourceType'] or ''
        return (0 if not generic or res in ('ART_DEF_RESOURCE_NONE', 'ART_DEF_RESOURCE_ALL') else 1, ERA_PREF.index(r['Era']) if r['Era'] in ERA_PREF else 9)
    entry = {'layout': None, 'contour': False, 'built': [], 'pillaged': []}
    for state, key in ((('Any', 'Constructed'), 'built'), (('Pillaged',), 'pillaged')):
        pool = sorted([r for r in cand if r['State'] in state], key=rank)
        if pool:
            best = rank(pool[0])
            pool = [r for r in pool if rank(r) == best][:4]
        for r in pool:
            fx = fxs(packs, os.path.basename(r['FXSXML'].replace('\\', '/')))
            if not fx or not fx['mesh'] or packs.get(fx['mesh']) is None:
                continue
            name = 'i_' + os.path.splitext(os.path.basename(r['FXSXML'].replace('\\', '/')))[0].lower() + ('' if key == 'built' else '#p') + ('#r' if bare else '')
            if name in entry[key]:
                continue
            if name not in bundle.models:
                parts = member_parts(packs, bundle, fx, float(r['fScale'] or 1), cutout=True, skip=BARE if bare else BUILT if key == 'built' else PILLAGED)
                if not parts:
                    continue
                bundle.add(name, parts, group)
            entry[key].append(name)
            entry['layout'] = entry['layout'] or r['LayoutHandler']
            entry['contour'] = entry['contour'] or r['bTerrainContour'] == 'True'
    return entry if entry['built'] else None


def export_improvements(packs, bundle, imps, rows):
    tags = art_tags(packs, 'CIV5Improvements*.xml', 'IMPROVEMENT_')
    out = {}
    for imp in sorted(imps):
        art = tags.get(imp, imp.replace('IMPROVEMENT_', 'ART_DEF_IMPROVEMENT_'))
        cand = [r for r in rows if re.fullmatch(re.escape(art) + r'\d*', r['ImprovementType'] or '') and r['FXSXML'] and not re.search(r'super|truffle', r['FXSXML'], re.I)]
        entry = landmark_entry(packs, bundle, cand, True, 'imp-' + imp) if cand else None
        if entry:
            out[imp] = entry
    return out


def export_resources(packs, bundle, rows, wanted):
    imp_rev = {v: k for k, v in art_tags(packs, 'CIV5Improvements*.xml', 'IMPROVEMENT_').items()}
    out = {}
    for res, art in sorted(art_tags(packs, 'CIV5Resources*.xml', 'RESOURCE_').items()):
        if res not in wanted:
            continue
        cand = [r for r in rows if r['ResourceType'] == art and r['FXSXML']]
        entry = {}
        shared = {r['FXSXML'].lower() for r in cand if r['ImprovementType'] != 'ART_DEF_IMPROVEMENT_NONE'}
        for ia in sorted(set(r['ImprovementType'] for r in cand)):
            sub = [r for r in cand if r['ImprovementType'] == ia]
            bare = ia == 'ART_DEF_IMPROVEMENT_NONE' and any(r['FXSXML'].lower() in shared for r in sub)
            e = landmark_entry(packs, bundle, sub, False, 'res-' + res, bare)
            if e:
                entry['NONE' if ia == 'ART_DEF_IMPROVEMENT_NONE' else imp_rev.get(ia, ia.replace('ART_DEF_', ''))] = e
        if entry:
            out[res] = entry
    return out


if __name__ == '__main__':
    out, puzzles = sys.argv[1], sys.argv[2:]
    types, imps, ress = set(), set(), set()
    for f in puzzles:
        s = json.load(open(f))['snapshot']
        for u in s['units']:
            types.add(u['type'])
        for p in s['plots']:
            if p[8]:
                imps.add(p[8])
            if len(p) > 15 and p[15]:
                ress.add(p[15])
    packs = Packs()
    bundle = Bundle(out)
    units, missing = export_units(packs, bundle, types)
    cities = export_cities(packs, bundle)
    walls, castles = export_walls(packs, bundle)
    forests = export_forests(packs, bundle)
    rows = landmark_rows(packs)
    improvements = export_improvements(packs, bundle, imps, rows)
    resources = export_resources(packs, bundle, rows, ress)
    terrain = export_terrain(packs, bundle)
    terrain['clouds'] = export_clouds(packs, bundle)
    crops = export_crops(packs, bundle)
    pieces = export_pieces()
    alpha = [e['overlay'] for k, v in forests.items() if k != 'tiles' for e in v.values() if e['overlay']]
    n = bundle.save(alpha_files=alpha, extra={'units': units, 'cities': cities, 'walls': walls, 'castles': castles, 'forests': forests, 'improvements': improvements, 'resources': resources, 'terrain': terrain, 'crops': crops, 'pieces': pieces, 'cultures': civ_cultures(packs)})
    print('pieces', {c: {k: len(v) for k, v in t.items()} for c, t in pieces.items()})
    print('improvements', {k: (v['layout'], len(v['built']), len(v['pillaged'])) for k, v in improvements.items()}, 'missing', sorted(imps - set(improvements)))
    print('units', len(units), 'of', len(types), 'models', len(bundle.models), 'bytes', n, 'textures', sum(1 for v in bundle.textures.values() if v))
    print('missing', missing)
