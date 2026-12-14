/* MiniSharpNX - paczki przez Wi-Fi do odtwarzacza (player_net.h). */
#include "player_net.h"
#include <SDL.h>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <sys/stat.h>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET sock_t;
#define BAD_SOCK INVALID_SOCKET
#define CLOSE_SOCK closesocket
typedef int socklen_t_;
#else
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
typedef int sock_t;
#define BAD_SOCK (-1)
#define CLOSE_SOCK close
typedef socklen_t socklen_t_;
#endif
#ifdef __SWITCH__
#include <switch.h>
#endif

namespace {

bool g_netUp;                           /* WSAStartup / socketInitialize */
#ifdef __SWITCH__
bool g_ownSockets;
#endif

bool net_up() {
    if (g_netUp) return true;
#ifdef _WIN32
    WSADATA w;
    g_netUp = WSAStartup(MAKEWORD(2, 2), &w) == 0;
#elif defined(__SWITCH__)
    /* nxlink mógł już włączyć sockety: wtedy init się nie uda, a sockety i tak działają (nie nasze do zamknięcia) */
    SocketInitConfig cfg = *socketGetDefaultInitConfig();
    cfg.tcp_rx_buf_size = 0x40000; cfg.tcp_rx_buf_max_size = 0x100000;   /* szybciej przy dużych paczkach */
    g_ownSockets = R_SUCCEEDED(socketInitialize(&cfg));
    g_netUp = true;
#else
    g_netUp = true;
#endif
    return g_netUp;
}
void net_down() {
    if (!g_netUp) return;
#ifdef _WIN32
    WSACleanup();
#elif defined(__SWITCH__)
    if (g_ownSockets) socketExit();     /* zostawione otwarte wywracają systemowy bsdsocket przy wyjściu */
    g_ownSockets = false;
#endif
    g_netUp = false;
}

/* czeka, aż da się czytać (1) / pisać (2); 0 = czas minął */
int wait_sock(sock_t s, bool write, int ms) {
    fd_set f; FD_ZERO(&f); FD_SET(s, &f);
    timeval tv; tv.tv_sec = ms / 1000; tv.tv_usec = (ms % 1000) * 1000;
    int r = select((int)s + 1, write ? nullptr : &f, write ? &f : nullptr, nullptr, &tv);
    return r > 0 ? 1 : r;
}
bool send_all(sock_t s, const char* p, size_t n) {
    while (n) {
        if (wait_sock(s, true, 10000) <= 0) return false;
        int k = send(s, p, (int)(n > 65536 ? 65536 : n), 0);
        if (k <= 0) return false;
        p += k; n -= (size_t)k;
    }
    return true;
}
bool recv_all(sock_t s, char* p, size_t n) {
    while (n) {
        if (wait_sock(s, false, 10000) <= 0) return false;
        int k = recv(s, p, (int)(n > 65536 ? 65536 : n), 0);
        if (k <= 0) return false;
        p += k; n -= (size_t)k;
    }
    return true;
}
bool recv_line(sock_t s, std::string& l) {
    l.clear();
    char c;
    while (l.size() < 600) {
        if (!recv_all(s, &c, 1)) return false;
        if (c == '\n') return true;
        l += c;
    }
    return false;
}
bool safe_game_name(const std::string& n) {
    if (n.empty() || n.size() > 120 || n[0] == '.') return false;
    for (char c : n) if (c == '/' || c == '\\' || c == ':' || (unsigned char)c < 32) return false;
    return true;
}

/* ---------- serwer (odtwarzacz) ---------- */
std::string g_gry;
sock_t g_listen = BAD_SOCK;
SDL_Thread* g_th;
SDL_mutex* g_mx;
volatile bool g_stop;
std::string g_addr;
/* pod g_mx */
std::string g_rxName, g_msg; bool g_msgErr, g_news;
float g_rxProg; bool g_rx;
std::string g_cmdPlay; bool g_cmdStop;
std::string g_hist, g_logOut;           /* ostatnie ~32 KB (dla nowego słuchacza) i jeszcze niewysłane */
sock_t g_logSock = BAD_SOCK;            /* Studio słuchające logu (jedno) – tylko wątek serwera */

void post(const std::string& msg, bool err) {
    SDL_LockMutex(g_mx); g_msg = msg; g_msgErr = err; g_news = true; SDL_UnlockMutex(g_mx);
}
std::string size_text(long long b) {
    char t[32];
    if (b < 1024 * 1024) snprintf(t, sizeof t, "%.1f KB", b / 1024.0); else snprintf(t, sizeof t, "%.1f MB", b / 1048576.0);
    return t;
}

/* true = gniazdo zostaje (LOG) */
bool handle(sock_t c) {
    std::string l;
    if (!recv_line(c, l) || l.compare(0, 5, "MSNX ") != 0) return false;
    std::string cmd = l.substr(5), arg;
    size_t sp = cmd.find(' ');
    if (sp != std::string::npos) { arg = cmd.substr(sp + 1); cmd = cmd.substr(0, sp); }
    if (cmd == "PLAY" || cmd == "STOP") {
        if (cmd == "PLAY" && !safe_game_name(arg)) { std::string r = "ERR zła nazwa\n"; send_all(c, r.data(), r.size()); return false; }
        SDL_LockMutex(g_mx);
        if (cmd == "PLAY") g_cmdPlay = arg; else g_cmdStop = true;
        SDL_UnlockMutex(g_mx);
        send_all(c, "OK\n", 3);
        return false;
    }
    if (cmd == "LOG") {
        if (g_logSock != BAD_SOCK) CLOSE_SOCK(g_logSock);  /* nowe Studio zastępuje stare */
        SDL_LockMutex(g_mx);
        std::string h = g_hist; g_logOut.clear();
        SDL_UnlockMutex(g_mx);
        std::string head = "OK\n";
        if (!send_all(c, head.data(), head.size()) || !send_all(c, h.data(), h.size())) return false;
        g_logSock = c;
        return true;
    }
    if (cmd == "PING") { std::string r = "OK MiniSharpNX odtwarzacz\n"; send_all(c, r.data(), r.size()); return false; }
    if (cmd == "GET") {
        if (!safe_game_name(arg)) { send_all(c, "NO\n", 3); return false; }
        std::string s;
        FILE* f = fopen((g_gry + "/" + arg + "/pliki.txt").c_str(), "rb");
        if (!f) { send_all(c, "NO\n", 3); return false; }
        char b[8192]; size_t n;
        while ((n = fread(b, 1, sizeof b, f)) > 0) s.append(b, n);
        fclose(f);
        std::string h = "OK " + std::to_string(s.size()) + "\n";
        if (send_all(c, h.data(), h.size())) send_all(c, s.data(), s.size());
        return false;
    }
    if (cmd == "PUT") {
        size_t sp2 = arg.rfind(' ');
        std::string name = sp2 == std::string::npos ? "" : arg.substr(0, sp2);
        long long size = sp2 == std::string::npos ? -1 : atoll(arg.c_str() + sp2 + 1);
        if (!safe_game_name(name) || size < 0) { std::string r = "ERR zła nazwa\n"; send_all(c, r.data(), r.size()); return false; }
        std::string zip = g_gry + "/" + name + ".zip", part = zip + ".part";
        FILE* f = fopen(part.c_str(), "wb");
        if (!f) { std::string r = "ERR nie zapisze " + part + "\n"; send_all(c, r.data(), r.size()); return false; }
        SDL_LockMutex(g_mx); g_rx = true; g_rxName = name; g_rxProg = 0; SDL_UnlockMutex(g_mx);
        static char buf[65536];
        long long left = size;
        bool ok = true;
        while (left > 0 && ok && !g_stop) {
            size_t k = (size_t)(left > (long long)sizeof buf ? sizeof buf : left);
            if (wait_sock(c, false, 10000) <= 0) { ok = false; break; }
            int r = recv(c, buf, (int)k, 0);
            if (r <= 0) { ok = false; break; }
            if (fwrite(buf, 1, (size_t)r, f) != (size_t)r) ok = false;
            left -= r;
            SDL_LockMutex(g_mx); g_rxProg = size ? (float)((double)(size - left) / size) : 1; SDL_UnlockMutex(g_mx);
        }
        if (fclose(f) != 0) ok = false;
        if (ok && left == 0) { remove(zip.c_str()); ok = rename(part.c_str(), zip.c_str()) == 0; }
        else { ok = false; remove(part.c_str()); }
        SDL_LockMutex(g_mx); g_rx = false; SDL_UnlockMutex(g_mx);
        std::string r = ok ? "OK\n" : "ERR nie odebrano całej paczki\n";
        send_all(c, r.data(), r.size());
        post(ok ? "Odebrano ze Studia: " + name + " (" + size_text(size) + ") – A = Graj" : "Przerwane odbieranie " + name, !ok);
        return false;
    }
    return false;
}

void log_flush() {
    if (g_logSock == BAD_SOCK) return;
    char b[256];
    if (wait_sock(g_logSock, false, 0) > 0 && recv(g_logSock, b, sizeof b, 0) <= 0) {   /* Studio się rozłączyło */
        CLOSE_SOCK(g_logSock); g_logSock = BAD_SOCK; return;
    }
    SDL_LockMutex(g_mx);
    std::string out; out.swap(g_logOut);
    SDL_UnlockMutex(g_mx);
    if (!out.empty() && !send_all(g_logSock, out.data(), out.size())) { CLOSE_SOCK(g_logSock); g_logSock = BAD_SOCK; }
}
int server_thread(void*) {
    while (!g_stop) {
        log_flush();
        if (wait_sock(g_listen, false, 50) <= 0) continue;
        sockaddr_in a; socklen_t_ al = sizeof a;
        sock_t c = accept(g_listen, (sockaddr*)&a, &al);
        if (c == BAD_SOCK) continue;
        if (!handle(c)) CLOSE_SOCK(c);
    }
    if (g_logSock != BAD_SOCK) { log_flush(); CLOSE_SOCK(g_logSock); g_logSock = BAD_SOCK; }
    return 0;
}

/* ---------- klient (Studio) ---------- */
sock_t connect_to(const std::string& ip, int timeoutMs, std::string* why) {
    if (!net_up()) { if (why) *why = "sieć"; return BAD_SOCK; }
    sockaddr_in a; memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_port = htons(PN_PORT);
    if (inet_pton(AF_INET, ip.c_str(), &a.sin_addr) != 1) { if (why) *why = "zły adres " + ip; return BAD_SOCK; }
    sock_t s = socket(AF_INET, SOCK_STREAM, 0);
    if (s == BAD_SOCK) { if (why) *why = "socket"; return BAD_SOCK; }
#ifdef _WIN32
    u_long nb = 1; ioctlsocket(s, FIONBIO, &nb);
#else
    fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
#endif
    connect(s, (sockaddr*)&a, sizeof a);
    bool ok = wait_sock(s, true, timeoutMs) > 0;
    if (ok) { int e = 0; socklen_t_ el = sizeof e; getsockopt(s, SOL_SOCKET, SO_ERROR, (char*)&e, &el); ok = e == 0; }
#ifdef _WIN32
    nb = 0; ioctlsocket(s, FIONBIO, &nb);
#else
    fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) & ~O_NONBLOCK);
