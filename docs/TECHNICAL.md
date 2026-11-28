# APflex v0.1 — dokumentacja techniczna

Autor projektu: **wavelogik**.

## Architektura

- `src/Parameters.h` definiuje identyfikatory i zakresy 53 parametrów modułów oraz strukturę ośmiu wzorów. Parametry wzorów są grupowane po 36 wartości, co daje łącznie 341 parametrów. Kolejność i identyfikatory są częścią zgodności z sesjami.
- `src/Engine.cpp` to silnik C++17 działający bez JUCE. Przetwarza dwie próbki na wywołanie. Instancja mono w VST3 przetwarza sygnał w dwóch torach i miesza wyniki z wagami po 0,5.
- `src/Processor.cpp` łączy DSP z JUCE AudioProcessor, APVTS, transportem hosta, MIDI i formatami stanu. Wrappery CMake budują VST3 i CLAP z tego samego procesora. CLAP v0.1 zgłasza hostowi układ stereo.
- `src/Editor.cpp` zawiera skalowalny interfejs JUCE. Pokrętła, listy i przełączniki mają powiązania APVTS. Wykres kroków i XY używają gestów automatyzacji z początku i końca ruchu kursora. Odczyty miernika i playheadów odświeżają się z częstotliwością 30 Hz.
- `src/Presets.h` tworzy 128 ustawień na podstawie ośmiu rodzin, 16 wariantów oraz powtarzalnego ziarna dla wariantów kroków. Wzorce fabryczne i nazwy zostały przygotowane dla APflex.
- `src/vendor/LogisthReverb.h` zawiera pogłos FDN z logisth, MIT, z odizolowanym nagłówkiem. APflex używa algorytmu Room. Pochodzenie kodu i licencje są w katalogu [licenses](../licenses/THIRD-PARTY.md).

## Tor sygnału

```mermaid
flowchart LR
    IN[Wejście mono lub stereo] --> G[Bramka]
    G --> E[Enhancer]
    E --> P[Auto Pan]
    P --> F[Multimode Filter]
    F --> FL[Flanger]
    FL --> D[Delay stereo]
    D --> R[Pogłos]
    R --> M[Global Mix i Output]
    IN --> M
    M --> O[Wyjście]
    S[Sekwencer] -.-> G
    S -.-> P
    S -.-> FM[Filter Mod]
    FM -.-> F
```

- **Bramka i panorama.** Obwiednia mnoży oba tory. Panorama używa wzmocnień `sqrt(1 - p)` i `sqrt(1 + p)` dla `p ∈ [-1, 1]`, z jednostkowym wzmocnieniem w środku i wygładzaniem zmian. Przy skrajnej panoramie jeden kanał może osiągnąć około +3 dB.
- **Enhancer.** Jednobiegunowy filtr wydziela wyższą część pasma dla miękkiego wzbogacenia harmonicznych. Saturation miesza wejście z odpowiedzią `tanh`. Tor działa z częstotliwością próbkowania hosta.
- **Filtr.** Topology-preserving state variable filter zapewnia LP, BP, HP, Peak i Notch. Tryby driven dodają kształtowanie wejścia. Comb korzysta z krótkiego opóźnienia z ograniczonym sprzężeniem, Ring z mnożenia sinusoidą. Modulacja przelicza sterowanie na logarytmiczną zmianę częstotliwości. Częstotliwość aktywnego filtra jest ograniczona do 45% częstotliwości próbkowania, a współczynnik SVF jest aktualizowany co osiem próbek.
- **Opóźnienia.** Flanger, comb i stereo delay mają bufory kołowe z interpolacją liniową. Stereo delay ma dwie linie do 18 s na kanał, wynikające z maksymalnego podziału z kropką i 20 BPM. Filtr dolnoprzepustowy jest w torze sprzężenia. Maksimum feedbacku wynosi 94%. Reset unieważnia historię przez licznik zapisanych próbek.
- **Pogłos.** Room z logisth używa 16 linii FDN, macierzy Householdera, dyfuzji wejściowej, odbić wczesnych i tłumienia. Size mapuje się na długości linii i zanik 0,3–5 s.
- **Master.** Wygładzanie Global Mix, Output i Bypass ma stałą czasową 8 ms. Bramka i modulacja mają wygładzanie 1 ms. Wtyczka raportuje zerową latencję i ogon zależny od ustawień. Sterowanie nie obejmuje limitera wyjściowego.

## Czas i zdarzenia

Pozycja PPQ, BPM, metrum i flaga odtwarzania pochodzą z AudioPlayHead. Gdy DAW odtwarza muzykę i podaje PPQ, początek bloku jest kotwiczony do pozycji hosta, a pozycja rośnie o `BPM / (60 × sampleRate)` na próbkę. BPM pracy DSP mieści się w zakresie 20–400. Brak wskazania tempa przełącza na 120 BPM. Bez pozycji lub przy zatrzymanym transporcie silnik kontynuuje własny zegar. Wzór w taktach używa aktualnego metrum, np. 6/8 ma trzy jednostki ćwierćnuty. Podziały LFO i delayu są określone w wartościach nutowych względem ćwierćnuty.

