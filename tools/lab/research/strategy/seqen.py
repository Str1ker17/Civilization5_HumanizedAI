import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lib
TR = {'Разведчики': 'Scout', 'Рабочие': 'Worker', 'Поселенцы': 'Settler', 'Маяк': 'Lighthouse', 'Овин': 'Barn', 'Амбар': 'Granary', 'Храм_Артемиды': 'ToA', 'Рабочая_лодка': 'Workboat', 'Арена': 'Colosseum', 'Цирк': 'Circus', 'Александрийская_библиотека': 'GreatLibrary', 'Висячие_сады': 'HangingGardens', 'Меткие_лучники': 'CompBow', 'Библиотека': 'Library', 'Копейщики': 'Spearman', 'Грузовой_корабль': 'CargoShip', 'Стены': 'Walls', 'Рынок': 'Market', 'Мастерская': 'Workshop', 'Кузница': 'Forge', 'Собор_Святой_Софии': 'HagiaSophia', 'Университет': 'University', 'Воины': 'Warriors', 'Галикарнасский_мавзолей': 'Mausoleum', 'Каменная_мастерская': 'StoneWorks', 'Конюшня': 'Stable', 'Святилище': 'Shrine', 'Храм': 'Temple', 'Мастерская_каменотесов': 'Stonemason', 'Водяная_мельница': 'Watermill', 'Петра': 'Petra', 'Трирема': 'Trireme', 'Большой_цирк': 'CircusMaximus', 'Мачу-Пикчу': 'MachuPicchu', 'Амфитеатр': 'Amphitheater', 'Караван': 'Caravan', 'Фаросский_маяк': 'GreatLighthouse', 'Петра': 'Petra', 'Нац._колледж': 'NatCollege', 'Колосс': 'Colossus', 'Зиккурат': 'Ziggurat', 'Стоунхендж': 'Stonehenge', 'Парфенон': 'Parthenon', 'Чичен-Ица': 'ChichenItza', 'Пизанская_башня': 'LeaningTower', 'Лучники': 'Archers', 'Лучники_на_колесницах': 'ChariotArcher', 'Осадная_башня': 'SiegeTower', 'Всадники': 'Horseman', 'Монетный_двор': 'Mint', 'Статуя_Зевса': 'Zeus', 'Национальный_эпос': 'NatEpic', 'Оракул': 'Oracle', 'Катапульты': 'Catapult', 'Пайридаэза': 'Pairidaeza', 'Литейный_завод': 'Ironworks', 'Двор_сатрапа': 'SatrapCourt', 'Сад': 'Garden', 'Монумент': 'Monument'}
for gname in sys.argv[1:]:
    g = lib.G(gname)
    found = {}
    for t in g.turns:
        for (o, cid), c in g.cities[t].items():
            if o == 0 and int(c['original']) == 0: found.setdefault((o, cid), t)
    ks = sorted(found, key=lambda k: found[k])[:3]
    print(gname)
    for i, k in enumerate(ks):
        seq = []
        for t in g.turns:
            c = g.cities[t].get(k)
            if not c: continue
            b = c['build']
            if not seq or seq[-1][1] != b: seq.append((t, b))
        n = 12 if i == 0 else 8
        print('  %s T%d: %s' % ('capital' if i == 0 else 'city%d' % (i + 1), found[k], ' > '.join('%s T%d' % (TR.get(b, b), t) for t, b in seq[:n] if b)))
