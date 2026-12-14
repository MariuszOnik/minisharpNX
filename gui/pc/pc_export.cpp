/* MiniSharpNX Studio PC - „Eksportuj grę” (pc_export.h).
 * Do zrzutów / testów: MS_STUDIO_PC_EXPORT=1 otwiera okno eksportu otwartego projektu, =zip od razu zapisuje paczkę
 * (bez wątku), =test zapisuje i uruchamia „Testuj paczkę na PC”, =ftp od razu wysyła istniejącą paczkę, MS_STUDIO_PC_FTP=<host:port> zmienia adres konsoli. */
#include <SDL.h>
#include "imgui.h"
#include "pc_export.h"
#include "pc_files.h"
#include "game_pack.h"
#include "player_net.h"
#include "pc_remote.h"
#include <curl/curl.h>
#include <map>
#include <set>
#include <ctime>
#include <cstring>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
extern "C" {
#include "ms.h"
#include "lib.h"
#include "project.h"
}

using namespace pcf;

namespace {

std::string g_home;
bool g_open;
std::string g_projDir, g_name;

/* ---------- ścieżki spoza projektu z ▶ Graj ---------- */
std::string g_watchDir;                         /* projekt, który właśnie gra ("" = nie zapisujemy) */
struct Seen { std::string full; int n = 0; };
std::map<std::string, std::map<std::string, Seen>> g_seen;   /* projekt -> nazwa (jak w kodzie) -> pełna ścieżka */
std::set<std::string> g_played;                 /* projekty grane w tej sesji Studia */

bool outside(const std::string& name) {
    if (name.empty() || name[0] == '/' || name[0] == '\\' || name.find(':') != std::string::npos) return true;
    std::string n = name;
    for (auto& c : n) if (c == '\\') c = '/';
    size_t p = 0;
    while (p <= n.size()) {
        size_t e = n.find('/', p);
        if (e == std::string::npos) e = n.size();
        if (e - p == 2 && n.compare(p, 2, "..") == 0) return true;
        p = e + 1;
    }
    return false;
}
void watch(const char* name, const char* full) {
    if (g_watchDir.empty() || !outside(name)) return;
    auto& m = g_seen[g_watchDir];
    if (m.size() > 5000 && !m.count(name)) return;
    Seen& s = m[name];
    s.full = full; s.n++;
}

/* ---------- sprawdzenie ---------- */
struct Lit { std::string file; int line; std::string text; };
struct Check {
    bool done = false, compiled = false;
    std::string compileMsg;
    std::vector<PackFile> files;                /* bez gra.json */
    long long bytes = 0;
    std::vector<std::string> skipped;           /* pominięte pliki projektu */
    std::vector<std::string> libs;              /* "lib/IsoMapa (1 plik)" */
    std::vector<std::string> usesOut;           /* uses.txt poza projektem */
    std::vector<Lit> lits;                      /* napisy w kodzie wskazujące poza projekt */
    std::string start;                          /* scena startowa */
    std::vector<std::pair<std::string, long>> biggest;
} g_chk;

bool skip_file(const std::string& rel) {
    std::string n = name_of(rel);
    if (n.empty() || n[0] == '.') return true;
    std::string e = ext_of(n);
    return e == ".bak" || e == ".part" || e == ".tmp";
}
void walk(const std::string& root, const std::string& rel) {
    std::string d = join(root, rel);
    for (auto& n : list_dir(d, true)) {
        if (n[0] == '.') { g_chk.skipped.push_back(join(rel, n) + "/"); continue; }
        walk(root, join(rel, n));
    }
    for (auto& n : list_dir(d, false)) {
        std::string r = join(rel, n);
        if (skip_file(r)) { g_chk.skipped.push_back(r); continue; }
        long sz = file_size(join(root, r));
        g_chk.files.push_back({ join(root, r), "projekt/" + r });
        g_chk.bytes += sz;
        g_chk.biggest.push_back({ r, sz });
    }
}

/* ścieżka pliku względem projektu bez ".." (= w projekcie) */
bool in_project(const std::string& path) {
    std::string p = path; for (auto& c : p) if (c == '\\') c = '/';
    std::string d = g_projDir; for (auto& c : d) if (c == '\\') c = '/';
    if (p.compare(0, d.size() + 1, d + "/") != 0) return false;
    return !outside(p.substr(d.size() + 1));
}

void scan_literals(const std::string& path, const std::string& shown) {
    std::string s = read_file(path);
    int line = 1;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '\n') { line++; continue; }
        if (s[i] == '/' && i + 1 < s.size() && s[i + 1] == '/') { while (i < s.size() && s[i] != '\n') i++; line++; continue; }
        if (s[i] != '"') continue;
        size_t j = i + 1;
        std::string t;
        while (j < s.size() && s[j] != '"' && s[j] != '\n') { if (s[j] == '\\' && j + 1 < s.size()) t += s[j++]; t += s[j++]; }
        bool bad = t.find("../") != std::string::npos || t.find("..\\\\") != std::string::npos || t == ".." ||
                   t.find("sdmc:") != std::string::npos ||
                   (t.size() > 2 && isalpha((unsigned char)t[0]) && t[1] == ':' && (t[2] == '/' || t[2] == '\\'));
        if (bad) g_chk.lits.push_back({ shown, line, t });
        if (j < s.size() && s[j] == '\n') line++;
        i = j;
    }
}

