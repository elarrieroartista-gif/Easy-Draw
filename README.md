# EASY DRAW

JUCE-based VST3/Standalone audio effect plugin project.

> Development build: the current effect algorithms are an initial prototype and have not yet been validated in FL Studio. See the build instructions and current limitations below.

## Build (Windows 11)

1. Install Visual Studio 2022 with the Desktop development with C++ workload and CMake.
2. Configure: `cmake -S . -B build -A x64`
3. Build: `cmake --build build --config Release`
4. The VST3 bundle is generated under `build/EasyDraw_artefacts/Release/VST3/`.

JUCE 8.0.6 is fetched by CMake from its official Git repository.

## Current prototype effects

Throw, Reverse, Stutter, Tape, Demon, Doubler, Phone and Delay. The algorithms and interface are under active development; this is source code, not a tested production release.
