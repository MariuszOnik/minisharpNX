# Grupy kafli FreeFT (data/tile_group.xml, GPL 3 - dane zostaja poza repo) -> <katalog kafli>/grupy.json dla edytora map.
# Grupa = 8 pol brzegu (0 bok -X, 1 rog -X-Y, 2 bok -Y, 3 rog +X-Y, 4 bok +X, 5 rog +X+Y, 6 bok +Y, 7 rog -X+Y;
# (x, z) FreeFT = nasze (-Y, -X): sprawdzone na mapach FT, 99,3% zgodnych brzegow), wartosc = rodzaj powierzchni.
#   python -I tools/ft_grupy.py ../FreeFT/data/tile_group.xml build/karta/minisharpnx/FT/kafle/grupy.json
import json, re, sys
t = open(sys.argv[1], encoding='utf-8').read()
groups = [[int(v) for v in re.findall(r'side_surf_\d="(-?\d+)"', g)] for g in re.findall(r'<group ([^/]*)/>', t)]
tiles = [{'Nazwa': n, 'Grupa': int(g), 'Brudny': int(d)}
         for n, g, d in re.findall(r'<entry tile="([^"]+)" group_id="(\d+)" is_dirty="(\d)"', t)]
assert all(len(g) == 8 for g in groups)
json.dump({'Grupy': groups, 'Kafle': tiles}, open(sys.argv[2], 'w', encoding='utf-8'), ensure_ascii=False)
print(f'{sys.argv[2]}: grup {len(groups)}, kafli {len(tiles)}')
