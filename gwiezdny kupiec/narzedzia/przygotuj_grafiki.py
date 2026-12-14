# Przygotowanie grafik gry: surowe obrazy (Flux, Kenney) -> grafika/ w rozmiarach, w jakich gra je rysuje.
# Uruchom: python przygotuj_grafiki.py (z dowolnego miejsca; ścieżki liczone od tego pliku)
# Zasada: gra nie skaluje dużych obrazów w każdej klatce - przygotowujemy je raz (mniej pamięci na Switchu).
import os
from PIL import Image, ImageDraw, ImageFilter

TU = os.path.dirname(os.path.abspath(__file__))
SUROWE = os.path.join(TU, "surowe")                                 # wyniki generuj_flux.py
KENNEY = os.path.join(TU, "..", "..", "Keny grafiki")               # paczki Kenney (CC0)
CEL = os.path.join(TU, "..", "..", "gry", "KupcyMglawicy", "grafika")

def zapisz(im, sciezka):
    os.makedirs(os.path.dirname(sciezka), exist_ok=True)
    im.save(sciezka, optimize=True)
    print(sciezka, im.size)

def jasnosc(im):
    return im.convert("L")

# planeta: maska koła dopasowana do jasnej części obrazu (ciemna strona planety zostaje!)
def planeta(nazwa, rozmiar=120, kolo=True):
    im = Image.open(os.path.join(SUROWE, "planeta_" + nazwa + ".png")).convert("RGB")
    l = jasnosc(im).point(lambda v: 255 if v > 18 else 0)
    bb = l.getbbox()
    if kolo:
        # sama kula: "otwarcie" (erozja + dylatacja) zjada cienkie pierścienie i anteny, które poszerzały bbox
        kula = l.filter(ImageFilter.MinFilter(21)).filter(ImageFilter.MaxFilter(21)).getbbox()
        cx, cy = (kula[0] + kula[2]) / 2, (kula[1] + kula[3]) / 2
        r = max(kula[2] - kula[0], kula[3] - kula[1]) / 2 + 1
        duza = Image.new("L", (im.width * 4, im.height * 4), 0)
        ImageDraw.Draw(duza).ellipse(((cx - r) * 4, (cy - r) * 4, (cx + r) * 4, (cy + r) * 4), fill=255)
        dysk = duza.resize(im.size, Image.LANCZOS)
        # dysk (z ciemną stroną planety) + jasne detale poza nim (pierścień, anteny); czarne tło znika
        detale = jasnosc(im).point(lambda v: min(255, max(0, (v - 14) * 6)))
        maska = Image.fromarray(__import__("numpy").maximum(__import__("numpy").array(dysk), __import__("numpy").array(detale)))
        box = maska.point(lambda v: 255 if v > 30 else 0).getbbox()
    else:   # nieregularny kształt (rozbity księżyc): przezroczystość z jasności
        maska = jasnosc(im).point(lambda v: min(255, max(0, (v - 10) * 8))).filter(ImageFilter.GaussianBlur(0.8))
        box = bb
    im.putalpha(maska)
    im = im.crop(box)
    im.thumbnail((rozmiar, rozmiar), Image.LANCZOS)
    zapisz(im, os.path.join(CEL, "planety", nazwa + ".png"))

def ikona(plik, cel, rozmiar=64):
    im = Image.open(os.path.join(SUROWE, plik)).convert("RGB")
    maska = jasnosc(im).point(lambda v: min(255, max(0, (v - 14) * 6))).filter(ImageFilter.GaussianBlur(0.6))
    im.putalpha(maska)
    im = im.crop(maska.point(lambda v: 255 if v > 40 else 0).getbbox())
    kw = Image.new("RGBA", (max(im.size),) * 2, (0, 0, 0, 0))
    kw.paste(im, ((kw.width - im.width) // 2, (kw.height - im.height) // 2))
    kw = kw.resize((rozmiar, rozmiar), Image.LANCZOS)
    zapisz(kw, cel)

def obraz(plik, cel, w, h):
    im = Image.open(os.path.join(SUROWE, plik)).convert("RGB")
    s = max(w / im.width, h / im.height)            # wypełnij i przytnij środek
    im = im.resize((int(im.width * s + 0.5), int(im.height * s + 0.5)), Image.LANCZOS)
    x, y = (im.width - w) // 2, (im.height - h) // 2
    im = im.crop((x, y, x + w, y + h))
    if cel.endswith(".jpg"):
        os.makedirs(os.path.dirname(cel), exist_ok=True)
        im.save(cel, quality=88)
        print(cel, im.size)
    else:
        zapisz(im, cel)

def kenney(plik, cel, szer):
    im = Image.open(os.path.join(KENNEY, plik)).convert("RGBA")
    im = im.crop(im.getbbox())
    s = szer / im.width
    zapisz(im.resize((szer, int(im.height * s + 0.5)), Image.LANCZOS), cel)

for p in ["zenit", "kuznia", "ogrod", "lodowiec", "iglica", "rubiez"]:
    if os.path.exists(os.path.join(SUROWE, "planeta_" + p + ".png")): planeta(p)
if os.path.exists(os.path.join(SUROWE, "planeta_wrak.png")): planeta("wrak", kolo=False)
for t in ["lod", "ruda", "zywnosc", "chipy", "pyl"]:
    if os.path.exists(os.path.join(SUROWE, "towar_" + t + ".png")): ikona("towar_" + t + ".png", os.path.join(CEL, "towary", t + ".png"))
for k in ["piraci", "burza", "festiwal", "strajk", "zaraza", "oblawa", "boom", "zloze", "kontrakt"]:
    if os.path.exists(os.path.join(SUROWE, "karta_" + k + ".png")): obraz("karta_" + k + ".png", os.path.join(CEL, "karty", k + ".jpg"), 512, 256)
if os.path.exists(os.path.join(SUROWE, "tlo_mglawica.png")): obraz("tlo_mglawica.png", os.path.join(CEL, "tlo.jpg"), 1280, 720)
if os.path.exists(os.path.join(SUROWE, "tytul.png")): obraz("tytul.png", os.path.join(CEL, "tytul.jpg"), 1280, 720)

# statki graczy (Kenney space-kit, CC0): 4 modele x 4 kierunki
for i, m in enumerate(["craft_speederA", "craft_cargoA", "craft_cargoB", "craft_miner"]):
    for d in ["NE", "SE", "SW", "NW"]:
        kenney("kenney_space-kit/Isometric/%s_%s.png" % (m, d), os.path.join(CEL, "statki", "%d_%s.png" % (i, d)), 120)
# kości (Kenney boardgame-pack, CC0)
for n in range(1, 7):
    kenney("kenney_boardgame-pack/PNG/Dice/dieWhite_border%d.png" % n, os.path.join(CEL, "kosci", "%d.png" % n), 68)
