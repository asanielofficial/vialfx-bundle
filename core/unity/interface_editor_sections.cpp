// VitalFX unity translation unit, derived from Vital's src/unity_build/interface_editor_sections.cpp (GPL-3.0-or-later).
// Vital's headers are not self-contained; they rely on this include order.
#include "vitalfx_prelude.h"

#include "about_section.cpp"
#include "delay_section.cpp"
#include "synth_section.cpp"
#include "volume_section.cpp"
#include "chorus_section.cpp"
#if VITALFX_HAS_MORPH
#include "wavetable_edit_section.cpp"
#endif
#include "phaser_section.cpp"
#include "compressor_section.cpp"
#include "reverb_section.cpp"
#include "pitch_shifter_section.cpp"
#include "utility_section.cpp"
#include "freq_shifter_section.cpp"
#include "vibrato_section.cpp"
#include "resonator_section.cpp"
#include "../generated/vial_effects/effect_unity_interface.inc"
#include "tremolo_section.cpp"