#endif
    if (!ok) { CLOSE_SOCK(s); if (why) *why = "odtwarzacz nie odpowiada pod " + ip + ":" + std::to_string(PN_PORT); return BAD_SOCK; }
    return s;
}

} // namespace

bool pn_start(const std::string& gryDir) {
    if (g_th) return true;
    g_gry = gryDir;
    if (!net_up()) return false;
    g_listen = socket(AF_INET, SOCK_STREAM, 0);
    if (g_listen == BAD_SOCK) { net_down(); return false; }
    int one = 1;
    setsockopt(g_listen, SOL_SOCKET, SO_REUSEADDR, (const char*)&one, sizeof one);
    sockaddr_in a; memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_port = htons(PN_PORT);
#ifdef __SWITCH__
    a.sin_addr.s_addr = htonl(INADDR_ANY);
#else
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);     /* PC: tylko ten komputer (testy; bez okna zapory Windows) */
#endif
    if (bind(g_listen, (sockaddr*)&a, sizeof a) != 0 || listen(g_listen, 2) != 0) {
        CLOSE_SOCK(g_listen); g_listen = BAD_SOCK; net_down(); return false;
    }
#ifdef __SWITCH__
    in_addr ip; ip.s_addr = (in_addr_t)gethostid();
    g_addr = std::string(inet_ntoa(ip)) + ":" + std::to_string(PN_PORT);
