# APflex

APflex is a rhythmic audio effect available as **VST3** and **CLAP**. It applies independent patterns to signal level, panning, and filter cutoff, with LFO modulation, an enhancer, flanger, stereo delay, and reverb. APflex is created by **wavelogik**.

- [User guide](docs/USER.md)
- [Technical documentation](docs/TECHNICAL.md)
- [Changelog](CHANGELOG.md)
- [Releases and plug-in downloads](https://github.com/logik93/APflex/releases)

## Build from source

You need Git, CMake 3.25 or newer, a C++17 compiler, and access to GitHub to download dependencies pinned to specific commits. Use Visual Studio 2022 on Windows or the Xcode Command Line Tools on macOS. On Debian or Ubuntu, install the Linux development packages.

```sh
sudo apt-get install build-essential ninja-build pkg-config libasound2-dev libfreetype6-dev libfontconfig1-dev libgl1-mesa-dev libx11-dev libxext-dev libxinerama-dev libxrandr-dev libxcursor-dev libxcomposite-dev
```

Run these commands from the repository root. On Windows, add `-A x64` to the configure command with the Visual Studio generator. For a universal macOS build, add `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0`.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 3
ctest --test-dir build -C Release --output-on-failure
```

Find the plug-ins under `build/APflex_artefacts/Release/VST3` and `build/APflex_artefacts/Release/CLAP`.

## License

APflex is licensed under AGPL-3.0-only. The build uses the AGPLv3 option for JUCE, the GPLv3 option for the bundled VST3 SDK, and the MIT-licensed CLAP wrapper. The earlier MIT-licensed logisth reverb backend remains in the source tree. See the [third-party notices](licenses/THIRD-PARTY.md) for sources and licenses.
