/* MiniSharpNX - module M3D: an animated 3D model (skeleton + clips) drawn by the CPU into an RGBA picture, with the
 * camera of the isometric games (Fallout Tactics: parallel, 30 degrees down, map axes at 45 degrees). The game turns
 * the bytes into a picture (Gfx.MakeImage) and draws it like a sprite - any angle, smooth animation, no GPU needed.
 *
 * File .m3d (little endian), written by SprajtyVoxele/eksport_3d.py from Blender:
 *   "M3D1", int verts, tris, bones, textures, clips, 0
 *   verts:    float x, y, z, u, v (metres, model looks at -Y, z up), byte r, g, b, a, byte bone[4], byte weight[4] (sum 255)
 *   tris:     int a, b, c, uint texture
 *   textures: int w, h, w*h*4 bytes RGBA (rows from the top); texture 0 is white
 *   clips:    char name[32], int frames, frames * bones * 12 floats (3x4 matrices: rest position -> posed, metres)
 * Rigid things (a shovel) are bones of their own; a matrix of zeros hides them. */
#include "m3d.h"
#include "ms.h"
#include "libvalue.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

typedef struct { float x, y, z, u, v; uint8_t c[4], b[4], w[4]; } MVert;
typedef struct { int32_t a, b, c; uint32_t t; } MTri;
typedef struct { int w, h; const uint8_t* px; } MTex;
typedef struct { char name[33]; int frames; const float* m; } MClip;
typedef struct { uint8_t* data; int nv, nt, nb, ntex, nclip; MVert* v; MTri* t; MTex* tex; MClip* clip; } Model;

#define MAX_MODELS 16
static Model* models[MAX_MODELS];
static float* tmp;                      /* the posed vertices: x, y (screen), depth, light */
static int tmpCap;
static float* zbuf;
static uint8_t* shadow;
static int bufCap;

static void model_free(Model* m) { if (!m) return; free(m->data); free(m->tex); free(m->clip); free(m); }
static void reset(void) { for (int i = 0; i < MAX_MODELS; i++) { model_free(models[i]); models[i] = NULL; } }

static Model* model_of(VM* vm, Value v) {
    int h = v.as.i;
    if (h < 0 || h >= MAX_MODELS || !models[h]) { ms_vm_fail(vm, "Model3D: this model does not exist"); return NULL; }
    return models[h];
}

static Value n_load(VM* vm, Value* a) {
    if (a[0].t != V_OBJ) { ms_vm_fail(vm, "new Model3D: the bytes are null"); return vint(-1); }
    ObjBytes* b = (ObjBytes*)a[0].as.o;
    int slot = -1;
    for (int i = 0; i < MAX_MODELS && slot < 0; i++) if (!models[i]) slot = i;
    if (slot < 0) { ms_vm_fail(vm, "new Model3D: at most %d models at once", MAX_MODELS); return vint(-1); }
    if (b->len < 28 || memcmp(b->items, "M3D1", 4)) { ms_vm_fail(vm, "new Model3D: not a .m3d file"); return vint(-1); }
    Model* m = calloc(1, sizeof *m);
    m->data = malloc(b->len);
    if (!m || !m->data) { model_free(m); ms_vm_fail(vm, "new Model3D: out of memory"); return vint(-1); }
    memcpy(m->data, b->items, b->len);
    int32_t h[6];
    memcpy(h, m->data + 4, sizeof h);
    m->nv = h[0]; m->nt = h[1]; m->nb = h[2]; m->ntex = h[3]; m->nclip = h[4];
    size_t p = 28, n = (size_t)b->len;
    int bad = m->nv <= 0 || m->nt <= 0 || m->nb <= 0 || m->nb > 255 || m->ntex <= 0 || m->nclip <= 0;
    if (!bad) {
        m->v = (MVert*)(m->data + p); p += (size_t)m->nv * sizeof(MVert);
        m->t = (MTri*)(m->data + p); p += (size_t)m->nt * sizeof(MTri);
        m->tex = calloc(m->ntex, sizeof(MTex)); m->clip = calloc(m->nclip, sizeof(MClip));
        for (int i = 0; i < m->ntex && !bad; i++) {
            if (p + 8 > n) { bad = 1; break; }
            memcpy(&m->tex[i].w, m->data + p, 4); memcpy(&m->tex[i].h, m->data + p + 4, 4); p += 8;
            m->tex[i].px = m->data + p; p += (size_t)m->tex[i].w * m->tex[i].h * 4;
        }
        for (int i = 0; i < m->nclip && !bad; i++) {
            if (p + 36 > n) { bad = 1; break; }
            memcpy(m->clip[i].name, m->data + p, 32); memcpy(&m->clip[i].frames, m->data + p + 32, 4); p += 36;
            m->clip[i].m = (const float*)(m->data + p); p += (size_t)m->clip[i].frames * m->nb * 12 * 4;
        }
        if (p > n) bad = 1;
        for (int i = 0; i < m->nt && !bad; i++)
            if (m->t[i].a < 0 || m->t[i].a >= m->nv || m->t[i].b < 0 || m->t[i].b >= m->nv || m->t[i].c < 0 ||
                m->t[i].c >= m->nv || m->t[i].t >= (uint32_t)m->ntex) bad = 1;
        for (int i = 0; i < m->nv && !bad; i++)
            for (int k = 0; k < 4; k++) if (m->v[i].b[k] >= m->nb) bad = 1;
    }
    if (bad) { model_free(m); ms_vm_fail(vm, "new Model3D: the file is damaged"); return vint(-1); }
    models[slot] = m;
    return vint(slot);
}

