# Builds sdk/examples/IsoMiastoGrafika/miasto.png from Kenney's isometric packs (CC0, kenney.nl):
#   python tools/kenney_atlas.py D:/Programowanie/assets
# One sheet of 7 x 8 cells, each 132 x 128, so that the program draws every piece the same way:
#   - floor tiles and ground floors: centred, standing on the bottom of the cell (the near corner of the top face is
#     34 px above the bottom, 94 px below the top of the cell);
#   - upper storeys and roofs (99 wide): centred, their top 1 px below the top of the cell like a ground floor's, so storey k is the
#     cell drawn 33 * k px higher than the ground floor (a roof: like the top storey, 2 px higher);
#   - cars: twice as big (the vehicle pack is smaller), image centre at (66, 61); the point (66, 69) is the middle of the car on the ground.
import os, sys
from PIL import Image, ImageOps

root = sys.argv[1] if len(sys.argv) > 1 else 'D:/Programowanie/assets'
out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(os.path.dirname(__file__), '..', 'sdk', 'examples', 'IsoMiastoGrafika', 'miasto.png')
CITY = root + '/kenney_isometric-city/PNG/cityTiles_%03d.png'
BLD = root + '/kenney_isometric-buildings/PNG/buildingTiles_%03d.png'
CAR = root + '/kenney_isometric-vehicles/PNG/%s_%s.png'
CW, CH, COLS, ROWS = 132, 128, 7, 8

def img(p): return Image.open(p).convert('RGBA')

cells = []                      # (image, placement)
# row 0: floor (0 road along y, 1 road along x, 2 crossroads, 3 pavement, 4 tree, 5 grass with a tree, 6 park)
cells.append((img(CITY % 73), 'floor'))
cells.append((ImageOps.mirror(img(CITY % 73)), 'floor'))
cells.append((img(CITY % 89), 'floor'))
cells.append((img(CITY % 72), 'floor'))
cells.append((img(CITY % 67), 'floor'))
cells.append((img(CITY % 75), 'floor'))
cells.append((img(CITY % 59), 'floor'))
# rows 1-2: 14 ground floors (with their own pavement)
for n in [1, 2, 3, 4, 9, 10, 17, 18, 22, 26, 29, 30, 33, 34]:
    cells.append((img(BLD % n), 'floor'))
# rows 3-4: 14 upper storeys
for n in [0, 7, 8, 45, 15, 16, 23, 31, 38, 39, 43, 44, 49, 52]:
    cells.append((img(BLD % n), 'storey'))
# row 5: 7 roofs
for n in [57, 62, 63, 70, 71, 75, 79]:
    cells.append((img(BLD % n), 'storey'))
# rows 6-7: cars, 4 directions each (NE = +x, NW = +y, SW = -x, SE = -y), in rows 6-7: 3 cars
for c in ['Taxi/taxi', 'Ambulance/ambulance', 'Police/police']:
    for d in ['NE', 'NW', 'SW', 'SE']:
        im = img(CAR % (c, d))
        im = im.resize((im.width * 2, im.height * 2), Image.LANCZOS)
        cells.append((im, 'car'))
assert len(cells) <= COLS * ROWS, len(cells)

sheet = Image.new('RGBA', (CW * COLS, CH * ROWS), (0, 0, 0, 0))
for i, (im, how) in enumerate(cells):
    if im is None: continue
    cx, cy = (i % COLS) * CW, (i // COLS) * CH
    x = cx + (CW - im.width) // 2
    if how == 'floor': y = cy + CH - im.height
    elif how == 'storey': y = cy + 1
    else:
        x = cx + 66 - im.width // 2
        y = cy + 61 - im.height // 2
    sheet.alpha_composite(im, (x, y))
sheet.save(out, optimize=True)
print(out, sheet.size, len(cells), 'cells')
