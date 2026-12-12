# Notice

VialFX-Bundle is derived from the open-source synthesizer source code published by Matt Tytel under the GNU General
Public License v3 (the `LICENSE` file and the copyright headers in the source files are kept as required by that
license). VialFX-Bundle is an independent project and is not affiliated with or endorsed by the original author or the
services of the original product.

## Conditions that came with the source code

The original source-code publication states these conditions, which this project follows:

- The names and trademarks of the original product and its author are not used to market or to name any distribution
  of binaries built from this source.
- Builds do not connect to the original product's web services (website, account or store sites).
- The presets that ship with the original product's free version are under a separate license that does not allow
  redistribution. They are not included in this repository and must not be added to builds.
- The source code does not grant any trademark rights.
- Apps built from this source cannot be distributed through app stores that are incompatible with the GPLv3.

## Third-party code

`Vial Ultracomb` is modeled on the [Ultracomb](https://github.com/Wasaka0/ultracomb) plugin by Wasaka0 (GPL-3.0) and on
the effect chain described by the artist Au5. It is a new implementation and shares no code with it.

`vendor/vital` contains the source files from the original synthesizer project that the plugins are built from (see
`vendor/vital/UPSTREAM.txt` for the exact commit), including its modified JUCE 6.0.5 modules, under their own licenses.
