# EASY DRAW

JUCE-based VST3 / Standalone audio-effect project for Windows.

## Build on Windows 11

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

This repository is an in-progress prototype, **not yet a validated release**. The delay tap and modulated short-delay Doubler path have been corrected in the latest development commit. Several algorithms still need proper implementation and listening tests: Reverse is not yet a correct captured-buffer reverse, Stutter is currently a gating approximation rather than true retriggered looping, Pitch is not a pitch-shifter, and the waveform graphic is decorative rather than an input waveform display. Do not treat this build as production-ready.

Before release, validate the build in GitHub Actions, install the resulting VST3 in FL Studio, and test at common sample rates and buffer sizes.
