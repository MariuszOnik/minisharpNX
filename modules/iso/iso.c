/* MiniSharpNX - module Iso: isometric worlds for MiniSharp programs ('using Iso;'). The depth sorting is iso_sort.c;
 * this file gives it to programs as two small C# classes (IsoWorld, IsoObject, in ISO_SRC below) over hidden natives
 * __Iso.* (a world is a number here, an object is its number in the world). Drawing: IsoWorld.Draw(o) paints the
 * object's box (top and the two front walls, shaded) through lib_draw_triangles, so a game can start with
 * coloured blocks and move to sprites later.
 *
 * Coordinates (PLAN-ISO.md): x, y on the floor and z up, in tiles. Screen = base pixels * Zoom + Camera. */
#include "iso.h"
#include "iso_sort.h"
#include "ms.h"
#include "libvalue.h"
#include "gfx.h"
#include <stdlib.h>

#define MAX_WORLDS 16
static IsoSort* worlds[MAX_WORLDS];

static void reset(void) {                       /* a new program: no worlds */
    for (int i = 0; i < MAX_WORLDS; i++) { if (worlds[i]) iso_free(worlds[i]); worlds[i] = NULL; }
}

static IsoSort* world_of(VM* vm, Value v) {
    int h = v.as.i;
    if (h < 0 || h >= MAX_WORLDS || !worlds[h]) { ms_vm_fail(vm, "IsoWorld: this world does not exist"); return NULL; }
    return worlds[h];
}

static Value n_new(VM* vm, Value* a) {
    for (int i = 0; i < MAX_WORLDS; i++)
        if (!worlds[i]) {
            worlds[i] = iso_new();
            if (!worlds[i]) { ms_vm_fail(vm, "new IsoWorld: out of memory"); return vint(-1); }
            iso_setup(worlds[i], a[0].as.f, a[1].as.f, a[2].as.f, a[3].as.f);
            return vint(i);
        }
    ms_vm_fail(vm, "new IsoWorld: at most %d worlds at once", MAX_WORLDS);
    return vint(-1);
}
static Value n_setup(VM* vm, Value* a) {
    IsoSort* w = world_of(vm, a[0]);
    if (w) iso_setup(w, a[1].as.f, a[2].as.f, a[3].as.f, a[4].as.f);
    return vnone();
}
static Value n_add(VM* vm, Value* a) {
    IsoSort* w = world_of(vm, a[0]);
    if (!w) return vint(-1);
    if (a[4].as.f < 0 || a[5].as.f < 0 || a[6].as.f < 0) { ms_vm_fail(vm, "IsoWorld.Add: a size cannot be negative"); return vint(-1); }
    int id = iso_add(w, a[1].as.f, a[2].as.f, a[3].as.f, a[4].as.f, a[5].as.f, a[6].as.f, a[7].as.i);
    if (id < 0) ms_vm_fail(vm, "IsoWorld.Add: out of memory");
    return vint(id);
}
static Value n_move(VM* vm, Value* a) {
    IsoSort* w = world_of(vm, a[0]);
    if (w) iso_move(w, a[1].as.i, a[2].as.f, a[3].as.f, a[4].as.f);
    return vnone();
}
static Value n_resize(VM* vm, Value* a) {
    IsoSort* w = world_of(vm, a[0]);
    if (w) iso_resize(w, a[1].as.i, a[2].as.f, a[3].as.f, a[4].as.f);
    return vnone();
}
static Value n_remove(VM* vm, Value* a) {
    IsoSort* w = world_of(vm, a[0]);
    if (w) iso_remove(w, a[1].as.i);
    return vnone();
}
static Value n_clear(VM* vm, Value* a) {
    IsoSort* w = world_of(vm, a[0]);
    if (w) iso_clear(w);
    return vnone();
}
static Value n_count(VM* vm, Value* a) { IsoSort* w = world_of(vm, a[0]); return vint(w ? iso_count(w) : 0); }
static Value n_sort(VM* vm, Value* a) {
    IsoSort* w = world_of(vm, a[0]);
    if (!w) return vint(0);
    int n = iso_sort(w, a[1].as.f, a[2].as.f, a[3].as.f, a[4].as.f);
    if (n < 0) { ms_vm_fail(vm, "IsoWorld.Sort: out of memory"); return vint(0); }
    return vint(n);
}
static Value n_at(VM* vm, Value* a) { IsoSort* w = world_of(vm, a[0]); return vint(w ? iso_at(w, a[1].as.i) : -1); }
static Value n_stat(VM* vm, Value* a) { IsoSort* w = world_of(vm, a[0]); return vint(w ? iso_stat(w, a[1].as.i) : 0); }
static Value n_screen_x(VM* vm, Value* a) {
    IsoSort* w = world_of(vm, a[0]);
    float sx = 0, sy = 0;
    if (w) iso_to_screen(w, a[1].as.f, a[2].as.f, a[3].as.f, &sx, &sy);
    return vfloat(sx);
}
static Value n_screen_y(VM* vm, Value* a) {
    IsoSort* w = world_of(vm, a[0]);
    float sx = 0, sy = 0;
    if (w) iso_to_screen(w, a[1].as.f, a[2].as.f, a[3].as.f, &sx, &sy);
    return vfloat(sy);
}
static Value n_iso_x(VM* vm, Value* a) {
    IsoSort* w = world_of(vm, a[0]);
    float x = 0, y = 0;
    if (w) iso_from_screen(w, a[1].as.f, a[2].as.f, a[3].as.f, &x, &y);
    return vfloat(x);
}
static Value n_iso_y(VM* vm, Value* a) {
    IsoSort* w = world_of(vm, a[0]);
    float x = 0, y = 0;
    if (w) iso_from_screen(w, a[1].as.f, a[2].as.f, a[3].as.f, &x, &y);
    return vfloat(y);
}

