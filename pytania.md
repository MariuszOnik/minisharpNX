nie do konca rozumiem jaki beckend grafiki dla naszego projektu bedzie lepszy : sdl ? raylib (jest port raylibNX) opengl ? chicalbym aby minisharpNX byl w miare wydajny ale tez zeby ni "wymyslac koła na nowo "  w sensie nie pisac od nowa API do obsługi grafiki rozumiesz ? 

https://github.com/luizpestana/raylib-nx

i nie wiem jak to potem połączyć z : GUI = Dear ImGui

dodamy toString() do jezyka ? mozesz zapisywac logi minisharpNX do pliku na konsoli (emulatorze) i je czytac ? 

musimy zaprojektowac cos na kształt projektu , czyli folderu gdzie kazdy plik minisharpnx bedzie mial swoje pliki czy juz to mamy ? moze folder LIB dla minisharp jako przydaten biblioteki w Minisharp ? 


 czy mozemy dodac opcje do czytania plikow stumienia ? np mam sprajty z fallouta ( jako przyklad) i chce napisac w minisharp dekoder tego foramtu ? C:\Program Files (x86)\Steam\steamapps\common\Fallout Tactics

opis formatu : 
D:\Programowanie\FreeFT

zrobimy test ? 


Bytecode to „pośredni język maszynowy” dla wirtualnej maszyny (VM) — zamiast interpretować bezpośrednio tekst skryptu (albo drzewo AST), kompilator skryptu zamienia go na ciąg prostych, zwartych instrukcji (zazwyczaj 1 bajt na kod operacji plus opcjonalne argumenty). Potem mała pętla VM czyta te instrukcje po kolei i wykonuje w natywnym C/C++.Daje to znacznie szybsze wykonanie niż interpretacja tekstu, a jednocześnie nie wymaga pisania kompilatora do natywnego kodu maszynowego (np. na aarch64 dla Switcha) ani użerania się z surowymi wskaźnikami.Jak to wygląda w praktyceZamiast w każdej klatce czytać napisy lub chodzić po drzewie składniowym, skrypt kompilujesz raz (przy starcie gry lub wczytywaniu skryptu) do paczki instrukcji bytecode'u:Tekst skryptu: np. wynik = (punkty + 10) * 2Bytecode (np. maszyna stosowa):LOAD_VAR "punkty" (wrzuć wartość zmiennej na stos)PUSH_INT 10ADD (zdejmij dwie liczby, dodaj, wrzuć wynik)PUSH_INT 2MULSTORE_VAR "wynik"VM w C/C++: duża pętla (często switch albo computed goto) wykonująca kolejne instrukcje na stosie lub rejestrach.Dlaczego to jest przydatne przy skryptach gierBrak ponownego parsowania: tekst i składnię analizujesz tylko raz — podczas uruchamiania gry.Zwartość i cache: proste instrukcje i indeksy (np. numer zmiennej w tablicy zamiast szukania po nazwie w słowniku przy każdym odczycie) lepiej siedzą w cache i są szybsze niż chodzenie po strukturach AST.Bezpieczeństwo i sandbox: VM kontroluje, do jakich funkcji i obiektów w silniku skrypt ma dostęp — zły skrypt zawiesi lub wywali tylko maszynę skryptową, a nie cały proces gry.Przenośność: ten sam bytecode działa na każdym CPU, dla którego skompilujesz samą VM w C/C++ (PC, Switch, inne konsole).Bytecode vs natywny kod (np. C/C++) vs interpretator tekstowyCechaInterpretator tekstu / ASTBytecode + VMNatywny kompilator (C/C++)Czas pisania narzędziaNajkrótszyŚredni (kompilator bytecode + VM)OgromnySzybkość wykonaniaNajwolniejszaSzybka (zazwyczaj kilkukrotnie szybsza od AST)NajwyższaBezpieczeństwo / sandboxŁatweŁatweTrudne (wskaźniki, UB)PrzenośnośćBardzo wysokaBardzo wysoka (wystarczy VM)Zależna od targetu i ABIW skrócie: bytecode to kompromis między wygodą i bezpieczeństwem skryptu a rozsądną wydajnością — bez wchodzenia w pełną kompilację do natywnego kodu.