static Value n_clip(VM* vm, Value* a) {
    Model* m = model_of(vm, a[0]);
    if (!m) return vint(-1);
    for (int i = 0; i < m->nclip; i++) if (!strcmp(m->clip[i].name, vstr(a[1]))) return vint(i);
    return vint(-1);
}
static Value n_frames(VM* vm, Value* a) {
    Model* m = model_of(vm, a[0]);
    if (!m || a[1].as.i < 0 || a[1].as.i >= m->nclip) return vint(0);
    return vint(m->clip[a[1].as.i].frames);
}

/* one triangle into the picture: z-buffer, texture (affine is exact for a parallel camera), alpha test */
static void tri(uint8_t* out, int w, int h, const float* A, const float* B, const float* C, const MVert* va, const MVert* vb,
                const MVert* vc, const MTex* tx, float light) {
    float minx = fminf(A[0], fminf(B[0], C[0])), maxx = fmaxf(A[0], fmaxf(B[0], C[0]));
    float miny = fminf(A[1], fminf(B[1], C[1])), maxy = fmaxf(A[1], fmaxf(B[1], C[1]));
    int x0 = (int)fmaxf(0, floorf(minx)), x1 = (int)fminf(w - 1, ceilf(maxx));
    int y0 = (int)fmaxf(0, floorf(miny)), y1 = (int)fminf(h - 1, ceilf(maxy));
    float d = (B[0] - A[0]) * (C[1] - A[1]) - (B[1] - A[1]) * (C[0] - A[0]);
    if (fabsf(d) < 1e-6f || x0 > x1 || y0 > y1) return;
    float id = 1 / d;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            float px = x + 0.5f, py = y + 0.5f;
            float l1 = ((C[0] - B[0]) * (py - B[1]) - (C[1] - B[1]) * (px - B[0])) * id;
            float l2 = ((A[0] - C[0]) * (py - C[1]) - (A[1] - C[1]) * (px - C[0])) * id;
            float l3 = 1 - l1 - l2;
            if (l1 < 0 || l2 < 0 || l3 < 0) continue;
            float z = l1 * A[2] + l2 * B[2] + l3 * C[2];
            int i = y * w + x;
            if (z >= zbuf[i]) continue;
            float u = l1 * va->u + l2 * vb->u + l3 * vc->u, v = l1 * va->v + l2 * vb->v + l3 * vc->v;
            u -= floorf(u); v -= floorf(v);
            const uint8_t* t = tx->px + ((int)(v * tx->h) % tx->h * tx->w + (int)(u * tx->w) % tx->w) * 4;
            if (t[3] < 128) continue;
            zbuf[i] = z;
            uint8_t* o = out + i * 4;
            for (int k = 0; k < 3; k++) {
                float c = t[k] * (l1 * va->c[k] + l2 * vb->c[k] + l3 * vc->c[k]) * (1 / 255.0f) * light;
                o[k] = (uint8_t)(c > 255 ? 255 : c);
            }
            o[3] = 255;
        }
}

