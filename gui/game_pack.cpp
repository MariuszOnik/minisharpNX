/* MiniSharpNX - paczka gry .zip (game_pack.h): zapis i rozpakowanie zwykłego ZIP-a przez zlib (deflate surowy). */
#include "game_pack.h"
#include <zlib.h>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <cstring>
#include <cstdint>
#include <ctime>
#include <dirent.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#define RMDIR(p) _rmdir(p)
#else
#include <unistd.h>
#define MKDIR(p) mkdir(p, 0777)
#define RMDIR(p) rmdir(p)
#endif

namespace {

bool is_dir(const std::string& p) { struct stat st; return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode); }

void make_dirs(const std::string& p) {          /* mkdir -p (bez części "sdmc:") */
    for (size_t i = 1; i <= p.size(); i++)
        if (i == p.size() || p[i] == '/') {
            std::string s = p.substr(0, i);
            if (!s.empty() && s.back() != ':' && !is_dir(s)) MKDIR(s.c_str());
        }
}

bool read_all(const std::string& p, std::vector<uint8_t>& d) {
    FILE* f = fopen(p.c_str(), "rb");
    if (!f) return false;
    d.clear();
    uint8_t buf[65536]; size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) d.insert(d.end(), buf, buf + n);
    fclose(f);
    return true;
}

void put16(std::vector<uint8_t>& v, uint32_t x) { v.push_back(x & 255); v.push_back((x >> 8) & 255); }
void put32(std::vector<uint8_t>& v, uint32_t x) { put16(v, x & 0xFFFF); put16(v, x >> 16); }
uint32_t u16(const uint8_t* p) { return p[0] | p[1] << 8; }
uint32_t u32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

bool stored_kind(const std::string& n) {       /* już ściśnięte: bez deflate */
    size_t d = n.rfind('.');
    if (d == std::string::npos) return false;
    std::string e = n.substr(d + 1);
    for (auto& c : e) c = (char)tolower((unsigned char)c);
    return e == "png" || e == "jpg" || e == "jpeg" || e == "ogg" || e == "mp3" || e == "zip" || e == "bos" || e == "gz";
}

void dos_time(time_t t, uint32_t* dt, uint32_t* dd) {
    struct tm* m = localtime(&t);
    if (!m || m->tm_year < 80) { *dt = 0; *dd = (1 << 5) | 1; return; }
    *dt = (m->tm_hour << 11) | (m->tm_min << 5) | (m->tm_sec / 2);
    *dd = ((m->tm_year - 80) << 9) | ((m->tm_mon + 1) << 5) | m->tm_mday;
}

bool deflate_raw(const std::vector<uint8_t>& in, std::vector<uint8_t>& out) {
    z_stream z; memset(&z, 0, sizeof z);
    if (deflateInit2(&z, 6, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY) != Z_OK) return false;
    out.resize(deflateBound(&z, (uLong)in.size()) + 16);
    z.next_in = (Bytef*)in.data(); z.avail_in = (uInt)in.size();
    z.next_out = out.data(); z.avail_out = (uInt)out.size();
    int r = deflate(&z, Z_FINISH);
    out.resize(z.total_out);
    deflateEnd(&z);
    return r == Z_STREAM_END;
}

struct Ent { std::string name; uint32_t off = 0, csize = 0, usize = 0, crc = 0; int method = 0; };

