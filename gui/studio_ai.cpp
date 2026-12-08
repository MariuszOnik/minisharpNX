/* MiniSharpNX Studio - the AI assistant, see studio_ai.h. */
#include "studio_ai.h"
#include "studio_help.h"
#include "http.h"
#include "json_mini.h"
#include "touch.h"
#include <SDL.h>
#include "imgui.h"
#include <string>
#include <vector>
#include <cstdio>
#include <cstring>
#include <sys/stat.h>
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <zlib.h>
extern "C" {
#include "image.h"
}

namespace {

AiHost g_h;

/* ---------- the chat ---------- */
struct Seg { bool code = false; std::string text; int check = 0; std::string err; };   /* check: 0 none, 1 ok, 2 error */
struct Msg {
    int role = 0;                       /* 0 the user, 1 the model, 2 a note of Studio (not sent) */
    std::string shown, sent;            /* sent: what the model gets (the question with the code) */
    std::string sentShort;              /* the same without the attached code: for the older questions in the history */
    std::vector<Seg> segs;
};
std::vector<Msg> g_chat;
char g_q[4096];
bool g_withCode, g_scrollDown;          /* "dołącz mój kod": for one question, then off again */
int g_tokIn, g_tokOut;                  /* this conversation */
std::string g_system;                   /* the instructions: built once */

/* ---------- the request in its own thread ---------- */
struct Job {
    std::string url, body;
    std::string imgPath;                /* a picture is being made: where its PNG goes ("" = a chat answer) */
    std::string imgPrompt;
    bool magenta = false;               /* the picture has a magenta background to cut out */
    std::vector<std::string> headers;
    HttpResult res;
    volatile bool cancel = false;
    SDL_atomic_t done;
    SDL_Thread* th = nullptr;
    bool autoFix = false;               /* this is the automatic fix: no further one */
    Uint32 start = 0;
};
Job g_job;

const char* MODELS[] = { "gpt-5.4-mini", "gpt-5.4-nano", "gpt-5.5", "gpt-4.1-mini" };
const char* DEFAULT_MODEL = "gpt-5.4-mini";

std::string model() { std::string m = g_h.model ? g_h.model() : ""; return m.empty() ? DEFAULT_MODEL : m; }

std::string read_text(const std::string& path) {
    std::string s;
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return s;
    char b[4096]; size_t n;
    while ((n = fread(b, 1, sizeof b, f)) > 0) s.append(b, n);
    fclose(f);
    return s;
}
std::string doc(const char* name) {
    std::string d = g_h.docsDir.empty() ? "sdk/docs" : g_h.docsDir;
    if (d.back() != '/' && d.back() != ':') d += '/';
    return read_text(d + name);
}

const std::string& system_text() {
    if (!g_system.empty()) return g_system;
    g_system =
        "Jesteś pomocnikiem w MiniSharpNX Studio (edytor kodu na Nintendo Switch i PC). Użytkownik pisze programy w "
        "MiniSharp: to podzbiór C# (własny kompilator i maszyna wirtualna). Program poprawny w MiniSharp działa tak samo "
        "jak w .NET, ale MiniSharp ma tylko to, co opisują ściągi i lista klas poniżej. Nie używaj niczego spoza nich "
        "(np. async/await, wątków, refleksji, sieci), a gdy czegoś nie ma, powiedz to i zaproponuj obejście.\n"
        "Zasady odpowiedzi:\n"
        "- pisz po polsku, krótko i prosto, jak do ucznia;\n"
        "- kod zawsze w bloku ```cs; gdy piszesz albo poprawiasz program, podaj CAŁY plik gotowy do uruchomienia "
        "(klasa ze static void Main() albo gra ze static void Update() i static void Draw()), jeden blok, nie kawałki;\n"
        "- nie wymyślaj metod ani klas; używaj tylko tych z listy;\n"
        "- gra: Studio samo woła static void Update() i static void Draw() 60 razy na sekundę; NIGDY nie pisz własnej "
        "pętli gry (while (true) w Main zawiesza program), Main tylko przygotowuje grę albo go nie ma;\n"
        "- klas nie wolno zagnieżdżać (wewnątrz klasy może być tylko enum): każda klasa osobno na górnym poziomie pliku;\n"
        "- komentarze w kodzie po polsku, nazwy zmiennych mogą być polskie bez ogonków.\n\n"
        "=== Ściąga języka ===\n" + doc("28-sciaga-jezyka.md") +
        "\n\n=== Ściąga: grafika i przyciski ===\n" + doc("19-sciaga-grafika-i-przyciski.md") +
        "\n\n=== Świat izometryczny (moduł Iso: na początku pliku using Iso;) ===\n" + doc("30-swiat-izometryczny.md") +
        "\n\n=== Wbudowane klasy i ich metody (\"(using X;)\" = klasa modułu, wymaga using X; na początku pliku) ===\n" + api_text();
    return g_system;
}
/* a longer chapter only when the conversation is about it (the cost of every question stays small) */
std::string extra_docs(const std::string& talk) {
    std::string low;
    for (char c : talk) low += (char)tolower((unsigned char)c);
    std::string x;
    if (low.find("iso") != std::string::npos || low.find("sprajt") != std::string::npos || low.find("sprite") != std::string::npos)
        x += "\n\n=== Sprajty izometryczne, pudełka sortowania, iso.json ===\n" + doc("32-sprajty-iso.md");
    return x;
}

/* the answer cut into text and ```code blocks */
std::vector<Seg> split(const std::string& t) {
    std::vector<Seg> v;
    Seg cur;
    size_t i = 0;
    while (i < t.size()) {
        size_t e = t.find('\n', i);
        if (e == std::string::npos) e = t.size();
        std::string line = t.substr(i, e - i);
        size_t s = line.find_first_not_of(" \t");
        if (s != std::string::npos && line.compare(s, 3, "```") == 0) {
            while (!cur.text.empty() && cur.text.back() == '\n') cur.text.pop_back();
            if (!cur.text.empty() || cur.code) v.push_back(cur);
            bool wasCode = cur.code;
            cur = Seg();
            cur.code = !wasCode;
        } else cur.text += line + "\n";
        i = e + 1;
    }
    while (!cur.text.empty() && cur.text.back() == '\n') cur.text.pop_back();
    if (!cur.text.empty()) v.push_back(cur);
    return v;
}

bool is_program(const std::string& c) {
    return c.find("Main(") != std::string::npos || c.find("void Update(") != std::string::npos || c.find("void Draw(") != std::string::npos;
}

void note(const std::string& s) {
    Msg m; m.role = 2; m.shown = s; m.segs.push_back(Seg()); m.segs.back().text = s;
    g_chat.push_back(m); g_scrollDown = true;
}

int worker(void*) {
    http_request(g_job.url, g_job.headers, &g_job.body, g_job.res, 240, &g_job.cancel);
    SDL_AtomicSet(&g_job.done, 1);
    return 0;
}
bool busy() { return g_job.th != nullptr; }

std::string key_or_note() {
    std::string key = g_h.key ? g_h.key() : "";
    if (key.empty())
        note("Brak klucza. Zapisz klucz OpenAI (jedna linia) w pliku openai.key w folderze programów: " + g_h.appDir +
             (g_h.appDir.compare(0, 5, "sdmc:") == 0 ? " (na konsolę najłatwiej przez FTP)." : "."));
    return key;
}
void start(const std::string& url, const std::string& body, const std::string& key) {
    g_job.url = url;
    g_job.body = body;
    g_job.headers = { "Content-Type: application/json", "Authorization: Bearer " + key };
    g_job.res = HttpResult();
    g_job.cancel = false;
    g_job.start = SDL_GetTicks();
    SDL_AtomicSet(&g_job.done, 0);
    g_job.th = SDL_CreateThreadWithStackSize(worker, "ai", 512 * 1024, nullptr);
    if (!g_job.th) note(std::string("Nie udało się uruchomić wątku: ") + SDL_GetError());
    g_scrollDown = true;
}

/* sends the conversation (the last messages) with the instructions */
void send(bool autoFix) {
    std::string key = key_or_note();
    if (key.empty()) return;
    std::string m = model();
    std::string b = "{\"model\":" + json_quote(m) + ",";
    if (m.compare(0, 5, "gpt-5") == 0) b += "\"reasoning_effort\":\"low\",";      /* faster and cheaper; enough here */
    std::vector<const Msg*> hist;
    for (const Msg& x : g_chat) if (x.role != 2) hist.push_back(&x);
    size_t from = hist.size() > 10 ? hist.size() - 10 : 0;      /* the last 10: the cost stays small */
    std::string talk;
    for (size_t i = from; i < hist.size(); i++) talk += hist[i]->sent;
    b += "\"messages\":[{\"role\":\"system\",\"content\":" + json_quote(system_text() + extra_docs(talk)) + "}";
    /* the attached code goes once: only with the newest question that has it, the older ones without it */
    size_t withCode = hist.size();
    for (size_t i = from; i < hist.size(); i++) if (!hist[i]->role && !hist[i]->sentShort.empty()) withCode = i;
    for (size_t i = from; i < hist.size(); i++) {
        const std::string& c = !hist[i]->role && !hist[i]->sentShort.empty() && i != withCode ? hist[i]->sentShort : hist[i]->sent;
        b += std::string(",{\"role\":\"") + (hist[i]->role ? "assistant" : "user") + "\",\"content\":" + json_quote(c) + "}";
    }
    b += "]}";
    g_job.autoFix = autoFix;
    g_job.imgPath.clear();
    start("https://api.openai.com/v1/chat/completions", b, key);
}

/* a picture from a description: a PNG (1024 x 1024, transparent background) in the folder of the open file.
   magenta = the model without a transparent background: a flat #FF00FF one, cut out after the download (key_out) */
void image_send(const std::string& prompt, const std::string& path, bool magenta) {
    std::string key = key_or_note();
    if (key.empty()) return;
    std::string b;
    if (magenta)
        b = "{\"model\":\"gpt-image-2\",\"prompt\":" + json_quote(prompt + "\nTło: cały obraz poza obiektem wypełniony "
            "jednolitym, płaskim kolorem magenta #FF00FF (bez szachownicy, bez gradientu, bez cienia na tle). Obiekt nie "
            "zawiera koloru magenta.") + ",\"size\":\"1024x1024\",\"quality\":\"low\"}";
    else
        b = "{\"model\":\"gpt-image-2.6-flare\",\"prompt\":" + json_quote(prompt) +
            ",\"size\":\"1024x1024\",\"quality\":\"low\",\"background\":\"transparent\"}";
    g_job.autoFix = true;
    g_job.imgPath = path;
    g_job.imgPrompt = prompt;
    g_job.magenta = magenta;
    start("https://api.openai.com/v1/images/generations", b, key);
}
void image(const std::string& prompt) {
    if (busy() || prompt.empty()) return;
    std::string dir = g_h.folder ? g_h.folder() : g_h.appDir;
    std::string path;
    struct stat st;
    for (int i = 1; i < 1000; i++) {
        path = dir + "/obrazek" + std::to_string(i) + ".png";
        if (stat(path.c_str(), &st) != 0) break;
    }
    Msg u; u.role = 2; u.shown = "Obrazek: " + prompt;
    u.segs.push_back(Seg()); u.segs.back().text = u.shown;
    g_chat.push_back(u);
    image_send(prompt, path, false);
}

std::string base64_decode(const std::string& in) {
    std::string out;
    int val = 0, bits = -8;
    for (unsigned char c : in) {
        int d = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52
              : c == '+' ? 62 : c == '/' ? 63 : -1;
        if (d < 0) continue;
        val = (val << 6) | d; bits += 6;
        if (bits >= 0) { out += (char)((val >> bits) & 0xFF); bits -= 8; }
    }
    return out;
}

/* the magenta background -> transparent (the edges half-transparent, their pink tint taken away) */
void key_out(unsigned char* px, int n) {
    for (int i = 0; i < n; i++, px += 4) {
        int r = px[0], g = px[1], b = px[2];
        int m = std::min(r, b) - g;                     /* how magenta: 255 = pure #FF00FF */
        if (m >= 140) { px[0] = px[1] = px[2] = px[3] = 0; continue; }
        if (m > 60) {
            px[3] = (unsigned char)(255 * (140 - m) / 80);
            int k = (m - 60) * 255 / 80;                /* take the pink out of the edge */
            px[0] = (unsigned char)(r - (r - g) * k / 255 / 2);
            px[2] = (unsigned char)(b - (b - g) * k / 255);
        }
    }
}

/* RGBA -> a PNG file (zlib) */
bool png_write(const std::string& path, const unsigned char* px, int w, int h) {
    std::vector<unsigned char> raw((size_t)(w * 4 + 1) * h);
    for (int y = 0; y < h; y++) { raw[(size_t)y * (w * 4 + 1)] = 0; memcpy(&raw[(size_t)y * (w * 4 + 1) + 1], px + (size_t)y * w * 4, (size_t)w * 4); }
    uLongf zn = compressBound((uLong)raw.size());
    std::vector<unsigned char> z(zn);
    if (compress2(z.data(), &zn, raw.data(), (uLong)raw.size(), 6) != Z_OK) return false;
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return false;
    auto be = [](unsigned char* p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = (unsigned char)v; };
    auto chunk = [&](const char* type, const unsigned char* data, uint32_t len) {
        unsigned char hd[8]; be(hd, len); memcpy(hd + 4, type, 4);
        fwrite(hd, 1, 8, f);
        if (len) fwrite(data, 1, len, f);
        uLong c = crc32(0, (const Bytef*)type, 4);
        if (len) c = crc32(c, data, len);
        unsigned char cb[4]; be(cb, (uint32_t)c); fwrite(cb, 1, 4, f);
    };
    static const unsigned char sig[8] = { 137, 'P', 'N', 'G', 13, 10, 26, 10 };
    fwrite(sig, 1, 8, f);
    unsigned char ihdr[13]; be(ihdr, w); be(ihdr + 4, h);
    ihdr[8] = 8; ihdr[9] = 6; ihdr[10] = ihdr[11] = ihdr[12] = 0;   /* 8 bits, RGBA */
    chunk("IHDR", ihdr, 13);
    chunk("IDAT", z.data(), (uint32_t)zn);
    chunk("IEND", nullptr, 0);
    bool ok = !ferror(f);
    fclose(f);
    return ok;
}

void ask(const std::string& question, bool withCode) {
    if (busy() || question.empty()) return;
    Msg u; u.role = 0; u.shown = question; u.sent = question;
    std::string code = withCode && g_h.code ? g_h.code() : "";
    if (!code.empty()) {
        std::string name = g_h.fileName ? g_h.fileName() : "";
        u.sentShort = u.sent + "\n\n(dołączyłem wtedy plik " + name + ")";
        u.sent += "\n\nMój kod (plik " + name + "):\n```cs\n" + code + "\n```";
        u.shown += "\n[+ kod: " + name + "]";
    }
    u.segs.push_back(Seg()); u.segs.back().text = u.shown;
    g_chat.push_back(u);
    send(false);
}

/* the answer arrived (the main thread) */
void finished() {
    SDL_WaitThread(g_job.th, nullptr);
    g_job.th = nullptr;
    HttpResult& r = g_job.res;
    if (g_job.cancel) { note("(zatrzymano)"); return; }
    JVal j;
    bool ok = json_parse(r.body, j);
    if (r.status != 200) {
        std::string msg = ok && j.get("error") ? j.get("error")->str("message") : "";
        if (r.status == 400 && !g_job.imgPath.empty() && !g_job.magenta && msg.find("ransparent") != std::string::npos) {
            std::string p = g_job.imgPath, q = g_job.imgPrompt;   /* the model refused the transparent background */
            image_send(q, p, true);
            return;
        }
        if (!r.status) note("Brak połączenia: " + r.error + " (Wi-Fi włączone?)");
        else if (r.status == 401) note("Klucz nie pasuje (HTTP 401). Sprawdź plik openai.key.");
        else if (ok && j.get("error") && j.get("error")->str("code") == "insufficient_quota")
            note("Skończyły się pieniądze na koncie OpenAI. Doładuj je na platform.openai.com (Billing), potem pytaj dalej.");
        else if (r.status == 429) note("Za dużo pytań naraz - odczekaj chwilę (HTTP 429). " + msg);
        else note("Błąd HTTP " + std::to_string(r.status) + ": " + msg);
        return;
    }
    if (!g_job.imgPath.empty()) {       /* a picture */
        const JVal* d = ok ? j.get("data") : nullptr;
        std::string png = d && !d->a.empty() ? base64_decode(d->a[0].str("b64_json")) : "";
        if (png.empty()) { note("Dziwna odpowiedź serwera (brak obrazka)."); return; }
        FILE* f = fopen(g_job.imgPath.c_str(), "wb");
        if (!f) { note("Nie da się zapisać " + g_job.imgPath); return; }
        fwrite(png.data(), 1, png.size(), f);
        fclose(f);
        bool cut = !g_job.magenta;                   /* the model made the background transparent itself */
        if (g_job.magenta) {                         /* else the magenta background cut out here */
            int w, h; const char* why = nullptr;
            unsigned char* px = image_load_file(g_job.imgPath.c_str(), &w, &h, &why);
            if (px) { key_out(px, w * h); cut = png_write(g_job.imgPath, px, w, h); image_free_pixels(px); }
        }
        struct stat st;
        long kb = stat(g_job.imgPath.c_str(), &st) == 0 ? (long)st.st_size / 1024 : 0;
        note("Zapisano obrazek: " + g_job.imgPath + " (" + std::to_string(kb) + " KB" +
             (cut ? ", tło przezroczyste)" : ", tło zostało)"));
        if (g_h.refresh) g_h.refresh();
        return;
    }
    const JVal* ch = ok ? j.get("choices") : nullptr;
    const JVal* msgv = ch && !ch->a.empty() ? ch->a[0].get("message") : nullptr;
    if (!msgv) { note("Dziwna odpowiedź serwera."); return; }
    if (const JVal* u = j.get("usage")) { g_tokIn += (int)u->num("prompt_tokens", 0); g_tokOut += (int)u->num("completion_tokens", 0); }
    Msg a; a.role = 1; a.sent = a.shown = msgv->str("content");
    a.segs = split(a.shown);
    /* the code of a whole program: does it compile in MiniSharp? */
    std::string firstErr;
    for (Seg& s : a.segs)
        if (s.code && is_program(s.text) && g_h.compile) {
            std::string err;
            s.check = g_h.compile(s.text, err) ? 1 : 2;
            s.err = err;
            if (s.check == 2 && firstErr.empty()) firstErr = err;
        }
    g_chat.push_back(a);
    g_scrollDown = true;
    if (!firstErr.empty() && !g_job.autoFix) {     /* one automatic fix */
        Msg u; u.role = 0;
        u.sent = "Ten kod nie kompiluje się w MiniSharp: " + firstErr + "\nPopraw go i podaj cały plik jeszcze raz.";
        u.shown = "(automatycznie) Kod się nie kompiluje: " + firstErr;
        u.segs.push_back(Seg()); u.segs.back().text = u.shown;
        g_chat.push_back(u);
        send(true);
    }
}

/* ---------- saving an answer's code as a new file ---------- */
char g_saveName[128];
std::string g_saveCode;
bool g_saving, g_focusName;             /* the "Zapisz jako" row is shown / its field gets the focus once */
bool g_qActive, g_nameActive;           /* an ImGui field is being typed in (last frame): the keyboard goes there */

bool save_as() {
    std::string n = g_saveName;
    while (!n.empty() && n.back() == ' ') n.pop_back();
    if (n.empty() || n.find_first_of("/\\:") != std::string::npos) { note("Zła nazwa pliku."); return false; }
    if (n.find('.') == std::string::npos) n += ".cs";
    std::string path = g_h.appDir + "/" + n;
    struct stat st;
    if (stat(path.c_str(), &st) == 0) { note("Plik " + n + " już jest - wybierz inną nazwę."); return false; }
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) { note("Nie da się zapisać " + path); return false; }
    fwrite(g_saveCode.data(), 1, g_saveCode.size(), f);
    fclose(f);
    note("Zapisano " + n + ".");
    if (g_h.opened) g_h.opened(path);
    return true;
}

