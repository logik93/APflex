# APflex

APflex to rytmiczny efekt audio w formatach **VST3** i **CLAP**. Nakłada na sygnał niezależne sekwencje głośności, panoramy i częstotliwości filtra. Łączy je z modulacją LFO, enhancerem, flangerem, delayem stereo i pogłosem. Autorem projektu jest **wavelogik**.

- [Instrukcja użytkownika](docs/USER.md)
- [Dokumentacja techniczna](docs/TECHNICAL.md)
- [Historia zmian](CHANGELOG.md)
- [Wydania i paczki dla DAW](https://github.com/logik93/APflex/releases)

## Budowanie ze źródeł

Wymagania to Git, CMake 3.25+, kompilator C++17 i dostęp do GitHuba na czas pobrania zależności przypiętych do commitów. Użyj Visual Studio 2022 na Windowsie i Xcode Command Line Tools na macOS. Na Debianie lub Ubuntu zainstaluj pakiety deweloperskie Linuksa.

```sh
sudo apt-get install build-essential ninja-build pkg-config libasound2-dev libfreetype6-dev libfontconfig1-dev libgl1-mesa-dev libx11-dev libxext-dev libxinerama-dev libxrandr-dev libxcursor-dev libxcomposite-dev
```

Z katalogu repozytorium uruchom poniższe polecenia. Na Windowsie do pierwszego polecenia dodaj `-A x64`, używając domyślnego generatora Visual Studio. Aby zbudować obie architektury macOS w jednej paczce, dodaj `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0`.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 3
ctest --test-dir build -C Release --output-on-failure
```

Wtyczki znajdziesz w `build/APflex_artefacts/Release/VST3` oraz `build/APflex_artefacts/Release/CLAP`.

## Licencja

Kod APflex jest udostępniony na licencji AGPL-3.0-only. JUCE używa wariantu AGPLv3, a dołączony SDK VST3 wariantu GPLv3. Wrapper CLAP i pogłos logisth korzystają z licencji MIT. Szczegóły i źródła zależności znajdują się w [informacjach o licencjach](licenses/THIRD-PARTY.md).
