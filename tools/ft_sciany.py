# Analiza scian w mapach FT (wyniki w PLAN.md, E2): co stoi przy koncach segmentow i z czym lacza sie narozniki.
#   python -I tools/ft_sciany.py build/studio_home/FT/mapy
import json, os, re, sys, collections
root = sys.argv[1]
T = 0.01
seg_end = collections.Counter()      # (dir, koniec, sasiad) -> n
corner = collections.Counter()       # (dir naroznika, frozenset((bok, dir segmentu))) -> n
offs = collections.Counter()         # (dir, x%6, y%6) polozenie w kratce 6x6
fam_dirs = collections.defaultdict(collections.Counter)
nmaps = nwalls = 0
def info(name):
    base = name.rsplit('/', 1)[-1]
    parts = base.split('_')
    d = parts[-1].upper() if parts[-1].upper() in ('NE','NW','SE','SW') else '?'
    return base, d, '_'.join(parts[:4])
def touch(a, b):
    return all(a[k] <= b[k] + b[k+3] + T and b[k] <= a[k] + a[k+3] + T for k in range(2)) and \
           a[2] < b[2] + b[5] - T and b[2] < a[2] + a[5] - T
for m in sorted(os.listdir(root)):
    p = os.path.join(root, m)
    if not os.path.exists(os.path.join(p, 'mapa.json')): continue
    iso = json.load(open(os.path.join(p, 'iso.json'), encoding='utf-8'))
    spr = {}
    for o in iso['Obrazy']:
        for s in o['Sprajty']: spr[(o['Plik'], s['Komorka'])] = s
    mp = json.load(open(os.path.join(p, 'mapa.json'), encoding='utf-8'))
    objs = []
    for o in mp['Obiekty']:
        s = spr.get((o.get('Obraz'), o.get('Komorka')))
        if not s or not re.search(r'_wall_', s['Nazwa'], re.I) or s['SZ'] < 4: continue
        b = (o['X'] + s['DX'], o['Y'] + s['DY'], o['Z'] + s['Z'], s['SX'], s['SY'], s['SZ'])
        base, d, fam = info(s['Nazwa'])
        kind = 'naroznik' if max(s['SX'], s['SY']) <= 2 else 'X' if s['SX'] > s['SY'] else 'Y'
        objs.append((b, base, d, fam, kind))
    nmaps += 1; nwalls += len(objs)
    grid = collections.defaultdict(list)
    for i, (b, *_r) in enumerate(objs):
        for gx in range(int(b[0] // 6) - 1, int((b[0] + b[3]) // 6) + 2):
            for gy in range(int(b[1] // 6) - 1, int((b[1] + b[4]) // 6) + 2): grid[(gx, gy)].append(i)
    def near(i):
        b = objs[i][0]; seen = set()
        for gx in range(int(b[0] // 6), int((b[0] + b[3]) // 6) + 1):
            for gy in range(int(b[1] // 6), int((b[1] + b[4]) // 6) + 1):
                for j in grid[(gx, gy)]:
                    if j != i and j not in seen and touch(b, objs[j][0]): seen.add(j); yield j
    for i, (b, base, d, fam, kind) in enumerate(objs):
        fam_dirs[fam][(kind, d)] += 1
        if kind != 'naroznik': offs[(kind, d, round(b[0] % 6, 2), round(b[1] % 6, 2))] += 1
        nb = list(near(i))
        if kind == 'naroznik':
            sides = set()
            for j in nb:
                c, _, dj, _, kj = objs[j]
                if kj == 'naroznik': continue
                if kj == 'X': side = '-X' if c[0] + c[3] <= b[0] + T else '+X' if c[0] >= b[0] + b[3] - T else 'w srodku'
                else:         side = '-Y' if c[1] + c[4] <= b[1] + T else '+Y' if c[1] >= b[1] + b[4] - T else 'w srodku'
                sides.add((side, kj + ':' + dj))
            corner[(d, frozenset(sides))] += 1
            continue
        ax = 0 if kind == 'X' else 1
        for end, at in (('-', b[ax]), ('+', b[ax] + b[ax + 3])):
            found = []
            for j in nb:
                c, _, dj, _, kj = objs[j]
                lo, hi = c[ax], c[ax] + c[ax + 3]
                if end == '+' and lo >= at - T or end == '-' and hi <= at + T or lo < at - T < hi or lo < at + T < hi and kj != kind:
                    if kj == kind and not (lo >= at - T if end == '+' else hi <= at + T): continue
                    found.append('naroznik:' + dj if kj == 'naroznik' else ('ciag:' if kj == kind else 'poprzeczna:') + dj)
            seg_end[(kind + ':' + d, end, ' + '.join(sorted(set(found))) or 'nic')] += 1
print(f'map {nmaps}, scian (pudlo SZ>=4, nazwa _Wall_) {nwalls}\n')
print('== polozenie segmentow w kratce 6x6 (rodzaj, kierunek, X%6, Y%6) - najczestsze')
for k, v in offs.most_common(12): print(f'{v:7}  {k}')
print('\n== konce segmentow: co dotyka (rodzaj:kierunek, koniec, sasiedzi)')
by = collections.defaultdict(list)
for (sd, end, f), v in seg_end.items(): by[(sd, end)].append((v, f))
for k in sorted(by):
    tot = sum(v for v, _ in by[k])
    print(f'{k[0]} koniec {k[1]}  ({tot}):  ' + ';  '.join(f'{f} {100*v/tot:.0f}%' for v, f in sorted(by[k], reverse=True)[:6]))
print('\n== narozniki: z ktorej strony jakie segmenty (najczestsze uklady)')
cby = collections.defaultdict(list)
for (d, s), v in corner.items(): cby[d].append((v, s))
for d in sorted(cby):
    tot = sum(v for v, _ in cby[d])
    print(f'naroznik {d} ({tot}):')
    for v, s in sorted(cby[d], key=lambda t: -t[0])[:5]: print(f'   {100*v/tot:3.0f}%  ' + (', '.join(f'{a} {b}' for a, b in sorted(s)) or 'sam'))
print('\n== zestawy scian (najczestsze): ile segmentow X/Y i naroznikow wg kierunku')
for fam, c in sorted(fam_dirs.items(), key=lambda t: -sum(t[1].values()))[:10]:
    print(f'{sum(c.values()):6}  {fam:40} ' + '  '.join(f'{k}:{d} {v}' for (k, d), v in sorted(c.items())))
