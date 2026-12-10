/* MiniSharpNX - module iso: where a character can stand, see navi.h. */
#include "navi.h"
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <ctype.h>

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

int navi_kind(const char* name, int* ladder) {
    const char* n = strrchr(name, '/');
    *ladder = strstr(name, "/Ladders/") != NULL || strstr(name, "Ladder") != NULL;
    n = n ? n + 1 : name;
    if (strstr(name, "Invisible") || strncmp(n, "SPECIAL_", 8) == 0 || strncmp(n, "QA_", 3) == 0) return -1;
    const char* a = strchr(n, '_');
    char t[32]; int k = 0;
    for (const char* p = a ? a + 1 : n; *p && *p != '_' && k < 31; p++) t[k++] = (char)tolower((unsigned char)*p);
    t[k] = 0;
    if (strstr(t, "bject") || strstr(t, "obect") || strcmp(t, "stone") == 0) return 1;
    return *ladder ? 1 : 0;
}

int navi_ladders(const NaviBox* b, int n, NaviLink* out, int cap) {
    int found = 0;
    char* used = (char*)calloc(n > 0 ? n : 1, 1);
    if (!used) return 0;
    for (int i = 0; i < n; i++) {
        if (!b[i].ladder || used[i]) continue;
        float z0 = b[i].z, z1 = b[i].z + b[i].sz;
        for (int j = i; j < n; j++)         /* the same column */
            if (b[j].ladder && !used[j] && b[j].x == b[i].x && b[j].y == b[i].y && b[j].sx == b[i].sx && b[j].sy == b[i].sy) {
                used[j] = 1;
                if (b[j].z < z0) z0 = b[j].z;
                if (b[j].z + b[j].sz > z1) z1 = b[j].z + b[j].sz;
            }
        if (z1 - z0 < 3) continue;          /* a piece, not a ladder */
        NaviLink k;
        if (b[i].sx >= b[i].sy) { k.x0 = k.x1 = b[i].x + b[i].sx * 0.5f; k.y0 = b[i].y - 1; k.y1 = b[i].y + b[i].sy + 1; }
        else { k.y0 = k.y1 = b[i].y + b[i].sy * 0.5f; k.x0 = b[i].x - 1; k.x1 = b[i].x + b[i].sx + 1; }
        k.z0 = z0; k.z1 = z1; k.cost = (z1 - z0) * 2;
        if (found < cap) out[found] = k;
        found++;
    }
    free(used);
    return found;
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
    NaviLink* lk; int* la;          /* the links and the rectangle of each one's first end (-1 not found) */
    int* adjStart; int* adj;        /* for each rectangle its edges (indices into e) */
    float* pts; int npts, cpts;     /* the last way found (x, y, z) */
    int agent;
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
int navi_quad_near(const NaviGraph* g, float fx, float fy, float fz, int r) {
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
    g->lk = (NaviLink*)malloc(sizeof(NaviLink) * (nlinks > 0 ? nlinks : 1));
    g->la = (int*)malloc(sizeof(int) * (nlinks > 0 ? nlinks : 1));
    g->nlinks = nlinks;
    g->agent = agent;
    if (!g->cell || !g->zc || !g->linkOk || !g->lk || !g->la) { navi_graph_free(g); return NULL; }
    for (int i = 0; i < nlinks; i++) { g->lk[i] = links[i]; g->la[i] = -1; }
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
        int a = navi_quad_near(g, k->x0, k->y0, k->z0, 2 + agent), b = navi_quad_near(g, k->x1, k->y1, k->z1, 2 + agent);
        if (a < 0 || b < 0 || a == b) continue;
        g->linkOk[i] = 1;
        g->la[i] = a;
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
    /* each rectangle's edges */
    g->adjStart = (int*)calloc((size_t)g->nq + 1, sizeof(int));
    g->adj = (int*)malloc(sizeof(int) * (size_t)(g->ne * 2 + 1));
    if (!g->adjStart || !g->adj) { navi_graph_free(g); return NULL; }
    for (int i = 0; i < g->ne; i++) { g->adjStart[g->e[i].a + 1]++; g->adjStart[g->e[i].b + 1]++; }
    for (int i = 0; i < g->nq; i++) g->adjStart[i + 1] += g->adjStart[i];
    int* fill = (int*)malloc(sizeof(int) * ((size_t)g->nq + 1));
    if (!fill) { navi_graph_free(g); return NULL; }
    for (int i = 0; i <= g->nq; i++) fill[i] = g->adjStart[i];
    for (int i = 0; i < g->ne; i++) { g->adj[fill[g->e[i].a]++] = i; g->adj[fill[g->e[i].b]++] = i; }
    free(fill);
    return g;
}

void navi_graph_free(NaviGraph* g) {
    if (!g) return;
    free(g->cell); free(g->zc); free(g->q); free(g->e); free(g->linkOk);
    free(g->lk); free(g->la); free(g->adjStart); free(g->adj); free(g->pts); free(g);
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

/* ---------- the way: A* over the rectangles ---------- */
/* the point of rectangle q nearest (x, y) (a character's corner: it keeps agent - 1 cells inside on +x, +y... the
   rectangle holds corners, so any point of it will do) */
static void clamp_in(const NaviQuad* q, float x, float y, float* ox, float* oy) {
    float x1 = (float)(q->x + q->w) - 0.01f, y1 = (float)(q->y + q->h) - 0.01f;
    *ox = x < q->x ? (float)q->x : x > x1 ? x1 : x;
    *oy = y < q->y ? (float)q->y : y > y1 ? y1 : y;
}

static int add_pt(NaviGraph* g, float x, float y, float z) {
    if (g->npts == g->cpts) {
        int c = g->cpts ? g->cpts * 2 : 64;
        float* p = (float*)realloc(g->pts, sizeof(float) * 3 * c);
        if (!p) return 0;
        g->pts = p; g->cpts = c;
    }
    g->pts[g->npts * 3] = x; g->pts[g->npts * 3 + 1] = y; g->pts[g->npts * 3 + 2] = z;
    g->npts++;
    return 1;
}

/* a straight walk from a to b stays on rectangles, each step at most 1 up or down */
static int line_ok(const NaviGraph* g, const float* a, const float* b) {
    float dx = b[0] - a[0], dy = b[1] - a[1];
    int n = (int)(sqrtf(dx * dx + dy * dy) * 3) + 1;
    int z = (int)lroundf(a[2]);
    for (int i = 1; i <= n; i++) {
        float t = (float)i / n;
        int x = (int)floorf(a[0] + dx * t) - g->x0, y = (int)floorf(a[1] + dy * t) - g->y0;
        if (x < 0 || y < 0 || x >= g->w || y >= g->h) return 0;
        int nz = NAVI_NONE;
        for (int l = 0; l < g->levels; l++)
            if (*gcell(g, x, y, l) >= 0 && abs(*gz(g, x, y, l) - z) <= 1) { nz = *gz(g, x, y, l); break; }
        if (nz == NAVI_NONE) return 0;
        z = nz;
    }
    return abs(z - (int)lroundf(b[2])) <= 1;
}

typedef struct { float f; int q; } HeapItem;
static void heap_push(HeapItem* h, int* n, HeapItem it) {
    int i = (*n)++;
    while (i > 0) { int p = (i - 1) / 2; if (h[p].f <= it.f) break; h[i] = h[p]; i = p; }
    h[i] = it;
}
static HeapItem heap_pop(HeapItem* h, int* n) {
    HeapItem top = h[0], last = h[--(*n)];
    int i = 0;
    for (;;) {
        int c = i * 2 + 1;
        if (c >= *n) break;
        if (c + 1 < *n && h[c + 1].f < h[c].f) c++;
        if (h[c].f >= last.f) break;
        h[i] = h[c]; i = c;
    }
    if (*n > 0) h[i] = last;
    return top;
}

int navi_find(NaviGraph* g, float sx, float sy, float sz, float tx, float ty, float tz) {
    g->npts = 0;
    int s = navi_quad_near(g, sx, sy, sz, 1 + g->agent), t = navi_quad_near(g, tx, ty, tz, 1 + g->agent);
    if (s < 0 || t < 0 || g->q[s].region != g->q[t].region) return 0;
    int n = g->nq;
    float* cost = (float*)malloc(sizeof(float) * n);
    float* px = (float*)malloc(sizeof(float) * n * 3);     /* where the way enters each rectangle */
    int* from = (int*)malloc(sizeof(int) * n);             /* the edge it came by */
    int* prevq = (int*)malloc(sizeof(int) * n);
    char* done = (char*)calloc(n, 1);
    HeapItem* heap = (HeapItem*)malloc(sizeof(HeapItem) * (size_t)(g->ne * 2 + n + 1));
    int hn = 0, found = 0;
    if (!cost || !px || !from || !prevq || !done || !heap) goto out;
    for (int i = 0; i < n; i++) { cost[i] = 1e30f; from[i] = -1; prevq[i] = -1; }
    float gx, gy; clamp_in(&g->q[t], tx, ty, &gx, &gy);
    clamp_in(&g->q[s], sx, sy, &px[s * 3], &px[s * 3 + 1]);
    px[s * 3 + 2] = (float)g->q[s].z;
    cost[s] = 0;
    heap_push(heap, &hn, (HeapItem){ 0, s });
    while (hn > 0) {
        int a = heap_pop(heap, &hn).q;
        if (done[a]) continue;
        done[a] = 1;
        if (a == t) { found = 1; break; }
        float ax = px[a * 3], ay = px[a * 3 + 1], az = px[a * 3 + 2];
        for (int k = g->adjStart[a]; k < g->adjStart[a + 1]; k++) {
            const NaviEdge* e = &g->e[g->adj[k]];
            int b = e->a == a ? e->b : e->a;
            if (done[b]) continue;
            float bx, by, bz = (float)g->q[b].z, c;
            if (e->link >= 0) {             /* a ladder: from its end on this side to its other end */
                const NaviLink* L = &g->lk[e->link];
                int first = g->la[e->link] == a;
                float ex = first ? L->x0 : L->x1, ey = first ? L->y0 : L->y1;
                float fx = first ? L->x1 : L->x0, fy = first ? L->y1 : L->y0;
                clamp_in(&g->q[b], fx, fy, &bx, &by);
                c = cost[a] + hypotf(ex - ax, ey - ay) + L->cost + hypotf(bx - fx, by - fy);
            } else {
                clamp_in(&g->q[b], ax, ay, &bx, &by);
                c = cost[a] + hypotf(bx - ax, by - ay) + fabsf(bz - az) * 0.5f;
            }
            if (c >= cost[b]) continue;
            cost[b] = c; from[b] = g->adj[k]; prevq[b] = a;
            px[b * 3] = bx; px[b * 3 + 1] = by; px[b * 3 + 2] = bz;
            heap_push(heap, &hn, (HeapItem){ c + hypotf(gx - bx, gy - by), b });
        }
    }
    if (found) {
        /* back from the goal; a ladder adds its two ends (the way is turned round at the end) */
        int cnt = 0;
        if (!add_pt(g, gx, gy, (float)g->q[t].z)) goto out;
        for (int q = t; q != s; q = prevq[q]) {
            const NaviEdge* e = &g->e[from[q]];
            if (!add_pt(g, px[q * 3], px[q * 3 + 1], px[q * 3 + 2])) goto out;
            if (e->link >= 0) {
                const NaviLink* L = &g->lk[e->link];
                int first = g->la[e->link] == prevq[q];     /* climbed from end 0 to end 1 */
                if (!add_pt(g, first ? L->x1 : L->x0, first ? L->y1 : L->y0, -(first ? L->z1 : L->z0) - 1000)) goto out;
                if (!add_pt(g, first ? L->x0 : L->x1, first ? L->y0 : L->y1, -(first ? L->z0 : L->z1) - 1000)) goto out;
            }
            if (++cnt > n) break;
        }
        if (!add_pt(g, px[s * 3], px[s * 3 + 1], px[s * 3 + 2])) goto out;
        for (int i = 0, j = g->npts - 1; i < j; i++, j--)
            for (int k = 0; k < 3; k++) { float tmp = g->pts[i * 3 + k]; g->pts[i * 3 + k] = g->pts[j * 3 + k]; g->pts[j * 3 + k] = tmp; }
        /* straightening: from each kept point to the farthest one in a straight line (ladder ends stay: z < -500) */
        int m = 0;
        for (int i = 0; i < g->npts;) {
            for (int k = 0; k < 3; k++) g->pts[m * 3 + k] = g->pts[i * 3 + k];
            m++;
            int j = i + 1;
            if (g->pts[i * 3 + 2] > -500) {
                int lim = i + 1;            /* up to the next ladder end (it stays) */
                while (lim < g->npts - 1 && g->pts[lim * 3 + 2] > -500) lim++;
                for (int k = lim; k > i + 1; k--)
                    if (line_ok(g, &g->pts[i * 3], &g->pts[k * 3])) { j = k; break; }
            }
            i = j;
        }
        g->npts = 0;                        /* ladder heights back; a point equal to the one before it goes */
        for (int i = 0; i < m; i++) {
            float* p = &g->pts[i * 3];
            if (p[2] < -500) p[2] = -(p[2] + 1000);
            float* o = &g->pts[g->npts * 3];
            if (g->npts > 0 && fabsf(o[-3] - p[0]) < 0.1f && fabsf(o[-2] - p[1]) < 0.1f && fabsf(o[-1] - p[2]) < 0.01f) continue;
            o[0] = p[0]; o[1] = p[1]; o[2] = p[2];
            g->npts++;
        }
    }
out:
    free(cost); free(px); free(from); free(prevq); free(done); free(heap);
    if (!found) g->npts = 0;
    return g->npts;
}

int navi_points(const NaviGraph* g) { return g->npts; }
const float* navi_point(const NaviGraph* g, int i) { return &g->pts[i * 3]; }
