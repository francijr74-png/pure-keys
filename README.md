# Pure Keys · 0.1 Alpha

![Pure Keys alpha editor](docs/editor.png)
Studio & Worship Piano is a C++20 sample instrument for stereo output. It starts with **Synthetic Test** when no compatible WAV or FLAC bank is found. These generated tones are for engineering checks only. No commercial piano assets or recordings are bundled.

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

Run `bash scripts/Install-Salamander.command` on macOS or Linux. The installer downloads the FreePats V3+20200602 archive (708 MiB), verifies its SHA-256, and installs the original samples and notices in `~/Music/Pure Keys/Samples`. Allow 2 GB of temporary disk space. An existing Samples folder is left untouched. To install offline pass the downloaded tar.gz as the first argument. See [recording credits](THIRD_PARTY.md).

Reopen the app and close existing plugin instances to reload. Check for **641 samples** under the preset name. The full bank has 480 attacks, 88 hammer releases 69 harmonic samples and four alternating pedal recordings. The first load is synchronous and can take tens of seconds. During playback the shared bank requires no file access.

You can instead put stereo WAV or FLAC files in the same directory using names like A0v1.wav, C4v8.wav or D#4v16.wav. Use one bank per directory. The environment variable PURE_KEYS_SAMPLES overrides this path. Invalid matching files, a missing bank or exceeding the 1792 MiB packed payload limit selects Synthetic Test.

Attack selection uses the closest root, then closest layer. Banks with rel1 through rel88 style key releases use the Salamander velocity boundaries. Other banks use 16 equal bands. Pure Keys interprets filenames directly and does not parse SFZ. The preset curves reshape MIDI velocity before layer selection. Harmonic samples respond to pedal-down playing, open related strings and damper closure. This is an approximation of sympathetic resonance. The undamped treble starts at MIDI 89.

For a complete acoustic smoke test, run the following after installation. Use new output paths as the files are overwritten.

```sh
PURE_KEYS_VERIFY=1 build/instrument_tests "$PWD/editor.png" "$PWD/presets.wav"
```

## Pure Strings

![Pure Strings editor](docs/strings.png)

