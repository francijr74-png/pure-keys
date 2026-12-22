# Pure Keys engineering instructions

Build a studio and worship piano for live performance. Prioritize natural tone, dynamics and reliable low latency on an Apple M1 with 8 GB RAM. Keep Windows support viable.

- Use C++20, CMake and pinned JUCE. Maintain Standalone and VST3 plus AU on macOS.
- Keep DSP independent of JUCE. Keep sample data immutable during rendering. Never allocate, lock, wait, log, access files or destroy shared resources on the audio thread.
- Preserve 88 keys, MIDI timing, sustain and a bounded 128-voice pool. Test voice exhaustion and release behavior.
- Use synthetic fixtures in CI and label test tones in the UI. Never commit sample libraries, proprietary Keyscape material, build products or credentials.
- Review dependency licenses and update THIRD_PARTY.md. Get approval before adding paid dependencies.
- Keep the live UI minimalist, matte black and champagne gold. Avoid inactive controls.
- Run CTest, build affected formats where possible and report the precise platform, failures and untested areas. Measure CPU, latency and peak RAM on target hardware before making performance claims.