void run_check() {
    g_chk = Check();
    walk(g_projDir, "");
    std::sort(g_chk.biggest.begin(), g_chk.biggest.end(), [](auto& a, auto& b) { return a.second > b.second; });
    if (g_chk.biggest.size() > 5) g_chk.biggest.resize(5);
    Project pr{};
    char err[1024] = "";
    if (!project_load(g_projDir.c_str(), &pr, err, sizeof err)) g_chk.compileMsg = err;
    else {
        std::map<std::string, int> libs;
        for (int i = 0; i < pr.nfiles; i++) {
            const ProjFile& f = pr.files[i];
            if (in_project(f.path)) { scan_literals(f.path, f.name); continue; }
            std::string dir = dir_of(f.path), x = name_of(dir);
            if (lower(x) == "lib") x = name_of(dir_of(dir));
            std::string zn = "lib/" + x + "/" + name_of(f.path);
            g_chk.files.push_back({ f.path, zn });
            g_chk.bytes += file_size(f.path);
            libs["lib/" + x]++;
        }
        for (auto& l : libs) g_chk.libs.push_back(l.first + "  (" + std::to_string(l.second) + (l.second == 1 ? " plik)" : " pliki)"));
        static char uses[32][320];
        int nu = project_uses(g_projDir.c_str(), uses, 32);
        for (int i = 0; i < nu; i++) if (!in_project(uses[i])) g_chk.usesOut.push_back(uses[i]);
        Program* p = ms_compile(pr.src, err, sizeof err);
        if (p) { g_chk.compiled = true; ms_free_program(p); }
        else { project_map_error(&pr, err, sizeof err); g_chk.compileMsg = err; }
    }
    project_free(&pr);
    std::string st = read_file(g_projDir + "/start.json");
    size_t m = st.find("\"Mapa\"");
    if (m != std::string::npos) g_chk.start = pack_json_str(st.substr(m), "Mapa");
    g_chk.done = true;
}

/* ---------- dołączanie plików spoza projektu (tylko gdy użytkownik zaznaczy) ----------
 * Pliki, po które gra sięgała w ostatnim ▶ Graj, idą do paczki tam, gdzie szuka ich kod: w paczce projekt leży
 * w projekt/, więc "../FT/a.spr" = "FT/a.spr" (na konsoli gry/<Nazwa>/FT/a.spr). Ścieżek bezwzględnych (sdmc:, C:/)
 * i takich, co wychodzą poza folder gry ("../../x"), nie da się tak przenieść – zostają BRAK. */
bool g_addSeen = false;
bool g_seenOld = false;                 /* lista wczytana z poprzedniej sesji Studia (eksport/<Nazwa>.dolaczone.txt) */
struct Extra { std::string name, full, zip, why; bool dir = false; };   /* zip = nazwa w paczce ("" = nie da się) */
std::vector<Extra> extras() {
    std::vector<Extra> v;
    auto it = g_seen.find(g_projDir);
    if (it == g_seen.end()) return v;
    for (auto& s : it->second) {
        Extra e; e.name = s.first; e.full = s.second.full;
        e.dir = is_dir(e.full);
        std::string n = s.first; for (auto& c : n) if (c == '\\') c = '/';
        if (!e.dir && !is_file(e.full)) e.why = "nie ma na PC";
        else if (n.empty() || n[0] == '/' || n.find(':') != std::string::npos) e.why = "ścieżka bezwzględna – zmień w kodzie";
        else {
            std::vector<std::string> parts{ "projekt" };
            size_t p = 0;
            bool bad = false;
            while (p <= n.size()) {
                size_t q = n.find('/', p); if (q == std::string::npos) q = n.size();
                std::string seg = n.substr(p, q - p);
                if (seg == "..") { if (parts.empty()) { bad = true; break; } parts.pop_back(); }
                else if (!seg.empty() && seg != ".") parts.push_back(seg);
                p = q + 1;
            }
            std::string z;
            for (auto& s2 : parts) z += (z.empty() ? "" : "/") + s2;
            std::string top = parts.empty() ? "" : lower(parts[0]);
            if (bad || parts.empty()) e.why = "wychodzi poza folder gry";
            else if (top == "projekt" || top == "lib" || top == "gra.json") e.why = "zderza się z " + parts[0] + "/ w paczce";
            else e.zip = z;
        }
        v.push_back(e);
    }
    return v;
}
/* pliki do dołożenia (bez folderów: te powstaną same z plików w nich) */
std::vector<PackFile> extra_files(long long* bytes) {
    std::vector<PackFile> v;
    if (bytes) *bytes = 0;
    for (auto& e : extras())
        if (!e.dir && !e.zip.empty()) { v.push_back({ e.full, e.zip }); if (bytes) *bytes += file_size(e.full); }
    return v;
}
/* folder z Directory.Exists: będzie w paczce, gdy dołożymy jakiś plik w nim */
bool dir_covered(const Extra& d, const std::vector<PackFile>& add) {
    if (d.zip.empty()) return false;
    for (auto& f : add) if (f.name.compare(0, d.zip.size() + 1, d.zip + "/") == 0) return true;
    return false;
}
std::vector<PackFile> all_files() {
    std::vector<PackFile> v = g_chk.files;
    if (g_addSeen) for (auto& f : extra_files(nullptr)) v.push_back(f);
    return v;
}

/* ---------- zapis paczki i FTP w osobnym wątku ---------- */
enum { JOB_NONE, JOB_ZIP, JOB_FTP };
struct Job {
    volatile int kind = JOB_NONE;
    volatile float progress = 0;
    volatile bool done = false;
    bool ok = false, needDolacz = false; /* needDolacz: paczka usunęłaby z konsoli dołączony plik */
    std::string msg;
    std::vector<PackFile> files; std::string json, zip, host, remote;
    SDL_Thread* th = nullptr;
} g_job;
std::string g_lastMsg; bool g_lastOk;
char g_host[64] = "192.168.1.22:5000";

