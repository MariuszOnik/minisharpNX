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
#include <ctype.h>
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

#define MAX_FILE MS_MAX_BYTES           /* the largest byte[] (lang/vm.c OP_NEWARR) */

static char baseDir[300];

void lib_set_dir(const char* dir) { snprintf(baseDir, sizeof baseDir, "%s", dir ? dir : ""); }

static void (*pathWatch)(const char* name, const char* full);
void lib_set_path_watch(void (*fn)(const char* name, const char* full)) { pathWatch = fn; }

void lib_path(const char* name, char* out, int cap) {
    if (name[0] == '/' || name[0] == '\\' || strchr(name, ':') || !baseDir[0]) snprintf(out, cap, "%s", name);
    else snprintf(out, cap, "%s/%s", baseDir, name);
    if (pathWatch) pathWatch(name, out);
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
    if (n > MAX_FILE) { fclose(f); ms_vm_fail(vm, "Cannot read file '%.150s': bigger than %d MB.", name, MAX_FILE >> 20); return NULL; }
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

/* ---------- Directory: listing, deleting with everything inside, moving; File.Copy / File.Move ---------- */

/* a search pattern as in .NET: '*' = any characters, '?' = one character; letters without regard to case
   (as on Windows and on the Switch's FAT card); "*.*" is everything (also names without a dot) */
static int glob_match(const char* p, const char* s) {
    while (*p) {
        if (*p == '*') {
            while (*p == '*') p++;
            if (!*p) return 1;
            for (; *s; s++) if (glob_match(p, s)) return 1;
            return 0;
        }
        if (!*s) return 0;
        if (*p == '?') {                                        /* one character = one UTF-8 sequence */
            s++;
            while (((unsigned char)*s & 0xC0) == 0x80) s++;
            p++;
            continue;
        }
        unsigned char a = (unsigned char)*p, b = (unsigned char)*s;
        if (a < 128 && b < 128 ? tolower(a) != tolower(b) : a != b) return 0;
        p++; s++;
    }
    return !*s;
}

static int is_sep(char ch) { return ch == '/' || ch == '\\'; }

static int cmp_str(const void* a, const void* b) { return strcmp(*(char* const*)a, *(char* const*)b); }

/* the names in folder `name` (kind 0: files, 1: folders) matching the pattern, sorted (ordinal, the same order
   everywhere; .NET does not promise one), each as path + '/' + name, the way .NET gives them */
static Value n_dirlist(VM* vm, Value* a) {
    char full[600];
    const char* name = path_arg(vm, a[0], full, sizeof full);
    if (!name) return vnone();
    if (a[1].t != V_OBJ) { ms_vm_fail(vm, "Value cannot be null. (Parameter 'searchPattern')"); return vnone(); }
    const char* pat = vstr(a[1]);
    if (!strcmp(pat, "*.*")) pat = "*";
    int kind = a[2].as.i;
    DIR* d = opendir(full);
    if (!d) { ms_vm_fail(vm, "Could not find a part of the path '%.150s'.", name); return vnone(); }
    char** names = NULL; int n = 0, cap = 0;
    struct dirent* e;
    while ((e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..") || !glob_match(pat, e->d_name)) continue;
        char p[900]; snprintf(p, sizeof p, "%s/%s", full, e->d_name);
        if (is_dir(p) != (kind == 1)) continue;
        if (n == cap) {
            cap = cap ? cap * 2 : 16;
            char** nn = (char**)realloc(names, sizeof(char*) * (size_t)cap);
            if (!nn) break;
            names = nn;
        }
        size_t nl = strlen(name), el = strlen(e->d_name);
        int sep = nl && !is_sep(name[nl - 1]);
        char* s = (char*)malloc(nl + el + 2);
        if (!s) break;
        memcpy(s, name, nl); if (sep) s[nl] = '/';
        memcpy(s + nl + sep, e->d_name, el + 1);
        names[n++] = s;
    }
    closedir(d);
    if (n > 1) qsort(names, (size_t)n, sizeof(char*), cmp_str);
    Value arr = vm_make_array(vm, n);
    if (arr.t != V_NULL) {
        ms_vm_push_root(vm, arr);
        for (int i = 0; i < n; i++) {
            Value s = vm_make_string(vm, names[i], (int)strlen(names[i]));
            if (s.t == V_NULL) { arr = vnone(); break; }
            ((ObjArray*)arr.as.o)->items[i] = s;
        }
        ms_vm_pop_root(vm);
    }
    for (int i = 0; i < n; i++) free(names[i]);
    free(names);
    if (arr.t == V_NULL) ms_vm_fail(vm, "out of memory");
    return arr;
}

/* a folder with everything in it; 0 on failure */
static int remove_tree(const char* p) {
    DIR* d = opendir(p);
    if (!d) return 0;
    struct dirent* e; int ok = 1;
    while (ok && (e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char c[900]; snprintf(c, sizeof c, "%s/%s", p, e->d_name);
        ok = is_dir(c) ? remove_tree(c) : remove(c) == 0;
    }
    closedir(d);
    return ok && RMDIR(p) == 0;
}

/* Directory.Delete(path, recursive): with true also everything inside */
static Value n_dirdelete2(VM* vm, Value* a) {
    if (!a[1].as.i) return n_dirdelete(vm, a);
    char full[600];
    const char* name = path_arg(vm, a[0], full, sizeof full);
    if (!name) return vnone();
    if (!is_dir(full)) { ms_vm_fail(vm, "Could not find a part of the path '%.150s'.", name); return vnone(); }
    if (!remove_tree(full)) ms_vm_fail(vm, "Cannot delete directory '%.150s'.", name);
    return vnone();
}

/* source and destination of Copy / Move; 0 after reporting the error */
static int two_paths(VM* vm, Value* a, char* src, char* dst, const char** sn, const char** dn) {
    if (a[0].t != V_OBJ) { ms_vm_fail(vm, "Value cannot be null. (Parameter 'sourceFileName')"); return 0; }
    if (a[1].t != V_OBJ) { ms_vm_fail(vm, "Value cannot be null. (Parameter 'destFileName')"); return 0; }
    *sn = vstr(a[0]); *dn = vstr(a[1]);
    if (!**sn || !**dn) { ms_vm_fail(vm, "The path is empty. (Parameter 'path')"); return 0; }
    lib_path(*sn, src, 600); lib_path(*dn, dst, 600);
    return 1;
}

static Value file_copy(VM* vm, Value* a, int overwrite) {
    char src[600], dst[600]; const char *sn, *dn;
    if (!two_paths(vm, a, src, dst, &sn, &dn)) return vnone();
    if (!is_file(src)) { open_fail(vm, sn, src, 0); return vnone(); }
    if (!parent_exists(dst)) { ms_vm_fail(vm, "Could not find a part of the path '%.150s'.", dn); return vnone(); }
    if (is_dir(dst)) { ms_vm_fail(vm, "Cannot write file '%.150s': it is a folder.", dn); return vnone(); }
    if (!overwrite && is_file(dst)) { ms_vm_fail(vm, "The file '%.150s' already exists.", dn); return vnone(); }
    long n;
    char* buf = read_all(vm, a[0], &n);
    if (!buf) return vnone();
    write_all(vm, a[1], buf, (size_t)n, "wb");
    free(buf);
    return vnone();
}
static Value n_filecopy2(VM* vm, Value* a) { return file_copy(vm, a, 0); }
static Value n_filecopy3(VM* vm, Value* a) { return file_copy(vm, a, a[2].as.i); }

/* a byte-for-byte copy of file src to dst (a new file); 1 = ok, on failure nothing is left at dst */
static int copy_raw(const char* src, const char* dst) {
    FILE* in = fopen(src, "rb");
    if (!in) return 0;
    FILE* out = fopen(dst, "wb");
    if (!out) { fclose(in); return 0; }
    char buf[16384]; size_t n; int ok = 1;
    while ((n = fread(buf, 1, sizeof buf, in)) > 0) if (fwrite(buf, 1, n, out) != n) { ok = 0; break; }
    if (ferror(in)) ok = 0;
    fclose(in);
    if (fclose(out)) ok = 0;
    if (!ok) remove(dst);
    return ok;
}

static Value n_filemove(VM* vm, Value* a) {
    char src[600], dst[600]; const char *sn, *dn;
    if (!two_paths(vm, a, src, dst, &sn, &dn)) return vnone();
    if (!is_file(src)) { open_fail(vm, sn, src, 0); return vnone(); }
    if (!parent_exists(dst)) { ms_vm_fail(vm, "Could not find a part of the path '%.150s'.", dn); return vnone(); }
    if (is_file(dst) || is_dir(dst)) { ms_vm_fail(vm, "Cannot create '%.150s' because a file or directory with the same name already exists.", dn); return vnone(); }
    if (!rename(src, dst)) return vnone();
    /* rename can fail where a copy works (another drive, the yuzu emulator's SD card): copy, then delete the
       original - as .NET's File.Move does between volumes */
    if (!copy_raw(src, dst)) { ms_vm_fail(vm, "Cannot move file '%.150s'.", sn); return vnone(); }
    if (remove(src)) { remove(dst); ms_vm_fail(vm, "Cannot move file '%.150s'.", sn); }
    return vnone();
}

/* folder src with everything in it copied to a new folder dst; 0 on failure */
static int copy_tree(const char* src, const char* dst) {
    if (MKDIR(dst)) return 0;
    DIR* d = opendir(src);
    if (!d) return 0;
    struct dirent* e; int ok = 1;
    while (ok && (e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char s[900], t[900];
        snprintf(s, sizeof s, "%s/%s", src, e->d_name);
        snprintf(t, sizeof t, "%s/%s", dst, e->d_name);
        ok = is_dir(s) ? copy_tree(s, t) : copy_raw(s, t);
    }
    closedir(d);
    return ok;
}

static Value n_dirmove(VM* vm, Value* a) {
    char src[600], dst[600]; const char *sn, *dn;
    if (!two_paths(vm, a, src, dst, &sn, &dn)) return vnone();
    if (!is_dir(src)) { ms_vm_fail(vm, "Could not find a part of the path '%.150s'.", sn); return vnone(); }
    if (!parent_exists(dst)) { ms_vm_fail(vm, "Could not find a part of the path '%.150s'.", dn); return vnone(); }
    if (is_file(dst) || is_dir(dst)) { ms_vm_fail(vm, "Cannot create '%.150s' because a file or directory with the same name already exists.", dn); return vnone(); }
    if (!rename(src, dst)) return vnone();
    /* as File.Move: where rename fails (the yuzu emulator's SD card), copy everything, then delete the original */
    if (!copy_tree(src, dst)) { remove_tree(dst); ms_vm_fail(vm, "Cannot move directory '%.150s'.", sn); return vnone(); }
    if (!remove_tree(src)) ms_vm_fail(vm, "Cannot move directory '%.150s'.", sn);
    return vnone();
}

/* ---------- Path: only text, nothing is read from the card. Separators: '/' and '\\' are both read,
   '/' is written (Path.DirectorySeparatorChar = '/', as on Linux and on the Switch) ---------- */

static Value str_or_fail(VM* vm, const char* s, int len) {
    Value v = vm_make_string(vm, s, len);
    if (v.t == V_NULL) ms_vm_fail(vm, "out of memory");
    return v;
}
/* rooted: starts with a separator, or a drive / device before the first separator ("C:", "sdmc:/") */
static int path_rooted(const char* s) {
    if (is_sep(s[0])) return 1;
    for (; *s && !is_sep(*s); s++) if (*s == ':') return 1;
    return 0;
}
/* where the file name starts: after the last separator (or a drive's ':') */
static int name_start(const char* s) {
    int st = 0;
    for (int i = 0; s[i]; i++) if (is_sep(s[i]) || s[i] == ':') st = i + 1;
    return st;
}
/* the extension's '.' in the file name, -1 if none */
static int ext_pos(const char* s) {
    int st = name_start(s), pos = -1;
    for (int i = st; s[i]; i++) if (s[i] == '.') pos = i;
    return pos;
}

/* Combine (rooted part starts again; null is an error) and Join (only glues; null = "") */
static Value path_glue(VM* vm, Value* parts, int n, int combine, int fromArray) {
    size_t total = 1;
    for (int i = 0; i < n; i++) {
        if (parts[i].t != V_OBJ) {
            if (!combine) continue;
            if (fromArray) ms_vm_fail(vm, "Value cannot be null. (Parameter 'paths')");
            else ms_vm_fail(vm, "Value cannot be null. (Parameter 'path%d')", i + 1);
            return vnone();
        }
        total += strlen(vstr(parts[i])) + 1;
    }
    char* buf = (char*)malloc(total);
    if (!buf) { ms_vm_fail(vm, "out of memory"); return vnone(); }
    size_t o = 0;
    for (int i = 0; i < n; i++) {
        const char* s = vstr(parts[i]);
        if (!*s) continue;
        if (combine && path_rooted(s)) o = 0;
        else if (o && !is_sep(buf[o - 1]) && !is_sep(s[0])) buf[o++] = '/';
        size_t l = strlen(s);
        memcpy(buf + o, s, l); o += l;
    }
    Value r = str_or_fail(vm, buf, (int)o);
    free(buf);
    return r;
}
static Value n_combine2(VM* vm, Value* a) { return path_glue(vm, a, 2, 1, 0); }
static Value n_combine3(VM* vm, Value* a) { return path_glue(vm, a, 3, 1, 0); }
static Value n_combine4(VM* vm, Value* a) { return path_glue(vm, a, 4, 1, 0); }
static Value n_combinearr(VM* vm, Value* a) {
    if (a[0].t != V_OBJ) { ms_vm_fail(vm, "Value cannot be null. (Parameter 'paths')"); return vnone(); }
    ObjArray* arr = (ObjArray*)a[0].as.o;
    return path_glue(vm, arr->items, arr->len, 1, 1);
}
static Value n_join2(VM* vm, Value* a) { return path_glue(vm, a, 2, 0, 0); }
static Value n_join3(VM* vm, Value* a) { return path_glue(vm, a, 3, 0, 0); }

static Value n_getfilename(VM* vm, Value* a) {
    if (a[0].t != V_OBJ) return vnone();
    const char* s = vstr(a[0]); int st = name_start(s);
    return str_or_fail(vm, s + st, (int)strlen(s) - st);
}
static Value n_getfilenamenoext(VM* vm, Value* a) {
    if (a[0].t != V_OBJ) return vnone();
    const char* s = vstr(a[0]); int st = name_start(s), e = ext_pos(s);
    return str_or_fail(vm, s + st, (e < 0 ? (int)strlen(s) : e) - st);
}
/* with the dot (".txt"); "" without an extension or when the name ends with a dot */
static Value n_getextension(VM* vm, Value* a) {
    if (a[0].t != V_OBJ) return vnone();
    const char* s = vstr(a[0]); int e = ext_pos(s), len = (int)strlen(s);
    if (e < 0 || e == len - 1) return str_or_fail(vm, "", 0);
    return str_or_fail(vm, s + e, len - e);
}
static Value n_hasextension(VM* vm, Value* a) {
    (void)vm;
    if (a[0].t != V_OBJ) return vbool(0);
    const char* s = vstr(a[0]); int e = ext_pos(s);
    return vbool(e >= 0 && s[e + 1]);
}
static Value n_ispathrooted(VM* vm, Value* a) { (void)vm; return vbool(a[0].t == V_OBJ && path_rooted(vstr(a[0]))); }

/* the length of the root: "/" 1, "C:" 2, "C:/" and "sdmc:/" with the separator, otherwise 0 */
static int root_len(const char* s) {
    if (is_sep(s[0])) return 1;
    for (int i = 0; s[i] && !is_sep(s[i]); i++)
        if (s[i] == ':') return i + 1 + (is_sep(s[i + 1]) ? 1 : 0);
    return 0;
}
/* as .NET: null for null, "" and a root alone; "" for a bare name; separators before the name are dropped */
static Value n_getdirectoryname(VM* vm, Value* a) {
    if (a[0].t != V_OBJ) return vnone();
    const char* s = vstr(a[0]);
    int root = root_len(s), end = (int)strlen(s);
    if (end <= root) return vnone();
    while (end > root && !is_sep(s[--end])) {}
    while (end > root && is_sep(s[end - 1])) end--;
    return str_or_fail(vm, s, end);
}
/* ChangeExtension(path, ".bak" / "bak"); null takes the extension away, "" leaves the dot */
static Value n_changeextension(VM* vm, Value* a) {
    if (a[0].t != V_OBJ) return vnone();
    const char* s = vstr(a[0]);
    int e = ext_pos(s), base = e < 0 ? (int)strlen(s) : e;
    if (a[1].t != V_OBJ) return str_or_fail(vm, s, base);
    const char* x = vstr(a[1]);
    size_t xl = strlen(x);
    int dot = !xl || x[0] != '.';
    char* buf = (char*)malloc((size_t)base + xl + 2);
    if (!buf) { ms_vm_fail(vm, "out of memory"); return vnone(); }
    memcpy(buf, s, (size_t)base);
    if (dot) buf[base] = '.';
    memcpy(buf + base + dot, x, xl);
    Value r = str_or_fail(vm, buf, base + dot + (int)xl);
    free(buf);
    return r;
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
    {"Directory", "Delete", 2, {S, B}, VD, n_dirdelete2},
    {"Directory", "Move", 2, {S, S}, VD, n_dirmove},
    {"Directory", "__List", 3, {S, S, I}, SA, n_dirlist},
    {"File", "Copy", 2, {S, S}, VD, n_filecopy2},
    {"File", "Copy", 3, {S, S, B}, VD, n_filecopy3},
    {"File", "Move", 2, {S, S}, VD, n_filemove},
    {"Path", "Combine", 2, {S, S}, S, n_combine2},
    {"Path", "Combine", 3, {S, S, S}, S, n_combine3},
    {"Path", "Combine", 4, {S, S, S, S}, S, n_combine4},
    {"Path", "Combine", 1, {SA}, S, n_combinearr},
    {"Path", "Join", 2, {S, S}, S, n_join2},
    {"Path", "Join", 3, {S, S, S}, S, n_join3},
    {"Path", "GetFileName", 1, {S}, S, n_getfilename},
    {"Path", "GetFileNameWithoutExtension", 1, {S}, S, n_getfilenamenoext},
    {"Path", "GetExtension", 1, {S}, S, n_getextension},
    {"Path", "GetDirectoryName", 1, {S}, S, n_getdirectoryname},
    {"Path", "ChangeExtension", 2, {S, S}, S, n_changeextension},
    {"Path", "HasExtension", 1, {S}, B, n_hasextension},
    {"Path", "IsPathRooted", 1, {S}, B, n_ispathrooted},
};

/* What is easier in MiniSharp: SearchOption, the GetFiles / GetDirectories overloads (AllDirectories walks the
 * folders: the files of a folder first, then its subfolders, in name order), Enumerate* (the same arrays) and the
 * separator constants. A source class named like a built-in class extends it (builtin_fallback, lang/comp_types.c). */
static const char FILE_SRC[] =
    "enum SearchOption { TopDirectoryOnly, AllDirectories }\n"
    "static class Directory\n"
    "{\n"
    "    public static string[] GetFiles(string path) => Directory.__List(path, \"*\", 0);\n"
    "    public static string[] GetFiles(string path, string searchPattern) => Directory.__List(path, searchPattern, 0);\n"
    "    public static string[] GetFiles(string path, string searchPattern, SearchOption searchOption) => Directory.__Find(path, searchPattern, searchOption, 0);\n"
    "    public static string[] GetDirectories(string path) => Directory.__List(path, \"*\", 1);\n"
    "    public static string[] GetDirectories(string path, string searchPattern) => Directory.__List(path, searchPattern, 1);\n"
    "    public static string[] GetDirectories(string path, string searchPattern, SearchOption searchOption) => Directory.__Find(path, searchPattern, searchOption, 1);\n"
    "    public static IEnumerable<string> EnumerateFiles(string path) => GetFiles(path);\n"
    "    public static IEnumerable<string> EnumerateFiles(string path, string searchPattern) => GetFiles(path, searchPattern);\n"
    "    public static IEnumerable<string> EnumerateFiles(string path, string searchPattern, SearchOption searchOption) => GetFiles(path, searchPattern, searchOption);\n"
    "    public static IEnumerable<string> EnumerateDirectories(string path) => GetDirectories(path);\n"
    "    public static IEnumerable<string> EnumerateDirectories(string path, string searchPattern) => GetDirectories(path, searchPattern);\n"
    "    public static IEnumerable<string> EnumerateDirectories(string path, string searchPattern, SearchOption searchOption) => GetDirectories(path, searchPattern, searchOption);\n"
    "    static string[] __Find(string path, string pattern, SearchOption option, int kind)\n"
    "    {\n"
    "        if (option != SearchOption.AllDirectories) return Directory.__List(path, pattern, kind);\n"
    "        List<string> all = new List<string>();\n"
    "        Directory.__Walk(path, pattern, kind, all);\n"
    "        string[] r = new string[all.Count];\n"
    "        for (int i = 0; i < r.Length; i++) r[i] = all[i];\n"
    "        return r;\n"
    "    }\n"
    "    static void __Walk(string path, string pattern, int kind, List<string> all)\n"
    "    {\n"
    "        foreach (string f in Directory.__List(path, pattern, kind)) all.Add(f);\n"
    "        foreach (string d in Directory.__List(path, \"*\", 1)) Directory.__Walk(d, pattern, kind, all);\n"
    "    }\n"
    "}\n"
    "static class Path\n"
    "{\n"
    "    public const char DirectorySeparatorChar = '/';\n"
    "    public const char AltDirectorySeparatorChar = '\\\\';\n"
    "    public const char VolumeSeparatorChar = ':';\n"
    "}\n";

void lib_register_file(void) { MS_REGISTER(file); ms_register_source(FILE_SRC); }
