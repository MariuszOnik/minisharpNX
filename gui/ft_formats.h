/* MiniSharpNX Studio - the readers of Fallout Tactics' formats for the asset browser (studio_assets.cpp).
 * Format after FreeFT (github.com/nadult/FreeFT: src/gfx/packed_texture.cpp, src/game/sprite_legacy.cpp), the same as
 * the MiniSharp readers sdk/examples/SprajtyFT/czytnik/FtSprite.cs and MapaFT/czytnik/FtMapa.cs.
 * The games never read these: the browser exports them to the neutral PNG + JSON (studio_assets.h). */
#ifndef MS_FT_FORMATS_H
#define MS_FT_FORMATS_H

#include <string>
#include <vector>
#include <cstdint>

/* a picture <zar>: RLE with a palette; pal = the palette to use when the picture has none of its own (in .spr) */
bool ft_zar_decode(const uint8_t* d, size_t n, size_t* used, const uint8_t* pal, std::vector<uint8_t>& px, int* w, int* h,
                   std::string* why);

/* ---------- a sprite .spr: animations (steps = frames and events), collections of pictures (frames x directions) ---------- */
enum {      /* the events between the frames of an animation (negative step ids) */
    FT_EV_STOP = -2, FT_EV_TIME = -3, FT_EV_REPEAT = -4, FT_EV_JUMP = -5, FT_EV_OVERLAY = -6,
    FT_EV_STEP_LEFT = -40, FT_EV_STEP_RIGHT = -41, FT_EV_HIT = -42, FT_EV_FIRE = -43, FT_EV_SOUND = -44, FT_EV_PICKUP = -45
};
const char* ft_event_name(int id);      /* "krok L", "strzal"... (the names the neutral format keeps) */
int ft_event_params(int id);            /* how many numbers follow it */

struct FtStep { int id = 0, p[3] = { 0, 0, 0 }; };
struct FtAnim { std::string name; int coll = 0; std::vector<FtStep> steps; };
struct FtColl {
    std::string name;
    int frames = 0, dirs = 0;
    std::vector<int> rectL, rectT;      /* per frame * dirs + dir */
    uint32_t off = 0, end = 0;          /* its pictures' bytes in the file */
    /* after ft_spr_decode: the layers put together, one cell per (frame, dir): a strip, column = frame, row = dir */
    bool decoded = false;
    int minX = 0, minY = 0, cellW = 0, cellH = 0;
    std::vector<uint8_t> strip;         /* (cellW * frames) x (cellH * dirs) RGBA */
};
struct FtSpr {
    std::vector<uint8_t> data;
    int boxX = 0, boxY = 0, boxZ = 0;   /* the sorting box in FT units (y up) */
    int offX = 0, offY = 0;             /* the picture's offset as in the file */
    std::vector<FtAnim> anims;
    std::vector<FtColl> colls;
    /* the point of cell (frame, dir) that stands on the object's corner (where the game puts it), in the cell's pixels */
    void pivot(int c, int frame, int dir, int* x, int* y) const {
        const FtColl& k = colls[c];
        int r = frame * k.dirs + dir;
        *x = offX - k.rectL[r] - k.minX;
        *y = offY - k.rectT[r] - k.minY;
    }
};
bool ft_spr_open(FtSpr& s, std::string* why);           /* s.data = the file's bytes: the names, steps and rectangles */
bool ft_spr_decode(FtSpr& s, int c, std::string* why);  /* the pictures of collection c into its strip */
void ft_spr_forget(FtSpr& s, int c);

#endif
