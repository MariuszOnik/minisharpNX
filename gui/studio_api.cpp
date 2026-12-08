/* MiniSharpNX Studio - Help: the list of built-in classes and their methods (studio_help.h), and the keywords.
 * Built when it is first shown from what is really registered, so it never goes out of date: the native functions
 * (ms_native_at), the constants (ms_const_at), the C# classes of the library (indexed with codeindex) and the
 * modules (using X;). Only the one-line descriptions of the classes and the keywords are written here by hand. */
#include "studio_help.h"
#include "touch.h"
#include "imgui.h"
#include <map>
#include <set>
#include <vector>
#include <string>
#include <algorithm>
#include <cstring>
extern "C" {
#include "ms.h"
#include "codeindex.h"
}

namespace {

struct ApiClass {
    std::string name, module;               /* module: "" or the name for 'using X;' */
    std::vector<std::string> members;       /* "double Sin(double)" */
    std::set<std::string> seen;
};
std::vector<ApiClass> g_api;
bool g_built;
int g_sel = 0;
bool g_scrollTop;

const char* type_name(int t) {
    switch (t) {
    case T_VOID: return "void"; case T_INT: return "int"; case T_FLOAT: return "float"; case T_BOOL: return "bool";
    case T_STRING: return "string"; case T_NULL: return "null"; case T_CLASS: return "object"; case T_ARRAY: return "T[]";
    case T_ANY: return "object"; case T_CHAR: return "char"; case T_LIST: return "List<T>"; case T_STRARR: return "string[]";
    case T_CORO: return "IEnumerator"; case T_DICT: return "Dictionary<K,V>"; case T_KVP: return "KeyValuePair<K,V>";
    case T_FUNC: return "Func<...>"; case T_ENUM: return "enum"; case T_STRUCT: return "struct"; case T_OBJECT: return "object";
    case T_BYTE: return "byte"; case T_BYTEARR: return "byte[]"; case T_SBYTE: return "sbyte"; case T_SHORT: return "short";
    case T_USHORT: return "ushort"; case T_SEQ: return "IEnumerable<T>"; case T_ITER: return "IEnumerator<T>";
    case T_LONG: return "long"; case T_DOUBLE: return "double";
    }
    return "?";
}

/* one line about each system (the class list shows it under the name) */
const std::map<std::string, const char*> DESC = {
    {"Console", "Tekst na ekranie i z klawiatury: WriteLine pisze linie, ReadLine czeka na odpowiedz gracza."},
    {"Math", "Matematyka na double: pierwiastki, potegi, sinusy, zaokraglanie, Min/Max, Abs, PI."},
    {"Mathf", "Matematyka na float (jak w Unity): Sin, Lerp, Clamp - wygodna w grach."},
    {"Random", "Liczby losowe: new Random(), potem Next(od, do) albo NextDouble()."},
    {"File", "Pliki na karcie: ReadAllText / WriteAllText, Exists, Delete, Copy, Move."},
    {"Directory", "Foldery: tworzenie, lista plikow (GetFiles), usuwanie, przenoszenie."},
    {"Path", "Sklejanie i rozbieranie sciezek: Combine, GetFileName, GetExtension."},
    {"string", "Napisy. Statyczne: string.Join, string.IsNullOrEmpty. Metody napisu (s.X): ToUpper, Split, Replace, Contains..."},
    {"char", "Pojedyncze znaki: char.IsDigit, char.IsLetter, char.ToUpper."},
    {"int", "Liczby calkowite: int.Parse, int.TryParse, int.MaxValue."},
    {"float", "Liczby z przecinkiem (pojedyncza precyzja): float.Parse, float.TryParse."},
    {"double", "Liczby z przecinkiem (podwojna precyzja): double.Parse, double.TryParse."},
    {"long", "Duze liczby calkowite (64 bity)."},
    {"bool", "Prawda / falsz: bool.Parse."},
    {"Gfx", "Grafika gry: rysowanie prostokatow, kol, linii, tekstu i obrazkow w Draw()."},
    {"Color", "Kolory do Gfx: gotowe nazwy (Color.Red) albo Color.Rgb(r, g, b)."},
    {"Btn", "Nazwy przyciskow pada do Input: Btn.A, Btn.Left..."},
    {"Input", "Pad i dotyk w grze: Input.Held(Btn.A), Input.Pressed(...), pozycja dotyku."},
    {"Time", "Czas gry: Time.Delta (sekundy od poprzedniej klatki), czas od startu."},
    {"Screen", "Rozmiar ekranu gry."},
    {"Layout", "Pomoc w ukladaniu przyciskow i napisow na ekranie."},
    {"CultureInfo", "Jezyk i format liczb / dat (np. przecinek czy kropka), sortowanie napisow."},
    {"Array", "Tablice: dlugosc tab.Length, Array.Copy kopiuje kawalek tablicy. Sortowanie: LINQ (OrderBy) albo List.Sort."},
    {"List", "Lista, ktora rosnie: Add, Remove, Count, Contains, Sort, indeks [i]."},
    {"Dictionary", "Slownik klucz -> wartosc: d[klucz] = x, ContainsKey, TryGetValue, Keys, Values."},
    {"Queue", "Kolejka: Enqueue dodaje na koniec, Dequeue zdejmuje z poczatku (pierwszy przyszedl, pierwszy wychodzi)."},
    {"Stack", "Stos: Push kladzie na wierzch, Pop zdejmuje z wierzchu (ostatni polozony wychodzi pierwszy)."},
    {"HashSet", "Zbior bez powtorzen: Add, Contains, Remove - szybkie sprawdzanie, czy cos juz jest."},
    {"Vector2", "Wektor 2D (x, y): pozycje i predkosci w grze, dlugosc, normalizacja, odleglosc."},
    {"Vector3", "Wektor 3D (x, y, z)."},
    {"StringBuilder", "Skladanie dlugiego napisu kawalek po kawalku (Append), na koniec ToString()."},
    {"JsonSerializer", "Zapis obiektu do JSON (Serialize) i odczyt z powrotem (Deserialize<T>) - np. stan gry. Rozdzial 29."},
    {"JsonSerializerOptions", "Opcje JSON: wciecia (WriteIndented), nazwy pol, enumy jako tekst."},
    {"Enumerable", "LINQ: Where, Select, OrderBy, Sum, Count, First... na listach i tablicach. Rozdzial 24."},
    {"Encoding", "Zamiana tekstu na bajty i z powrotem (UTF-8)."},
    {"Exception", "Blad, ktory mozna zlapac w try / catch; Message = opis."},
    {"Stream", "Strumien bajtow: czytanie i pisanie po kawalku (plik, pamiec)."},
    {"FileStream", "Strumien pliku: otwarcie pliku do czytania lub pisania po bajtach."},
    {"MemoryStream", "Strumien w pamieci (bez pliku)."},
    {"BinaryReader", "Czytanie liczb i napisow z bajtow (formaty plikow, np. obrazki z gier)."},
    {"BinaryWriter", "Zapisywanie liczb i napisow jako bajty."},
    {"StreamReader", "Czytanie pliku tekstowego linia po linii (ReadLine)."},
    {"StreamWriter", "Pisanie pliku tekstowego linia po linii (WriteLine)."},
    {"Png", "Odczyt i zapis obrazkow PNG."},
    {"TextGrid", "Siatka znakow na ekranie (gry tekstowe, mapy z liter)."},
    {"ConsoleColor", "Kolory tekstu w konsoli: Console.ForegroundColor = ConsoleColor.Green."},
};

/* classes whose members the compiler knows itself (not in the tables): written here */
const std::map<std::string, std::vector<std::string>> BUILTIN = {
    {"List", {"List<T>()", "void Add(T item)", "void AddRange(IEnumerable<T> items)", "bool Remove(T item)", "void RemoveAt(int index)",
              "void Insert(int index, T item)", "void Clear()", "bool Contains(T item)", "int IndexOf(T item)", "int Count",
              "T this[int index]", "void Sort()", "void Sort(Comparison<T> cmp)", "void Reverse()",
              "T Find(Predicate<T> p)", "T FindLast(Predicate<T> p)", "List<T> FindAll(Predicate<T> p)",
              "int FindIndex(Predicate<T> p)", "int FindLastIndex(Predicate<T> p)", "bool Exists(Predicate<T> p)",
              "bool TrueForAll(Predicate<T> p)", "int RemoveAll(Predicate<T> p)", "void ForEach(Action<T> a)"}},
    {"Array", {"int Length", "int GetLength(int wymiar)", "T this[int index]"}},
    {"Dictionary", {"Dictionary<K,V>()", "void Add(K key, V value)", "V this[K key]", "bool ContainsKey(K key)",
                    "bool TryGetValue(K key, out V value)", "bool Remove(K key)", "void Clear()", "int Count",
                    "Keys", "Values", "bool ContainsValue(V value)"}},
};

const char* SKIP[] = { "App", "Help", "Programs", "Tests", "Back", "Copy", "Save", "Quit", "Terminal", "IsoSort" };

ApiClass& cls(const std::string& name) {
    for (ApiClass& c : g_api) if (c.name == name) return c;
    g_api.push_back(ApiClass());
    g_api.back().name = name;
    return g_api.back();
}
void add(const std::string& c, const std::string& sig) {
    ApiClass& k = cls(c);
    if (k.seen.insert(sig).second) k.members.push_back(sig);
}

void build() {
    g_api.clear();
    std::map<std::string, std::string> modOf;          /* class -> module */
    for (int i = 0; i < ms_module_count(); i++) {
        const MsModule* m = ms_module_at(i);
        for (int j = 0; j < m->nnatives; j++) modOf[m->natives[j].cls] = m->name;
        for (int j = 0; j < m->nconsts; j++) modOf[m->consts[j].cls] = m->name;
    }
    for (int i = 0; i < ms_native_count(); i++) {
        const NativeDef* d = ms_native_at(i);
        bool inst = d->cls[0] == '.';                  /* ".string": a method of a value, s.ToUpper() */
        std::string c = inst ? d->cls + 1 : d->cls;
        if (c.compare(0, 2, "__") == 0 || !strncmp(d->name, "__", 2)) continue;
        std::string sig = std::string(type_name(d->ret)) + " " + (inst ? "x." : "") + d->name + "(";
        for (int p = inst ? 1 : 0; p < d->np; p++) { if (p > (inst ? 1 : 0)) sig += ", "; sig += type_name(d->params[p]); }
        add(c, sig + ")");
    }
    for (int i = 0; i < ms_const_count(); i++) {
        const ConstDef* d = ms_const_at(i);
        if (d->cls[0] == '_' || d->name[0] == '_') continue;
        add(d->cls, std::string(d->isFloat == 1 ? "float " : d->isFloat == 2 ? "double " : d->isFloat == 3 ? "long " : "int ") + d->name);
    }
    {   /* the C# classes of the library: members with parameter names */
        CodeIndex ci; memset(&ci, 0, sizeof ci);
        ci_build(&ci, nullptr, 0);
        for (int i = 0; i < ci.nclasses; i++) {
            const CIClass& k = ci.cls[i];
            if (k.name[0] == '_') continue;
            cls(k.name);
            for (int j = 0; j < ci.n; j++) {
                const CIMember& m = ci.m[j];
                if (strcmp(m.cls, k.name) || m.access != CI_PUBLIC || m.name[0] == '_') continue;
                add(k.name, m.sig);
            }
        }
        ci_free(&ci);
    }
    for (const auto& b : BUILTIN) for (const std::string& s : b.second) add(b.first, s);
    for (const char* s : SKIP) g_api.erase(std::remove_if(g_api.begin(), g_api.end(), [&](const ApiClass& c) { return c.name == s; }), g_api.end());
    for (ApiClass& c : g_api) { auto it = modOf.find(c.name); if (it != modOf.end()) c.module = it->second; }
    /* the described systems first (in the order above would be arbitrary): alphabetically, the rest after them */
    std::sort(g_api.begin(), g_api.end(), [](const ApiClass& a, const ApiClass& b) {
        bool da = DESC.count(a.name) > 0, db = DESC.count(b.name) > 0;
        if (da != db) return da;
        return a.name < b.name;
    });
    g_built = true;
}

struct Keyword { const char* kw; const char* desc; };
const Keyword KEYWORDS[] = {
    {"int, float, double, long", "liczby: calkowite, z przecinkiem (float krotszy, double dokladniejszy), duze calkowite"},
    {"bool, char, string", "prawda/falsz, jeden znak 'a', napis \"abc\""},
    {"var", "typ zgadnie kompilator z prawej strony: var x = 5; to int x = 5;"},
    {"if / else", "jesli warunek prawdziwy - zrob to, inaczej tamto"},
    {"switch / case", "wybor jednej z wielu drog wedlug wartosci; break konczy przypadek"},
    {"for", "petla z licznikiem: for (int i = 0; i < 10; i++)"},
    {"foreach / in", "po kolei kazdy element listy lub tablicy: foreach (var w in wrogowie)"},
    {"while / do", "powtarzaj, dopoki warunek jest prawdziwy (do: najpierw raz zrob, potem sprawdz)"},
    {"break / continue", "wyjdz z petli / przejdz od razu do nastepnego obrotu"},
    {"return", "zakoncz metode (i oddaj wynik)"},
    {"class", "przepis na obiekty: pola (dane) i metody (co umie)"},
    {"struct", "maly typ wartosciowy - kopiuje sie przy przypisaniu (np. punkt)"},
    {"enum", "lista nazwanych wartosci: enum Stan { Menu, Gra, Koniec }"},
    {"new", "tworzy obiekt: new Wrog()"},
    {"static", "nalezy do klasy, nie do obiektu (Main, licznik wspolny dla wszystkich)"},
    {"public / private / protected", "kto widzi pole lub metode: wszyscy / tylko ta klasa / ta klasa i dziedziczace"},
    {"void", "metoda nic nie zwraca"},
    {"this", "ten obiekt, w ktorym jestesmy"},
    {"base", "klasa nadrzedna: base.Draw() wywoluje wersje rodzica"},
    {"virtual / override / abstract", "metoda do nadpisania w klasie pochodnej / nadpisanie / metoda bez tresci, ktora pochodna musi napisac"},
    {"interface", "lista metod, ktore klasa obiecuje miec"},
    {"null", "brak obiektu"},
    {"true / false", "prawda / falsz"},
    {"is / as", "czy obiekt jest danego typu (if (w is Smok s)) / zamiana typu albo null"},
    {"try / catch / finally / throw", "zlap blad / co zrobic z bledem / zawsze na koniec / zglos blad"},
    {"using", "using System; - wlacza przestrzen nazw albo modul (using Iso;)"},
    {"namespace", "grupa klas pod wspolna nazwa"},
    {"const / readonly", "stala znana od poczatku / pole ustawiane tylko w konstruktorze"},
    {"get / set", "wlasciwosc: jak pole, ale z kodem przy odczycie i zapisie"},
    {"out / ref / params", "argument, przez ktory metoda oddaje wynik / ktory moze zmienic / dowolna liczba argumentow"},
    {"yield return", "metoda oddaje elementy po jednym (iterator, korutyna w grze)"},
    {"=>", "lambda (x => x * 2) albo krotka metoda: int Pole() => a * b;"},
    {"?: / ??", "warunek w jednej linii (a > b ? a : b) / wartosc zapasowa, gdy null (imie ?? \"gosc\")"},
    {"$\"...\"", "napis z wstawkami: $\"Punkty: {punkty}\""},
};

void class_ui(const ApiClass& c) {
    ImGui::SetWindowFontScale(1.3f);
    ImGui::TextColored(ImVec4(1, 0.85f, 0.5f, 1), "%s", c.name.c_str());
    ImGui::SetWindowFontScale(1);
    auto d = DESC.find(c.name);
    if (d != DESC.end()) ImGui::TextWrapped("%s", d->second);
    if (!c.module.empty()) ImGui::TextColored(ImVec4(0.6f, 0.8f, 1, 1), "Modul: na poczatku pliku napisz  using %s;", c.module.c_str());
    ImGui::Separator();
    if (c.members.empty()) ImGui::TextDisabled("(bez metod - typ do deklaracji albo wyjatek do lapania)");
    for (const std::string& m : c.members) {
        /* the type dim, the name bright: "double Sin(double)" */
        size_t paren = m.find('('), sp = m.rfind(' ', paren == std::string::npos ? m.size() : paren);
        if (sp != std::string::npos && sp > 0) {
            ImGui::TextDisabled("%s", m.substr(0, sp).c_str());
            ImGui::SameLine();
            ImGui::TextWrapped("%s", m.substr(sp + 1).c_str());
        } else ImGui::TextWrapped("%s", m.c_str());
    }
}
}

