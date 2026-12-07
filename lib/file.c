/* MiniSharp - File and Directory (System.IO): whole files at once. A relative path is taken from the program's
 * folder (lib_set_dir: the project's folder or the folder of the .cs file; on the Switch under sdmc:/minisharpnx/).
 * Errors are .NET's messages, so the VM makes them into FileNotFoundException, DirectoryNotFoundException,
 * IOException, ArgumentNullException (lang/vm.c, EX_MSGS). Streams (FileStream, BinaryReader) are C# text over
 * byte[] (lib/stream.c). */
#include "libvalue.h"
#include "lib.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <sys/stat.h>
#include <dirent.h>
#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#define RMDIR(p) _rmdir(p)
#else
#include <unistd.h>
#define MKDIR(p) mkdir((p), 0777)
#define RMDIR(p) rmdir(p)
#endif

#define MAX_FILE (64 * 1024 * 1024)     /* the largest byte[] */

static char baseDir[300];

void lib_set_dir(const char* dir) { snprintf(baseDir, sizeof baseDir, "%s", dir ? dir : ""); }

void lib_path(const char* name, char* out, int cap) {
    if (name[0] == '/' || name[0] == '\\' || strchr(name, ':') || !baseDir[0]) snprintf(out, cap, "%s", name);
    else snprintf(out, cap, "%s/%s", baseDir, name);
}

/* the path argument: NULL (after reporting the error) when it is null or empty */
static const char* path_arg(VM* vm, Value v, char* full, int cap) {
    if (v.t != V_OBJ) { ms_vm_fail(vm, "Value cannot be null. (Parameter 'path')"); return NULL; }
    const char* name = vstr(v);
    if (!*name) { ms_vm_fail(vm, "The path is empty. (Parameter 'path')"); return NULL; }
    lib_path(name, full, cap);
    return name;
}

static int is_dir(const char* p) { struct stat st; return !stat(p, &st) && (st.st_mode & S_IFMT) == S_IFDIR; }
static int is_file(const char* p) { struct stat st; return !stat(p, &st) && (st.st_mode & S_IFMT) != S_IFDIR; }

/* the folder part of p exists (or there is none) */
static int parent_exists(const char* p) {
    char d[600]; snprintf(d, sizeof d, "%s", p);
    char* s = strrchr(d, '/'); char* b = strrchr(d, '\\');
    if (b > s) s = b;
    if (!s) return 1;
    if (s == d || s[-1] == ':') return 1;              /* "/x", "sdmc:/x" */
    *s = 0;
    return is_dir(d);
}

static void open_fail(VM* vm, const char* name, const char* full, int writing) {
    if (!parent_exists(full)) ms_vm_fail(vm, "Could not find a part of the path '%.150s'.", name);
    else if (!writing && errno == ENOENT) ms_vm_fail(vm, "Could not find file '%.150s'.", name);
    else ms_vm_fail(vm, "Cannot %s file '%.150s'.", writing ? "write" : "read", name);
}

/* the whole file in malloc'ed memory (+1 byte for a 0 at the end); NULL after reporting the error */
static char* read_all(VM* vm, Value pathv, long* len) {
    char full[600];
    const char* name = path_arg(vm, pathv, full, sizeof full);
    if (!name) return NULL;
    if (is_dir(full)) { ms_vm_fail(vm, "Cannot read file '%.150s': it is a folder.", name); return NULL; }
    FILE* f = fopen(full, "rb");
    if (!f) { open_fail(vm, name, full, 0); return NULL; }
    long n = -1;
    if (!fseek(f, 0, SEEK_END)) n = ftell(f);
    if (n < 0 || fseek(f, 0, SEEK_SET)) { fclose(f); ms_vm_fail(vm, "Cannot read file '%.150s'.", name); return NULL; }
    if (n > MAX_FILE) { fclose(f); ms_vm_fail(vm, "Cannot read file '%.150s': bigger than 64 MB.", name); return NULL; }
    char* buf = (char*)malloc((size_t)n + 1);
    if (!buf) { fclose(f); ms_vm_fail(vm, "out of memory"); return NULL; }
    size_t got = fread(buf, 1, (size_t)n, f);
    fclose(f);
    if ((long)got != n) { free(buf); ms_vm_fail(vm, "Cannot read file '%.150s'.", name); return NULL; }
    buf[n] = 0;
    *len = n;
    return buf;
}

