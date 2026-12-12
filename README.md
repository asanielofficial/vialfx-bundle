# VialFX-Bundle

VialFX-Bundle is a set of seventeen audio effect plugins, each one a module from the effects tab of the open-source
synthesizer [Vital](https://github.com/mtytel/vital) (and a few new ones in the same style), as its own plugin in
its own window: **Vial Chorus, Compressor, Delay, Distortion, EQ, Filter, Flanger, Phaser, Reverb, Pitch Shifter,
Utility, Freq Shifter, Vibrato, Tremolo, Morph, Resonator and Ultracomb.** It is built from GPLv3 source code (see
[License](#license) for the origin of the code) and shares its look, skins and presets with the main
[VialFX](https://github.com/asanielofficial/vialfx) plugin.

**Contents:** [Install](#install) · [Highlights](#highlights) · [The plugins](#the-plugins) ·
[Documentation](#documentation) · [Platforms](#supported-platforms-and-hosts) · [Building](#building) ·
[Known limitations](#known-limitations)

## Install

The easiest way is [VialLauncher](https://github.com/asanielofficial/VialLauncher): it installs the bundle and keeps it
up to date. To install by hand, download an archive from the
[latest release](https://github.com/asanielofficial/vialfx-bundle/releases/latest), copy the plugin folders for your
format into your system plugin folders and rescan in your DAW:

| File | What it is |
|---|---|
| `VialFX-Bundle-1.4.1-windows.zip` | `VST3/`, `CLAP/`, `LV2/` |
| `VialFX-Bundle-1.4.1-linux.tar.gz` | `VST3/`, `CLAP/`, `LV2/` |
| `VialFX-Bundle-1.4.1-macos.zip` | `VST3/`, `CLAP/`, `LV2/`, `AU/` (universal; ad-hoc signed, allow it once in Privacy & Security) |

| Format | Windows | Linux | macOS |
|---|---|---|---|
| VST3 | `C:\Program Files\Common Files\VST3` | `~/.vst3` | `/Library/Audio/Plug-Ins/VST3` |
| CLAP | `C:\Program Files\Common Files\CLAP` | `~/.clap` | `/Library/Audio/Plug-Ins/CLAP` |
| LV2 | `C:\Program Files\Common Files\LV2` | `~/.lv2` | `/Library/Audio/Plug-Ins/LV2` |
| AU | | | `/Library/Audio/Plug-Ins/Components` |

Details, first-launch steps and format advice are in [docs/installing.md](docs/installing.md). The newest `main` build
is the [nightly pre-release](https://github.com/asanielofficial/vialfx-bundle/releases/tag/nightly), meant for testing.
Version 1.3 also has installers; from 1.4 on, VialLauncher replaces them.

## Highlights

- **Seventeen separate plugins** instead of one rack: load only what a track needs, in any order, in any host.
- **Vital's own DSP and look**: each effect is the module from Vital's effects tab, with its animated displays, tempo
  sync and keytracking (Filter follows incoming MIDI notes).
- **New effects in the same style:** Pitch Shifter (four engines with formant control), Utility, Freq Shifter, Vibrato,
  Tremolo, Morph (spectral and warp modes with drawn curves and wavetables) and Resonator (a tuned resonator with
  MIDI, MPE and microtonal tuning) and Ultracomb (flanger, phaser and frequency shifter in series with moving notches).
- **Skins:** `.vialskin` files, a full **Skin Editor** with bins, glow, gradients and bevels, and **Sync all** to
  restyle every plugin at once.
- **Resizable windows** with locked proportions, a preset browser, a built-in volume slider and level meter.
- **Formats:** VST3, CLAP and LV2 on Windows, Linux and macOS (universal), plus AU on macOS.

## The plugins

| | |
|---|---|
| <img src="docs/images/chorus.png" alt="Vial Chorus" width="100%"><br>**Vial Chorus** | <img src="docs/images/compressor.png" alt="Vial Compressor" width="100%"><br>**Vial Compressor** |
| <img src="docs/images/delay.png" alt="Vial Delay" width="100%"><br>**Vial Delay** | <img src="docs/images/distortion.png" alt="Vial Distortion" width="100%"><br>**Vial Distortion** |
| <img src="docs/images/eq.png" alt="Vial EQ" width="100%"><br>**Vial EQ** | <img src="docs/images/filter.png" alt="Vial Filter" width="100%"><br>**Vial Filter** |
| <img src="docs/images/flanger.png" alt="Vial Flanger" width="100%"><br>**Vial Flanger** | <img src="docs/images/phaser.png" alt="Vial Phaser" width="100%"><br>**Vial Phaser** |
| <img src="docs/images/reverb.png" alt="Vial Reverb" width="100%"><br>**Vial Reverb** | <img src="docs/images/pitch-shifter.png" alt="Vial Pitch Shifter" width="100%"><br>**Vial Pitch Shifter** |
| <img src="docs/images/utility.png" alt="Vial Utility" width="100%"><br>**Vial Utility** | <img src="docs/images/freq-shifter.png" alt="Vial Freq Shifter" width="100%"><br>**Vial Freq Shifter** |
| <img src="docs/images/vibrato.png" alt="Vial Vibrato" width="100%"><br>**Vial Vibrato** | <img src="docs/images/tremolo.png" alt="Vial Tremolo" width="100%"><br>**Vial Tremolo** |
| <img src="docs/images/morph.png" alt="Vial Morph" width="100%"><br>**Vial Morph** | <img src="docs/images/resonator.png" alt="Vial Resonator" width="100%"><br>**Vial Resonator** |
| <img src="docs/images/ultracomb.png" alt="Vial Ultracomb" width="100%"><br>**Vial Ultracomb** | |

| Plugin | What it is |
|---|---|
| **Vial Chorus** | Voices, delay, feedback, mod depth and tempo sync |
| **Vial Compressor** | Multiband compressor with its band display |
| **Vial Delay** | Stereo delay with sync, feedback and filtering |
| **Vial Distortion** | Vital's types plus Tube, Saturator and Overdrive |
| **Vial EQ** | Three-band EQ with its response display |
| **Vial Filter** | Vital's filter models plus the Other category, drive and MIDI Keytrack |
| **Vial Flanger** | Flanger with sync and feedback |
| **Vial Phaser** | Phaser with sync and feedback |
| **Vial Reverb** | Size, decay, filter and chorus controls |
| **Vial Pitch Shifter** | Four engines with formant control and latency settings |
| **Vial Utility** | Gain, pan, width, Haas delay, mono bass, polarity, channel swap, DC filter, level meter |
| **Vial Freq Shifter** | Single-sideband frequency shifting with feedback |
| **Vial Vibrato** | Two vibrato voices with rate, amount and sync |
| **Vial Tremolo** | Two tremolo voices with rate, amount and sync |
| **Vial Morph** | Spectral morph and distortion warp with drawn curves and wavetables |
| **Vial Resonator** | Tuned resonator (Comb, Modal, String, Formant) with MIDI, MPE and Scala tuning |
| **Vial Ultracomb** | Stacked flanger, phaser and frequency shifter whose notches keep sliding across the spectrum |

Every plugin has the same window layout (top bar with spectrum, preset browser, volume and level meter, settings cog; the effect below). Full descriptions, the Morph and Resonator guides, the settings page and presets are in [docs/plugins.md](docs/plugins.md).

## Documentation

- [Installing](docs/installing.md): folders for every format and platform, macOS first launch, which format to use, LV2 notes
- [The plugins](docs/plugins.md): every plugin, Resonator and Morph in depth, settings, presets, automation
- [Skins](docs/skins.md): choosing, syncing and editing skins
- [Troubleshooting](docs/troubleshooting.md): plugin not found, MIDI routing, tempo sync, latency, blank editor
- [Building](docs/building.md): layout, CMake options, formats, tests, CI and releasing
- [Release notes](RELEASE_NOTES.md) and [NOTICE](NOTICE.md)

## Supported platforms and hosts

- **Platforms:** Windows (x64), Linux (x64) and macOS (universal x86_64 + arm64, 10.13+).
- **Formats:** VST3 and CLAP everywhere, LV2 everywhere (URIs `urn:vialfx:<Name>`), AU on macOS.
- **Testing:** Windows and Linux are tested by hand. The LV2 builds are checked in CI with a lilv host (audio on Linux
  and macOS) and the Linux editor was opened in an LV2 host window. The macOS builds, the Windows and macOS LV2 builds
  and AU have not been tried in a real DAW yet.
- **Automation:** only the effect's own parameters, bypass and the volume are exposed to the host.

## Building

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Options, Linux packages, tests, CI workflows and the release steps are in [docs/building.md](docs/building.md).

## Known limitations

- The macOS builds are ad-hoc signed (not notarized) and have had limited testing on real hardware; AU has not been
  tried in a host.
- LV2 versions don't receive host tempo or position yet (tempo sync uses the plugin's own tempo) and have an empty
  host preset list.
- Drawn curves and wavetables in Vial Morph are saved with the preset but cannot be automated. (The Random Amplitudes dice and seed can.)
- Vial Resonator supports Scala scale files but not MTS-ESP, and has had little testing on macOS. Its VST3 shows the
  host a long list of hidden MIDI parameters.
- Vial Morph leaves out Vocode, FM and RM, which need a sidechain lane the effect does not have.
- Vial Morph reports its FFT size as latency while a spectral mode is active (up to about 0.74 s at 32768); use your
  host's delay compensation.
- Oversampling above 2x slightly rolls off the top end.

Found a bug? Please [open an issue](https://github.com/asanielofficial/vialfx-bundle/issues) with your host, platform
and the plugin version.

## Acknowledgements

**Matt Tytel.** VialFX-Bundle would not exist without him. It is built on the open-source synthesizer code he wrote
and released under the GPLv3, including the DSP, the interface and the modified JUCE modules. Thank you for
sharing that work openly so that others can learn from it and build on it. VialFX-Bundle is an independent project
and is not affiliated with or endorsed by him or Vital Audio.

**-LightningPig** made the art for VialFX. Thank you for giving the plugins their look.

**Every tester.** Thank you to everyone who installed early builds, reported bugs and sent screenshots.

## License

GPL-3.0-or-later, see [LICENSE](LICENSE). This project contains code from [Vital](https://github.com/mtytel/vital)
by Matt Tytel (GPL-3.0), vendored under `vendor/vital` (see `vendor/vital/UPSTREAM.txt` for the exact commit), and
Vital's modified JUCE 6.0.5 modules. If you distribute builds you must comply with that license, including making the
corresponding source available. Additional conditions inherited with the source code are listed in
[NOTICE.md](NOTICE.md).
