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
