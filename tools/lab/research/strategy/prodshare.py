import sys, os, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lib
G = {
    'food': 'Овин Маяк Рабочая_лодка Водяная_мельница Амбар Акведук Сад Плавучий_рынок',
    'trade': 'Грузовой_корабль Караван',
    'happy': 'Арена Цирк Колизей Зоопарк Большой_цирк Ипподром Термы Хаммам',
    'army': 'Воины Лучники Копейщики Гоплиты Гетайры Боевые_слоны Меткие_лучники Мечники Пикинеры Арбалетчики Рыцари Трирема Великий_галеас Галеас Стены Замок Конюшня Катапульты Требушет Йомены Боевые_колесницы Всадники Длиннолучники Кузница Казармы Оружейная Бессмертные Осадная_башня Дромон Лучники_на_колесницах Конные_лучники',
    'scout': 'Разведчики',
    'settler': 'Поселенцы',
    'worker': 'Рабочие',
    'wonder': 'Александрийская_библиотека Висячие_сады Галикарнасский_мавзолей Парфенон Петра Стоунхендж Терракотовая_армия Фаросский_маяк Храм_Артемиды Чичен-Ица Оракул Колосс Великая_стена Пирамиды Мачу-Пикчу Статуя_Зевса Национальный_эпос Нац._колледж Гильдия_писателей',
    'science': 'Библиотека',
    'culture/faith': 'Монумент Святилище Храм Зиккурат',
    'gold': 'Рынок Монетный_двор Агора Базар',
    'prodbld': 'Каменная_мастерская Мастерская_каменотесов Мастерская',
}
CAT = {n: k for k, v in G.items() for n in v.split()}
ORDER = ['settler', 'worker', 'food', 'wonder', 'science', 'happy', 'army', 'scout', 'trade', 'culture/faith', 'gold', 'prodbld', 'other']
rng = [tuple(int(x) for x in r.split('-')) for r in os.environ.get('RNG', '1-50,51-100').split(',')]
tot = {r: collections.defaultdict(collections.Counter) for r in rng}
for gname in sys.argv[1:]:
    g = lib.G(gname)
    for t in g.turns:
        for (o, cid), c in g.cities[t].items():
            if o not in g.majors: continue
            k = 'H' if o == 0 else 'AI'
            cat = CAT.get(c['build'], 'other')
            for r in rng:
                if r[0] <= t <= r[1]:
                    tot[r][(gname, k)][cat] += int(c['prod'])
for r in rng:
    print('T%d-T%d share of production by queue category' % r)
    agg = {'H': collections.Counter(), 'AI': collections.Counter()}
    for (gn, k), v in sorted(tot[r].items()):
        s = sum(v.values()) or 1
        agg[k].update(v)
        print('  %-10s %-2s %6d ' % (gn, k, s) + ' '.join('%s=%.0f%%' % (x, 100 * v[x] / s) for x in ORDER))
    for k, v in agg.items():
        s = sum(v.values()) or 1
        print('  %-10s %-2s %6d ' % ('ALL', k, s) + ' '.join('%s=%.0f%%' % (x, 100 * v[x] / s) for x in ORDER))