std::string zip_path() { return g_home + "/eksport/" + g_name + ".zip"; }
std::string host_file() { return g_home + "/eksport/konsola.txt"; }
std::string sent_file() { return g_home + "/eksport/" + g_name + ".wyslano.txt"; }

std::string json_esc(const std::string& s) {
    std::string o;
    for (char c : s) { if (c == '"' || c == '\\') o += '\\'; o += c; }
    return o;
}
std::string gra_json() {
    time_t now = time(nullptr);
    char d[32]; strftime(d, sizeof d, "%Y-%m-%d %H:%M:%S", localtime(&now));
    return "{\n  \"Nazwa\": \"" + json_esc(g_name) + "\",\n  \"Wersja\": \"" + std::string(d, 16) + "\",\n  \"Data\": \"" + d +
           "\",\n  \"ScenaStartowa\": \"" + json_esc(g_chk.start) + "\",\n  \"Pliki\": \"" + std::to_string(all_files().size() + 1) +
           "\",\n  \"Dolaczone\": \"" + std::to_string(g_addSeen ? extra_files(nullptr).size() : 0) +
           "\",\n  \"Studio\": \"MiniSharpNX Studio PC\"\n}\n";
}

int zip_thread(void*) {
    std::string why;
    make_dirs(dir_of(g_job.zip));
    g_job.ok = pack_write(g_job.zip, g_job.files, g_job.json, &why, &g_job.progress);
    g_job.msg = g_job.ok ? "zapisano " + g_job.zip + " (" + size_text(file_size(g_job.zip)) + ")" : why;
    g_job.done = true;
    return 0;
}