/* spis paczki z końca pliku */
bool read_dir(FILE* f, std::vector<Ent>& ents, std::string* why) {
    if (fseek(f, 0, SEEK_END)) { *why = "nie czyta paczki"; return false; }
    long size = ftell(f);
    if (size < 22) { *why = "to nie paczka ZIP"; return false; }
    long tail = size < 65557 ? size : 65557;
    std::vector<uint8_t> t((size_t)tail);
    fseek(f, size - tail, SEEK_SET);
    if (fread(t.data(), 1, t.size(), f) != t.size()) { *why = "nie czyta paczki"; return false; }
    long e = tail - 22;
    while (e > 0 && u32(&t[e]) != 0x06054b50) e--;
    if (u32(&t[e]) != 0x06054b50) { *why = "to nie paczka ZIP (brak spisu)"; return false; }
    uint32_t count = u16(&t[e + 10]), dsize = u32(&t[e + 12]), at = u32(&t[e + 16]);
    std::vector<uint8_t> d(dsize);
    fseek(f, at, SEEK_SET);
    if (fread(d.data(), 1, d.size(), f) != d.size()) { *why = "ucięta paczka"; return false; }
    size_t p = 0;
    for (uint32_t i = 0; i < count; i++) {
        if (p + 46 > d.size() || u32(&d[p]) != 0x02014b50) { *why = "zepsuty spis paczki"; return false; }
        Ent z;
        z.method = (int)u16(&d[p + 10]);
        z.crc = u32(&d[p + 16]); z.csize = u32(&d[p + 20]); z.usize = u32(&d[p + 24]);
        uint32_t nl = u16(&d[p + 28]), el = u16(&d[p + 30]), cl = u16(&d[p + 32]);
        z.off = u32(&d[p + 42]);
        if (p + 46 + nl > d.size()) { *why = "zepsuty spis paczki"; return false; }
        z.name.assign((const char*)&d[p + 46], nl);
        for (char& c : z.name) if (c == '\\') c = '/';
        if (!z.name.empty() && z.name.back() != '/') ents.push_back(z);
        p += 46 + nl + el + cl;
    }
    return true;
}

bool read_ent(FILE* f, const Ent& z, std::vector<uint8_t>& out, std::string* why) {
    uint8_t h[30];
    if (fseek(f, z.off, SEEK_SET) || fread(h, 1, 30, f) != 30 || u32(h) != 0x04034b50) { *why = "zepsuty plik w paczce: " + z.name; return false; }
    fseek(f, z.off + 30 + u16(h + 26) + u16(h + 28), SEEK_SET);
    std::vector<uint8_t> c(z.csize);
    if (fread(c.data(), 1, c.size(), f) != c.size()) { *why = "ucięta paczka: " + z.name; return false; }
    if (z.method == 0) out.swap(c);
    else if (z.method == 8) {
        out.resize(z.usize);
        z_stream s; memset(&s, 0, sizeof s);
        if (inflateInit2(&s, -15) != Z_OK) { *why = "zlib"; return false; }
        s.next_in = c.data(); s.avail_in = (uInt)c.size();
        s.next_out = out.data(); s.avail_out = (uInt)out.size();
        int r = inflate(&s, Z_FINISH);
        inflateEnd(&s);
        if (r != Z_STREAM_END || s.total_out != z.usize) { *why = "nie rozpakowuje: " + z.name; return false; }
    } else { *why = "nieznana kompresja: " + z.name; return false; }
    if (crc32(0, out.data(), (uInt)out.size()) != z.crc) { *why = "zła suma (uszkodzona paczka): " + z.name; return false; }
    return true;
}

bool safe_name(const std::string& n) {
    if (n.empty() || n[0] == '/' || n.find(':') != std::string::npos) return false;
    size_t p = 0;
    while (p <= n.size()) {
        size_t e = n.find('/', p);
        if (e == std::string::npos) e = n.size();
        if (n.compare(p, e - p, "..") == 0 && e - p == 2) return false;
        p = e + 1;
    }
    return true;
}

} // namespace