void api_ui() {
    if (!g_built) build();
    if (g_api.empty()) { ImGui::TextUnformatted("Brak klas."); return; }
    if (g_sel < 0 || g_sel >= (int)g_api.size()) g_sel = 0;
    ImVec2 avail = ImGui::GetContentRegionAvail();
    ImGui::BeginChild("klasy", ImVec2(ImGui::GetFontSize() * 11, avail.y), ImGuiChildFlags_Borders);
    touch_scroll();
    float rowH = ImGui::GetFontSize() * 1.7f;
    for (int i = 0; i < (int)g_api.size(); i++) {
        bool described = DESC.count(g_api[i].name) > 0;
        if (!described) ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyle().Colors[ImGuiCol_TextDisabled]);
        ImGui::PushID(i);
        if (ImGui::Selectable(g_api[i].name.c_str(), i == g_sel, 0, ImVec2(0, rowH))) { g_sel = i; g_scrollTop = true; }
        ImGui::PopID();
        if (!described) ImGui::PopStyleColor();
    }
    ImGui::EndChild();
    ImGui::SameLine();
    ImGui::BeginChild("klasa", ImVec2(0, avail.y), ImGuiChildFlags_Borders);
    touch_scroll();
    if (g_scrollTop) { ImGui::SetScrollY(0); g_scrollTop = false; }
    class_ui(g_api[g_sel]);
    ImGui::EndChild();
}

void keywords_ui() {
    ImGui::BeginChild("slowa", ImVec2(0, 0), ImGuiChildFlags_Borders);
    touch_scroll();
    for (const Keyword& k : KEYWORDS) {
        ImGui::TextColored(ImVec4(0.55f, 0.75f, 1, 1), "%s", k.kw);
        ImGui::Indent();
        ImGui::TextWrapped("%s", k.desc);
        ImGui::Unindent();
        ImGui::Spacing();
    }
    ImGui::EndChild();
}