int ftp_progress(void* p, curl_off_t, curl_off_t, curl_off_t ultotal, curl_off_t ulnow) {
    (void)p;
    if (ultotal > 0) g_job.progress = (float)((double)ulnow / ultotal);
    return 0;
}
size_t ftp_mem(char* p, size_t a, size_t b, void* u) { ((std::string*)u)->append(p, a * b); return a * b; }
/* plik z konsoli do pamięci (spis gry); false = nie ma albo FTP nie działa */
bool ftp_get(const std::string& path, std::string& out, CURLcode* rc) {
    CURL* c = curl_easy_init();
    std::string url = "ftp://" + g_job.host;
    size_t p = 0;
    while (p < path.size()) {           /* każdy człon ścieżki osobno (nazwy ze spacjami) */
        size_t e = path.find('/', p + 1); if (e == std::string::npos) e = path.size();
        std::string seg = path.substr(p + 1, e - p - 1);
        char* esc = curl_easy_escape(c, seg.c_str(), 0); url += "/" + std::string(esc); curl_free(esc);
        p = e;
    }
    curl_easy_setopt(c, CURLOPT_URL, url.c_str());
    curl_easy_setopt(c, CURLOPT_FTP_USE_EPSV, 0L);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 5L);
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, ftp_mem);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &out);
    *rc = curl_easy_perform(c);
    curl_easy_cleanup(c);
    return *rc == CURLE_OK;
}
/* plik na konsolę jako gry/<Nazwa>.zip (najpierw .part, potem zamiana: przerwane wysyłanie nie psuje poprzedniej) */
CURLcode ftp_put(const std::string& local) {
    FILE* f = fopen(local.c_str(), "rb");
    if (!f) return CURLE_READ_ERROR;
    CURL* c = curl_easy_init();
    char* esc = curl_easy_escape(c, (g_name + ".zip.part").c_str(), 0);
    std::string url = "ftp://" + g_job.host + "/minisharpnx/gry/" + esc;
    curl_free(esc);
    std::string fin = "/minisharpnx/gry/" + g_name + ".zip";
    std::string q1 = "*DELE " + fin, q2 = "RNFR " + fin + ".part", q3 = "RNTO " + fin;
    curl_slist* post = nullptr;
    post = curl_slist_append(post, q1.c_str());
    post = curl_slist_append(post, q2.c_str());
    post = curl_slist_append(post, q3.c_str());
    curl_easy_setopt(c, CURLOPT_URL, url.c_str());
    curl_easy_setopt(c, CURLOPT_UPLOAD, 1L);
    curl_easy_setopt(c, CURLOPT_READDATA, f);
    curl_easy_setopt(c, CURLOPT_INFILESIZE_LARGE, (curl_off_t)file_size(local));
    curl_easy_setopt(c, CURLOPT_FTP_CREATE_MISSING_DIRS, (long)CURLFTP_CREATE_DIR);
    curl_easy_setopt(c, CURLOPT_FTP_USE_EPSV, 0L);
    curl_easy_setopt(c, CURLOPT_POSTQUOTE, post);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 5L);
    curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, ftp_progress);
    CURLcode r = curl_easy_perform(c);
    fclose(f);
    curl_slist_free_all(post);
    curl_easy_cleanup(c);
    return r;
}
bool g_sendFull = false;                /* „wyślij całą” zamiast samych zmian */
bool g_chainPlay = false;               /* „▶ Graj na konsoli”: zip -> wysyłka -> PLAY */
std::string g_chainMsg; bool g_chainOk; /* wynik dla paska Studia */
int ftp_thread(void*) {
    if (!is_file(g_job.zip)) { g_job.msg = "nie czyta " + g_job.zip + " – najpierw Eksportuj"; g_job.done = true; return 0; }
    /* co ma konsola: spis rozpakowanej gry (gry/<Nazwa>/pliki.txt); różnica = paczka zmian, reszta zostaje na karcie */
    std::string send = g_job.zip, what, why, mine, theirs;
    PackManifest me;
    if (pack_read_text(g_job.zip, "pliki.txt", mine, &why)) me = pack_parse_manifest(mine);
    CURLcode rc = CURLE_OK;
    /* najpierw prosto do odtwarzacza (lista gier otwarta na konsoli, port PN_PORT), inaczej ftpd */
    std::string ip = g_job.host.substr(0, g_job.host.find(':'));
    bool direct = pn_ping(ip, 1500);
    std::string via = direct ? "przez Wi-Fi do odtwarzacza" : "przez ftpd";
    bool missing = false;
    if (g_sendFull) what = "cała paczka (zaznaczone „całą”)";
    else if (me.empty()) what = "cała paczka (bez spisu plików – Eksportuj .zip od nowa)";
    else if (direct ? !pn_get_manifest(ip, g_name, theirs, &missing, &why) : !ftp_get("/minisharpnx/gry/" + g_name + "/pliki.txt", theirs, &rc)) {
        if (direct ? !missing : (rc == CURLE_COULDNT_CONNECT || rc == CURLE_OPERATION_TIMEDOUT || rc == CURLE_COULDNT_RESOLVE_HOST)) {
            g_job.msg = direct ? why : std::string("Konsola nie odpowiada: ani odtwarzacz (lista gier, port ") + std::to_string(PN_PORT) +
                                       "), ani ftpd (" + curl_easy_strerror(rc) + ") pod " + g_job.host;
            g_job.done = true; return 0;
        }
        what = "cała paczka (na konsoli nie ma jeszcze rozpakowanej gry)";
    } else {
        PackManifest them = pack_parse_manifest(theirs);
        std::vector<std::string> changed;
        long long bytes = 0;
        for (auto& m : me) {
            auto t = them.find(m.first);
            if (t == them.end() || t->second.crc != m.second.crc || t->second.size != m.second.size) { changed.push_back(m.first); bytes += m.second.size; }
        }
        int gone = 0;
        std::string goneOut;            /* dołączone spoza projektu, których ta paczka już nie ma */
        for (auto& t : them) if (!me.count(t.first)) {
            gone++;
            if (goneOut.empty() && t.first.compare(0, 8, "projekt/") != 0 && t.first.compare(0, 4, "lib/") != 0) goneOut = t.first;
        }
        if (!goneOut.empty() && !g_sendFull) {
            g_job.needDolacz = true;
            g_job.msg = "Na konsoli jest dołączony plik " + goneOut + ", którego ta paczka nie ma – odtwarzacz by go usunął. "
                        "Zaznacz „Dołącz” w oknie eksportu (lista z ▶ Graj) i Eksportuj od nowa, albo zaznacz „całą”, jeśli ma zniknąć.";
            g_job.done = true; return 0;
        }
        if (changed.size() == me.size()) what = "cała paczka (wszystko inne niż na konsoli)";
        else {
            std::string part = g_home + "/eksport/" + g_name + ".zmiany.zip";
            if (!pack_copy(g_job.zip, changed, part, &why)) { g_job.msg = "paczka zmian: " + why; g_job.done = true; return 0; }
            send = part;
            what = "zmiany: " + std::to_string(changed.size()) + (changed.size() == 1 ? " plik" : " plików") + " (" + size_text((long)bytes) + ")" +
                   (gone ? ", " + std::to_string(gone) + " do usunięcia" : "") + ", reszta (" + std::to_string(me.size() - changed.size()) +
                   ") już jest na konsoli";
        }
    }
    long sent = file_size(send);
    CURLcode r = CURLE_OK;
    if (direct) { g_job.ok = pn_put(ip, g_name, send, &g_job.progress, &why); }
    std::string played;
    if (g_job.ok && g_chainPlay) {
        if (!direct) played = " – uruchom na konsoli (A), bo poszło przez ftpd";
        else { std::string w; played = pn_play(ip, g_name, &w) ? " – gra rusza na konsoli" : " – nie uruchomił: " + w; }
    }
    else { r = ftp_put(send); g_job.ok = r == CURLE_OK; }
    if (send != g_job.zip) remove(send.c_str());
    if (g_job.ok) {                     /* co jest na konsoli: Data paczki, kiedy, dokąd (okno eksportu to pokazuje) */
        std::string j;
        pack_read_text(g_job.zip, "gra.json", j, &why);
        time_t now = time(nullptr);
        char d[32]; strftime(d, sizeof d, "%Y-%m-%d %H:%M", localtime(&now));
        write_file(sent_file(), pack_json_str(j, "Data") + "\n" + d + "\n" + g_job.host + "\n");
    }
    g_job.msg = g_job.ok ? "wysłano " + via + " " + size_text(sent) + " – " + what + (!played.empty() ? played : direct ? ". Na konsoli: A = Graj" : ". W odtwarzaczu: Y = odśwież, A = Graj")
                         : direct ? why : std::string("FTP: ") + curl_easy_strerror(r) + " (czy ftpd na konsoli działa pod " + g_job.host + "?)";
    g_job.done = true;
    return 0;
}

/* lista „Dołącz” zostaje między sesjami Studia: bez niej paczka zmian po restarcie nie miałaby tych plików w spisie
 * i odtwarzacz by je skasował */
