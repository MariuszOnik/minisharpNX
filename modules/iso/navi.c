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

/* ---------- the graph: rectangles of cells where a character stands ---------- */
struct NaviGraph {
    int x0, y0, w, h, levels;
    int* cell;                      /* [level][y][x]: the rectangle, -1 */
    short* zc;                      /* [level][y][x]: the height there (copied, for the neighbours) */
    NaviQuad* q; int nq, cq;
    NaviEdge* e; int ne, ce;
    int* linkOk; int nlinks;
};

static int add_quad(NaviGraph* g, NaviQuad q) {
    if (g->nq == g->cq) {
        int c = g->cq ? g->cq * 2 : 256;
        NaviQuad* p = (NaviQuad*)realloc(g->q, sizeof(NaviQuad) * c);
        if (!p) return -1;
        g->q = p; g->cq = c;
    }
    g->q[g->nq] = q;
    return g->nq++;
}
static int add_edge(NaviGraph* g, int a, int b, int link) {
    if (g->ne == g->ce) {
        int c = g->ce ? g->ce * 2 : 512;
        NaviEdge* p = (NaviEdge*)realloc(g->e, sizeof(NaviEdge) * c);
        if (!p) return 0;
        g->e = p; g->ce = c;
    }
    NaviEdge e = { a < b ? a : b, a < b ? b : a, link };
    g->e[g->ne++] = e;
    return 1;
}
static int edge_cmp(const void* p, const void* q) {
    const NaviEdge* a = (const NaviEdge*)p; const NaviEdge* b = (const NaviEdge*)q;
    if (a->a != b->a) return a->a - b->a;
    if (a->b != b->b) return a->b - b->b;
    return a->link - b->link;
}
static int* gcell(const NaviGraph* g, int x, int y, int l) { return &g->cell[((size_t)l * g->h + y) * g->w + x]; }
static short* gz(const NaviGraph* g, int x, int y, int l) { return &g->zc[((size_t)l * g->h + y) * g->w + x]; }

/* the rectangle near (x, y) with the height nearest z (at most 2 away), searched within r cells */
static int quad_near(const NaviGraph* g, float fx, float fy, float fz, int r) {
    int cx = (int)floorf(fx) - g->x0, cy = (int)floorf(fy) - g->y0, best = -1;
    float bd = 1e30f;
    for (int y = cy - r; y <= cy + r; y++)
        for (int x = cx - r; x <= cx + r; x++) {
            if (x < 0 || y < 0 || x >= g->w || y >= g->h) continue;
            for (int l = 0; l < g->levels; l++) {
                int q = *gcell(g, x, y, l);
                if (q < 0) continue;
                float dz = fabsf(*gz(g, x, y, l) - fz);
                if (dz > 2) continue;
                float d = dz * 4 + (float)((x - cx) * (x - cx) + (y - cy) * (y - cy));
                if (d < bd) { bd = d; best = q; }
            }
        }
    return best;
}

