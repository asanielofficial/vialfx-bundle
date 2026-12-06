# Skins and the Skin Editor

Skins use the `.vialskin` extension (older `.vitalskin` files still open); the default skin is bundled. Skins are
shared with the main [VialFX](https://github.com/asanielofficial/vialfx) plugin.

## Choosing and syncing a skin

Pick a skin in a plugin's settings page (**Skin**). **Sync all** publishes the current skin to
`Documents/VialFX/Bundle/Shared/bundle.vialskin`; every open or newly opened Vial plugin picks it up (unless you later
choose a different skin in that plugin).

## Skin Editor

![The Skin Editor open next to Vial Reverb, with the section under the cursor outlined in the plugin](images/skin-editor.png)

Open it by Alt-clicking the menu (≡) button next to the preset name and choosing **Open Skin Editor**. It is the
editor from the main VialFX plugin: it opens next to the plugin window (never on top of it), stays on top and can be
resized.

- **Bins:** the interface is grouped into bins (Header, Effects, Preset Browser, Settings / Overlays) plus a Global
  bin for the base skin. The Effects bin edits every effect module together and each module (Chorus ... Morph) has its
  own sub-bin. **+ Add override** adds more colours or values to a bin.
- **Colour picker:** hex (AARRGGBB), RGB, alpha, undo/redo, Default (full reset), Save and Import of `.vialskin`
  files.
- **Hover outline / Alt inspector:** the selected bin stays outlined in the plugin; hovering the plugin outlines the
  section and its bin; hold Alt to inspect a single knob, slider, button or text and Alt-click it to edit the colours
  it uses.
- **Glow, gradients and bevels:** every colour has Glow Strength and Glow Size knobs, can become a 2-3 stop gradient
  with an angle, and can be given a bevel (size, depth, gloss and light direction). All of these are drawn by a
  full-screen pass and saved in the skin.
- The plugin window keeps its proportions when the skin's spacing changes.