std::string seen_file() { return g_home + "/eksport/" + g_name + ".dolaczone.txt"; }
void save_seen() {
    auto it = g_seen.find(g_projDir);
    if (it == g_seen.end() || it->second.empty()) return;
    std::string t = std::string("dolacz ") + (g_addSeen ? "1" : "0") + "\n";
    for (auto& s2 : it->second) t += s2.first + "\t" + s2.second.full + "\n";
    make_dirs(g_home + "/eksport");
    write_file(seen_file(), t);
}
void load_seen() {
    auto& m = g_seen[g_projDir];
    if (!m.empty()) return;
    std::string t = read_file(seen_file());
    if (t.empty()) return;
    size_t p = 0, e;
    bool first = true;
    while ((e = t.find('\n', p)) != std::string::npos) {
        std::string l = t.substr(p, e - p); p = e + 1;
        if (first) { first = false; if (l.compare(0, 7, "dolacz ") == 0) { g_addSeen = l[7] == '1'; continue; } }
        size_t tab = l.find('\t');
        if (tab == std::string::npos) continue;
        Seen& sn = m[l.substr(0, tab)]; sn.full = l.substr(tab + 1); sn.n = 1;
    }
    if (!m.empty()) { g_played.insert(g_projDir); g_seenOld = true; }
}

bool job_busy() { return g_job.kind != JOB_NONE; }
void job_start(int kind) {
    if (job_busy()) return;
    g_job.kind = kind; g_job.progress = 0; g_job.done = false; g_job.ok = false; g_job.needDolacz = false; g_job.msg.clear();
    g_job.zip = zip_path(); g_job.host = g_host;
    if (kind == JOB_ZIP) { g_job.files = all_files(); g_job.json = gra_json(); save_seen(); }
    else { make_dirs(g_home + "/eksport"); write_file(host_file(), std::string(g_host) + "\n"); }
    g_job.th = SDL_CreateThread(kind == JOB_ZIP ? zip_thread : ftp_thread, "eksport", nullptr);
    if (!g_job.th) { g_job.kind = JOB_NONE; g_lastMsg = "nie ruszył wątek"; g_lastOk = false; }
}
void job_poll() {
    if (!job_busy() || !g_job.done) return;
    SDL_WaitThread(g_job.th, nullptr);
    g_job.th = nullptr;
    g_lastMsg = g_job.msg; g_lastOk = g_job.ok;
    int was = g_job.kind;
    g_job.kind = JOB_NONE;
    if (g_chainPlay) {
        if (was == JOB_ZIP && g_job.ok) { job_start(JOB_FTP); return; }
        g_chainPlay = false;
        g_chainMsg = g_job.msg; g_chainOk = g_job.ok;
        if (g_job.needDolacz) {         /* decyzja użytkownika: okno eksportu z polem „Dołącz” */
            g_chainMsg = "wstrzymane: paczka nie ma dołączonego pliku z konsoli – zobacz okno eksportu";
            g_open = true;
        }
    }
}

/* „Testuj paczkę na PC”: odtwarzacz (player.exe obok studio_pc.exe, ten sam co na konsoli) w osobnym folderze
 * <home>/eksport/test_pc (= sdmc:/minisharpnx): tylko ta paczka, nic spoza niej – czego brakuje, wyjdzie jak na konsoli */