NaviGraph* navi_graph(const NaviMap* m, int agent, const NaviLink* links, int nlinks) {
    NaviGraph* g = (NaviGraph*)calloc(1, sizeof(NaviGraph));
    if (!g) return NULL;
    g->x0 = m->x0; g->y0 = m->y0; g->w = m->w; g->h = m->h; g->levels = m->levels;
    size_t n = (size_t)g->w * g->h * (g->levels ? g->levels : 1);
    g->cell = (int*)malloc(sizeof(int) * n);
    g->zc = (short*)malloc(sizeof(short) * n);
    g->linkOk = (int*)calloc(nlinks > 0 ? nlinks : 1, sizeof(int));
    g->nlinks = nlinks;
    if (!g->cell || !g->zc || !g->linkOk) { navi_graph_free(g); return NULL; }
    for (int l = 0; l < g->levels; l++)
        for (int y = 0; y < g->h; y++)
            for (int x = 0; x < g->w; x++) {
                int ok = navi_stand(m, x + m->x0, y + m->y0, l, agent);
                *gcell(g, x, y, l) = ok ? -2 : -1;          /* -2: stands here, no rectangle yet */
                *gz(g, x, y, l) = *at(m, x, y, l);
            }
    /* rectangles: from each free cell as wide as it goes (one height), then as many rows as fit */
    for (int l = 0; l < g->levels; l++)
        for (int y = 0; y < g->h; y++)
            for (int x = 0; x < g->w; x++) {
                if (*gcell(g, x, y, l) != -2) continue;
                short z = *gz(g, x, y, l);
                int w = 1, h = 1;
                while (x + w < g->w && w < NAVI_QUAD && *gcell(g, x + w, y, l) == -2 && *gz(g, x + w, y, l) == z) w++;
                for (;;) {
                    if (y + h >= g->h || h >= NAVI_QUAD) break;
                    int k = 0;
                    while (k < w && *gcell(g, x + k, y + h, l) == -2 && *gz(g, x + k, y + h, l) == z) k++;
                    if (k < w) break;
                    h++;
                }
                NaviQuad q = { x + g->x0, y + g->y0, w, h, z, -1 };
                int id = add_quad(g, q);
                if (id < 0) { navi_graph_free(g); return NULL; }
                for (int yy = y; yy < y + h; yy++)
                    for (int xx = x; xx < x + w; xx++) *gcell(g, xx, yy, l) = id;
            }
    /* side by side: a cell and its right / lower neighbour on any level at most 1 higher or lower */
    for (int l = 0; l < g->levels; l++)
        for (int y = 0; y < g->h; y++)
            for (int x = 0; x < g->w; x++) {
                int a = *gcell(g, x, y, l);
                if (a < 0) continue;
                short z = *gz(g, x, y, l);
                for (int d = 0; d < 2; d++) {
                    int nx = x + (d == 0), ny = y + (d == 1);
                    if (nx >= g->w || ny >= g->h) continue;
                    for (int l2 = 0; l2 < g->levels; l2++) {
                        int b = *gcell(g, nx, ny, l2);
                        if (b < 0 || b == a || abs(*gz(g, nx, ny, l2) - z) > 1) continue;
                        if (!add_edge(g, a, b, -1)) { navi_graph_free(g); return NULL; }
                    }
                }
            }
    for (int i = 0; i < nlinks; i++) {
        const NaviLink* k = &links[i];
        int a = quad_near(g, k->x0, k->y0, k->z0, 2 + agent), b = quad_near(g, k->x1, k->y1, k->z1, 2 + agent);
        if (a < 0 || b < 0 || a == b) continue;
        g->linkOk[i] = 1;
        if (!add_edge(g, a, b, i)) { navi_graph_free(g); return NULL; }
    }
    qsort(g->e, g->ne, sizeof(NaviEdge), edge_cmp);
    int k = 0;                      /* each pair once for side by side, each link on its own */
    for (int i = 0; i < g->ne; i++) {
        const NaviEdge* p = k ? &g->e[k - 1] : NULL;
        if (p && p->a == g->e[i].a && p->b == g->e[i].b && p->link == g->e[i].link) continue;
        g->e[k++] = g->e[i];
    }
    g->ne = k;
    /* regions: union of what is joined */
    int* up = (int*)malloc(sizeof(int) * (g->nq ? g->nq : 1));
    if (!up) { navi_graph_free(g); return NULL; }
    for (int i = 0; i < g->nq; i++) up[i] = i;
    for (int i = 0; i < g->ne; i++) {
        int a = g->e[i].a, b = g->e[i].b;
        while (up[a] != a) a = up[a] = up[up[a]];
        while (up[b] != b) b = up[b] = up[up[b]];
        if (a != b) up[a] = b;
    }
    int nr = 0;
    for (int i = 0; i < g->nq; i++) {
        int r = i;
        while (up[r] != r) r = up[r];
        if (g->q[r].region < 0) g->q[r].region = nr++;
        g->q[i].region = g->q[r].region;
    }
    free(up);
    return g;
}

void navi_graph_free(NaviGraph* g) {
    if (!g) return;
    free(g->cell); free(g->zc); free(g->q); free(g->e); free(g->linkOk); free(g);
}
int navi_quads(const NaviGraph* g) { return g->nq; }
const NaviQuad* navi_quad(const NaviGraph* g, int i) { return &g->q[i]; }
int navi_edges(const NaviGraph* g) { return g->ne; }
const NaviEdge* navi_edge(const NaviGraph* g, int i) { return &g->e[i]; }
int navi_link_ok(const NaviGraph* g, int link) { return link >= 0 && link < g->nlinks && g->linkOk[link]; }
int navi_quad_at(const NaviGraph* g, int x, int y, int z) {
    x -= g->x0; y -= g->y0;
    if (x < 0 || y < 0 || x >= g->w || y >= g->h) return -1;
    int best = -1, bd = 1 << 30;
    for (int l = 0; l < g->levels; l++) {
        int q = *gcell(g, x, y, l);
        if (q < 0) continue;
        int d = abs(*gz(g, x, y, l) - z);
        if (d < bd) { bd = d; best = q; }
    }
    return best;
}