void text_block(const std::string& s, ImVec4 col) {
    ImGui::PushStyleColor(ImGuiCol_Text, col);
    ImGui::PushTextWrapPos(0);
    ImGui::TextUnformatted(s.c_str(), s.c_str() + s.size());
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
}

bool g_codeHover, g_selecting;         /* a finger / the mouse is selecting in a code field: the chat does not scroll */

/* the code: a read-only text field, so a part of it can be selected (drag) and copied */
void code_block(Seg& s, int id) {
    ImGui::PushID(id);
    int lines = 1;
    for (char c : s.text) lines += c == '\n';
    const ImGuiStyle& st = ImGui::GetStyle();
    float h = std::min(lines, 40) * ImGui::GetTextLineHeight() + st.FramePadding.y * 2 + st.ScrollbarSize;
    ImGuiID fid = ImGui::GetID("##kod");
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.08f, 0.09f, 0.12f, 1));
    ImGui::InputTextMultiline("##kod", &s.text[0], s.text.size() + 1, ImVec2(-1, h),
                              ImGuiInputTextFlags_ReadOnly);
    ImGui::PopStyleColor();
    if (ImGui::IsItemHovered()) g_codeHover = true;
    if (s.check == 1) ImGui::TextColored(ImVec4(0.4f, 0.9f, 0.4f, 1), "kompiluje się w MiniSharp");
    else if (s.check == 2) text_block("nie kompiluje się: " + s.err, ImVec4(1, 0.45f, 0.4f, 1));
    if (ImGui::Button("Wstaw w kursor") && g_h.insert) g_h.insert(s.text);
    ImGui::SameLine();
    if (ImGui::Button("Zastąp plik") && g_h.replaceAll) g_h.replaceAll(s.text);
    ImGui::SameLine();
    if (ImGui::Button("Kopiuj")) {      /* the selected part, or everything */
        ImGuiInputTextState* ts = ImGui::GetInputTextState(fid);
        if (ts && ts->HasSelection()) {
            int a = std::max(0, std::min(ts->GetSelectionStart(), (int)s.text.size()));
            int b = std::max(a, std::min(ts->GetSelectionEnd(), (int)s.text.size()));
            ImGui::SetClipboardText(s.text.substr(a, b - a).c_str());
        } else ImGui::SetClipboardText(s.text.c_str());
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("zaznaczony kawałek (przeciągnij po kodzie), bez zaznaczenia cały kod");
    ImGui::SameLine();
    if (ImGui::Button("Zapisz jako...")) { g_saveCode = s.text; g_saveName[0] = 0; g_saving = g_focusName = true; }
    ImGui::PopID();
}

} // namespace