std::string test_dir() { return g_home + "/eksport/test_pc"; }
bool test_on_pc(std::string* why) {
    char* base = SDL_GetBasePath();
    std::string exe = std::string(base ? base : "") + "player.exe";
    SDL_free(base);
    if (!is_file(exe)) { *why = "nie ma " + exe + " (make player)"; return false; }
    std::string gry = test_dir() + "/gry";
    make_dirs(gry);
    if (is_dir(gry + "/" + g_name) && !pack_remove_dir(gry + "/" + g_name)) { *why = "nie usunie " + gry + "/" + g_name; return false; }
    if (!copy_file(zip_path(), gry + "/" + g_name + ".zip")) { *why = "nie skopiuje paczki do " + gry; return false; }
    write_file(gry + "/auto.txt", g_name + " graj\n");
#ifdef _WIN32
    std::string cmd = "\"" + exe + "\" \"" + test_dir() + "\"";
    STARTUPINFOA si{}; si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessA(nullptr, &cmd[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) { *why = "nie uruchomił " + exe; return false; }
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
#else
    std::string cmd = "'" + exe + "' '" + test_dir() + "' &";
    if (system(cmd.c_str()) != 0) { *why = "nie uruchomił " + exe; return false; }
#endif
    return true;
}

void show_in_explorer(const std::string& p) {
    std::string d = is_dir(p) ? p : dir_of(p);
    for (auto& c : d) if (c == '\\') c = '/';
    SDL_OpenURL(("file:///" + d).c_str());
}

const ImVec4 RED(1, 0.45f, 0.4f, 1), GREEN(0.5f, 0.9f, 0.5f, 1), YELLOW(1, 0.8f, 0.35f, 1);

/* ---------- co wiadomo o ostatniej paczce: gra.json z niej, czy starsza od projektu, co wysłano na konsolę ---------- */
struct ZipInfo {
    long long mtime = -1;               /* .zip na dysku (0 = nie ma) */
    std::string data, pliki, dolaczone; /* z gra.json w paczce */
    long long newest = 0; std::string newestName;   /* najnowszy plik źródłowy paczki */
    std::string sentData, sentWhen, sentHost;
    Uint32 checked = 0;
} g_zi;
std::string when_text(long long t) {
    time_t tt = (time_t)t, now = time(nullptr);
    char a[32], b[32];
    strftime(a, sizeof a, "%Y-%m-%d", localtime(&tt)); strftime(b, sizeof b, "%Y-%m-%d", localtime(&now));
    strftime(a, sizeof a, strcmp(a, b) ? "%d.%m %H:%M" : "%H:%M", localtime(&tt));
    return a;
}
void zip_info_refresh() {
    if (g_zi.checked && SDL_GetTicks() - g_zi.checked < 1000) return;
    g_zi.checked = SDL_GetTicks() | 1;
    std::string zp = zip_path();
    long long mt = is_file(zp) ? file_mtime(zp) : 0;
    if (mt != g_zi.mtime) {
        g_zi.mtime = mt; g_zi.data.clear(); g_zi.pliki.clear(); g_zi.dolaczone.clear();
        std::string j, why;
        if (mt && pack_read_text(zp, "gra.json", j, &why)) {
            g_zi.data = pack_json_str(j, "Data"); g_zi.pliki = pack_json_str(j, "Pliki"); g_zi.dolaczone = pack_json_str(j, "Dolaczone");
        }
    }
    g_zi.newest = 0; g_zi.newestName.clear();
    for (auto& f : all_files()) {
        long long t = file_mtime(f.src);
        if (t > g_zi.newest) { g_zi.newest = t; g_zi.newestName = f.name.compare(0, 8, "projekt/") == 0 ? f.name.substr(8) : f.name; }
    }
    std::string sf = read_file(sent_file());
    size_t a = sf.find('\n'), b = a == std::string::npos ? a : sf.find('\n', a + 1);
    g_zi.sentData = a == std::string::npos ? "" : sf.substr(0, a);
    g_zi.sentWhen = b == std::string::npos ? "" : sf.substr(a + 1, b - a - 1);
    g_zi.sentHost = b == std::string::npos ? "" : sf.substr(b + 1, sf.find('\n', b + 1) - b - 1);
}
void zip_info_ui() {
    zip_info_refresh();
    if (!g_zi.mtime) { ImGui::TextDisabled("Paczki jeszcze nie ma – Eksportuj .zip."); ImGui::TextDisabled("Na konsolę: nie wysyłana."); return; }
    std::string t = "Paczka z " + (g_zi.data.empty() ? when_text(g_zi.mtime) : g_zi.data.substr(0, 16));
    if (!g_zi.pliki.empty()) t += ", " + g_zi.pliki + " plików";
    if (!g_zi.dolaczone.empty() && g_zi.dolaczone != "0") t += ", w tym " + g_zi.dolaczone + " dołączonych spoza projektu";
    ImGui::TextUnformatted(t.c_str());
    if (g_zi.newest > g_zi.mtime) {
        ImGui::SameLine();
        ImGui::TextColored(YELLOW, "– STARSZA niż projekt (%s %s): kliknij Eksportuj .zip", g_zi.newestName.c_str(), when_text(g_zi.newest).c_str());
    }
    if (g_zi.sentWhen.empty()) ImGui::TextDisabled("Na konsolę: nie wysyłana z tego Studia.");
    else if (!g_zi.data.empty() && g_zi.sentData == g_zi.data)
        ImGui::TextColored(GREEN, "Na konsoli ta sama paczka (wysłana %s na %s).", g_zi.sentWhen.c_str(), g_zi.sentHost.c_str());
    else ImGui::TextColored(YELLOW, "Na konsoli starsza paczka (z %s, wysłana %s) – Wyślij na konsolę.", g_zi.sentData.substr(0, 16).c_str(), g_zi.sentWhen.c_str());
}

} // namespace

void pc_export_init(const std::string& home) {
    g_home = home;
    curl_global_init(CURL_GLOBAL_DEFAULT);
    lib_set_path_watch(watch);
    std::string h = read_file(host_file());
    while (!h.empty() && (h.back() == '\n' || h.back() == ' ')) h.pop_back();
    if (!h.empty()) snprintf(g_host, sizeof g_host, "%s", h.c_str());
    if (const char* e = getenv("MS_STUDIO_PC_FTP")) snprintf(g_host, sizeof g_host, "%s", e);
    std::string hs = g_host;
    pc_remote_set_ip(hs.substr(0, hs.find(':')));
}

void pc_export_play_on_console(const std::string& projDir, const std::string& name) {
    if (job_busy()) return;
    g_projDir = projDir; g_name = name;
    load_seen();
    g_zi = ZipInfo();
    run_check();
    if (!g_chk.compiled) { g_open = true; g_lastMsg = "błąd kompilacji – popraw i spróbuj znowu"; g_lastOk = false; return; }
    g_chainPlay = true; g_chainMsg.clear();
    job_start(JOB_ZIP);
}

std::string pc_export_status(bool* ok) {
    *ok = true;
    if (job_busy() && (g_chainPlay || g_job.kind != JOB_NONE)) {
        char b[64]; snprintf(b, sizeof b, "%s %d%%", g_job.kind == JOB_ZIP ? "pakuję" : "wysyłam", (int)(g_job.progress * 100));
        return b;
    }
    *ok = g_chainOk;
    return g_chainMsg;
}

void pc_export_play_begin(const std::string& projDir) {
    g_watchDir = projDir;               /* lista rośnie (nie czyścimy przy każdym Graj – „Wyczyść listę” w oknie) */
    g_played.insert(projDir);
}

