# APflex v0.1 — instrukcja użytkownika

APflex nakłada rytm i ruch na przychodzący sygnał audio. Umieść go jako efekt insertowy na ścieżce syntezatora, gitary, pętli perkusyjnej albo na szynie. Instancja stereo daje pełny efekt panoramy i niezależne odbicia delayu.

## Instalacja

Pobierz paczkę dla swojego systemu z [GitHub Releases](https://github.com/logik93/APflex/releases). Rozpakuj archiwum i skopiuj cały pakiet `APflex.vst3` albo plik lub pakiet `APflex.clap` do katalogu skanowanego przez DAW. W razie potrzeby odśwież listę wtyczek w ustawieniach DAW.

| System | VST3 | CLAP |
| --- | --- | --- |
| Windows x64 | `C:\Program Files\Common Files\VST3` | `C:\Program Files\Common Files\CLAP` |
| Linux x86-64 | `~/.vst3` | `~/.clap` |
| macOS Universal, Apple Silicon i Intel | `~/Library/Audio/Plug-Ins/VST3` | `~/Library/Audio/Plug-Ins/CLAP` |

Sprawdź w DAW obsługę wybranego formatu i jego ścieżki skanowania. CLAP v0.1 zgłasza hostowi porty stereo. VST3 obsługuje także mono. Paczki są dystrybuowane jako archiwa, a dostępność skanowania na macOS zależy również od ustawień podpisu i zasad Gatekeepera na danym komputerze.

## Pierwszy rytm

1. Wstaw efekt na ścieżkę stereo i uruchom odtwarzanie w DAW. Preset **Init / Pulse** włącza bramkę na wzorze 1.
2. Wybierz **Steps → Every 4 steps**, by otwierać bramkę co ćwierćnutę przy metrum 4/4 i ustawieniu **Bars = 1**.
3. Przeciągnij po kolumnach wykresu, aby zmienić poziomy. Prawy przycisk zeruje krok. Przycisk pod kolumną wiąże ten krok z następnym.
4. Skróć **Sustain**, aby uzyskać bardziej perkusyjny efekt. Zwiększ **Decay**, aby złagodzić zamknięcie bramki. **Global Mix** zmiesza oryginalny dźwięk z efektem.
5. Wybierz strzałki obok nazwy presetu albo otwórz menu z kategoriami, aby przesłuchać 128 ustawień fabrycznych.

## Sekwencer

Osiem zakładek wybiera wzór do edycji. Każdy wzór ma 16 kroków. Gdy **Variable** jest włączone, wysokość kolumny określa poziom od 0 do 100%. Po wyłączeniu tej opcji każdy krok przyjmuje stan wyłączony lub pełny.

**Gate**, **Pan** i **Filter** przypisują edytowany wzór do odpowiedniego celu. Przypisanie włącza moduł, a w Pan oraz Filter Mod wybiera źródło **Steps**. Dla każdego celu APflex odtwarza jego przypisane wzory w rosnącej kolejności, a potem wraca do pierwszego. Wskaźniki w górnej części kolumny pokazują bieżący krok dla każdego celu. Przykład: bramka może odtwarzać wzory 1 i 2, a filtr w tym samym czasie zapętlać wzór 3.

- **Bars** to czas trwania całego wzoru wyrażony w taktach hosta. **Timing** wybiera podział prosty, triolowy lub z kropką.
- **Attack**, **Sustain**, **Decay** opisują fazy przebiegu w procentach bieżącego kroku. Fazy wykraczające poza koniec kroku są skracane. Wiązanie utrzymuje wartość do granicy kolejnego kroku, a jego atak prowadzi od poprzedniej wartości do następnej.
- **Swing** przyspiesza początek drugiego kroku każdej pary, zachowując czas całej pary.
- **Copy / Paste** przenosi poziomy, wiązania, tryb poziomu i przypisanie celów. Menu **Steps** zawiera szybkie wypełnianie, rotację, wiązanie i pliki wzorów.

Do prawidłowego startu razem z projektem potrzebna jest pozycja muzyczna z DAW. Gdy pozycji brakuje, sekwencer działa na wewnętrznym zegarze, przy 120 BPM, jeśli host nie podaje też tempa.

## Moduły

Pad XY i miernik są w środku nad sekwencerem. Po lewej są Auto Pan, filtr, modulacja filtra i enhancer. Po prawej znajdziesz flanger, delay, pogłos i master.

| Moduł | Działanie |
| --- | --- |
| Trance Gate | Zmienia głośność na podstawie sekwencji. Przełącznik znajduje się w środkowym panelu. |
| Enhancer | On włącza Exciter wzbogacający wyższe składowe oraz Saturation zaokrąglającą szczyty sygnału. |
| Auto Pan | Depth ustala zakres ruchu. Źródłem jest LFO z siedmioma kształtami albo Steps. Pełny krok oznacza ruch w lewo, a zerowy ruch w prawo. |
| Multimode Filter | Tryby LP, BP, HP i ich nasycone warianty, Peak, Notch, Comb i Ring. Cutoff steruje częstotliwością, Resonance intensywnością, Mix udziałem przetworzonego sygnału. |
| Filter Mod | Moduluje Cutoff z LFO lub z sekwencji. Depth określa zakres modulacji. Aby usłyszeć pełniejszy ruch, zacznij od Cutoff w środkowej części skali. |
| Flanger | Krótkie opóźnienie o zmiennym czasie. Delay, Rate i Depth kształtują przemiatanie, a dodatni lub ujemny Feedback zmienia rezonans. |
| Stereo Delay | Osobne czasy dla lewego i prawego kanału. Feedback zwiększa liczbę odbić, Damping przyciemnia powtórzenia, Mix reguluje ich udział. |
| Reverb | Size zmienia rozmiar przestrzeni i czas zaniku. Mix reguluje głośność pogłosu względem sygnału wejściowego. |
| Master | Global Mix ustala proporcję wejścia do całego przetworzonego sygnału, Output poziom wyjścia, a Bypass płynnie przełącza na wejście. Dwa paski u góry pokazują poziomy szczytowe wyjść. |

W Auto Pan, Filter Mod i Stereo Delay **Clock = Sync** pozwala wybrać podział nutowy i wariant rytmiczny. **Free** przełącza częstotliwość LFO na Hz albo czas delayu na milisekundy. Podwójne kliknięcie pokrętła przywraca wartość początkową. Z jego menu kontekstowego możesz wybrać liniowy lub obrotowy sposób przeciągania.

## Pad XY i MIDI

W menu **X** i **Y** wybierz po jednym parametrze ciągłym. Przeciąganie punktu zmienia oba parametry i można je zapisać jako automatyzację DAW. Prawy przycisk na padzie otwiera naukę MIDI oddzielnie dla osi. Możesz też kliknąć prawym przyciskiem bezpośrednio na pokrętle, przełączniku albo liście parametru. Wybierz **MIDI Learn** i porusz kontrolerem CC wysyłanym do wtyczki. Z tego samego menu możesz usunąć przypisanie. **Cancel Learn** kończy nasłuchiwanie.

Włącz **MIDI Trigger**, aby przełączać wzór nutami. Posługuj się numerami MIDI, ponieważ oznaczenia oktaw różnią się między DAW.

| Cel | Nuty MIDI dla wzorów 1–8 |
| --- | --- |
| Gate | 48–55 |
| Filter | 60–67 |
| Pan | 72–79 |

Wyzwolenie odtwarza wybrany wzór od początku dla jednego celu. Przeskok transportu lub wyłączenie **MIDI Trigger** przywraca zwykłą kolejność. Żeby usłyszeć zmianę, włącz docelowy moduł i wybierz **Steps** w Auto Pan lub Filter Mod.

## Zapisywanie ustawień

Projekt DAW zapamiętuje bieżący preset, wszystkie osiem wzorów, kontrolery CC oraz przypisania osi XY. Do przenoszenia ustawień między DAW użyj menu **Files**.

| Rozszerzenie | Zawartość |
| --- | --- |
| `.apflexpreset` | Wszystkie parametry, wzory i mapowania jednej instancji |
| `.apflexbank` | Ustawienia użytkownika zapisane w 64 slotach banku A lub B, z fabrycznymi wartościami dla pozostałych slotów |
| `.apflexpattern` | Jeden wzór wraz z poziomami, wiązaniami i przypisaniem. Opcja w menu **Steps** |

Aby nadpisać ustawienie w banku, wybierz slot, ustaw brzmienie, kliknij **Files → Store current in selected slot**, a następnie **Save bank A** lub **Save bank B**. Banki A i B zawierają pierwsze i drugie 64 ustawienia odpowiednio. Wyeksportuj bank, aby zachować jego sloty poza bieżącą sesją.

**Randomize** zmienia ustawienia włączonych efektów i edytowanego wzoru z zakresów dobranych do bezpieczniejszego odsłuchu. Przed losowaniem zapisz aktualne ustawienie, jeśli chcesz do niego wrócić.

v0.1 używa własnego formatu plików APflex. Import FXP, FXB i CSP oraz automatyczne przenoszenie ustawień ze starszych sesji CamelSpace nie są dostępne.
