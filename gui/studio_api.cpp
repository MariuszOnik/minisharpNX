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
    /* the most used systems */
    {"Console", "Tekst na ekranie i z klawiatury: WriteLine pisze linię, ReadLine czeka na odpowiedź gracza."},
    {"Math", "Matematyka na double: pierwiastki, potęgi, sinusy, zaokrąglanie, Min/Max, Abs, PI."},
    {"Mathf", "Matematyka na float (jak w Unity): Sin, Lerp, Clamp – wygodna w grach."},
    {"Random", "Liczby losowe: new Random(), potem Next(od, do) albo NextDouble()."},
    {"File", "Pliki na karcie: ReadAllText / WriteAllText, Exists, Delete, Copy, Move."},
    {"Directory", "Foldery: tworzenie, lista plików (GetFiles), usuwanie, przenoszenie."},
    {"Path", "Sklejanie i rozbieranie ścieżek: Combine, GetFileName, GetExtension."},
    {"string", "Napisy. Statyczne: string.Join, string.IsNullOrEmpty. Metody napisu (x.Metoda): ToUpper, Split, Replace, Contains…"},
    {"char", "Pojedyncze znaki: char.IsDigit, char.IsLetter, char.ToUpper."},
    {"int", "Liczby całkowite (od około -2 mld do 2 mld): int.Parse, int.TryParse, int.MaxValue."},
    {"float", "Liczby z przecinkiem, pojedyncza precyzja (ok. 7 cyfr): float.Parse, float.TryParse."},
    {"double", "Liczby z przecinkiem, podwójna precyzja (ok. 15 cyfr): double.Parse, double.TryParse."},
    {"long", "Duże liczby całkowite (64 bity), np. czas w milisekundach albo wielkie wyniki."},
    {"bool", "Prawda / fałsz: bool.Parse."},
    {"byte", "Liczba 0–255 (jeden bajt): kolory, dane z plików, byte[] to tablica bajtów."},
    {"sbyte", "Mała liczba ze znakiem: -128 do 127."},
    {"short", "Liczba całkowita 16-bitowa: -32768 do 32767 (formaty plików)."},
    {"ushort", "Liczba całkowita 16-bitowa bez znaku: 0 do 65535 (formaty plików)."},
    {"Gfx", "Grafika gry: rysowanie prostokątów, kół, linii, tekstu i obrazków w Draw()."},
    {"Color", "Kolory do Gfx: gotowe nazwy (Color.Red) albo Color.Rgb(r, g, b)."},
    {"Btn", "Nazwy przycisków pada do Input: Btn.A, Btn.Left, Btn.ZL…"},
    {"Audio", "Dźwięk: efekty i muzyka z plików WAV / OGG, tony z kodu (Audio.Tone), głośność."},
    {"Gui", "Okna, przyciski, suwaki i pola tekstu nad grą – wywołuj w static void OnGui() (rozdział 33)."},
    {"Wave", "Kształty tonu do Audio.Tone: Wave.Square, Sine, Triangle, Saw, Noise."},
    {"IsoWorld", "Świat izometryczny: dodawanie klocków, sortowanie głębokości (Sort), kamera, zoom, rysowanie (rozdział 30)."},
    {"IsoObject", "Klocek świata izometrycznego: pozycja X/Y/Z, rozmiar, MoveTo, kolor i Tag na Twoje dane."},
    {"Input", "Pad i dotyk w grze: Input.Held(Btn.A), Input.Pressed(…), gałki (StickX…), pozycja dotyku."},
    {"Time", "Czas gry: Time.Delta (sekundy od poprzedniej klatki), czas od startu."},
    {"Screen", "Rozmiar ekranu gry."},
    {"Layout", "Pomoc w układaniu przycisków i napisów na ekranie."},
    {"CultureInfo", "Język i format liczb / dat (przecinek czy kropka), sortowanie napisów po polsku."},
    {"Array", "Tablice: długość tab.Length, Array.Copy kopiuje kawałek tablicy. Sortowanie: LINQ (OrderBy) albo List.Sort."},
    {"List", "Lista, która rośnie: Add, Remove, Count, Contains, Sort, indeks [i]."},
    {"Dictionary", "Słownik klucz → wartość: d[klucz] = x, ContainsKey, TryGetValue, Keys, Values."},
    {"Queue", "Kolejka: Enqueue dodaje na koniec, Dequeue zdejmuje z początku (kto pierwszy przyszedł, ten pierwszy wychodzi)."},
    {"Stack", "Stos: Push kładzie na wierzch, Pop zdejmuje z wierzchu (ostatni położony wychodzi pierwszy)."},
    {"HashSet", "Zbiór bez powtórzeń: Add, Contains, Remove – szybkie sprawdzanie, czy coś już jest."},
    {"Vector2", "Wektor 2D (x, y): pozycje i prędkości w grze, długość, normalizacja, odległość."},
    {"Vector3", "Wektor 3D (x, y, z)."},
    {"StringBuilder", "Składanie długiego napisu kawałek po kawałku (Append), na koniec ToString()."},
    {"JsonSerializer", "Zapis obiektu do JSON (Serialize) i odczyt z powrotem (Deserialize<T>) – np. stan gry. Rozdział 29."},
    {"JsonSerializerOptions", "Opcje JSON: wcięcia (WriteIndented), nazwy pól, enumy jako tekst."},
    {"Enumerable", "LINQ: Where, Select, OrderBy, Sum, Count, First… na listach i tablicach. Rozdział 24."},
    {"Encoding", "Zamiana tekstu na bajty i z powrotem (UTF-8)."},
    {"Stream", "Strumień bajtów: czytanie i pisanie po kawałku (plik, pamięć)."},
    {"FileStream", "Strumień pliku: otwarcie pliku do czytania lub pisania po bajtach."},
    {"MemoryStream", "Strumień w pamięci (bez pliku)."},
    {"BinaryReader", "Czytanie liczb i napisów z bajtów (formaty plików, np. obrazki z gier)."},
    {"BinaryWriter", "Zapisywanie liczb i napisów jako bajty."},
    {"StreamReader", "Czytanie pliku tekstowego linia po linii (ReadLine)."},
    {"StreamWriter", "Pisanie pliku tekstowego linia po linii (WriteLine)."},
    {"GZipStream", "Kompresja GZip: strumień, który pakuje (Compress) albo rozpakowuje (Decompress) dane w locie."},
    {"DeflateStream", "Kompresja Deflate (jak w plikach ZIP) – strumień pakujący lub rozpakowujący."},
    {"ZLibStream", "Kompresja ZLib (Deflate z nagłówkiem, np. w plikach PNG) – strumień pakujący lub rozpakowujący."},
    {"Png", "Odczyt i zapis obrazków PNG."},
    {"TextGrid", "Siatka znaków na ekranie (gry tekstowe, mapy z liter)."},
    {"ConsoleColor", "Kolory tekstu w konsoli: Console.ForegroundColor = ConsoleColor.Green."},
    {"ConsoleKey", "Nazwy klawiszy (Enter, Escape, strzałki) – porównanie z tym, co zwróci Console.ReadKey()."},
    {"ConsoleKeyInfo", "Wciśnięty klawisz z Console.ReadKey(): Key (który klawisz) i KeyChar (jaki znak)."},
    /* options passed to other methods */
    {"FileMode", "Jak otworzyć plik w FileStream: Create (nowy), Open (istniejący), Append (dopisywanie)…"},
    {"FileAccess", "Co wolno z otwartym plikiem: Read (czytać), Write (pisać), ReadWrite (oba)."},
    {"SeekOrigin", "Skąd liczyć przesunięcie w strumieniu (Seek): Begin, Current, End."},
    {"SearchOption", "Czy Directory.GetFiles szuka też w podfolderach: TopDirectoryOnly albo AllDirectories."},
    {"CompressionLevel", "Jak mocno pakować: Optimal (mniejszy plik), Fastest (szybciej), NoCompression."},
    {"CompressionMode", "Kierunek strumienia kompresji: Compress (pakuj) albo Decompress (rozpakuj)."},
    {"JsonNamingPolicy", "Jak zmieniać nazwy pól w JSON, np. CamelCase: Punkty → punkty."},
    {"JsonIgnoreCondition", "Kiedy pomijać pole w JSON, np. WhenWritingNull (gdy jest null)."},
    {"JsonCommentHandling", "Czy JSON może mieć komentarze // i /* */: Skip = pomiń je przy czytaniu."},
    {"JsonConverter", "Własna zamiana typu na JSON i z powrotem (dla zaawansowanych)."},
    {"JsonStringEnumConverter", "Zapisuje enumy w JSON jako nazwy (\"Menu\") zamiast liczb."},
    /* interfaces */
    {"IComparable", "Interfejs: obiekty, które umieją się porównać (CompareTo) – wtedy Sort wie, jak je ułożyć."},
    {"IEquatable", "Interfejs: obiekty, które same mówią, kiedy są równe (Equals)."},
    {"IDisposable", "Interfejs: obiekt do zamknięcia po użyciu (Dispose), np. plik – w bloku using zamyka się sam."},
    /* exceptions: errors to catch with try / catch */
    {"Exception", "Błąd, który można złapać w try / catch; Message = opis. Wszystkie wyjątki poniżej to jego odmiany."},
    {"SystemException", "Wspólny rodzic błędów zgłaszanych przez sam system (dzielenie przez zero, null…)."},
    {"ApplicationException", "Wspólny rodzic błędów zgłaszanych przez twój program (rzadko używany)."},
    {"ArgumentException", "Wyjątek: metoda dostała złą wartość argumentu."},
    {"ArgumentNullException", "Wyjątek: metoda dostała null tam, gdzie musi być obiekt."},
    {"ArgumentOutOfRangeException", "Wyjątek: liczba poza dozwolonym zakresem (np. indeks za duży)."},
    {"ArithmeticException", "Wyjątek: błąd w rachunkach (rodzic dzielenia przez zero i przepełnienia)."},
    {"DivideByZeroException", "Wyjątek: dzielenie liczby całkowitej przez zero."},
    {"OverflowException", "Wyjątek: wynik nie mieści się w typie (checked, Convert)."},
    {"FormatException", "Wyjątek: napis to nie liczba (int.Parse(\"abc\")). Bez wyjątku: int.TryParse."},
    {"IndexOutOfRangeException", "Wyjątek: indeks tablicy poza zakresem (tab[10] przy 10 elementach)."},
    {"InvalidCastException", "Wyjątek: nie da się zamienić obiektu na ten typ (rzutowanie (Smok)w, gdy w to nie smok)."},
    {"InvalidOperationException", "Wyjątek: operacja nie pasuje do stanu obiektu (np. Dequeue z pustej kolejki)."},
    {"KeyNotFoundException", "Wyjątek: w słowniku nie ma takiego klucza (bez wyjątku: TryGetValue)."},
    {"NullReferenceException", "Wyjątek: użycie zmiennej, w której jest null (brak obiektu)."},
    {"NotImplementedException", "Wyjątek: „tego jeszcze nie napisałem” – zaślepka w niedokończonej metodzie."},
    {"NotSupportedException", "Wyjątek: ta operacja nie jest obsługiwana (np. pisanie do strumienia tylko do czytania)."},
    {"ObjectDisposedException", "Wyjątek: użycie obiektu po jego zamknięciu (np. pliku po Dispose)."},
    {"IOException", "Wyjątek: błąd czytania lub pisania pliku."},
    {"FileNotFoundException", "Wyjątek: nie ma takiego pliku."},
    {"DirectoryNotFoundException", "Wyjątek: nie ma takiego folderu."},
    {"EndOfStreamException", "Wyjątek: próba czytania za końcem pliku lub strumienia."},
    {"InvalidDataException", "Wyjątek: dane są uszkodzone (np. zepsuty plik skompresowany)."},
    {"JsonException", "Wyjątek: zły JSON przy Deserialize (podaje linię i miejsce błędu)."},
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
    {"int", {"bool TryParse(string s, out int wynik)"}},
    {"float", {"bool TryParse(string s, out float wynik)"}},
    {"double", {"bool TryParse(string s, out double wynik)"}},
    {"long", {"bool TryParse(string s, out long wynik)"}},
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
        for (const char* s = m->source; s && (s = strstr(s, "class ")); ) {     /* the module's C# classes: IsoWorld... */
            s += 6;
            const char* e = s;
            while ((*e >= 'A' && *e <= 'Z') || (*e >= 'a' && *e <= 'z') || (*e >= '0' && *e <= '9') || *e == '_') e++;
            if (e > s) modOf[std::string(s, e - s)] = m->name;
        }
    }
    for (int i = 0; i < ms_native_count(); i++) {
        const NativeDef* d = ms_native_at(i);
        bool inst = d->cls[0] == '.';                  /* ".string": a method of a value, s.ToUpper() */
        std::string c = inst ? d->cls + 1 : d->cls;
        if (c.compare(0, 2, "__") == 0 || c[0] == '#' || !strncmp(d->name, "__", 2)) continue;   /* the compiler's helpers */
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
    /* the order of the list: the classes one uses, then options and interfaces, then the exceptions, then anything
       without a description; alphabetically inside each group */
    auto rank = [](const std::string& n) {
        if (!DESC.count(n)) return 4;
        if (n.size() > 9 && n.compare(n.size() - 9, 9, "Exception") == 0) return 3;
        static const std::set<std::string> opts = { "FileMode", "FileAccess", "SeekOrigin", "SearchOption", "CompressionLevel",
            "CompressionMode", "JsonNamingPolicy", "JsonIgnoreCondition", "JsonCommentHandling", "JsonConverter",
            "JsonStringEnumConverter", "IComparable", "IEquatable", "IDisposable", "ConsoleKey", "ConsoleKeyInfo", "ConsoleColor" };
        return opts.count(n) ? 2 : 0;
    };
    std::sort(g_api.begin(), g_api.end(), [&](const ApiClass& a, const ApiClass& b) {
        int ra = rank(a.name), rb = rank(b.name);
        if (ra != rb) return ra < rb;
        return a.name < b.name;
    });
    g_built = true;
}