void pc_export_open(const std::string& projDir, const std::string& name) {
    g_projDir = projDir; g_name = name; g_open = true;
    load_seen();
    g_zi = ZipInfo();
    g_lastMsg.clear();
    if (getenv("MS_STUDIO_PC_DOLACZ")) g_addSeen = true;     /* test: jak zaznaczone pole „Dołącz” */
    run_check();
    if (const char* e = getenv("MS_STUDIO_PC_EXPORT"))
        if ((!strcmp(e, "zip") || !strcmp(e, "test")) && g_chk.compiled) {   /* test: od razu, bez wątku; =test potem odtwarzacz */
            std::string why;
            make_dirs(g_home + "/eksport");
            g_lastOk = pack_write(zip_path(), all_files(), gra_json(), &why);
            g_lastMsg = g_lastOk ? "zapisano " + zip_path() : why;
            printf("eksport: %s\n", g_lastMsg.c_str());
            if (g_lastOk && !strcmp(e, "test")) { g_lastOk = test_on_pc(&why); printf("test na PC: %s\n", g_lastOk ? "uruchomiony" : why.c_str()); }
        } else if (!strcmp(e, "ftp")) {                 /* test: wyślij istniejącą paczkę, bez wątku */
            g_job.zip = zip_path(); g_job.host = g_host;
            ftp_thread(nullptr);
            g_lastOk = g_job.ok; g_lastMsg = g_job.msg;
            printf("ftp: %s\n", g_lastMsg.c_str());
        }
}