static void shadow_tri(int w, int h, const float* A, const float* B, const float* C) {
    int x0 = (int)fmaxf(0, floorf(fminf(A[0], fminf(B[0], C[0])))), x1 = (int)fminf(w - 1, ceilf(fmaxf(A[0], fmaxf(B[0], C[0]))));
    int y0 = (int)fmaxf(0, floorf(fminf(A[1], fminf(B[1], C[1])))), y1 = (int)fminf(h - 1, ceilf(fmaxf(A[1], fmaxf(B[1], C[1]))));
    float d = (B[0] - A[0]) * (C[1] - A[1]) - (B[1] - A[1]) * (C[0] - A[0]);
    if (fabsf(d) < 1e-6f) return;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            float px = x + 0.5f, py = y + 0.5f;
            float l1 = ((C[0] - B[0]) * (py - B[1]) - (C[1] - B[1]) * (px - B[0])) / d;
            float l2 = ((A[0] - C[0]) * (py - C[1]) - (A[1] - C[1]) * (px - C[0])) / d;
            if (l1 >= 0 && l2 >= 0 && l1 + l2 <= 1) shadow[y * w + x] = 1;
        }
}

/* __M3D.Render(model, rgba, w, h, anchorX, anchorY, clip, frame, angle, pixelsPerMetre): the feet at (anchorX, anchorY);
 * frame may be fractional (smooth), angle in degrees on the map: 0 = looks along +Y, 90 = along +X */
static Value n_render(VM* vm, Value* a) {
    Model* m = model_of(vm, a[0]);
    if (!m) return vnone();
    if (a[1].t != V_OBJ) { ms_vm_fail(vm, "Model3D.Render: the pixels are null"); return vnone(); }
    ObjBytes* px = (ObjBytes*)a[1].as.o;
    int w = a[2].as.i, h = a[3].as.i, ci = a[6].as.i;
    if (w <= 0 || h <= 0 || (int64_t)w * h * 4 != px->len) { ms_vm_fail(vm, "Model3D.Render: %d x %d needs %d bytes", w, h, w * h * 4); return vnone(); }
    memset(px->items, 0, px->len);
    if (ci < 0 || ci >= m->nclip || m->clip[ci].frames <= 0) return vnone();
    float ax = a[4].as.f, ay = a[5].as.f, fr = a[7].as.f, s = a[9].as.f;
    float ang = a[8].as.f * 3.14159265f / 180, th = 3.14159265f - ang, cs = cosf(th), sn = sinf(th);
    if (m->nv > tmpCap) { free(tmp); tmpCap = m->nv; tmp = malloc(sizeof(float) * 6 * tmpCap); }
    if (w * h > bufCap) { free(zbuf); free(shadow); bufCap = w * h; zbuf = malloc(sizeof(float) * bufCap); shadow = malloc(bufCap); }
    if (!tmp || !zbuf || !shadow) { ms_vm_fail(vm, "Model3D.Render: out of memory"); return vnone(); }
    /* the pose: two frames mixed (the matrices themselves: fine for neighbouring frames) */
    MClip* c = &m->clip[ci];
    int f0 = (int)floorf(fr), n = c->frames;
    float t = fr - f0;
    f0 = ((f0 % n) + n) % n;
    int f1 = (f0 + 1) % n;
    float M[256][12];
    for (int b = 0; b < m->nb; b++)
        for (int k = 0; k < 12; k++) M[b][k] = c->m[(f0 * m->nb + b) * 12 + k] * (1 - t) + c->m[(f1 * m->nb + b) * 12 + k] * t;
    const float r2 = 0.70710678f, c30 = 0.8660254f;
    for (int i = 0; i < m->nv; i++) {
        const MVert* v = &m->v[i];
        float x = 0, y = 0, z = 0;
        for (int k = 0; k < 4; k++) {
            if (!v->w[k]) continue;
            const float* q = M[v->b[k]];
            float wk = v->w[k] * (1 / 255.0f);
            x += wk * (q[0] * v->x + q[1] * v->y + q[2] * v->z + q[3]);
            y += wk * (q[4] * v->x + q[5] * v->y + q[6] * v->z + q[7]);
            z += wk * (q[8] * v->x + q[9] * v->y + q[10] * v->z + q[11]);
        }
        float X = x * cs - y * sn, Y = x * sn + y * cs;         /* on the map */
        float* o = tmp + i * 6;
        o[0] = ax + s * (X - Y) * r2;
        o[1] = ay - s * ((X + Y) * r2 * 0.5f + z * c30);
        o[2] = (X + Y) * r2 * c30 - z * 0.5f;                   /* larger = further from the camera */
        o[3] = X; o[4] = Y; o[5] = z;
        (void)o;
    }
    for (int i = 0; i < w * h; i++) { zbuf[i] = 1e9f; shadow[i] = 0; }
    /* light from the upper left of the screen, a little from the camera */
    float L[3] = { -0.55f, 0.25f, 0.8f }, ll = sqrtf(L[0] * L[0] + L[1] * L[1] + L[2] * L[2]);
    for (int k = 0; k < 3; k++) L[k] /= ll;
    const float V[3] = { -r2 * c30, -r2 * c30, 0.5f };          /* towards the camera */
    for (int i = 0; i < m->nt; i++) {
        const MTri* q = &m->t[i];
        const float *A = tmp + q->a * 6, *B = tmp + q->b * 6, *C = tmp + q->c * 6;
        float e1[3] = { B[3] - A[3], B[4] - A[4], B[5] - A[5] }, e2[3] = { C[3] - A[3], C[4] - A[4], C[5] - A[5] };
        float nx = e1[1] * e2[2] - e1[2] * e2[1], ny = e1[2] * e2[0] - e1[0] * e2[2], nz = e1[0] * e2[1] - e1[1] * e2[0];
        float nl = sqrtf(nx * nx + ny * ny + nz * nz);
        if (nl < 1e-12f) continue;
        nx /= nl; ny /= nl; nz /= nl;
        if (nx * V[0] + ny * V[1] + nz * V[2] < 0) { nx = -nx; ny = -ny; nz = -nz; }
        float d = nx * L[0] + ny * L[1] + nz * L[2];
        float light = 0.55f + 0.75f * (d > 0 ? d : 0);
        tri(px->items, w, h, A, B, C, &m->v[q->a], &m->v[q->b], &m->v[q->c], &m->tex[q->t], light);
    }
    /* the shadow on the floor: every vertex along the sun to z = 0 */
    for (int i = 0; i < m->nv; i++) {
        float* o = tmp + i * 6;
        float X = o[3] + o[5] * 0.25f, Y = o[4] - o[5] * 0.75f;
        o[0] = ax + s * (X - Y) * r2;
        o[1] = ay - s * ((X + Y) * r2 * 0.5f);
    }
    for (int i = 0; i < m->nt; i++) {
        const MTri* q = &m->t[i];
        if (m->tex[q->t].w > 1 || 1) shadow_tri(w, h, tmp + q->a * 6, tmp + q->b * 6, tmp + q->c * 6);
    }
    for (int i = 0; i < w * h; i++)
        if (shadow[i] && px->items[i * 4 + 3] == 0) { px->items[i * 4 + 3] = 90; }
    return vnone();
}