bool pack_write(const std::string& zipPath, const std::vector<PackFile>& files, const std::string& graJson,
                std::string* why, volatile float* progress) {
    std::string tmp = zipPath + ".part";
    FILE* f = fopen(tmp.c_str(), "wb");
    if (!f) { *why = "nie zapisze " + tmp; return false; }
    std::vector<uint8_t> cd;
    uint32_t off = 0, count = 0;
    bool ok = true;
    std::vector<uint8_t> data, comp;
    std::string manifest;
    for (size_t i = 0; i <= files.size() + 1 && ok; i++) {
        std::string name;
        time_t mt = time(nullptr);
        if (i == 0) { name = "gra.json"; data.assign(graJson.begin(), graJson.end()); }
        else if (i == files.size() + 1) { name = "pliki.txt"; data.assign(manifest.begin(), manifest.end()); }
        else {
            const PackFile& pf = files[i - 1];
            name = pf.name;
            if (!read_all(pf.src, data)) { *why = "nie czyta " + pf.src; ok = false; break; }
            struct stat st; if (stat(pf.src.c_str(), &st) == 0) mt = st.st_mtime;
        }
        uint32_t crc = crc32(0, data.data(), (uInt)data.size());
        if (i > 0 && i <= files.size()) {
            char l[32]; snprintf(l, sizeof l, "%08x %u ", (unsigned)crc, (unsigned)data.size());
            manifest += l + name + "\n";
        }
        int method = 0;
        const std::vector<uint8_t>* body = &data;
        if (!stored_kind(name) && data.size() > 64 && deflate_raw(data, comp) && comp.size() < data.size()) { method = 8; body = &comp; }
        uint32_t dt, dd; dos_time(mt, &dt, &dd);
        std::vector<uint8_t> h;
        put32(h, 0x04034b50); put16(h, 20); put16(h, 0x0800); put16(h, method); put16(h, dt); put16(h, dd);
        put32(h, crc); put32(h, (uint32_t)body->size()); put32(h, (uint32_t)data.size());
        put16(h, (uint32_t)name.size()); put16(h, 0);
        h.insert(h.end(), name.begin(), name.end());
        ok = fwrite(h.data(), 1, h.size(), f) == h.size() && fwrite(body->data(), 1, body->size(), f) == body->size();
        put32(cd, 0x02014b50); put16(cd, 20); put16(cd, 20); put16(cd, 0x0800); put16(cd, method); put16(cd, dt); put16(cd, dd);
        put32(cd, crc); put32(cd, (uint32_t)body->size()); put32(cd, (uint32_t)data.size());
        put16(cd, (uint32_t)name.size()); put16(cd, 0); put16(cd, 0); put16(cd, 0); put16(cd, 0); put32(cd, 0); put32(cd, off);
        cd.insert(cd.end(), name.begin(), name.end());
        off += (uint32_t)(h.size() + body->size());
        count++;
        if (progress) *progress = (float)(i + 1) / (files.size() + 2);
        if (!ok) *why = "błąd zapisu " + tmp + " (brak miejsca?)";
    }
    if (ok) {
        std::vector<uint8_t> e;
        put32(e, 0x06054b50); put16(e, 0); put16(e, 0); put16(e, count); put16(e, count);
        put32(e, (uint32_t)cd.size()); put32(e, off); put16(e, 0);
        ok = fwrite(cd.data(), 1, cd.size(), f) == cd.size() && fwrite(e.data(), 1, e.size(), f) == e.size();
        if (!ok) *why = "błąd zapisu " + tmp;
    }
    if (fclose(f) != 0 && ok) { ok = false; *why = "błąd zapisu " + tmp; }
    if (!ok) { remove(tmp.c_str()); return false; }
    remove(zipPath.c_str());
    if (rename(tmp.c_str(), zipPath.c_str()) != 0) { *why = "nie zmieni nazwy " + tmp; return false; }
    return true;
}

bool pack_read_text(const std::string& zipPath, const std::string& name, std::string& out, std::string* why) {
    FILE* f = fopen(zipPath.c_str(), "rb");
    if (!f) { *why = "nie czyta " + zipPath; return false; }
    std::vector<Ent> ents;
    bool ok = read_dir(f, ents, why);
    std::vector<uint8_t> d;
    const Ent* z = nullptr;
    if (ok) for (auto& e : ents) if (e.name == name) z = &e;
    if (ok && !z) { ok = false; *why = "w paczce nie ma " + name; }
    if (ok) ok = read_ent(f, *z, d, why);
    fclose(f);
    if (ok) out.assign(d.begin(), d.end());
    return ok;
}

bool pack_extract(const std::string& zipPath, const std::string& dest, std::string* why, volatile float* progress, int* nfiles) {
    FILE* f = fopen(zipPath.c_str(), "rb");
    if (!f) { *why = "nie czyta " + zipPath; return false; }
    std::vector<Ent> ents;
    bool ok = read_dir(f, ents, why);
    make_dirs(dest);
    uint64_t total = 0, done = 0;
    for (auto& e : ents) total += e.usize + 1;
    std::vector<uint8_t> d;
    int n = 0;
    for (size_t i = 0; ok && i < ents.size(); i++) {
        const Ent& e = ents[i];
        if (!safe_name(e.name)) { ok = false; *why = "zła nazwa w paczce: " + e.name; break; }
        if (!(ok = read_ent(f, e, d, why))) break;
        std::string p = dest + "/" + e.name;
        size_t sl = p.rfind('/');
        make_dirs(p.substr(0, sl));
        FILE* o = fopen(p.c_str(), "wb");
        ok = o && fwrite(d.data(), 1, d.size(), o) == d.size();
        if (o && fclose(o) != 0) ok = false;
        if (!ok) { *why = "nie zapisze " + p + " (brak miejsca?)"; break; }
        n++;
        done += e.usize + 1;
        if (progress) *progress = total ? (float)((double)done / total) : 1;
    }
    fclose(f);
    if (nfiles) *nfiles = n;
    return ok;
}