void ai_init(const AiHost& host) { g_h = host; SDL_AtomicSet(&g_job.done, 0); }

void ai_demo() {
    Msg u; u.role = 0; u.shown = u.sent = "Jak narysować kółko?";
    u.segs.push_back(Seg()); u.segs.back().text = u.shown;
    g_chat.push_back(u);
    Msg a; a.role = 1;
    a.shown = a.sent = "Użyj Gfx.Circle w Draw:\n```cs\nclass Gra\n{\n    static void Draw()\n    {\n        Gfx.Clear(Color.DarkBlue);\n"
                       "        Gfx.Circle(200, 120, 30, Color.Yellow);\n    }\n}\n```\nPierwsze dwie liczby to środek, trzecia to promień.";
    a.segs = split(a.shown);
    for (Seg& s : a.segs) if (s.code && g_h.compile) { std::string e; s.check = g_h.compile(s.text, e) ? 1 : 2; s.err = e; }
    g_chat.push_back(a);
}

void ai_type(int kind, const char* text) {
    /* straight into the buffer: an ImGui field still being edited would overwrite it, so it lets go first */
    if (g_qActive || g_nameActive) { ImGui::ClearActiveID(); g_qActive = g_nameActive = false; }
    char* buf = g_saving ? g_saveName : g_q;
    size_t cap = g_saving ? sizeof g_saveName : sizeof g_q, n = strlen(buf);
    if (kind == AI_KEY_TEXT && text) { if (n + strlen(text) < cap) strcat(buf, text); }
    else if (kind == AI_KEY_BACKSPACE && n) { do n--; while (n && ((unsigned char)buf[n] & 0xC0) == 0x80); buf[n] = 0; }
    else if (kind == AI_KEY_ENTER) {
        if (g_saving) { if (save_as()) g_saving = false; }
        else if (n + 1 < cap) strcat(buf, "\n");
    }
}