/* writes (or appends) len bytes; 0 after reporting the error */
static int write_all(VM* vm, Value pathv, const void* data, size_t len, const char* mode) {
    char full[600];
    const char* name = path_arg(vm, pathv, full, sizeof full);
    if (!name) return 0;
    FILE* f = fopen(full, mode);
    if (!f) { open_fail(vm, name, full, 1); return 0; }
    size_t put = len ? fwrite(data, 1, len, f) : 0;
    int ok = fclose(f) == 0 && put == len;
    if (!ok) ms_vm_fail(vm, "Cannot write file '%.150s'.", name);
    return ok;
}

static Value n_readallbytes(VM* vm, Value* a) {
    long n;
    char* buf = read_all(vm, a[0], &n);
    if (!buf) return vnone();
    Value r = vm_make_bytes(vm, buf, (int)n);
    free(buf);
    if (r.t == V_NULL) ms_vm_fail(vm, "out of memory");
    return r;
}

/* text: without the UTF-8 mark (BOM) at the start, as .NET reads it */
static const char* skip_bom(const char* s, long* n) {
    if (*n >= 3 && (unsigned char)s[0] == 0xEF && (unsigned char)s[1] == 0xBB && (unsigned char)s[2] == 0xBF) { *n -= 3; return s + 3; }
    return s;
}

static Value n_readalltext(VM* vm, Value* a) {
    long n;
    char* buf = read_all(vm, a[0], &n);
    if (!buf) return vnone();
    const char* s = skip_bom(buf, &n);
    Value r = vm_make_string(vm, s, (int)n);
    free(buf);
    if (r.t == V_NULL) ms_vm_fail(vm, "out of memory");
    return r;
}

/* lines end with \n or \r\n; an end of line at the very end does not start one more (empty) line */
static Value n_readalllines(VM* vm, Value* a) {
    long n;
    char* buf = read_all(vm, a[0], &n);
    if (!buf) return vnone();
    const char* s = skip_bom(buf, &n);
    int lines = 0;
    for (long i = 0; i < n; i++) if (s[i] == '\n') lines++;
    if (n > 0 && s[n - 1] != '\n') lines++;
    Value arr = vm_make_array(vm, lines);
    if (arr.t == V_NULL) { free(buf); ms_vm_fail(vm, "out of memory"); return arr; }
    ms_vm_push_root(vm, arr);
    long st = 0;
    for (int k = 0; k < lines; k++) {
        long e = st;
        while (e < n && s[e] != '\n') e++;
        long l = e - st;
        if (l > 0 && s[st + l - 1] == '\r') l--;
        Value line = vm_make_string(vm, s + st, (int)l);
        if (line.t == V_NULL) { ms_vm_fail(vm, "out of memory"); break; }
        ((ObjArray*)arr.as.o)->items[k] = line;
        st = e + 1;
    }
    ms_vm_pop_root(vm);
    free(buf);
    return arr;
}

static Value n_writeallbytes(VM* vm, Value* a) {
    if (a[1].t != V_OBJ) { ms_vm_fail(vm, "Value cannot be null. (Parameter 'bytes')"); return vnone(); }
    ObjBytes* b = (ObjBytes*)a[1].as.o;
    write_all(vm, a[0], b->items, (size_t)b->len, "wb");
    return vnone();
}
static Value n_writealltext(VM* vm, Value* a) {
    const char* s = vstr(a[1]);
    write_all(vm, a[0], s, strlen(s), "wb");
    return vnone();
}
static Value n_appendalltext(VM* vm, Value* a) {
    const char* s = vstr(a[1]);
    write_all(vm, a[0], s, strlen(s), "ab");
    return vnone();
}
/* each line and "\n" after it (also on Windows, so files are the same everywhere) */
static Value n_writealllines(VM* vm, Value* a) {
    if (a[1].t != V_OBJ) { ms_vm_fail(vm, "Value cannot be null. (Parameter 'contents')"); return vnone(); }
    ObjArray* arr = (ObjArray*)a[1].as.o;
    size_t total = 0;
    for (int i = 0; i < arr->len; i++) total += strlen(vstr(arr->items[i])) + 1;
    char* buf = (char*)malloc(total + 1);
    if (!buf) { ms_vm_fail(vm, "out of memory"); return vnone(); }
    size_t o = 0;
    for (int i = 0; i < arr->len; i++) {
        const char* s = vstr(arr->items[i]); size_t l = strlen(s);
        memcpy(buf + o, s, l); o += l; buf[o++] = '\n';
    }
    write_all(vm, a[0], buf, o, "wb");
    free(buf);
    return vnone();
}