bool pack_remove_dir(const std::string& dir) {
#ifdef _WIN32
    DWORD a = GetFileAttributesA(dir.c_str());     /* dowiązanie (junction): tylko ono, nigdy to, na co wskazuje */
    if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_REPARSE_POINT)) return RMDIR(dir.c_str()) == 0;
#endif
    if (DIR* d = opendir(dir.c_str())) {
        while (dirent* e = readdir(d)) {
            std::string n = e->d_name;
            if (n == "." || n == "..") continue;
            std::string p = dir + "/" + n;
            if (is_dir(p)) pack_remove_dir(p);
            else remove(p.c_str());
        }
        closedir(d);
    }
    return RMDIR(dir.c_str()) == 0 || !is_dir(dir);
}

std::string pack_json_str(const std::string& json, const char* key) {
    std::string k = std::string("\"") + key + "\"";
    size_t p = json.find(k);
    if (p == std::string::npos) return "";
    p = json.find(':', p + k.size());
    if (p == std::string::npos) return "";
    p = json.find('"', p);
    if (p == std::string::npos) return "";
    std::string v;
    for (size_t i = p + 1; i < json.size() && json[i] != '"'; i++) {
        if (json[i] == '\\' && i + 1 < json.size()) i++;
        v += json[i];
    }
    return v;
}

PackManifest pack_parse_manifest(const std::string& txt) {
    PackManifest m;
    size_t p = 0;
    while (p < txt.size()) {
        size_t e = txt.find('\n', p); if (e == std::string::npos) e = txt.size();
        std::string l = txt.substr(p, e - p);
        if (!l.empty() && l.back() == '\r') l.pop_back();
        size_t a = l.find(' '), b = a == std::string::npos ? a : l.find(' ', a + 1);
        if (b != std::string::npos) {
            PackSum s;
            s.crc = (uint32_t)strtoul(l.substr(0, a).c_str(), nullptr, 16);
            s.size = (uint32_t)strtoul(l.substr(a + 1, b - a - 1).c_str(), nullptr, 10);
            m[l.substr(b + 1)] = s;
        }
        p = e + 1;
    }
    return m;
}

bool pack_copy(const std::string& srcZip, const std::vector<std::string>& names, const std::string& dstZip, std::string* why) {
    FILE* f = fopen(srcZip.c_str(), "rb");
    if (!f) { *why = "nie czyta " + srcZip; return false; }
    std::vector<Ent> ents;
    if (!read_dir(f, ents, why)) { fclose(f); return false; }
    std::map<std::string, bool> want;
    for (auto& n : names) want[n] = true;
    want["gra.json"] = want["pliki.txt"] = true;
    std::string tmp = dstZip + ".part";
    FILE* o = fopen(tmp.c_str(), "wb");
    if (!o) { fclose(f); *why = "nie zapisze " + tmp; return false; }
    std::vector<uint8_t> cd, raw;
    uint32_t off = 0, count = 0;
    bool ok = true;
    for (auto& z : ents) {
        if (!want.count(z.name)) continue;
        uint8_t h[30];
        if (fseek(f, z.off, SEEK_SET) || fread(h, 1, 30, f) != 30 || u32(h) != 0x04034b50) { *why = "zepsuty plik w paczce: " + z.name; ok = false; break; }
        size_t len = 30 + u16(h + 26) + u16(h + 28) + z.csize;
        raw.resize(len);
        fseek(f, z.off, SEEK_SET);
        if (fread(raw.data(), 1, len, f) != len) { *why = "ucięta paczka: " + z.name; ok = false; break; }
        if (fwrite(raw.data(), 1, len, o) != len) { *why = "błąd zapisu " + tmp; ok = false; break; }
        put32(cd, 0x02014b50); put16(cd, 20); put16(cd, 20); put16(cd, 0x0800); put16(cd, z.method);
        put16(cd, u16(h + 10)); put16(cd, u16(h + 12));
        put32(cd, z.crc); put32(cd, z.csize); put32(cd, z.usize);
        put16(cd, (uint32_t)z.name.size()); put16(cd, 0); put16(cd, 0); put16(cd, 0); put16(cd, 0); put32(cd, 0); put32(cd, off);
        cd.insert(cd.end(), z.name.begin(), z.name.end());
        off += (uint32_t)len; count++;
        want.erase(z.name);
    }
    fclose(f);
    if (ok && !want.empty()) { *why = "w paczce nie ma " + want.begin()->first; ok = false; }
    if (ok) {
        std::vector<uint8_t> e;
        put32(e, 0x06054b50); put16(e, 0); put16(e, 0); put16(e, count); put16(e, count);
        put32(e, (uint32_t)cd.size()); put32(e, off); put16(e, 0);
        ok = fwrite(cd.data(), 1, cd.size(), o) == cd.size() && fwrite(e.data(), 1, e.size(), o) == e.size();
        if (!ok) *why = "błąd zapisu " + tmp;
    }
    if (fclose(o) != 0 && ok) { ok = false; *why = "błąd zapisu " + tmp; }
    if (!ok) { remove(tmp.c_str()); return false; }
    remove(dstZip.c_str());
    if (rename(tmp.c_str(), dstZip.c_str()) != 0) { *why = "nie zmieni nazwy " + tmp; return false; }
    return true;
}

