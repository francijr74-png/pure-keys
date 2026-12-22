# Pure Keys · 0.1 Alpha

![Pure Keys alpha editor](docs/editor.png)
Studio & Worship Piano is a C++20 sample instrument for stereo output. It starts with **Synthetic Test** when no compatible WAV bank is found. These generated tones are for engineering checks only. No commercial piano assets or recordings are bundled.

## Build on an Apple Silicon Mac

Install Xcode with command line tools, Git and CMake 3.22 or newer. The first configuration downloads JUCE 8.0.6 at the commit pinned in CMakeLists.txt. To use a local checkout add `-DFETCHCONTENT_SOURCE_DIR_JUCE=/absolute/path/to/JUCE`.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
open "build/PureKeys_artefacts/Release/Standalone/Pure Keys.app"
```

AU and VST3 bundles are in sibling AU and VST3 directories. For local host testing copy the component to ~/Library/Audio/Plug-Ins/Components and the VST3 to ~/Library/Audio/Plug-Ins/VST3, then rescan. CI builds and archives these bundles on macOS. Signing for distribution and notarization are pending.

Select an audio output and MIDI input in standalone settings or create an instrument track in a host. Start with low monitor volume. Click or drag across the keyboard, play A0 through C8 from a MIDI controller, hold CC64 at 64 or above and release below 64. Volume is host automatable. Dense chords can exceed full scale.

## Load a local library

1. Review [licenses and attribution](THIRD_PARTY.md). Use a small selection of stereo WAV attack samples. Convert FLAC files separately if necessary.
2. Put the files directly in the system Music folder under `Pure Keys/Samples`. Use names such as `A0v1.wav`, `C4v8.wav`, `D#4v16.wav`. Middle C is C4, sharp signs are literal, and velocity indices run from 1 to 16.
3. Reopen the application or recreate the plugin instance. Check for **Stereo Samples** and the file count. Unrecognized names are ignored. Invalid matched files, an empty bank or exceeding 384 MiB of decoded stereo floats per instance selects Synthetic Test.

The loader is a subset importer. It does not parse SFZ or load a complete multi-gigabyte Salamander library. It selects the closest root then closest layer, dividing MIDI velocity into 16 bands. Sparse banks stretch across missing keys. Samples play once with linear interpolation and a short release. Auditioning with the actual recordings is pending.

## Architecture

- **src/Bank.h** decodes the bank synchronously at instance construction. **src/Fixture.h** generates fallback samples. A long load can delay opening. Each instance owns its samples.
- **src/Engine.h** maps 88 × 16 zones during preparation. A fixed pool of 128 voices handles pitch, velocity gain, per-channel pedal, attack, release and smoothed master gain. Stealing prefers releasing voices, then sustained voices, then held voices, oldest first. The outgoing value decays briefly to soften discontinuities.
- **src/Instrument.cpp** provides JUCE processor, volume state and editor. External MIDI splits rendering at event offsets. The editor communicates through lock-free key states on channel 16, polled once per block. Very short UI taps can be missed. The render path uses preallocated storage, no file access and no explicit locks.
- **tests/** contains DSP checks, a check for ordinary C++ new and new[] calls in the engine during rendering and MIDI, and a JUCE integration test using generated WAVs. For a dependency-free engine check use the commands below.

```sh
cmake -S . -B build-core -DBUILD_INSTRUMENT=OFF
cmake --build build-core
ctest --test-dir build-core --output-on-failure
```

Other platforms omit AU. Linux builds require JUCE's ALSA, X11, FreeType and Fontconfig development packages. See [the roadmap](ROADMAP.md) for planned features and hardware validation.

## Live controls

Use **Play chord** to audition the current sound for 1.2 seconds. Click again to release it early. **All notes off** clears held notes and sustain on every channel. Double-click Volume to return to 70%. The voice count includes sustained and releasing notes. The original AI-generated grand piano illustration is decorative. Check Current Sound to see which audio bank is loaded.

Run the instrument_tests executable with an absolute PNG destination to capture the editor.

## Presets and sound controls

Choose Pure Grand, Glory Grand, Intimate, Presence or Majesty at the top of the editor. These are five settings for the same loaded bank. Favorite places a sound first in the menu. Favorites and current controls are saved with the instance. Selecting another preset replaces manual tone, reverb and pad edits. Master volume stays independent.

Tone adjusts high frequency detail above roughly 1 kHz. Reverb blends in a stereo JUCE room. Pad adds a soft stereo harmonic layer that swells with each sample voice and ends with it. Tone and reverb ramp over 80 ms. Pad uses a 40 ms smoothing time constant. Preset changes preserve voices and reverb tails. Double-click a knob to return to its factory default.

To render a synthetic comparison on a machine without a local bank, pass the instrument_tests executable two absolute paths for the editor PNG and the output WAV. The five presets play in menu order for 3.2 seconds each. The WAV destination will be overwritten.