struct Keyword { const char* kw; const char* desc; };
const Keyword KEYWORDS[] = {
    {"int, float, double, long", "liczby: całkowite, z przecinkiem (float krótszy, double dokładniejszy), duże całkowite"},
    {"bool, char, string", "prawda/fałsz, jeden znak 'a', napis \"abc\""},
    {"var", "typ zgadnie kompilator z prawej strony: var x = 5; to to samo co int x = 5;"},
    {"if / else", "jeśli warunek jest prawdziwy – zrób to, inaczej tamto"},
    {"switch / case", "wybór jednej z wielu dróg według wartości; break kończy przypadek"},
    {"for", "pętla z licznikiem: for (int i = 0; i < 10; i++)"},
    {"foreach / in", "po kolei każdy element listy lub tablicy: foreach (var w in wrogowie)"},
    {"while / do", "powtarzaj, dopóki warunek jest prawdziwy (do: najpierw raz zrób, potem sprawdź)"},
    {"break / continue", "wyjdź z pętli / przejdź od razu do następnego obrotu"},
    {"return", "zakończ metodę (i oddaj wynik)"},
    {"class", "przepis na obiekty: pola (dane) i metody (co umie)"},
    {"struct", "mały typ wartościowy – kopiuje się przy przypisaniu (np. punkt)"},
    {"enum", "lista nazwanych wartości: enum Stan { Menu, Gra, Koniec }"},
    {"new", "tworzy obiekt: new Wrog()"},
    {"static", "należy do klasy, nie do obiektu (Main, licznik wspólny dla wszystkich)"},
    {"public / private / protected", "kto widzi pole lub metodę: wszyscy / tylko ta klasa / ta klasa i dziedziczące"},
    {"void", "metoda nic nie zwraca"},
    {"this", "ten obiekt, w którym jesteśmy"},
    {"base", "klasa nadrzędna: base.Draw() wywołuje wersję rodzica"},
    {"virtual / override / abstract", "metoda do nadpisania w klasie pochodnej / nadpisanie / metoda bez treści, którą pochodna musi napisać"},
    {"interface", "lista metod, które klasa obiecuje mieć"},
    {"null", "brak obiektu"},
    {"true / false", "prawda / fałsz"},
    {"is / as", "czy obiekt jest danego typu (if (w is Smok s)) / zamiana typu albo null"},
    {"try / catch / finally / throw", "złap błąd / co zrobić z błędem / zawsze na koniec / zgłoś błąd"},
    {"using", "using System; – włącza przestrzeń nazw albo moduł (using Iso;)"},
    {"namespace", "grupa klas pod wspólną nazwą"},
    {"const / readonly", "stała znana od początku / pole ustawiane tylko w konstruktorze"},
    {"get / set", "właściwość: jak pole, ale z kodem przy odczycie i zapisie"},
    {"out / ref / params", "argument, przez który metoda oddaje wynik / który może zmienić / dowolna liczba argumentów"},
    {"yield return", "metoda oddaje elementy po jednym (iterator, korutyna w grze)"},
    {"=>", "lambda (x => x * 2) albo krótka metoda: int Pole() => a * b;"},
    {"?: / ??", "warunek w jednej linii (a > b ? a : b) / wartość zapasowa, gdy null (imie ?? \"gość\")"},
    {"$\"...\"", "napis z wstawkami: $\"Punkty: {punkty}\""},
};

