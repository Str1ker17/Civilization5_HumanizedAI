import sys
p = sys.argv[1]
s = open(p, encoding="utf-8").read()
subs = [
 ('выбор верования вне списка E93.', 'выбор верования вне списка {econ-rel-beliefs}.'),
 ('или план дал городу заказ. При перевыборе здание в работе остаётся кандидатом. За исключением E5, E7.', 'или план дал городу заказ. При перевыборе здание в работе остаётся кандидатом. За исключением {econ-prod-plan-order}, {econ-prod-emergency}.'),
 ('"measured", exc=["E5", "E7"])', '"measured", exc=["econ-prod-plan-order", "econ-prod-emergency"])'),
 ('иначе атака. За исключением E7.",', 'иначе атака. За исключением {econ-prod-emergency}.",'),
 ('    exc=["E7"])', '    exc=["econ-prod-emergency"])'),
 ('За исключением E3: разведчик столицы', 'За исключением {econ-prod-scout}: разведчик столицы'),
 ('    exc=["E3"])', '    exc=["econ-prod-scout"])'),
 ('"не измерено как целое; отдельные ступени см. E9-E22"', '"не измерено как целое; отдельные ступени см. соседние правила раздела"'),
 ('Когда поселенец нужен (E47, E48, E50)', 'Когда поселенец нужен ({econ-set-cap}, {econ-set-city-ready}, {econ-set-site-exists})'),
 ('почти всех зданий. За исключением E5, E6, E7, E18, E19.', 'почти всех зданий. За исключением {econ-prod-plan-order}, {econ-prod-scout}, {econ-prod-emergency}, {econ-space-projects}, {econ-space-parts}.'),
 ('exc=["E5", "E6", "E7", "E18", "E19"])', 'exc=["econ-prod-plan-order", "econ-prod-scout", "econ-prod-emergency", "econ-space-projects", "econ-space-parts"])'),
 ('лодка доплывает (E66)', 'лодка доплывает ({econ-boat-reach})'),
 ('при Свободе (E41) бесполезен', 'при Свободе ({econ-pol-freedom}) бесполезен'),
 ('+400 к ценности. За исключением E19.",', '+400 к ценности. За исключением {econ-fallback-wonder}.",'),
 ('    exc=["E19"])', '    exc=["econ-fallback-wonder"])'),
 ('Ценность = доходы (E24) + счастье (E25) + слоты (E26) + космический ресурс (E27) - содержание (E28) + открытие национального чуда (E29) + военная ценность (E30).',
  'Ценность = доходы ({econ-bld-yields}) + счастье ({econ-bld-happiness}) + слоты ({econ-bld-slots}) + космический ресурс ({econ-bld-space-resource}) - содержание ({econ-bld-maintenance}) + открытие национального чуда ({econ-bld-unlock}) + военная ценность ({econ-bld-war}).'),
 ('Здание ценится по всем доходам с весами E3:', 'Здание ценится по всем доходам с весами {econ-yield-weights}:'),
 ('на пути к ней. За исключением E31.",', 'на пути к ней. За исключением {econ-tech-space}.",'),
 ('    exc=["E31"])', '    exc=["econ-tech-space"])'),
 ('Бесплатный тех выбирается так же. За исключением E31, E32.",', 'Бесплатный тех выбирается так же. За исключением {econ-tech-space}, {econ-tech-beeline}.",'),
 ('    exc=["E31", "E32"])', '    exc=["econ-tech-space", "econ-tech-beeline"])'),
 ('кроме списка E37.', 'кроме списка {econ-pol-list}.'),
 ('но при E39 не работает.', 'но при {econ-pol-freedom} не работает.'),
 ('Остальные доходы с весами E3.', 'Остальные доходы с весами {econ-yield-weights}.'),
 ('по общему счёту). За исключением E41, E42.",', 'по общему счёту). За исключением {econ-cit-avoid-unhappy}, {econ-cit-avoid-settler}.",'),
 ('"measured", exc=["E41", "E42"])', '"measured", exc=["econ-cit-avoid-unhappy", "econ-cit-avoid-settler"])'),
 ('с худшей клетки по счёту E43,', 'с худшей клетки по счёту {econ-cit-food-weight},'),
 ('место со счётом 40+ (E50, E51)', 'место со счётом 40+ ({econ-site-score}, {econ-site-filter})'),
 ('на пути безопасна (E56).', 'на пути безопасна ({econ-settler-danger}).'),
 ('без проверки пути. За исключением E54.",', 'без проверки пути. За исключением {econ-settler-found-here}.",'),
 ('"measured", exc=["E54"])', '"measured", exc=["econ-settler-found-here"])'),
 ('"fin38 (это правило и E55) против fin37:', '"fin38 (это правило и {econ-settler-no-site}) против fin37:'),
 ('"fin38 вместе с E54 (см. E54).",', '"fin38 вместе с {econ-settler-found-here} (см. там).",'),
 ('он продолжает. За исключением E57.",', 'он продолжает. За исключением {econ-wrk-flee}.",'),
 ('"measured", exc=["E57"])', '"measured", exc=["econ-wrk-flee"])'),
 ('по приросту доходов с весами E3.', 'по приросту доходов с весами {econ-yield-weights}.'),
 ('Дороги считаются отдельно (E64);', 'Дороги считаются отдельно ({econ-wrk-roads});'),
 ('в пакете v54 (см. E58).",', 'в пакете v54 (см. {econ-wrk-continue}).",'),
 ('затем армия и ГГ (E83, E85), затем покупки экономики по порядку E72-E79.', 'затем армия и ГГ ({econ-cs-trim-army}, {econ-cs-bully}), затем покупки экономики по порядку: {econ-buy-space-parts}, {econ-buy-worker}, {econ-buy-boat}, {econ-buy-lux-plot}, {econ-buy-resource-plot}, {econ-cs-gift-ally}, {econ-buy-strong-plot}, {econ-buy-building}, {econ-cs-gift-friend}.'),
 ('в самом маленьком городе. За исключением E73.",', 'в самом маленьком городе. За исключением {econ-buy-space-parts}.",'),
 ('    exc=["E73"])', '    exc=["econ-buy-space-parts"])'),
 ('Если городу не хватает лодок (E10,', 'Если городу не хватает лодок ({econ-prod-boats},'),
 ('ради роскоши, которой нет. За исключением E73, E75.",', 'ради роскоши, которой нет. За исключением {econ-buy-space-parts}, {econ-buy-worker}.",'),
 ('"measured", exc=["E73", "E75"])', '"measured", exc=["econ-buy-space-parts", "econ-buy-worker"])'),
 ('которой у него нет. За исключением E73, E75, E76.",', 'которой у него нет. За исключением {econ-buy-space-parts}, {econ-buy-worker}, {econ-buy-boat}.",'),
 ('    exc=["E73", "E75", "E76"])', '    exc=["econ-buy-space-parts", "econ-buy-worker", "econ-buy-boat"])'),
 ('по заданию ГГ. За исключением E73, E75, E76, E77.",', 'по заданию ГГ. За исключением {econ-buy-space-parts}, {econ-buy-worker}, {econ-buy-boat}, {econ-buy-lux-plot}.",'),
 ('    exc=["E73", "E75", "E76", "E77"])', '    exc=["econ-buy-space-parts", "econ-buy-worker", "econ-buy-boat", "econ-buy-lux-plot"])'),
 ('"После подарка союзнику (E83) ИИ покупает', '"После подарка союзнику ({econ-cs-gift-ally}) ИИ покупает'),
 ('(ресурс +60), лучшую. За исключением E73, E75-E78, E83.",', '(ресурс +60), лучшую. За исключением {econ-buy-space-parts}, {econ-buy-worker}, {econ-buy-boat}, {econ-buy-lux-plot}, {econ-buy-resource-plot}, {econ-cs-gift-ally}.",'),
 ('"не измерено отдельно; в пакете v56 (см. E72)",', '"не измерено отдельно; в пакете v56 (см. {econ-buy-order})",'),
 ('    exc=["E73", "E75", "E76", "E77", "E78", "E83"])', '    exc=["econ-buy-space-parts", "econ-buy-worker", "econ-buy-boat", "econ-buy-lux-plot", "econ-buy-resource-plot", "econ-cs-gift-ally"])'),
 ('не покупаются никогда. За исключением E73, E75-E79, E83.",', 'не покупаются никогда. За исключением {econ-buy-space-parts}, {econ-buy-worker}, {econ-buy-boat}, {econ-buy-lux-plot}, {econ-buy-resource-plot}, {econ-cs-gift-ally}, {econ-buy-strong-plot}.",'),
 ('"measured", exc=["E73", "E75", "E76", "E77", "E78", "E79", "E83"])', '"measured", exc=["econ-buy-space-parts", "econ-buy-worker", "econ-buy-boat", "econ-buy-lux-plot", "econ-buy-resource-plot", "econ-cs-gift-ally", "econ-buy-strong-plot"])'),
 ('покупки клеток и зданий. За исключением E73, E75-E78.",', 'покупки клеток и зданий. За исключением {econ-buy-space-parts}, {econ-buy-worker}, {econ-buy-boat}, {econ-buy-lux-plot}, {econ-buy-resource-plot}.",'),
 ('"measured", exc=["E73", "E75", "E76", "E77", "E78"])', '"measured", exc=["econ-buy-space-parts", "econ-buy-worker", "econ-buy-boat", "econ-buy-lux-plot", "econ-buy-resource-plot"])'),
 ('пока влияние ниже порога дружбы + 2. За исключением E73, E80.",', 'пока влияние ниже порога дружбы + 2. Только если за ход ничего не куплено. За исключением {econ-buy-space-parts}, {econ-buy-building}.",'),
 ('    exc=["E73", "E80"])', '    exc=["econ-buy-space-parts", "econ-buy-building"])'),
 ('или мирная цель E16)', 'или мирная цель из {econ-army-stock-war})'),
 ('Ветка ожидания в лучшем городе работает только при Порядке, при E39 мертва.', 'Ветка ожидания в лучшем городе работает только при Порядке, при {econ-pol-freedom} мертва.'),
 ('если расселение разрешено (E47)', 'если расселение разрешено ({econ-set-cap})'),
]
for a, b in subs:
    n = s.count(a)
    if n != 1:
        print("MISS", n, a[:70]); continue
    s = s.replace(a, b)
old = '''# assign ids
for i, r in enumerate(R):
    r["id"] = "E%d" % (i + 1)
'''
new = '''# assign ids
import re
ids = {}
for i, r in enumerate(R):
    r["id"] = "E%d" % (i + 1)
    ids[r["key"]] = r["id"]
for r in R:
    for f in ("rule", "impact", "title", "source", "code"):
        r[f] = re.sub(r"\\{([a-z0-9-]+)\\}", lambda m: ids[m.group(1)], r[f])
    r["except"] = [ids[k] for k in r["except"]]
'''
assert s.count(old) == 1
s = s.replace(old, new)
open(p, "w", encoding="utf-8").write(s)