bool pack_apply(const std::string& zipPath, const std::string& dest, std::string* why, volatile float* progress, int* nfiles, int* nremoved) {
    if (nfiles) *nfiles = 0;
    if (nremoved) *nremoved = 0;
    std::string mtxt;
    std::string w2;
    if (!pack_read_text(zipPath, "pliki.txt", mtxt, &w2)) {        /* starsza paczka bez spisu: całość od nowa */
        if (is_dir(dest) && !pack_remove_dir(dest)) { *why = "nie usunie starej wersji " + dest; return false; }
        return pack_extract(zipPath, dest, why, progress, nfiles);
    }
    PackManifest nw = pack_parse_manifest(mtxt);
    FILE* f = fopen(zipPath.c_str(), "rb");
    if (!f) { *why = "nie czyta " + zipPath; return false; }
    std::vector<Ent> ents;
    bool ok = read_dir(f, ents, why);
    fclose(f);
    if (!ok) return false;
    std::map<std::string, bool> inZip;
    for (auto& e : ents) inZip[e.name] = true;
    bool full = true;
    for (auto& m : nw) if (!inZip.count(m.first)) { full = false; break; }
    std::string otxt;
    bool haveOld = false;
    if (FILE* of = fopen((dest + "/pliki.txt").c_str(), "rb")) {
        char b[4096]; size_t n;
        while ((n = fread(b, 1, sizeof b, of)) > 0) otxt.append(b, n);
        fclose(of); haveOld = true;
    }
    PackManifest old = pack_parse_manifest(otxt);
    if (full && !haveOld) {                                         /* cała paczka, a folder bez spisu: jak dawniej, od nowa */
        if (is_dir(dest) && !pack_remove_dir(dest)) { *why = "nie usunie starej wersji " + dest; return false; }
        return pack_extract(zipPath, dest, why, progress, nfiles);
    }
    /* czego nie ma w paczce, musi już być: ta sama suma w starym spisie i ten sam rozmiar na dysku */
    std::vector<std::string> missing;
    for (auto& m : nw) {
        if (inZip.count(m.first)) continue;
        auto o = old.find(m.first);
        struct stat st;
        bool have = o != old.end() && o->second.crc == m.second.crc && o->second.size == m.second.size &&
                    stat((dest + "/" + m.first).c_str(), &st) == 0 && (uint32_t)st.st_size == m.second.size;
        if (!have) missing.push_back(m.first);
    }
    if (!missing.empty()) {
        *why = "paczka zmian nie pasuje do gry na konsoli – brak " + missing[0] +
               (missing.size() > 1 ? " (i " + std::to_string(missing.size() - 1) + " innych)" : "") + "; wyślij ze Studia całą paczkę";
        return false;
    }
    if (!pack_extract(zipPath, dest, why, progress, nfiles)) return false;
    int rm = 0;
    for (auto& o : old)
        if (!nw.count(o.first) && safe_name(o.first) && remove((dest + "/" + o.first).c_str()) == 0) rm++;
    if (nremoved) *nremoved = rm;
    return true;
}