#else
    g_addr = "127.0.0.1:" + std::to_string(PN_PORT);
#endif
    g_mx = SDL_CreateMutex();
    g_stop = false;
    g_th = SDL_CreateThread(server_thread, "odbior", nullptr);
    if (!g_th) { CLOSE_SOCK(g_listen); g_listen = BAD_SOCK; net_down(); g_addr.clear(); return false; }
    return true;
}

void pn_stop() {
    if (g_th) { g_stop = true; SDL_WaitThread(g_th, nullptr); g_th = nullptr; }
    if (g_listen != BAD_SOCK) { CLOSE_SOCK(g_listen); g_listen = BAD_SOCK; }
    if (g_mx) { SDL_DestroyMutex(g_mx); g_mx = nullptr; }
    g_addr.clear();
    net_down();
}

std::string pn_address() { return g_addr; }

void pn_log(const char* t) {
    if (!g_mx || !t) return;
    SDL_LockMutex(g_mx);
    g_hist += t;
    if (g_hist.size() > 48 * 1024) g_hist.erase(0, g_hist.size() - 32 * 1024);
    if (g_logSock != BAD_SOCK || g_logOut.size() < 256 * 1024) g_logOut += t;
    if (g_logOut.size() > 512 * 1024) g_logOut.erase(0, g_logOut.size() - 256 * 1024);
    SDL_UnlockMutex(g_mx);
}

