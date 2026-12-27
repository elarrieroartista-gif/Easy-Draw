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
- Global Mix, Amount, Time, Pitch and Feedback controls, with short parameter ramps to reduce zipper noise and clicks.
- Parameter state is saved/restored by the host.
- Reverse and Stutter use completed audio segments and update segment lengths at boundaries.
- Pitch uses a dual-tap, crossfaded delay-line pitch-shifting stage with a range of -12 to +12 semitones.
- A live input-level history display in the editor, fed by lock-free atomic metering.
- The host-reported effect tail is set to cover long feedback echoes.
- A GitHub Actions workflow builds and packages the Windows VST3.

## Current validation status

The project has successfully compiled and packaged on GitHub Actions for Windows. The DSP paths are implemented as distinct algorithms, including delay/feedback, reverse playback, segment repetition, saturation, modulated doubling, telephone band limiting and a global pitch-shift stage.

A successful compile does **not** certify sound quality or compatibility with every host. The plugin still requires listening tests in FL Studio at common sample rates and buffer sizes. In particular, verify pitch-shift artifacts, reverse/stutter timing, feedback stability, stereo behavior and automation while playback is running. The editor's display is a live input-level history meter, not a sample-accurate waveform editor.

## Installation

Copy the extracted `EASY DRAW.vst3` bundle to `C:\\Program Files\\Common Files\\VST3`, then rescan plugins in FL Studio.
