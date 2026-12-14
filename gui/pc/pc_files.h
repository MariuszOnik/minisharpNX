/* MiniSharpNX Studio PC - pliki: wspólne drobiazgi paneli (gui/pc/*.cpp). Ścieżki z '/', UTF-8. */
#ifndef MS_PC_FILES_H
#define MS_PC_FILES_H

#include <string>
#include <vector>
#include <algorithm>
#include <cstdio>
#include <cstdint>
#include <cctype>
#include <dirent.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#define PC_MKDIR(p) _mkdir(p)
#else
#define PC_MKDIR(p) mkdir(p, 0777)
#endif

namespace pcf {

inline bool is_dir(const std::string& p) { struct stat st; return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode); }
inline bool is_file(const std::string& p) { struct stat st; return stat(p.c_str(), &st) == 0 && !S_ISDIR(st.st_mode); }
inline long file_size(const std::string& p) { struct stat st; return stat(p.c_str(), &st) == 0 ? (long)st.st_size : 0; }
inline long long file_mtime(const std::string& p) { struct stat st; return stat(p.c_str(), &st) == 0 ? (long long)st.st_mtime : 0; }

/* bajty pliku bez zmian (raw) albo tekst (bez BOM i '\r') */
inline std::string read_raw(const std::string& p, bool* ok = nullptr) {
    std::string s;
    FILE* f = fopen(p.c_str(), "rb");
    if (ok) *ok = f != nullptr;
    if (!f) return s;
    char buf[65536]; size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) s.append(buf, n);
    fclose(f);
    return s;
}
inline std::string read_file(const std::string& p, bool* ok = nullptr) {
    std::string s = read_raw(p, ok);
    if (s.size() >= 3 && (unsigned char)s[0] == 0xEF && (unsigned char)s[1] == 0xBB && (unsigned char)s[2] == 0xBF) s.erase(0, 3);
    s.erase(std::remove(s.begin(), s.end(), '\r'), s.end());
    return s;
}
inline bool write_file(const std::string& p, const std::string& s) {
    FILE* f = fopen(p.c_str(), "wb");
    if (!f) return false;
    bool ok = fwrite(s.data(), 1, s.size(), f) == s.size();
    return fclose(f) == 0 && ok;
}
inline std::string lower(std::string s) { for (auto& c : s) c = (char)tolower((unsigned char)c); return s; }
inline std::vector<std::string> list_dir(const std::string& dir, bool dirs) {
    std::vector<std::string> v;
    if (DIR* d = opendir(dir.c_str())) {
        while (dirent* e = readdir(d)) {
            std::string n = e->d_name;
            if (n == "." || n == "..") continue;
            if (is_dir(dir + "/" + n) == dirs) v.push_back(n);
        }
        closedir(d);
    }
    std::sort(v.begin(), v.end(), [](const std::string& a, const std::string& b) { return lower(a) < lower(b); });
    return v;
}
inline std::string size_text(long b) {
    char t[32];
    if (b < 1024) snprintf(t, sizeof t, "%ld B", b);
    else if (b < 1024 * 1024) snprintf(t, sizeof t, "%.1f KB", b / 1024.0);
    else snprintf(t, sizeof t, "%.1f MB", b / 1048576.0);
    return t;
}
inline std::string dir_of(const std::string& p) { size_t i = p.find_last_of('/'); return i == std::string::npos ? "" : p.substr(0, i); }
inline std::string name_of(const std::string& p) { size_t i = p.find_last_of('/'); return i == std::string::npos ? p : p.substr(i + 1); }
inline std::string ext_of(const std::string& p) {
    std::string n = name_of(p); size_t i = n.find_last_of('.');
    return i == std::string::npos ? "" : lower(n.substr(i));
}
inline std::string join(const std::string& a, const std::string& b) { return a.empty() ? b : b.empty() ? a : a + "/" + b; }
/* tworzy folder razem z brakującymi nadrzędnymi */
inline bool make_dirs(const std::string& d) {
    if (d.empty() || is_dir(d)) return true;
    std::string up = dir_of(d);
    if (!up.empty() && up != d && !make_dirs(up)) return false;
    PC_MKDIR(d.c_str());
    return is_dir(d);
}
inline bool copy_file(const std::string& from, const std::string& to) {
    bool ok; std::string s = read_raw(from, &ok);
    return ok && make_dirs(dir_of(to)) && write_file(to, s);
}
/* suma pliku (FNV-1a 64) jako 16 znaków hex; "" = nie ma pliku */
inline std::string hash_bytes(const std::string& s) {
    uint64_t h = 1469598103934665603ull;
    for (unsigned char c : s) { h ^= c; h *= 1099511628211ull; }
    char t[20]; snprintf(t, sizeof t, "%016llx", (unsigned long long)h);
    return t;
}
inline std::string file_hash(const std::string& p) { bool ok; std::string s = read_raw(p, &ok); return ok ? hash_bytes(s) : ""; }

} // namespace pcf

#endif