static Value n_fileexists(VM* vm, Value* a) {
    (void)vm;
    if (a[0].t != V_OBJ || !*vstr(a[0])) return vbool(0);         /* .NET: false, not an error */
    char full[600]; lib_path(vstr(a[0]), full, sizeof full);
    return vbool(is_file(full));
}
/* a file that is not there: nothing happens (as in .NET); a missing folder is an error */
static Value n_filedelete(VM* vm, Value* a) {
    char full[600];
    const char* name = path_arg(vm, a[0], full, sizeof full);
    if (!name) return vnone();
    if (!parent_exists(full)) { ms_vm_fail(vm, "Could not find a part of the path '%.150s'.", name); return vnone(); }
    if (!is_file(full)) return vnone();
    if (remove(full)) ms_vm_fail(vm, "Cannot delete file '%.150s'.", name);
    return vnone();
}

static Value n_direxists(VM* vm, Value* a) {
    (void)vm;
    if (a[0].t != V_OBJ || !*vstr(a[0])) return vbool(0);
    char full[600]; lib_path(vstr(a[0]), full, sizeof full);
    return vbool(is_dir(full));
}
/* makes every missing folder on the way ("saves/slot1") */
static Value n_dircreate(VM* vm, Value* a) {
    char full[600];
    const char* name = path_arg(vm, a[0], full, sizeof full);
    if (!name) return vnone();
    size_t start = strlen(full) - strlen(name);         /* the program's folder exists already */
    for (size_t i = start + 1; ; i++) {
        char ch = full[i];
        if (ch == '/' || ch == '\\' || ch == 0) {
            full[i] = 0;
            if (full[i - 1] != ':' && !is_dir(full) && MKDIR(full) && !is_dir(full)) {
                ms_vm_fail(vm, "Cannot create directory '%.150s'.", name);
                return vnone();
            }
            full[i] = ch;
            if (!ch) break;
        }
    }
    return vnone();
}

static int dir_empty(const char* p) {
    DIR* d = opendir(p);
    if (!d) return 0;
    struct dirent* e; int empty = 1;
    while (empty && (e = readdir(d))) if (strcmp(e->d_name, ".") && strcmp(e->d_name, "..")) empty = 0;
    closedir(d);
    return empty;
}

/* an empty folder (as Directory.Delete(path) in .NET); checked here, because some file systems delete a full one */
static Value n_dirdelete(VM* vm, Value* a) {
    char full[600];
    const char* name = path_arg(vm, a[0], full, sizeof full);
    if (!name) return vnone();
    if (!is_dir(full)) { ms_vm_fail(vm, "Could not find a part of the path '%.150s'.", name); return vnone(); }
    if (!dir_empty(full) || RMDIR(full)) ms_vm_fail(vm, "Cannot delete directory '%.150s': it is not empty.", name);
    return vnone();
}

static const NativeDef file[] = {
    {"File", "ReadAllBytes", 1, {S}, BA, n_readallbytes},
    {"File", "ReadAllText", 1, {S}, S, n_readalltext},
    {"File", "ReadAllLines", 1, {S}, SA, n_readalllines},
    {"File", "WriteAllBytes", 2, {S, BA}, VD, n_writeallbytes},
    {"File", "WriteAllText", 2, {S, S}, VD, n_writealltext},
    {"File", "AppendAllText", 2, {S, S}, VD, n_appendalltext},
    {"File", "WriteAllLines", 2, {S, SA}, VD, n_writealllines},
    {"File", "Exists", 1, {S}, B, n_fileexists},
    {"File", "Delete", 1, {S}, VD, n_filedelete},
    {"Directory", "Exists", 1, {S}, B, n_direxists},
    {"Directory", "CreateDirectory", 1, {S}, VD, n_dircreate},
    {"Directory", "Delete", 1, {S}, VD, n_dirdelete},
};
void lib_register_file(void) { MS_REGISTER(file); }