Extract Pure-Strings-Library.zip and place the **Pure Strings** folder directly inside **~/Music/Pure Keys/**. The folder should contain 100 FLAC files, LICENSE.txt and Credits.txt. Reopen the application or all instances of the plugin. Select Pure Strings in the preset menu. The entry stays disabled when no valid string bank is installed. The piano installer is independent. PURE_KEYS_STRINGS can point to a different absolute folder.

The sustained vibrato patch combines a solo contrabass and cello, viola and violin sections. Adjacent sections overlap around MIDI 40, 54 and 68. Two recorded dynamics crossfade with velocity. A note can use up to four of the shared 128 sample voices. The extremes of the 88-key keyboard transpose the closest available recordings. Sustains use crossfaded loops. The patch does not include true legato transitions, pizzicato or short articulations.

To rebuild the library from the [pinned VSCO CE sources](https://github.com/sgossner/VSCO-2-CE/tree/440300901dfe9275fd84e0b7763af1f8443ae62e), install NumPy and SoundFile, then run the command below with your checkout path.

```sh
python3 scripts/prepare_strings.py /path/to/VSCO-2-CE "$HOME/Music/Pure Keys/Pure Strings"
```

Pass two additional absolute output paths to the acoustic smoke test for a Pure Strings screenshot and a 20-second string render. Use new paths.

## Piano response

The engine uses four-point cubic interpolation with linear endpoints and equal-power crossfades around Salamander velocity boundaries. Continuous CC64 values below 64 extend damping progressively. Values of 64 and above sustain and can catch a still-audible release. A switch pedal gives only on/off behavior. Recorded damper and pedal sounds complement 24 modeled resonances driven by the output of open strings. Three smoothed preset EQ bands shape body at 180 Hz, mids at 720 Hz and detail at 3.2 kHz.

## Architecture

- **src/Bank.h** decodes the bank synchronously at instance construction. **src/Fixture.h** generates fallback samples. A long load can delay opening. Instances in the same loaded module share an immutable bank. FLAC and WAV data are converted to signed 16-bit values with a separate float scale for every 256 stereo frames. This trades some precision for lower RAM usage.
- **src/Engine.h** maps 88 × 16 zones during preparation. A fixed pool of 128 voices handles pitch, velocity gain, per-channel pedal, attack, release and smoothed master gain. Stealing prefers auxiliary sounds, then releasing voices, then sustained voices, then held voices, oldest first. The outgoing value decays briefly to soften discontinuities.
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

Tone adjusts high frequency detail above roughly 1 kHz. Reverb blends a generated 2.6-second stereo hall impulse response using JUCE partitioned convolution. It includes early reflections and a diffuse tail with frequency-dependent decay. Pad adds a soft stereo harmonic layer that swells with each sample voice and ends with it. Tone and reverb ramp over 80 ms. Pad uses a 40 ms smoothing time constant. Preset changes preserve voices and reverb tails. Double-click a knob to return to its factory default.

To render a synthetic comparison on a machine without a local bank, pass the instrument_tests executable two absolute paths for the editor PNG and the output WAV. The five presets play in menu order for 8 seconds each. The WAV destination will be overwritten.

## Orchestral and worship presets

![Worship blend control](docs/worship.png)

The browser groups the 17 sounds under Piano, Orchestral and Worship. Favorites appear at the top. Install Pure Strings to enable the ensemble presets. The four piano and string combinations also require a local piano bank. Piano and strings share 128 sample voices, so overlaps and octave layers reduce the number of simultaneous notes.

| Orchestral | Arrangement |
| --- | --- |
| Pure Strings | Full ensemble |
| Chamber Strings | Cellos, violas and violins with a shorter release and less room |
| Warm Strings | Cellos and violas with a gradual attack |
| High Strings | Violas and violins |
| Low Strings | Contrabass and cellos |
| Cinematic Strings | Full ensemble with octave doubling in the middle register |

The six worship sounds are Glory Strings, Heaven Strings, Pure Grand + Strings, Glory Grand + Strings, Intimate Piano + Strings and Majesty Piano + Strings. Glory Strings combines a warm ensemble with a pad. Heaven Strings adds airy octave layers. Intimate Piano uses only cellos and violas, while Majesty adds octave doubling.

**Blend** appears between Pad and Volume on worship presets. At 0% the recorded strings fade out, leaving piano or pad and any remaining reverb tail. At 50% you hear the preset's original balance. At 100% the string gain doubles relative to that balance. Double-click to reset. The knob works on sustained notes, supports automation, stays set between worship presets and saves with the instance. Pad is independent. With a strings-and-pad preset, setting both Blend and Pad to zero leaves no new sound.

For a full library check, pass a fifth argument to instrument_tests after the two PNG/WAV pairs. Use an absolute output directory for the 12 combination renders and three editor snapshots. Existing files with those names will be overwritten.

### MIDI Learn

Connect an Akai or another controller set to send absolute 7-bit CC values. In a DAW, route notes and CC messages to the instrument. Some hosts consume CCs for their own control surfaces.

1. Open **MIDI Learn** and choose Piano, Strings, Pad, Tone, Reverb, Delay or Master.
2. Move one hardware knob or fader. The next CC sets the channel and number. Sustain (64) and channel mode messages (120–127) stay reserved.
3. Move through the displayed value to pick it up. This prevents the first movement from jumping to a different level. Pick up again after a preset or automation changes the value.
4. Reopen the menu to see assignments, cancel learning or unlearn a control. Learning an existing channel and CC moves it to the new control.

Assignments survive a normal standalone quit. Plug-ins store them per instance in the saved host project. Older sessions start unmapped with Delay at zero. Delay adds a 375 ms stereo echo before Master. Set Delay to zero for the original dry and reverb paths.

## iPad standalone alpha

See the [iPad setup and testing guide](docs/iPad.md) for Xcode, signing, sample installation and device checks.
