# EASY DRAW

JUCE-based VST3 / Standalone audio-effect project for Windows.

## Build on Windows 11

The Windows GitHub Actions workflow builds the VST3 on pushes to `development` or `main` and uploads a ZIP artifact when Actions is enabled for the repository.

1. Install Visual Studio 2022 with **Desktop development with C++** and CMake.
2. Open a Developer PowerShell in this folder.
3. Configure: `cmake -S . -B build -A x64`
4. Compile: `cmake --build build --config Release --target EasyDraw_VST3`
5. The VST3 bundle should be in `build/EasyDraw_artefacts/Release/VST3/`.

JUCE 8.0.6 is fetched by CMake from the official JUCE repository.

## Included controls and effects

- Effect selector: Throw, Reverse, Stutter, Tape, Demon, Doubler, Phone, Delay.
- Global Mix, Amount, Time, Pitch and Feedback controls.
- Parameter state is saved/restored by the host.
- A GitHub Actions workflow is provided at `.github/workflows/build-windows.yml` to build a Windows VST3 artifact.

## Development status — prototype

This repository is an in-progress prototype, **not yet a validated release**. The latest development code includes a captured-audio segment buffer for Reverse (playing the preceding captured segment backwards) and Stutter (repeating the preceding captured segment). The delay tap and modulated short-delay Doubler path are also implemented.

Important limitations remain: Pitch is not a pitch-shifter (in Demon it currently changes output gain); Tape, Phone and Demon are simplified effect approximations; Throw and Delay currently share the same delay algorithm; and the waveform graphic is decorative rather than a live input waveform display. The audio code has not yet been compiled or listening-tested, so behavior and build success are not guaranteed.

Before release, validate the build in GitHub Actions, install the resulting VST3 in FL Studio, and test at common sample rates and buffer sizes. Do not treat this build as production-ready.
