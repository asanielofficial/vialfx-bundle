# Troubleshooting

## The plugins do not show up in my host

- Check the files are in the right folder for the format ([where the files go](installing.md#where-the-files-go)) and
  that `.vst3` and `.lv2` were copied as whole folders.
- Rescan plugins in your host. Some hosts only scan at start-up; some remember a failed scan (reset or clear the
  blocklist).
- On macOS, allow the plugins once in *System Settings > Privacy & Security* (see
  [first launch](installing.md#macos-first-launch)).
- On Linux, hosts look in `~/.vst3`, `~/.clap` and `~/.lv2` (and the system folders `/usr/lib/...`, `/usr/local/lib/...`);
  some use the `LV2_PATH`, `VST3_PATH` and `CLAP_PATH` environment variables.
- Pick the format your host supports: VST3 almost everywhere, AU only on macOS, LV2 only in LV2 hosts.

## A plugin does not react to MIDI

Vial Filter (with Keytrack) and Vial Resonator (with Key track set to MIDI) follow the MIDI notes sent **to the
plugin**. Route a MIDI track to the plugin's track, or use your host's "MIDI to plugin" or sidechain-MIDI routing.
Effects are normally not given MIDI by default, and some hosts only deliver MIDI to instruments.

For MPE in the Resonator, send MPE-formatted MIDI (one note per channel) and switch MPE on in its settings page.

## Tempo sync does not follow my host (LV2)

The LV2 versions don't receive host tempo or transport position yet. Use the VST3, CLAP or AU version for
tempo-synced effects, or set rates manually.

## The editor is blank, tiny or the wrong size

- Plugin windows can be resized by dragging the corner; proportions are locked. Some hosts remember the last size.
- The editor uses OpenGL. On Linux install Mesa/GL drivers and run under a real or virtual X server (Xwayland works in
  most Wayland sessions).

## Latency / sound is late

Vial Pitch Shifter and Vial Morph (when a spectral mode is chosen) report latency to the host. Turn on your host's
plugin delay compensation. See [Morph](plugins.md#vial-morph) and the FFT size on its settings page.

## Resonator shows a long list of parameters in the host

The VST3 version of Vial Resonator exposes hidden MIDI parameters so that hosts deliver pitch bend, slide and
pressure. Ignore them, or hide them in your host's parameter list.

## Vial Delay crashes when I open it (Linux, version 1.4)

The 1.4 Linux builds crash when the Vial Delay editor opens. This is fixed after 1.4; until then use another version
of the plugin or a Windows/macOS build.

## Skins or presets are missing

They are stored in `Documents/VialFX/Bundle/` (per plugin folders and `Shared/bundle.vialskin`). Older `.vital` presets and
`.vitalskin` skins still load. Use **Sync all** in the settings to share a skin across plugins.

## Still stuck?

[Open an issue](https://github.com/asanielofficial/vialfx-bundle/issues) with your host and version, operating system,
plugin format and the plugin version (shown on the releases page for the build you installed).