bool pn_take_command(std::string* play, bool* stop) {
    if (!g_mx) return false;
    SDL_LockMutex(g_mx);
    bool any = !g_cmdPlay.empty() || g_cmdStop;
    *play = g_cmdPlay; *stop = g_cmdStop;
    g_cmdPlay.clear(); g_cmdStop = false;
    SDL_UnlockMutex(g_mx);
    return any;
}

bool pn_receiving(std::string* name, float* progress) {
    if (!g_mx) return false;
    SDL_LockMutex(g_mx);
    bool r = g_rx;
    if (name) *name = g_rxName;
    if (progress) *progress = g_rxProg;
    SDL_UnlockMutex(g_mx);
    return r;
}

bool pn_poll(std::string* msg, bool* err) {
    if (!g_mx) return false;
    SDL_LockMutex(g_mx);
    bool n = g_news;
    if (n) { *msg = g_msg; *err = g_msgErr; g_news = false; }
    SDL_UnlockMutex(g_mx);
    return n;
}

bool pn_ping(const std::string& ip, int timeoutMs) {
    sock_t s = connect_to(ip, timeoutMs, nullptr);
    if (s == BAD_SOCK) return false;
    std::string l;
    bool ok = send_all(s, "MSNX PING\n", 10) && recv_line(s, l) && l.compare(0, 2, "OK") == 0;
    CLOSE_SOCK(s);
    return ok;
}