void pc_export_window() {
    job_poll();
    if (!g_open) return;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowSize(ImVec2(std::min(980.0f, vp->WorkSize.x - 60), std::min(720.0f, vp->WorkSize.y - 60)), ImGuiCond_Appearing);
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x / 2, vp->WorkPos.y + vp->WorkSize.y / 2), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    std::string title = "Eksport gry: " + g_name + "###eksport";
    if (!ImGui::Begin(title.c_str(), &g_open, ImGuiWindowFlags_NoCollapse)) { ImGui::End(); return; }
    const Check& c = g_chk;
    if (ImGui::Button("Sprawdź ponownie") && !job_busy()) run_check();
    ImGui::SameLine();
    ImGui::TextDisabled("Paczka = tylko pliki projektu + biblioteki z 'using'. Na konsoli: sdmc:/minisharpnx/gry/%s.zip", g_name.c_str());
    ImGui::Separator();

    float bottom = ImGui::GetFrameHeightWithSpacing() * 5 + ImGui::GetTextLineHeightWithSpacing() * 2 + 10;
    ImGui::BeginChild("##spr", ImVec2(0, -bottom), ImGuiChildFlags_Borders);
    if (c.compiled) ImGui::TextColored(GREEN, "✓ Kompilacja: bez błędów");
    else { ImGui::TextColored(RED, "✗ Kompilacja:"); ImGui::SameLine(); ImGui::TextWrapped("%s", c.compileMsg.c_str()); }
    ImGui::Text("Scena startowa: %s", c.start.empty() ? "(brak start.json)" : c.start.c_str());

    ImGui::SeparatorText("W paczce");
    long long addB = 0;
    int addN = g_addSeen ? (int)extra_files(&addB).size() : 0;
    ImGui::Text("%d plików, %s", (int)c.files.size() + 1 + addN, size_text((long)(c.bytes + addB)).c_str());
    if (addN) { ImGui::SameLine(); ImGui::TextColored(GREEN, "(w tym %d dołączonych spoza projektu)", addN); }
    ImGui::SameLine(); ImGui::TextDisabled("(z gra.json: nazwa, wersja = data eksportu, scena startowa)");
    if (!c.biggest.empty() && ImGui::TreeNode("Największe pliki")) {
        for (auto& b : c.biggest) ImGui::BulletText("%s  %s", b.first.c_str(), size_text(b.second).c_str());
        ImGui::TreePop();
    }
    if (ImGui::TreeNode("##wszystkie", "Wszystkie pliki (%d)", (int)c.files.size())) {
        for (auto& f : c.files) ImGui::TextUnformatted(f.name.c_str());
        ImGui::TreePop();
    }
    if (c.libs.empty()) ImGui::TextDisabled("Biblioteki spoza projektu: brak");
    else for (auto& l : c.libs) { ImGui::Text("Biblioteka:"); ImGui::SameLine(); ImGui::TextUnformatted(l.c_str()); }
    if (!c.skipped.empty()) {
        std::string s;
        for (auto& k : c.skipped) s += (s.empty() ? "" : ", ") + k;
        ImGui::TextDisabled("Pominięte: %s", s.c_str());
    }

    ImGui::SeparatorText("Spoza projektu");
    int warn = 0;
    for (auto& u : c.usesOut) { ImGui::TextColored(RED, "BRAK"); ImGui::SameLine(); ImGui::Text("uses.txt wskazuje folder poza projektem: %s", u.c_str()); warn++; }
    auto it = g_seen.find(g_projDir);
    bool played = g_played.count(g_projDir) > 0;
    if (!played) ImGui::TextColored(YELLOW, "W tej sesji nie było ▶ Graj tego projektu – uruchom grę i pochodź po niej, żeby Studio zobaczyło, po co sięga.");
    else if (it == g_seen.end() || it->second.empty()) ImGui::TextColored(GREEN, "✓ Ostatnie ▶ Graj: gra nie sięgała po pliki spoza projektu.");
    else {
        long long addBytes = 0;
        std::vector<PackFile> add = extra_files(&addBytes);
        std::vector<Extra> ex = extras();
        int nFiles = 0;
        for (auto& e : ex) if (!e.dir) nFiles++;
        ImGui::Text("▶ Graj – gra sięgała po %d %s%s:", (int)ex.size(), ex.size() == 1 ? "ścieżkę" : "ścieżek", g_seenOld ? " (lista zapamiętana z wcześniejszych sesji)" : "");
        ImGui::SameLine();
        if (ImGui::SmallButton("Wyczyść listę")) { g_seen[g_projDir].clear(); g_seenOld = false; remove(seen_file().c_str()); }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Lista rośnie z każdym ▶ Graj (żeby nic nie wypadło z paczki). Wyczyść i zagraj od nowa,\nżeby zobaczyć, czego gra używa teraz.");
        ImGui::BeginDisabled(add.empty() || job_busy());
        if (ImGui::Checkbox("##dolacz", &g_addSeen)) save_seen(); ImGui::SameLine();
        ImGui::Text("Dołącz je do paczki: %d %s, %s – w paczce tam, gdzie szuka ich kod (\"../FT/x\" → FT/x obok projektu)",
                    (int)add.size(), add.size() == 1 ? "plik" : "plików", size_text((long)addBytes).c_str());
        ImGui::EndDisabled();
        for (auto& e : ex) {
            bool in = g_addSeen && (e.dir ? dir_covered(e, add) : !e.zip.empty());
            if (in) { ImGui::TextColored(GREEN, "W PACZCE"); ImGui::SameLine(); ImGui::Text("%s%s", e.name.c_str(), e.dir ? "  (folder)" : ""); ImGui::SameLine(); ImGui::TextDisabled("→ %s", e.zip.c_str()); continue; }
            ImGui::TextColored(RED, "BRAK"); ImGui::SameLine();
            ImGui::Text("%s%s", e.name.c_str(), e.dir ? "  (folder)" : "");
            if (!e.why.empty()) { ImGui::SameLine(); ImGui::TextDisabled("– %s", e.why.c_str()); }
            warn++;
        }
        if (nFiles) { ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled)); ImGui::TextWrapped("Tylko to, po co gra sięgnęła przy ▶ Graj. Czego nie użyła (np. drzwi, kroki), tego tu nie ma – pograj dłużej i „Sprawdź ponownie”."); ImGui::PopStyleColor(); }
    }
    if (!c.lits.empty()) {
        ImGui::Text("W kodzie (napisy z \"../\", \"sdmc:\", \"C:/\"):");
        for (auto& l : c.lits) {
            ImGui::TextColored(RED, "BRAK"); ImGui::SameLine();
            ImGui::Text("%s:%d  \"%s\"", l.file.c_str(), l.line, l.text.c_str());
            warn++;
        }
    }
    if (warn) ImGui::TextWrapped("Tych plików na konsoli może nie być (gra może je znaleźć tylko przypadkiem, np. w sdmc:/minisharpnx/FT). "
                                 "Żeby gra była kompletna: zaznacz „Dołącz” wyżej albo dodaj je do Zasobów projektu i zmień ścieżki w kodzie – decyzja Twoja, Studio niczego nie dokłada samo.");
    else if (played) ImGui::TextColored(GREEN, "✓ Nic spoza projektu.");
    ImGui::EndChild();

    std::string zp = zip_path();
    bool have = is_file(zp);
    ImGui::Text("Plik: %s", zp.c_str());
    if (have) { ImGui::SameLine(); ImGui::TextDisabled("(%s)", size_text(file_size(zp)).c_str()); }
    zip_info_ui();
    ImGui::BeginDisabled(job_busy() || !c.compiled);
    if (ImGui::Button("Eksportuj .zip", ImVec2(180, 0))) job_start(JOB_ZIP);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!have);
    if (ImGui::Button("Pokaż w Eksploratorze")) show_in_explorer(zp);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(job_busy() || !have);
    if (ImGui::Button("Testuj paczkę na PC")) {
        std::string why;
        g_lastOk = test_on_pc(&why);
        g_lastMsg = g_lastOk ? "odtwarzacz z samą paczką (" + test_dir() + "): Esc = stop, potem lista gier jak na konsoli" : why;
    }
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("Ten sam odtwarzacz co na konsoli, w osobnym folderze: gra widzi tylko pliki z paczki.");
    ImGui::AlignTextToFramePadding(); ImGui::Text("Konsola:"); ImGui::SameLine();
    ImGui::SetNextItemWidth(190);
    if (ImGui::InputText("##host", g_host, sizeof g_host)) { std::string hs = g_host; pc_remote_set_ip(hs.substr(0, hs.find(':'))); }
    ImGui::SameLine();
    ImGui::BeginDisabled(job_busy() || !have);
    if (ImGui::Button("Wyślij na konsolę", ImVec2(190, 0))) job_start(JOB_FTP);
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("Gdy na konsoli jest otwarta lista gier (MiniSharpNX), paczka idzie prosto do niej przez Wi-Fi (port %d).\n"
                          "Inaczej przez ftpd pod adresem obok.", PN_PORT);
    ImGui::SameLine();
    ImGui::Checkbox("całą", &g_sendFull);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Zwykle idą tylko pliki inne niż na konsoli (Studio czyta jej spis gry przez FTP).\nZaznacz, żeby wysłać całą paczkę.");
    if (job_busy()) {
        ImGui::ProgressBar(g_job.progress, ImVec2(-1, 0), g_job.kind == JOB_ZIP ? "pakowanie..." : "wysyłanie...");
    } else if (!g_lastMsg.empty()) ImGui::TextColored(g_lastOk ? GREEN : RED, "%s", g_lastMsg.c_str());
    else if (!c.compiled) ImGui::TextColored(RED, "Popraw błąd kompilacji – paczka z błędem nie ruszy na konsoli.");
    ImGui::End();
}
