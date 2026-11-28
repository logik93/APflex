# APflex development

- Write code, UI strings, documentation, commit messages, and release notes in English.
- Build VST3 and CLAP from the shared processor. Preserve released parameter IDs and project-state compatibility.
- For each project update, increment the CMake version, update the user and technical guides as needed, and add an English changelog entry.
- Build both formats and run CTest before pushing the version tag. The release workflow builds and tests the tagged source for Linux, Windows, and macOS.
- Create a new tag for each release and keep existing release tags intact. The first tag is `v0.1` for CMake version `0.1.0`. Use full versions for subsequent tags.
