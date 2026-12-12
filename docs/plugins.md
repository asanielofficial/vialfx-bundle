# The plugins

Every plugin runs Vital's own DSP for that module and has the same window: a top bar with the preset browser, the
volume slider and level meter, an input spectrum display and a settings cog; below it the effect module itself, with
an on/off button, its knobs and sliders, and tempo sync wherever Vital has it. Windows can be resized with their
proportions locked.

## Overview

| Plugin | What it is |
|---|---|
| **Vial Chorus** | Vital's chorus: voices, delay, feedback, mod depth and tempo sync, with its animated voice display |
| **Vial Compressor** | Vital's multiband compressor with its band display |
| **Vial Delay** | Stereo delay with sync, feedback and filtering |
| **Vial Distortion** | Vital's types plus **Tube** (asymmetric, even harmonics), **Saturator** (smooth cubic) and **Overdrive** (exponential soft clip with a stages knob), drive, filter and spectrum display |
| **Vial EQ** | Vital's three-band EQ with its response display |
| **Vial Filter** | Vital's filter models plus the **Other** category (Band Reject, All-Pass, Metal Comb, Metal Reverb, Disperser and a drawable **Custom** filter), a drive knob on every model, and **Keytrack** that follows incoming MIDI notes |
| **Vial Flanger** | Flanger with sync, feedback and its animated display |
| **Vial Phaser** | Phaser with sync, feedback and its animated display |
| **Vial Reverb** | Vital's reverb with size, decay, filter and chorus controls |
| **Vial Pitch Shifter** | Four engines (Granular, MB-Granular, Retro, Spectral) with a formant control and latency compensation settings |
| **Vial Utility** | Gain, pan, stereo width, Haas delay, mono bass, polarity invert, channel swap, DC filter and a level meter |
| **Vial Freq Shifter** | Single-sideband frequency shifting with a quality (all-pass poles) selector and feedback |
| **Vial Vibrato** | Two vibrato voices (A and B) with rate, amount, sync and unit selectors |
| **Vial Tremolo** | Two tremolo voices (A and B) with rate, amount, sync and unit selectors |
| **Vial Morph** | The spectral morph and distortion warp of the main VialFX plugin as an effect |
| **Vial Resonator** | A tuned resonator (Comb, Modal, String, Formant) that follows MIDI notes and MPE |
| **Vial Ultracomb** | Flanger, phaser and frequency shifter stacked in series, with notches that keep sliding across the spectrum |

## Screenshots

The plugin windows at their default size, with the default skin.

### Vial Chorus

![Vial Chorus](images/chorus.png)

### Vial Compressor

![Vial Compressor](images/compressor.png)

### Vial Delay

![Vial Delay](images/delay.png)

### Vial Distortion

![Vial Distortion](images/distortion.png)

### Vial EQ

![Vial EQ](images/eq.png)

### Vial Filter

![Vial Filter](images/filter.png)

### Vial Flanger

![Vial Flanger](images/flanger.png)

### Vial Phaser

![Vial Phaser](images/phaser.png)

### Vial Reverb

![Vial Reverb](images/reverb.png)

### Vial Pitch Shifter

![Vial Pitch Shifter](images/pitch-shifter.png)

### Vial Utility

![Vial Utility](images/utility.png)

### Vial Freq Shifter

![Vial Freq Shifter](images/freq-shifter.png)

### Vial Vibrato

![Vial Vibrato](images/vibrato.png)

### Vial Tremolo

![Vial Tremolo](images/tremolo.png)

