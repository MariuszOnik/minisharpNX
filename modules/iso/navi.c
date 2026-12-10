/* MiniSharpNX - module iso: where a character can stand, see navi.h. */
#include "navi.h"
#include <stdlib.h>
#include <math.h>

struct NaviMap {
    int x0, y0, w, h, levels;
    short* d;                       /* [level][y][x], NAVI_NONE = nothing */
};

typedef struct { int x, y, z, ex, ey, ez; } IB;

static IB ibox(const NaviBox* b) {
    IB r;
    r.x = (int)floorf(b->x + 0.001f); r.ex = (int)ceilf(b->x + b->sx - 0.001f);
    r.y = (int)floorf(b->y + 0.001f); r.ey = (int)ceilf(b->y + b->sy - 0.001f);
    r.z = (int)floorf(b->z + 0.001f); r.ez = (int)ceilf(b->z + b->sz - 0.001f);
    return r;
}

static int by_bottom(const void* a, const void* b) {
    const IB* p = (const IB*)a; const IB* q = (const IB*)b;
    if (p->z != q->z) return p->z - q->z;
    if (p->x != q->x) return p->x - q->x;
    return p->y - q->y;
}

static short* at(const NaviMap* m, int x, int y, int l) { return &m->d[((size_t)l * m->h + y) * m->w + x]; }

NaviMap* navi_build(const NaviBox* boxes, int n) {
    if (n <= 0) return NULL;
    IB* walk = (IB*)malloc(sizeof(IB) * n);
    IB* block = (IB*)malloc(sizeof(IB) * n);
    NaviMap* m = (NaviMap*)calloc(1, sizeof(NaviMap));
    if (!walk || !block || !m) { free(walk); free(block); free(m); return NULL; }
    int nw = 0, nb = 0, x0 = 1 << 30, y0 = 1 << 30, x1 = -(1 << 30), y1 = -(1 << 30);
    for (int i = 0; i < n; i++) {
        IB b = ibox(&boxes[i]);
        if (b.ex <= b.x || b.ey <= b.y) continue;
        if (b.x < x0) x0 = b.x;
        if (b.y < y0) y0 = b.y;
        if (b.ex > x1) x1 = b.ex;
        if (b.ey > y1) y1 = b.ey;
        if (boxes[i].blocks) block[nb++] = b; else walk[nw++] = b;
    }
    if (x1 <= x0) { x0 = y0 = 0; x1 = y1 = 1; }
    m->x0 = x0; m->y0 = y0; m->w = x1 - x0; m->h = y1 - y0;
    m->d = (short*)malloc(sizeof(short) * (size_t)m->w * m->h * NAVI_LEVELS);
    if (!m->d) { free(walk); free(block); free(m); return NULL; }
    for (size_t i = 0, k = (size_t)m->w * m->h * NAVI_LEVELS; i < k; i++) m->d[i] = NAVI_NONE;
    qsort(walk, nw, sizeof(IB), by_bottom);
    for (int i = 0; i < nw; i++) {
        const IB* b = &walk[i];
        for (int y = b->y; y < b->ey; y++)
            for (int x = b->x; x < b->ex; x++) {
                int l = 0;
                while (l < m->levels) {     /* the first level it lies on (or under) */
                    short v = *at(m, x - x0, y - y0, l);
                    if (v == NAVI_NONE || v >= b->z - NAVI_MERGE) break;
                    l++;
                }
                if (l == NAVI_LEVELS) continue;
                if (l == m->levels) m->levels++;
                *at(m, x - x0, y - y0, l) = (short)b->ez;
            }
    }
    for (int i = 0; i < nb; i++) {
        const IB* b = &block[i];
        int lo = b->z - NAVI_MERGE, hi = b->ez;
        for (int y = b->y; y < b->ey; y++)
            for (int x = b->x; x < b->ex; x++)
                for (int l = 0; l < m->levels; l++) {
                    short* v = at(m, x - x0, y - y0, l);
                    if (*v != NAVI_NONE && *v >= lo && *v <= hi) *v = NAVI_NONE;
                }
    }
    free(walk); free(block);
    return m;
}

void navi_free(NaviMap* m) { if (m) { free(m->d); free(m); } }

void navi_area(const NaviMap* m, int* x0, int* y0, int* w, int* h) { *x0 = m->x0; *y0 = m->y0; *w = m->w; *h = m->h; }

int navi_levels(const NaviMap* m) { return m->levels; }

int navi_height(const NaviMap* m, int x, int y, int level) {
    x -= m->x0; y -= m->y0;
    if (x < 0 || y < 0 || x >= m->w || y >= m->h || level < 0 || level >= m->levels) return NAVI_NONE;
    return *at(m, x, y, level);
}

int navi_stand(const NaviMap* m, int x, int y, int level, int agent) {
    enum { MAXA = 8 };
    if (agent < 1) agent = 1;
    if (agent > MAXA) agent = MAXA;
    x -= m->x0; y -= m->y0;
    if (x < 0 || y < 0 || x + agent > m->w || y + agent > m->h || level < 0 || level >= m->levels) return 0;
    int hs[MAXA][MAXA];
    int prev = *at(m, x, y, level);
    if (prev == NAVI_NONE) return 0;
    hs[0][0] = prev;
    for (int ty = 0; ty < agent; ty++) {
        prev = hs[ty == 0 ? 0 : ty - 1][0];
        for (int tx = 0; tx < agent; tx++) {
            int v = *at(m, x + tx, y + ty, level);
            if (v == NAVI_NONE || abs(v - prev) > 1) {      /* the neighbour may be kept on another level */
                v = NAVI_NONE;
                for (int l = 0; l < m->levels; l++) {
                    int u = *at(m, x + tx, y + ty, l);
                    if (u != NAVI_NONE && abs(u - prev) <= 1) { v = u; break; }
                }
                if (v == NAVI_NONE) return 0;
            }
            hs[ty][tx] = prev = v;
        }
    }
    for (int ty = 0; ty + 1 < agent; ty++)
        for (int tx = 0; tx + 1 < agent; tx++)
            if (abs(hs[ty][tx] - hs[ty + 1][tx]) > 1 || abs(hs[ty][tx] - hs[ty + 1][tx + 1]) > 1) return 0;
    return 1;
}