void class_ui(const ApiClass& c) {
    ImGui::SetWindowFontScale(1.3f);
    ImGui::TextColored(ImVec4(1, 0.85f, 0.5f, 1), "%s", c.name.c_str());
    ImGui::SetWindowFontScale(1);
    auto d = DESC.find(c.name);
    if (d != DESC.end()) ImGui::TextWrapped("%s", d->second);
    if (!c.module.empty()) ImGui::TextColored(ImVec4(0.6f, 0.8f, 1, 1), "Moduł: na początku pliku napisz  using %s;", c.module.c_str());
    ImGui::Separator();
    if (c.members.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyle().Colors[ImGuiCol_TextDisabled]);
        ImGui::TextWrapped("(bez metod – typ do deklaracji albo wyjątek do łapania)");
        ImGui::PopStyleColor();
    }
    for (const std::string& m : c.members) {
        /* the type dim, the name bright: "double Sin(double)" */
        size_t paren = m.find_first_of("(["), sp = m.rfind(' ', paren == std::string::npos ? m.size() : paren);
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
    ImGui::BeginChild("klasy", ImVec2(std::min(ImGui::GetFontSize() * 14, avail.x * 0.42f), avail.y), ImGuiChildFlags_Borders);
    touch_scroll();
    if (api_missing(nullptr)) ImGui::TextDisabled("szare = bez opisu");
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

int api_missing(std::string* names) {
    if (!g_built) build();
    int n = 0;
    for (const ApiClass& c : g_api)
        if (!DESC.count(c.name)) { n++; if (names) *names += c.name + " "; }
    return n;
}

/* the whole list as plain text (the AI assistant's instructions): "Class (using X;): member; member; ..." */
std::string api_text() {
    if (!g_built) build();
    std::string t;
    for (const ApiClass& c : g_api) {
        if (c.members.empty() && c.name.size() > 9 && c.name.compare(c.name.size() - 9, 9, "Exception") == 0) continue;
        t += c.name;
        if (!c.module.empty()) t += " (using " + c.module + ";)";
        t += ":";
        int n = 0;
        for (const std::string& m : c.members) {
            /* a field with a small letter (x, objects) is the class' inside: C# hides it, so the model must not use it */
            size_t sp = m.rfind(' ');
            if (m.find('(') == std::string::npos && sp != std::string::npos && m[sp + 1] >= 'a' && m[sp + 1] <= 'z') continue;
            t += (n++ ? "; " : " ") + m;
        }
        t += "\n";
    }
    return t;
}