static int shade(int rgb, float f) {
    int r = 0;
    for (int sh = 0; sh <= 16; sh += 8) {
        int c = (int)(((rgb >> sh) & 255) * f + 0.5f);
        r |= (c > 255 ? 255 : c) << sh;
    }
    return r;
}

/* the box of object id: the top (colour), the wall facing -x (darker) and the wall facing -y (a little darker);
   the other three faces look away from the viewer */
static Value n_draw_box(VM* vm, Value* a) {
    IsoSort* w = world_of(vm, a[0]);
    float b[6];
    if (!w || !iso_box(w, a[1].as.i, b)) return vnone();
    int color = a[2].as.i;
    float camX = a[3].as.f, camY = a[4].as.f, zoom = a[5].as.f;
    float x0 = b[0], y0 = b[1], z0 = b[2], x1 = b[0] + b[3], y1 = b[1] + b[4], z1 = b[2] + b[5];
    float p[8][2];                              /* corner i: x = i&1, y = i&2, z = i&4 */
    for (int i = 0; i < 8; i++) {
        float sx, sy;
        iso_to_screen(w, (i & 1) ? x1 : x0, (i & 2) ? y1 : y0, (i & 4) ? z1 : z0, &sx, &sy);
        p[i][0] = sx * zoom + camX; p[i][1] = sy * zoom + camY;
    }
#define Q(a, b, c, d) { p[a][0], p[a][1], p[b][0], p[b][1], p[c][0], p[c][1], p[a][0], p[a][1], p[c][0], p[c][1], p[d][0], p[d][1] }
    if (b[5] > 0) {
        float left[12] = Q(0, 2, 6, 4);         /* x = x0 */
        float right[12] = Q(0, 1, 5, 4);        /* y = y0 */
        lib_draw_triangles(left, 2, shade(color, 0.62f));
        lib_draw_triangles(right, 2, shade(color, 0.80f));
    }
    float top[12] = Q(4, 5, 7, 6);              /* z = z1 */
    lib_draw_triangles(top, 2, color);
#undef Q
    return vnone();
}

#define I T_INT
#define F T_FLOAT
#define B T_BOOL
#define VD T_VOID
static const NativeDef ISO_NATIVES[] = {
    {"__Iso", "New", 4, {F, F, F, F}, I, n_new},
    {"__Iso", "Setup", 5, {I, F, F, F, F}, VD, n_setup},
    {"__Iso", "Add", 8, {I, F, F, F, F, F, F, B}, I, n_add},
    {"__Iso", "Move", 5, {I, I, F, F, F}, VD, n_move},
    {"__Iso", "Resize", 5, {I, I, F, F, F}, VD, n_resize},
    {"__Iso", "Remove", 2, {I, I}, VD, n_remove},
    {"__Iso", "Clear", 1, {I}, VD, n_clear},
    {"__Iso", "Count", 1, {I}, I, n_count},
    {"__Iso", "Sort", 5, {I, F, F, F, F}, I, n_sort},
    {"__Iso", "At", 2, {I, I}, I, n_at},
    {"__Iso", "Stat", 2, {I, I}, I, n_stat},
    {"__Iso", "ScreenX", 4, {I, F, F, F}, F, n_screen_x},
    {"__Iso", "ScreenY", 4, {I, F, F, F}, F, n_screen_y},
    {"__Iso", "IsoX", 4, {I, F, F, F}, F, n_iso_x},
    {"__Iso", "IsoY", 4, {I, F, F, F}, F, n_iso_y},
    {"__Iso", "DrawBox", 6, {I, I, I, F, F, F}, VD, n_draw_box},
};