void ai_fix_error() {
    std::string tail = g_h.consoleTail ? g_h.consoleTail() : "";
    std::string q = "Mój program nie działa jak trzeba. Koniec konsoli:\n```\n" + tail +
                    "\n```\nWyjaśnij krótko, co jest źle, i podaj poprawiony cały plik.";
    ask(q, true);
}

int ai_test(const std::string& question) {
    printf("instrukcje dla modelu: %d znakow, model %s\n", (int)system_text().size(), model().c_str());
    ask(question, false);
    while (g_job.th) {
        while (!SDL_AtomicGet(&g_job.done)) SDL_Delay(50);
        finished();
    }
    int bad = 1;
    for (const Msg& m : g_chat) {
        printf("%s\n", m.role == 0 ? "--- Ty:" : m.role == 1 ? "--- AI:" : "--- Studio:");
        for (const Seg& s : m.segs) {
            printf("%s%s%s\n", s.code ? "```cs\n" : "", s.text.c_str(), s.code ? "\n```" : "");
            if (s.check == 1) { printf("[kompiluje sie]\n"); bad = 0; }
            if (s.check == 2) printf("[nie kompiluje sie: %s]\n", s.err.c_str());
        }
    }
    printf("tokeny: %d wyslane, %d odebrane\n", g_tokIn, g_tokOut);
    return bad;
}

