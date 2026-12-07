# Tworzy sdk/examples/SprajtyFT/przyklad.spr: mały sztuczny sprajt w formacie Fallout Tactics (jak w FreeFT:
# src/game/sprite_legacy.cpp, src/gfx/packed_texture.cpp), żeby przykład i test nie potrzebowały plików z gry.
# Niezależny od MiniSharpa (zlib z Pythona). Uruchom: python tools/make_ft_sample.py
import os, struct, zlib

def i16(v): return struct.pack('<h', v)
def i32(v): return struct.pack('<i', v)
def text(s): return i32(len(s)) + s.encode('ascii')

def palette(colors):                       # kolory (r, g, b) -> 4 bajty B, G, R, A
    return i32(len(colors)) + b''.join(bytes((b, g, r, 0)) for r, g, b in colors)

def rle(pixels, w):
    """pixels: lista (rodzaj, indeks, alfa) w kolejności wierszy; ciągi tego samego rodzaju -> polecenia"""
    out, i = b'', 0
    while i < len(pixels):
        kind = pixels[i][0]
        n = 1
        while i + n < len(pixels) and pixels[i + n][0] == kind and n < 63:
            n += 1
        out += bytes((n << 2 | kind,))
        for k, idx, a in pixels[i:i + n]:
            if k == 1: out += bytes((idx,))
            elif k == 2: out += bytes((idx, a))
            elif k == 3: out += bytes((a,))
        i += n
    return out

def zar(w, h, pixels, own_palette=None, default_idx=0):
    d = b'<zar>\0' + bytes((0x34, 0)) + i32(w) + i32(h)
    if own_palette:
        d += bytes((1,)) + palette(own_palette)
    else:
        d += bytes((0,))
    d += i32(default_idx) + rle(pixels, w)
    return d

def image(x, y, z):
    return bytes((1,)) + i32(x) + i32(y) + z

def body(w, h, frame, direction):
    """obiekt: ramka koloru 1, środek koloru 2 + klatka (kolory 3..), róg półprzezroczysty (rodzaj 2)"""
    px = []
    for y in range(h):
        for x in range(w):
            if x == 0 and y == 0: px.append((0, 0, 0))                       # przezroczysty róg
            elif x == w - 1 and y == 0: px.append((2, 1, 128))              # kolor 1, alfa 128
            elif x in (0, w - 1) or y in (0, h - 1): px.append((1, 1, 255))
            else: px.append((1, 3 + (frame + direction) % 3, 255))
    return px

def shadow(w, h):
    return [(3, 0, 100) if (x + y) % 2 == 0 else (0, 0, 0) for y in range(h) for x in range(w)]

pal_obj = [(0, 0, 0), (40, 40, 40), (200, 200, 200), (220, 40, 40), (40, 200, 40), (40, 40, 220)]
pal_shadow = [(0, 0, 0)] + [(255, 0, 255)] * 4     # kolor 0 = cień (czarny); fiolet wyszedłby przy złym kolorze domyślnym
pal_gray = [(i, i, i) for i in range(8)]

def collection_data(fc, dc, plain):
    d = palette(pal_shadow) + palette(pal_gray) + palette(pal_obj) + palette(pal_gray)
    imgs = {}
    for f in range(fc):
        for di in range(dc):
            imgs[(f, di, 0)] = image(2, 4, zar(6, 3, shadow(6, 3), default_idx=4))   # default_idx bez własnej palety: pominięty
            imgs[(f, di, 2)] = image(1 + f, 0, zar(5, 5, body(5, 5, f, di)))
    order = []
    if plain:                                           # typ '1': (klatka * kierunki + kierunek) * 4 + warstwa
        for f in range(fc):
            for di in range(dc):
                for l in range(4): order.append((f, di, l))
    else:                                               # typ '2': warstwa, kierunek, klatka
        for l in range(4):
            for di in range(dc):
                for f in range(fc): order.append((f, di, l))
    for key in order:
        d += imgs.get(key, bytes((0,)))
    return d

def build():
    seqs = [('Idle', 2, 0), ('Blink', 3, 1)]
    cols = [('Sample Packed', 2, 2, False), ('Sample Plain', 3, 1, True)]
    head = b'<sprite>\0' + i16(1) + bytes((10, 20, 10)) + i32(0) + i32(0) + b'\0\0\0' + i32(len(seqs))
    for name, frames, col in seqs:
        head += i16(frames) + i16(0) + b''.join(i16(f) for f in range(frames)) + b''.join(i32(0) for _ in range(frames))
        head += text(name) + i16(col)
    blocks = []
    for name, fc, dc, plain in cols:
        data = collection_data(fc, dc, plain)
        blocks.append(b'<spranim_img>\0' + (i16(ord('1')) + data if plain else i16(ord('2')) + i32(len(data)) + zlib.compress(data, 9)))
    table_len = sum(12 + 4 + 4 + len(n) + 8 + fc * dc * 16 for n, fc, dc, _ in cols)
    offset = len(head) + 4 + table_len
    table = i32(len(cols))
    for (name, fc, dc, _), blk in zip(cols, blocks):
        table += b'<spranim>\x001\0' + i32(offset) + text(name) + i32(fc) + i32(dc) + b''.join(i32(0) * 4 for _ in range(fc * dc))
        offset += len(blk)
    return head + table + b''.join(blocks)

root = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
out = os.path.join(root, 'sdk', 'examples', 'SprajtyFT', 'przyklad.spr')
os.makedirs(os.path.dirname(out), exist_ok=True)
open(out, 'wb').write(build())
print(out, os.path.getsize(out))
