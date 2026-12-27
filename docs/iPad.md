# Pure Keys for iPad • standalone alpha

The first target is an ARM64 iPad running iPadOS 16 or later, full screen in either landscape orientation. Use a Mac with Xcode, the iOS SDK, Git and CMake 3.22 or newer. No sample library is required to check the controls with the labeled synthetic test tone.

## Run on a device

1. In a terminal at the project root run `bash scripts/configure-ipad.sh` then `open build-ipad/PureKeys.xcodeproj`.
2. Select the PureKeys_Standalone scheme and your connected iPad. In Signing & Capabilities select your team and automatic signing. If the identifier is unavailable, assign one unique to your team. Enable Developer Mode on the iPad if prompted.
3. Run in Release configuration for performance tests. The GitHub workflow produces an unsigned device bundle for build verification. Installation requires signing in Xcode. TestFlight requires Apple Developer Program membership.

## Install instruments

Open the app once, then close it fully. In Files under On My iPad → Pure Keys, copy the unzipped folders directly into the app's Documents directory. Finder file sharing also works. Keep a backup elsewhere, since deleting the app removes local documents.

- **Samples** contains the individual Salamander FLAC files from the desktop installer.
- **Pure Strings** contains the 100 prepared string FLACs and credits.
- **Pure Upright** contains the optional upright library from the desktop installer.

Keep the license notices. See THIRD_PARTY.md. Restart after copying. Missing banks disable dependent presets. The main piano falls back to the labeled test tone. The app does not download instruments.

## Performance and controls

The standalone app preloads the libraries on a worker before starting audio. On devices reporting less than 5500 MiB RAM the standard Salamander FLAC bank uses eight attack layers (1, 3, 5, 7, 10, 12, 14, 16) and retains all other samples. Higher-memory iPads use all 16. These are initial settings, not a measured device memory guarantee. Banks stay in memory. Disk streaming, AUv3 and TestFlight distribution are outside this alpha.

Use the keyboard arrows to reach the full pitch range. Hide keys releases screen notes. Connect a USB MIDI controller, then select MIDI Learn and a mixer control. Move a fader through the current value. Check pickup, sustain, disconnect and reconnect, and saved mappings after backgrounding.

## Device validation still required

Check touch chords and simultaneous knob movement, both landscape orientations, background playback, interruptions, audio route changes and recovery. Measure launch time, peak memory, CPU, latency and dropouts with sustained worship layers at 44.1 and 48 kHz. Check the default 128-voice pool under load before relying on this for live performance.

## Fast local preview on an Apple Silicon Mac

Install full Xcode and an iOS 16 or later simulator runtime, then open Xcode once. Ensure an iPad simulator exists under Window → Devices and Simulators. Unzip the source and run `bash Start-iPad.command` from the extracted folder. The launcher downloads and checks CMake and JUCE locally, compiles for the simulator and launches the app. Rotate the simulator to landscape if needed.

The launcher copies missing sample folders from ~/Music/Pure Keys into the simulator, which takes extra disk space. It works without any libraries using the synthetic fixture. To configure the project for a connected iPad instead, run `bash Start-iPad.command device`, then select your signing team and iPad in Xcode. A simulator cannot establish real-world MIDI or audio latency.
