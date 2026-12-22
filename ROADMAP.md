# Pure Keys roadmap

## 0.1 Alpha · foundation

Validate the three macOS bundles, Logic AU discovery, a VST3 host, MIDI devices and keyboard behavior. On an 8 GB M1 measure cold load, peak memory and callback times at 44.1 and 48 kHz with 64 and 128 sample blocks. Stress dense pedaled chords at 128 voices. Listen for release and stealing artifacts and check output headroom before live use.

## Acoustic piano

Verify tuning and listen across every key. Add background loading and bounded disk streaming for the full library. Listen for layer transitions, validate half-pedal calibration on hardware and tune resonance and pedal noise. Test in offline DAW renders and disconnected standalone sessions.

## Studio and worship

Add user-adjustable EQ, measured room impulses, MIDI mapping, legato transitions and short string articulations. Refine the initial preset controls and validate level matching with acoustic samples.

| Alpha preset | Musical target |
| --- | --- |
| Pure Grand | Natural acoustic piano |
| Glory Grand | Warm worship piano |
| Intimate | Soft, close dynamics |
| Presence | Piano with atmospheric pads |
| Majesty | Bright live projection |
| Pure Strings | Sustained chamber strings |

## Release preparation

Validate Windows standalone and VST3, code signing, macOS notarization, installation, offline library discovery, licensing and attribution. Require listening tests and performance measurements before release.

## Native standalone and iPad targets

- Preserve macOS Monterey universal standalone, AU and VST3 builds.
- Add native iPadOS standalone and AUv3 targets using JUCE, with a supported Xcode/iOS SDK and signing configuration.
- Responsive landscape layout, large touch controls, accessible preset browser, automatic collection themes and independent layer controls.
- CoreMIDI USB/Bluetooth input, sustain, audio route and interruption handling; offline sample storage in the app sandbox/shared container as appropriate.
- Profile memory, CPU, sample loading and latency on physical iPads; validate standalone and AUv3 host behavior before release.
- Keep desktop compatibility and existing sample libraries intact. iPad support is planned, not yet implemented.
