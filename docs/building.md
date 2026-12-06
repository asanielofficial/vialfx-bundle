# Building, testing and releasing

## Repository layout

| Path | What is in it |
|---|---|
| `core/` | The shared plugin code: processor (`effect_plugin`), editor, header bar, settings page, state |
| `plugins/CMakeLists.txt` | One `vitalfx_add_plugin(...)` call per plugin, plus the CLAP and LV2 targets |
| `vendor/vital/` | Vital's source (GPL-3.0) with our changes, including its patched JUCE 6.0.5 modules; the exact upstream commit is in `vendor/vital/UPSTREAM.txt` |
| `tests/` | `host_test.cpp` (headless VST3 host test) and `lv2_host_test.cpp` (lilv-based LV2 host test) |
| `tools/` | `lv2_ttl_gen.cpp` (writes an LV2 bundle's `.ttl` files after the build) and the empty `AppConfig.h` the LV2 wrapper needs |
| `.github/workflows/` | `build.yml`, `test-build.yml`, `release.yml` |

Every plugin is the same program compiled once per effect (`VITALFX_EFFECT`); `EffectKind` selects the module.

## Building

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Build outputs are under `build/plugins/<Name>_artefacts/Release/{VST3,CLAP,LV2,AU}/`.

Linux needs JUCE's usual dev packages (X11, freetype, ALSA, OpenGL, curl):

```
sudo apt-get install build-essential ninja-build pkg-config libasound2-dev libfreetype6-dev libgl1-mesa-dev \
  libcurl4-openssl-dev libx11-dev libxext-dev libxinerama-dev libxrandr-dev libxcursor-dev
```

### CMake options

| Option | Default | What it does |
|---|---|---|
| `VITALFX_ONLY` | all | Semicolon list of plugins to build, e.g. `"Reverb;Delay"` |
| `VITALFX_ENABLE_CLAP` | ON | Also build CLAP (via clap-juce-extensions) |
| `VITALFX_ENABLE_LV2` | ON | Also build LV2 (JUCE 6's legacy LV2 wrapper) |
| `VITALFX_BUILD_TESTS` | ON | Build `vialfx_host_test` |

VST3 is always built; AU is added automatically on macOS. You can build a single target, for example
`cmake --build build --target Reverb_VST3` (also `_LV2`, `_CLAP`, `_AU`).

## Formats

- **VST3 / AU:** JUCE 6.0.5's own wrappers.
- **CLAP:** [clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions).
- **LV2:** JUCE 6.0.5 still contains the Projucer-era wrapper `juce_LV2_Wrapper.cpp`. CMake compiles it as an extra
  module target (`<Name>_LV2`) per plugin, then runs `vialfx_lv2_ttl_gen`, which loads the built library, calls its
  `lv2_generate_ttl` and writes `manifest.ttl` and `<name>.ttl` into the `.lv2` bundle. Our patch to the wrapper
  connects to X11 on the message thread first, which avoids a deadlock when a host opens the editor from its own
  thread. URIs are `urn:vialfx:<Name>`; the LV2 class comes from a table in `plugins/CMakeLists.txt`.
  Presets and time position are switched off for LV2 (`JucePlugin_WantsLV2Presets=0`, `...TimePos=0`).
- **Hidden MIDI parameters:** `MIDI_CC TRUE` on a plugin (only the Resonator) turns on JUCE's VST3 MIDI CC
  emulation so pitch bend, slide and pressure reach the plugin.

## Tests

- `vialfx_host_test` loads a built VST3 in a headless host and checks its parameters, audio, bypass and state, plus
  effect-specific modes: `--pitch`, `--utility`, `--shifter`, `--vibrato`, `--tremolo`, `--morph`, `--resonator`,
  `--keytrack`, `--modes`, `--editor` and `--editor-only [--audio]`. Linux needs an X server; CI uses `xvfb-run`.
- `lv2_host_test` loads an LV2 plugin through lilv, feeds it a sine and checks the output is finite and not silent.
  Build it with `g++ -std=c++17 tests/lv2_host_test.cpp $(pkg-config --cflags --libs lilv-0 x11) -ldl -o lv2_host_test`
  (on macOS drop `x11`), then run `LV2_PATH=<folder with .lv2 bundles> ./lv2_host_test urn:vialfx:Reverb`. On Linux
  `--ui <seconds>` also opens the editor in an X window (set `LV2_SHOT=<file.png>` to take a screenshot).

## GitHub Actions

| Workflow | What it does |
|---|---|
| **Build VialFX-Bundle** (`build.yml`) | Full build on Windows, Linux and macOS with all formats and the host tests; collects the portable archives. Run it on demand from the Actions tab; a run on `main` also refreshes the nightly pre-release. |
| **Test build** (`test-build.yml`) | One platform (Windows or Linux), VST3 only, optionally LV2 and a single plugin, as one zip. For trying a change quickly. |
| **Publish release** (`release.yml`) | Turns the artefacts of a finished full build into a GitHub release. Inputs: `run_id` (the build run) and `tag` (for example `v1.4`). |

Pushing to `main` does not start any of them.

## Releasing

1. Update the version in `CMakeLists.txt`, `VERSION` in `build.yml`, the default tag and title in `release.yml`,
   `README.md` and `RELEASE_NOTES.md`.
2. Run **Build VialFX-Bundle** on `main` and wait for all jobs to pass.
3. Run **Publish release** with that run's id and the tag. It publishes the Windows and macOS zips and the Linux
   tar.gz as the latest release.

## Contributing

Issues and pull requests are welcome. Keep changes to `vendor/vital` small and mention them in the pull request, since
they diverge from upstream. Run the host tests before sending a change that touches DSP or state.