Plugins that react to MIDI notes (Vial Filter with Keytrack, Vial Resonator) need MIDI routed to them in your host;
see [troubleshooting](troubleshooting.md#a-plugin-does-not-react-to-midi).

## Vial Ultracomb

![Vial Ultracomb](images/ultracomb.png)

Ultracomb is the effect chain Au5 describes: a flanger, a phaser and a frequency shifter in series, stacked several
times. The flanger makes a comb of notches, the phaser adds more, and the shifter makes every notch slide up or down the
spectrum, so the sound keeps sweeping without an LFO. It is modeled on Wasaka0's
[Ultracomb](https://github.com/Wasaka0/ultracomb) plugin (GPL-3.0); this is a separate implementation with the same
controls and ranges.

- **Flanging** (0 to 2.5 s): delay of the wet path. The knob is weighted towards short times: roughly the first third of
  its travel covers 0 to 20 ms, where the comb is, and long echoes sit at the far end.
- **Chaos** (0 to 2.5 s): delay of the dry path, which detunes the comb against the wet path. Same scale as Flanging.
- Both delays move without pitch glides: small moves (dragging a knob, an LFO) glide like a tape delay, and a big jump
  crossfades to the new time in about 25 ms. In stacked stages, comb-range times (up to 30 ms) are the same in every
  stage, so stacking deepens the same notches. The part of a delay beyond 30 ms gets shorter in each later stage, so
  long delays make a handful of echoes and not a dense cloud.
- **Phasing:** one control for the phaser. Raising it lowers the all-pass centre frequency and widens it (nine notches).
  At 0 the phaser does nothing.
- **Speed** (-30 to +30 Hz): frequency shift of the wet path. This is what moves the notches. At 0 the pattern stands still.
- **Multiplier** (1 to 8): how many times the chain runs in series. A fraction blends the last stage in.
- **Strength:** dry/wet mix.
- **Low Cut / High Cut:** only the band between them is processed; the bass and the air pass through unchanged.
- The level of the processed band is matched to the input automatically.
- The display shows the frequency response of the whole effect and scrolls (slowed down) when Speed is not 0.

The default settings leave the sound unchanged. Try Flanging around 1 to 5 ms with a Speed of +2 to +10 Hz and a
Multiplier of 3 or more. High Multiplier values with long delays use a lot of memory and CPU.

## Vial Resonator

![Vial Resonator](images/resonator.png)

The Resonator rings the incoming audio at a pitch you choose, which turns noise, drums and pads into tuned sounds.

- **Style:** Comb, Modal, String or Formant. **Resonance**, **Damping**, **Stretch** (inharmonicity), **Color** (tone
  tilt) and **Mix** shape the sound; **Tune** and **Fine** set the pitch.
- **Key track:** Off uses Tune; MIDI follows the notes sent to the plugin. **Voices** (1, 4, 8 or 16) lets several
  notes ring at once.
- **MPE:** with MPE on (settings page), each channel's pitch bend retunes its own note, **Slide** (CC74) and
  **Pressure** drive the destinations chosen in the settings, and the bend range is set there (48 semitones by
  default).
- **Microtonal:** the settings page has a **Tuning** selector (12-TET or a Scala `.scl` scale, with optional `.kbm`),
  an **A4 reference** and **Glide**.
- Because pitch bend, slide and pressure need the host to deliver MIDI controllers, the VST3 shows the host a long
  list of hidden MIDI parameters. Ignore them.

## Vial Morph

![Vial Morph](images/morph.png)

Morph is the spectral stage and the distortion warp of VialFX in one effect: a **spectral mode** and amount (left)
and a **warp mode** and amount (right), with a swap button between them.

- **Spectral modes:** Formant Scale, Harmonic Stretch, Inharmonic Stretch, Smear, Random Amplitudes (with the dice
  button that picks a new seed; both the dice and the seed are automatable, see below), Low Pass, High Pass, Phase Disperse, Shepard Tone, Spectral Time Skew, Spectral
  Gate, and the drawn and table modes below.
- **Warp modes:** Sync, Formant, Quantize, Bend, Squeeze, Pulse and Distort Table. (FM, RM and Vocode need a
  sidechain lane and are not part of the effect.)
- **Drawn modes:** Spectral Filter, Spectral Phaser and Spectral Flanger have a pencil button that docks a curve
  editor under the module: paint brush and patterns, grid sizes, smoothing, a shape selector, a logarithmic frequency
  axis and a bar of detail controls (gain, width/peak, notches/resonance, taps/spread/depth/phase).
- **Table modes:** Spectral Table and Distort Table each have a pencil that opens a full wavetable editor (save,
  import, edit, drop audio files to import) and a cogwheel that docks the table's settings menu (a live 3D view
  following the knob, plus phase, bias, smooth, drive, DC filter and mix, or gain, pitch, resonance and mix).
<p>
<img src="images/morph-random.png" alt="Random Amplitudes mode with MIX and SHUFFLE knobs and the dice" width="48%">
<img src="images/morph-filter.png" alt="Spectral Filter with the curve editor docked below" width="48%">
</p>

*Left: Random Amplitudes with MIX, SHUFFLE and the dice. Right: Spectral Filter with its curve editor docked under the module.*

![Spectral Table wavetable editor](images/morph-table.png)

*The wavetable editor of the Spectral Table and Distort Table modes.*

- **Split view:** two docked editors open side by side; the window grows to make room.
- **Dice and seed (Random Amplitudes):** the dice is a 0/1 switch: every time it flips (automation or modulation) the
  seed is scrambled to a new one. The **Morph Random Seed** parameter (0 to 999) sets the seed directly and can be
  automated or recorded. Clicking the dice in the editor writes the scrambled seed into the seed parameter, so your host
  sees the number it landed on.
- The drawn curves and the wavetables are saved with the preset, and so is the seed.
- **Latency:** with no spectral mode chosen there is no latency; with one, the FFT size is reported to the host for
  delay compensation.

## Settings page

![Settings page of Vial Reverb](images/settings-reverb.png)

*The settings page of an ordinary effect (Vial Reverb). Plugins with extra options add boxes, like the Resonator below.*

![Settings page of Vial Resonator](images/settings-resonator.png)

The settings cog of each plugin opens a page with:

- **Oversampling:** 1x (Draft), 2x (Recommended), 4x and 8x. Above 2x the top end rolls off slightly.
- **Display:** Frequency Units (Semitones / Hz) and the **Skin** selector, plus **Sync all**, which publishes the skin
  to every VialFX plugin (see [skins](skins.md)).
- **Vial Filter:** Keytrack (follow MIDI notes).
- **Vial Morph:** **FFT Size** (256, 512, 1024 (default), 2048, 4096, 8192, 16384 or 32768) with a latency readout
  in samples and milliseconds.
- **Vial Resonator:** MIDI, Tuning and Expression boxes (MPE, bend range, tuning file, A4 reference, glide, and the
  Slide and Pressure destinations).

## Presets

Presets are `.vialfx` files saved in `Documents/VialFX/Bundle/<Effect>/User/Presets`; sub-folders there show up as
folders in the preset browser. Older `.vital` presets still open. Each plugin has its own preset folder, and
**Initialize Preset** resets the plugin without turning the effect off. Presets are also stored in your DAW project
with the plugin state.

## Automation

Only the effect's own parameters, bypass and the volume are exposed to the host. Drawn curves and wavetables in Vial
Morph are saved with the preset but cannot be automated. The Random Amplitudes dice (0/1 switch) and seed (0 to 999) can.