Dla każdego celu powstaje posortowana lista wzorów. Bezwzględny numer cyklu indeksuje listę modulo jej długość. Swing przesuwa granicę wewnątrz każdej pary kroków. Atak liczy od zera lub od poziomu poprzedniego związanego kroku. Powiązanie ostatniego kroku przechodzi przez granicę zapętlenia pojedynczego wzoru.

Nutę MIDI procesor przekazuje do DSP na jej próbce w bloku. Wyzwalanie zmienia lokalny wzór i fazę jednego celu bez nadpisywania zapisanych przypisań. Przeskok PPQ większy niż ćwierć jednostki ćwierćnutowej albo ponowne zakotwiczenie do transportu anuluje ręczny wybór. Mapowania CC zapisują najnowszą wartość do atomowego bufora, a zegar 60 Hz na wątku komunikatów powiadamia hosta o zmianie parametru. Takie sterowanie CC ma rozdzielczość kontrolera 7-bit i opóźnienie zależne od harmonogramu wątku komunikatów. Parametry hosta są próbkowane na początku bloku DSP. Zapis kroków i parametrów w API hosta może być widoczny w kilku kolejnych blokach podczas masowych operacji GUI.

## Wątek audio i stan

Bufory opóźnień powstają w `prepareToPlay`. Typowa ścieżka audio nie tworzy obiektów MIDI, nie otwiera plików i nie aktualizuje GUI. Processor odczytuje wcześniej związane atomowe wartości APVTS. Playheady oraz szczyty wyjściowe są publikowane atomowo. Dla dużych buforów większość pamięci zajmuje stereo delay. Przy 48 kHz to ok. 6,6 MiB w dwóch liniach przed doliczeniem pogłosu i narzutu hosta.

`APflexState` w schemacie 1 serializuje nazwane wartości parametrów, numer slotu, osie XY, tryb pokręteł i mapowania CC. Host otrzymuje kontener XML JUCE. Pliki użytkownika używają czytelnego XML i oddzielnych elementów głównych dla presetu, wzoru oraz banku. Wczytanie stanu dopasowuje znane identyfikatory, odrzuca nieobsługiwany schemat i ogranicza parametry do zarejestrowanych zakresów. Bank przechowuje indeks zestawu oraz zmienione sloty. Stan projektu DAW zawiera aktualne ustawienie instancji. Zapisane sloty użytkownika są przenoszone plikiem banku.

Dodając parametr w kolejnych wydaniach, zachowaj identyfikatory już wydane w VST3 i CLAP. Jeśli zmienisz interpretację pola, uwzględnij migrację starego stanu, sprawdź zapis i odczyt w obydwu formatach oraz zaktualizuj numer schematu tam, gdzie jest to potrzebne.

## Walidacja

`apflex_dsp_test` sprawdza stan otwarty i zamknięty bramki, fazę i niezależność tras, metrum, MIDI, wiązanie, dokładne chwile odbić, reset, dziesięć trybów filtra, ogon efektów, bypass oraz zakresy 128 presetów. Render działa przy 44,1, 48 i 96 kHz.

Na Linuksie `apflex_format_test` ładuje rzeczywiste biblioteki VST3 i CLAP, tworzy instancje, podaje tempo, renderuje stereo i sprawdza otwarcie oraz zamknięcie bramki. Test CLAP sprawdza również automatyzację bypassu i odtwarzanie zapisu stanu. Flaga `--gui` dołącza rzeczywisty edytor CLAP do okna X11. GitHub Actions uruchamia ten test pod Xvfb. Test syntetyczny sprawdza interfejs formatów i podstawowe zachowanie. Porównania odsłuchowe i zgodność z konkretnymi DAW wymagają osobnych sesji testowych.

## Wydawanie każdej zmiany

1. Podnieś `project(APflex VERSION …)` w CMake, zaktualizuj numer w dokumentacji i dopisz wpis do `CHANGELOG.md`.
2. Zbuduj oba formaty i uruchom CTest przed zapisaniem commita. Push do `master` uruchamia macierz kompilacji i testów.
3. Oznacz commit tagiem wersji. Pierwszy tag to `v0.1` dla wersji CMake `0.1.0`. Następne poprawki używają pełnego numeru, np. `v0.1.1`. Wypchnij commit i tag.
4. Workflow po pomyślnym ukończeniu wszystkich zadań dla tagu tworzy GitHub Release z trzema archiwami i plikiem SHA-256. Archiwum każdej platformy zawiera VST3, CLAP, obie instrukcje i informacje o licencjach.

Workflow produkuje paczki dla Windows x64, Linux x86-64 i macOS Universal. Nie obejmuje certyfikatów podpisywania, notaryzacji ani instalatorów. Wydanie binarne odpowiada kodowi z tagu i przypiętym źródłom zależności.