/* the classes a program sees (thin: the numbers stay hidden) */
static const char* ISO_SRC =
    "public class IsoObject\n"
    "{\n"
    "    public IsoWorld World;\n"
    "    public int Id;\n"
    "    public int Color;\n"
    "    public object Tag;\n"
    "    float x, y, z, sx, sy, sz;\n"
    "    public IsoObject(IsoWorld world, int id, float x, float y, float z, float sx, float sy, float sz, int color)\n"
    "    {\n"
    "        World = world; Id = id; Color = color;\n"
    "        this.x = x; this.y = y; this.z = z; this.sx = sx; this.sy = sy; this.sz = sz;\n"
    "    }\n"
    "    public float X => x;\n"
    "    public float Y => y;\n"
    "    public float Z => z;\n"
    "    public float SizeX => sx;\n"
    "    public float SizeY => sy;\n"
    "    public float SizeZ => sz;\n"
    "    public Vector3 Position { get { return new Vector3(x, y, z); } set { MoveTo(value.x, value.y, value.z); } }\n"
    "    public void MoveTo(float nx, float ny, float nz) { x = nx; y = ny; z = nz; __Iso.Move(World.Handle, Id, nx, ny, nz); }\n"
    "    public void MoveBy(float dx, float dy, float dz) { MoveTo(x + dx, y + dy, z + dz); }\n"
    "    public void Resize(float nsx, float nsy, float nsz) { sx = nsx; sy = nsy; sz = nsz; __Iso.Resize(World.Handle, Id, nsx, nsy, nsz); }\n"
    "}\n"
    "public class IsoWorld\n"
    "{\n"
    "    public int Handle;\n"
    "    public float CameraX;\n"
    "    public float CameraY;\n"
    "    public float Zoom = 1;\n"
    "    List<IsoObject> objects = new List<IsoObject>();\n"
    "    List<IsoObject> sorted = new List<IsoObject>();\n"
    "    public IsoWorld() { Handle = __Iso.New(32, 0.5f, 45, 32); }\n"
    "    public IsoWorld(float tileSize, float tileRatio, float tileAngle, float tileHeight) { Handle = __Iso.New(tileSize, tileRatio, tileAngle, tileHeight); }\n"
    "    public void Setup(float tileSize, float tileRatio, float tileAngle, float tileHeight) { __Iso.Setup(Handle, tileSize, tileRatio, tileAngle, tileHeight); }\n"
    "    public IsoObject Add(float x, float y, float z, float sizeX, float sizeY, float sizeZ, bool moving = false, int color = 0xB0B0B0)\n"
    "    {\n"
    "        int id = __Iso.Add(Handle, x, y, z, sizeX, sizeY, sizeZ, moving);\n"
    "        IsoObject o = new IsoObject(this, id, x, y, z, sizeX, sizeY, sizeZ, color);\n"
    "        while (objects.Count <= id) objects.Add(null);\n"
    "        objects[id] = o;\n"
    "        return o;\n"
    "    }\n"
    "    public void Remove(IsoObject o)\n"
    "    {\n"
    "        if (o == null || o.World != this || o.Id >= objects.Count || objects[o.Id] != o) return;\n"
    "        __Iso.Remove(Handle, o.Id);\n"
    "        objects[o.Id] = null;\n"
    "    }\n"
    "    public void Clear() { __Iso.Clear(Handle); objects.Clear(); }\n"
    "    public int Count => __Iso.Count(Handle);\n"
    "    public int Pairs => __Iso.Stat(Handle, 0);\n"
    "    public int Dependencies => __Iso.Stat(Handle, 1);\n"
    "    // the objects on the screen (Gfx.Width x Gfx.Height), the farthest first: draw them in this order\n"
    "    public List<IsoObject> Sort() { return Sort(0, 0, Gfx.Width(), Gfx.Height()); }\n"
    "    public List<IsoObject> Sort(float left, float top, float width, float height)\n"
    "    {\n"
    "        float z = Zoom > 0.001f ? Zoom : 0.001f;\n"
    "        int n = __Iso.Sort(Handle, (left - CameraX) / z, (top - CameraY) / z, (left + width - CameraX) / z, (top + height - CameraY) / z);\n"
    "        sorted.Clear();\n"
    "        for (int i = 0; i < n; i++) sorted.Add(objects[__Iso.At(Handle, i)]);\n"
    "        return sorted;\n"
    "    }\n"
    "    public Vector2 ToScreen(float x, float y, float z = 0)\n"
    "    {\n"
    "        return new Vector2(__Iso.ScreenX(Handle, x, y, z) * Zoom + CameraX, __Iso.ScreenY(Handle, x, y, z) * Zoom + CameraY);\n"
    "    }\n"
    "    // the point of the floor at height z under the screen point (a touch -> a tile: Mathf.Floor of x and y)\n"
    "    public Vector3 FromScreen(float screenX, float screenY, float z = 0)\n"
    "    {\n"
    "        float bx = (screenX - CameraX) / Zoom, by = (screenY - CameraY) / Zoom;\n"
    "        return new Vector3(__Iso.IsoX(Handle, bx, by, z), __Iso.IsoY(Handle, bx, by, z), z);\n"
    "    }\n"
    "    public void Draw(IsoObject o) { __Iso.DrawBox(Handle, o.Id, o.Color, CameraX, CameraY, Zoom); }\n"
    "    public void DrawAll() { foreach (IsoObject o in Sort()) Draw(o); }\n"
    "}\n";

static const MsModule ISO_MODULE = { "Iso", ISO_NATIVES, (int)(sizeof ISO_NATIVES / sizeof ISO_NATIVES[0]), NULL, 0, NULL };

void iso_register(void) {
    static MsModule m;
    m = ISO_MODULE;
    m.source = ISO_SRC;
    ms_register_module(&m);
    ms_on_vm_new(reset);
}
