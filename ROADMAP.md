# Pure Keys roadmap

## 0.1 Alpha · foundation

Validate the three macOS bundles, Logic AU discovery, a VST3 host, MIDI devices and keyboard behavior. On an 8 GB M1 measure cold load, peak memory and callback times at 44.1 and 48 kHz with 64 and 128 sample blocks. Stress dense pedaled chords at 128 voices. Listen for release and stealing artifacts and check output headroom before live use.

## Acoustic piano

Audit the chosen Salamander package, verify tuning and velocity boundaries against its SFZ and listen across every key. Add shared sample storage, background loading and bounded disk streaming for the full library. Improve interpolation, layer transitions, velocity curves, release samples, sympathetic resonance and pedal noise. Test in offline DAW renders and disconnected standalone sessions.

## Studio and worship

Add parametric EQ, studio reverb, atmospheric pads, MIDI mapping and seamless preset transitions. Introduce an instrument selector and Tone, Reverb and Pad controls with the corresponding DSP.

| Planned preset | Musical target |
| --- | --- |
| Pure Grand | Natural acoustic piano |
| Glory Grand | Warm worship piano |
| Intimate | Soft, close dynamics |
| Presence | Piano with atmospheric pads |
| Majesty | Bright live projection |

## Release preparation

Validate Windows standalone and VST3, code signing, macOS notarization, installation, offline library discovery, licensing and attribution. Require listening tests and performance measurements before release.
