# Installing VialFX-Bundle

The easiest way is [VialLauncher](https://github.com/asanielofficial/VialLauncher), which installs the bundle and keeps
it up to date. This page covers installing by hand from the portable archives on the
[releases page](https://github.com/asanielofficial/vialfx-bundle/releases/latest).

## What is in the archives

| Archive | Contents |
|---|---|
| `VialFX-Bundle-<version>-windows.zip` | `VST3/`, `CLAP/`, `LV2/` |
| `VialFX-Bundle-<version>-linux.tar.gz` | `VST3/`, `CLAP/`, `LV2/` |
| `VialFX-Bundle-<version>-macos.zip` | `VST3/`, `CLAP/`, `LV2/`, `AU/` (universal: Intel and Apple Silicon) |

Each folder holds all seventeen plugins in that format, named `Vial Chorus`, `Vial Compressor` and so on. You only need
the formats your host uses; copy all seventeen or just the ones you want.

## Where the files go

| Format | Windows | Linux | macOS |
|---|---|---|---|
| **VST3** (`.vst3` folders) | `C:\Program Files\Common Files\VST3` | `~/.vst3` | `/Library/Audio/Plug-Ins/VST3` |
| **CLAP** (`.clap` files) | `C:\Program Files\Common Files\CLAP` | `~/.clap` | `/Library/Audio/Plug-Ins/CLAP` |
| **LV2** (`.lv2` folders) | `C:\Program Files\Common Files\LV2` | `~/.lv2` | `/Library/Audio/Plug-Ins/LV2` |
| **AU** (`.component`) | n/a | n/a | `/Library/Audio/Plug-Ins/Components` |

On macOS you can use the same folders under your home folder (`~/Library/Audio/Plug-Ins/...`) if you don't want to
install system-wide. After copying, rescan plugins in your host.

Copy each `.vst3` and `.lv2` **folder as a whole**; they are bundles with several files inside.

## macOS: first launch

The macOS builds are ad-hoc signed, not notarized. The first time macOS blocks a plugin, open
*System Settings > Privacy & Security* and allow it, or remove the quarantine flag once for everything you copied:

```
xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/VST3/Vial Chorus.vst3"
```

(repeat for the other files, or run it on the folder holding them).

## Which format should I use?

- **VST3** works in almost every DAW on all three platforms. Use it if you are unsure.
- **CLAP** if your host supports it (Bitwig, Reaper and others); it has the same features as the VST3.
- **AU** for Logic Pro, GarageBand and other Audio Unit hosts on macOS.
- **LV2** for Linux hosts such as Ardour or Carla, and for LV2-capable hosts on Windows and macOS. See
  [LV2 notes](#lv2-notes).

### LV2 notes

LV2 is built with JUCE 6's older LV2 wrapper, so it behaves a little differently from the other formats:

- Each plugin has the URI `urn:vialfx:<Name>` (for example `urn:vialfx:Reverb`).
- The plugin's own preset browser works; the host's LV2 preset list is empty.
- Filter and Resonator have a MIDI input port. The Resonator's MPE (pitch bend, slide, pressure) depends on what MIDI
  your host delivers to LV2 plugins.
- Host tempo and transport position are not passed to the LV2 versions yet, so tempo-synced controls use the plugin's
  own tempo instead of following the host.
- The editor is an X11 window on Linux. It is tested on Linux; the Windows and macOS LV2 builds have not been tried
  in a real LV2 host yet.

## Updating and removing

Install a newer version by copying over the old files (close your DAW first). To remove the plugins, delete the files
you copied (or remove them in VialLauncher). Your presets and skins live in `Documents/VialFX/Bundle/` and are not
touched.

Version 1.3 also came with Windows and macOS installers; from 1.4 on there are no installers. Uninstall a 1.3
installer through *Apps > Installed apps* (Windows) or by deleting the files (macOS).