bool pn_get_manifest(const std::string& ip, const std::string& name, std::string& out, bool* missing, std::string* why) {
    *missing = false;
    sock_t s = connect_to(ip, 3000, why);
    if (s == BAD_SOCK) return false;
    std::string q = "MSNX GET " + name + "\n", l;
    bool ok = send_all(s, q.data(), q.size()) && recv_line(s, l);
    if (ok && l == "NO") { *missing = true; ok = false; }
    else if (ok && l.compare(0, 3, "OK ") == 0) {
        out.resize((size_t)atoll(l.c_str() + 3));
        ok = recv_all(s, &out[0], out.size());
        if (!ok) *why = "przerwane czytanie spisu z konsoli";
    } else if (ok) { ok = false; *why = "dziwna odpowiedź konsoli: " + l; }
    else *why = "przerwane połączenie z konsolą";
    CLOSE_SOCK(s);
    return ok;
}

bool pn_put(const std::string& ip, const std::string& name, const std::string& zipPath, volatile float* progress, std::string* why) {
    FILE* f = fopen(zipPath.c_str(), "rb");
    if (!f) { *why = "nie czyta " + zipPath; return false; }
    fseek(f, 0, SEEK_END); long long size = ftell(f); fseek(f, 0, SEEK_SET);
    sock_t s = connect_to(ip, 3000, why);
    if (s == BAD_SOCK) { fclose(f); return false; }
    std::string q = "MSNX PUT " + name + " " + std::to_string(size) + "\n";
    bool ok = send_all(s, q.data(), q.size());
    static char buf[65536];
    long long done = 0;
    size_t n;
    while (ok && (n = fread(buf, 1, sizeof buf, f)) > 0) {
        ok = send_all(s, buf, n);
        done += (long long)n;
        if (progress) *progress = size ? (float)((double)done / size) : 1;
    }
    fclose(f);
    std::string l;
    if (ok) ok = recv_line(s, l) && l == "OK";
    if (!ok) *why = l.compare(0, 4, "ERR ") == 0 ? "konsola: " + l.substr(4) : "przerwane wysyłanie do odtwarzacza";
    CLOSE_SOCK(s);
    return ok;
}

namespace {
bool simple_cmd(const std::string& ip, const std::string& q, std::string* why) {
    sock_t s = connect_to(ip, 2000, why);
    if (s == BAD_SOCK) return false;
    std::string l;
    bool ok = send_all(s, q.data(), q.size()) && recv_line(s, l) && l == "OK";
    if (!ok) *why = l.compare(0, 4, "ERR ") == 0 ? "konsola: " + l.substr(4) : "konsola nie potwierdziła";
    CLOSE_SOCK(s);
    return ok;
}
}
bool pn_play(const std::string& ip, const std::string& name, std::string* why) { return simple_cmd(ip, "MSNX PLAY " + name + "\n", why); }
bool pn_stop_game(const std::string& ip, std::string* why) { return simple_cmd(ip, "MSNX STOP\n", why); }

bool pn_log_stream(const std::string& ip, volatile bool* stop, void (*onText)(const char* s, size_t n, void* u), void* u) {
    sock_t s = connect_to(ip, 1000, nullptr);
    if (s == BAD_SOCK) return false;
    std::string l;
    if (!send_all(s, "MSNX LOG\n", 9) || !recv_line(s, l) || l != "OK") { CLOSE_SOCK(s); return false; }
    onText(nullptr, 0, u);              /* połączono */
    char b[16384];
    while (!*stop) {
        int w = wait_sock(s, false, 200);
        if (w < 0) break;
        if (w == 0) continue;
        int k = recv(s, b, sizeof b, 0);
        if (k <= 0) break;
        onText(b, (size_t)k, u);
    }
    CLOSE_SOCK(s);
    return true;
}