int ai_image_test(const std::string& prompt) {
    image(prompt);
    while (g_job.th) {
        while (!SDL_AtomicGet(&g_job.done)) SDL_Delay(50);
        finished();
    }
    for (const Msg& m : g_chat) printf("%s\n", m.shown.c_str());
    return g_chat.empty() || g_chat.back().shown.compare(0, 8, "Zapisano") != 0;
}

void ai_shutdown() {
    if (!g_job.th) return;
    g_job.cancel = true;
    SDL_WaitThread(g_job.th, nullptr);
    g_job.th = nullptr;
}

bool ai_ui(int (*askText)(const char* header, char* out, int cap)) {
    if (g_job.th && SDL_AtomicGet(&g_job.done)) finished();
    bool open = true;
    float fs = ImGui::GetFontSize();
    if (ImGui::Button("Zamknij")) open = false;
    ImGui::SameLine();
    std::string cur = model();
    ImGui::SetNextItemWidth(fs * 9);
    if (ImGui::BeginCombo("##model", cur.c_str())) {
        for (const char* m : MODELS)
            if (ImGui::Selectable(m, cur == m, 0, ImVec2(0, fs * 1.7f)) && g_h.setModel) g_h.setModel(m);
        ImGui::EndCombo();
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("model: mini = tani i szybki, nano = najtańszy, 5.5 = mądrzejszy i droższy");
    ImGui::SameLine();
    if (ImGui::Button("Nowa rozmowa") && !busy()) { g_chat.clear(); g_tokIn = g_tokOut = 0; }
    ImGui::SameLine();
    ImGui::TextDisabled("tokeny: %d wysłane, %d odebrane", g_tokIn, g_tokOut);

    ImVec2 avail = ImGui::GetContentRegionAvail();
    float rowH = ImGui::GetFrameHeightWithSpacing();
    /* typing on the on-screen keyboard: compact (the question 2 lines, the buttons in one row), the chat keeps room */
    bool compact = g_h.keyboardShown && g_h.keyboardShown();
    float inH = compact ? rowH * 3 : rowH * 5 + ImGui::GetStyle().ItemSpacing.y;   /* else 4 buttons beside the question */
    if (g_saving) inH += rowH;
    ImGui::BeginChild("czat", ImVec2(0, avail.y - inH), ImGuiChildFlags_Borders);
    /* a drag that starts on a code field selects in it; anywhere else it scrolls the chat */
    if (ImGui::IsMouseClicked(0)) g_selecting = g_codeHover;
    if (!ImGui::IsMouseDown(0) && !ImGui::IsMouseReleased(0)) g_selecting = false;
    g_codeHover = false;
    if (!g_selecting) touch_scroll();
    if (g_chat.empty())
        text_block("Zadaj pytanie o MiniSharp albo poproś o program, np. \"napisz grę, w której łapię spadające gwiazdki\". "
                   "Z zaznaczonym \"dołącz mój kod\" model widzi otwarty plik. Kod z odpowiedzi od razu sprawdzam kompilatorem. "
                   "Klucz: plik openai.key w folderze programów.", ImGui::GetStyle().Colors[ImGuiCol_TextDisabled]);
    int id = 0;
    for (Msg& m : g_chat) {
        if (m.role == 0) ImGui::TextColored(ImVec4(0.5f, 0.75f, 1, 1), "Ty:");
        else if (m.role == 1) ImGui::TextColored(ImVec4(1, 0.8f, 0.4f, 1), "AI:");
        for (Seg& s : m.segs) {
            if (s.code) code_block(s, id++);
            else text_block(s.text, m.role == 2 ? ImVec4(1, 0.6f, 0.5f, 1) : ImGui::GetStyle().Colors[ImGuiCol_Text]);
        }
        ImGui::Separator();
    }
    if (busy()) ImGui::TextDisabled("czekam na odpowiedź... %u s", (SDL_GetTicks() - g_job.start) / 1000);
    if (g_scrollDown) { ImGui::SetScrollHereY(1); g_scrollDown = false; }
    ImGui::EndChild();

    /* saving an answer's code: a row, not a popup (a popup would close at the first tap on the on-screen keyboard) */
    if (g_saving) {
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("Nazwa nowego pliku:");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(fs * 12);
        if (g_focusName) { ImGui::SetKeyboardFocusHere(); g_focusName = false; }
        bool enter = ImGui::InputText("##n", g_saveName, sizeof g_saveName, ImGuiInputTextFlags_EnterReturnsTrue);
        g_nameActive = ImGui::IsItemActive();
        ImGui::SameLine();
        if ((ImGui::Button("Zapisz") || enter) && save_as()) g_saving = false;
        ImGui::SameLine();
        if (ImGui::Button("Anuluj")) g_saving = false;
    }
    /* the question */
    float sp = ImGui::GetStyle().ItemSpacing.x;
    float btnW = compact ? 0 : fs * 8;             /* compact: the buttons as wide as their labels, in a row */
    bool sendNow = false;
    ImGui::InputTextMultiline("##q", g_q, sizeof g_q, compact ? ImVec2(-1, rowH * 2 - ImGui::GetStyle().ItemSpacing.y)
                                                             : ImVec2(-btnW - sp, rowH * 4 - ImGui::GetStyle().ItemSpacing.y));
    g_qActive = ImGui::IsItemActive();
    if (ImGui::IsItemFocused() && ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Enter)) sendNow = true;
    auto next = [&] { if (compact) ImGui::SameLine(); };
    if (!compact) { ImGui::SameLine(); ImGui::BeginGroup(); }
    if (busy()) { if (ImGui::Button("Stop", ImVec2(btnW, 0))) g_job.cancel = true; }
    else if (ImGui::Button("Wyślij", ImVec2(btnW, 0))) sendNow = true;
    next();
    if (g_h.keyboard && ImGui::Button(compact ? "Schowaj klaw." : "Klawiatura", ImVec2(btnW, 0)))
        g_h.keyboard();                 /* the Studio's on-screen keyboard: it types into the question (ai_type) */
    next();
    if (ImGui::Button("Napraw błąd", ImVec2(btnW, 0)) && !busy()) ai_fix_error();
    next();
    if (ImGui::Button("Obrazek", ImVec2(btnW, 0)) && !busy() && g_q[0]) { image(g_q); g_q[0] = 0; }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("rysuje obrazek z opisu w polu (PNG 1024 x 1024 w folderze pliku)");
    if (!compact) ImGui::EndGroup();
    else ImGui::SameLine();
    std::string fname = g_h.fileName ? g_h.fileName() : "";
    std::string label = fname.empty() ? "dołącz mój kod (brak pliku)" : compact ? "dołącz " + fname : "dołącz mój kod do tego pytania: " + fname;
    ImGui::Checkbox(label.c_str(), &g_withCode);
    if (sendNow && !busy() && g_q[0]) { ask(g_q, g_withCode); g_q[0] = 0; g_withCode = false; }

    (void)askText;                      /* the system keyboard is not used here: the Studio's own one types */
    return open;
}