static const NativeDef M3D_NATIVES[] = {
    {"__M3D", "Load", 1, {BA}, I, n_load},
    {"__M3D", "Clip", 2, {I, S}, I, n_clip},
    {"__M3D", "Frames", 2, {I, I}, I, n_frames},
    {"__M3D", "Render", 10, {I, BA, I, I, F, F, I, F, F, F}, VD, n_render},
};

static const char* M3D_SRC =
    "// an animated 3D model (.m3d) drawn into RGBA bytes with the camera of isometric games; then Gfx.MakeImage\n"
    "public class Model3D\n"
    "{\n"
    "    int handle;\n"
    "    public Model3D(byte[] data) { handle = __M3D.Load(data); }\n"
    "    // the number of a clip by its name (-1 = none) and how many frames it has\n"
    "    public int Clip(string name) { return __M3D.Clip(handle, name); }\n"
    "    public int Frames(int clip) { return __M3D.Frames(handle, clip); }\n"
    "    // the feet at (anchorX, anchorY) of the w x h picture; frame may be fractional; angle in degrees on the map\n"
    "    // (0 = looks along +Y, 90 = along +X); pixelsPerMetre: 40 = Fallout Tactics at zoom 1\n"
    "    public void Render(byte[] rgba, int w, int h, float anchorX, float anchorY, int clip, float frame, float angle, float pixelsPerMetre)\n"
    "    {\n"
    "        __M3D.Render(handle, rgba, w, h, anchorX, anchorY, clip, frame, angle, pixelsPerMetre);\n"
    "    }\n"
    "}\n";

static const MsModule M3D_MODULE = { "M3D", M3D_NATIVES, (int)(sizeof M3D_NATIVES / sizeof M3D_NATIVES[0]), NULL, 0, NULL };

void m3d_register(void) {
    static MsModule m;
    m = M3D_MODULE;
    m.source = M3D_SRC;
    ms_register_module(&m);
    ms_on_vm_new(reset);
}
