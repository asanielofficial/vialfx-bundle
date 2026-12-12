// VialFX - Ultracomb effect. Licensed under GPL-3.0-or-later.
//
// Modeled on the effect chain Au5 describes (a flanger, a phaser and a frequency shifter in series, stacked several
// times so the notches keep moving) and on Wasaka0's Ultracomb plugin (GPL-3.0, https://github.com/Wasaka0/ultracomb).
// This is a new implementation: Vial's own Hilbert frequency shifter, delay lines and biquads.
#pragma once

#include "processor.h"
#include "freq_shifter.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace vital {

  class Ultracomb : public Processor {
    public:
      enum {
        kAudio,
        kStrength,        // 0 .. 1 dry/wet
        kPhasing,         // 0 .. 1, moves the all-pass centre frequency and Q together
        kFlanging,        // 0 .. 1 -> 0 .. kMaxDelaySeconds (squared by the control)
        kChaos,           // 0 .. 1 -> 0 .. kMaxDelaySeconds delay of the dry path
        kSpeed,           // Hz, -30 .. 30 frequency shift
        kMultiplier,      // 1 .. 8 stacked stages (fractions blend the last one in)
        kLowCut,          // Hz, effect only runs above this
        kHighCut,         // Hz, effect only runs below this
        kNumInputs
      };

      enum {
        kAudioOut,
        kNumOutputs
      };

      static constexpr int kMaxStages = 8;
      static constexpr int kNumAllpass = 9;          // 9 second-order all-passes = an order 18 all-pass = 9 notches
      static constexpr float kMaxDelaySeconds = 2.5f;

      Ultracomb();
      ~Ultracomb() override { }

      Processor* clone() const override {
        VITAL_ASSERT(false);
        return nullptr;
      }

      void process(int num_samples) override;
      void processWithInput(const poly_float* audio_in, int num_samples) override;
      void setSampleRate(int sample_rate) override;
      void hardReset() override;

      // All-pass centre frequency and Q for a Phasing position (0..1); shared with the editor's display.
      static void phasingToAllpass(float phasing, float sample_rate, float& frequency, float& q);

    private:
      struct Biquad {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f, z1 = 0.0f, z2 = 0.0f;
        float tick(float x) {
          float y = b0 * x + z1;
          z1 = b1 * x - a1 * y + z2;
          z2 = b2 * x - a2 * y;
          return y;
        }
        void reset() { z1 = z2 = 0.0f; }
        void setLowpass(float frequency, float sample_rate);
        void setHighpass(float frequency, float sample_rate);
        void setAllpass(float frequency, float q, float sample_rate);
      };

      struct DelayLine {
        std::vector<float> buffer;
        int position = 0;
        void resize(int samples) { buffer.assign(samples, 0.0f); position = 0; }
        void clear() { std::fill(buffer.begin(), buffer.end(), 0.0f); position = 0; }
        float tick(float x, float delay_samples) {
          const int size = static_cast<int>(buffer.size());
          delay_samples = std::min(std::max(delay_samples, 0.0f), static_cast<float>(size - 2));
          buffer[position] = x;
          // Integer and fractional delay are split first, so the read index can never round up to the buffer size.
          const int whole = static_cast<int>(delay_samples);
          const float frac = delay_samples - static_cast<float>(whole);
          int i0 = position - whole;
          if (i0 < 0) i0 += size;
          int i1 = i0 == 0 ? size - 1 : i0 - 1;
          float out = buffer[i0] + (buffer[i1] - buffer[i0]) * frac;
          if (++position == size) position = 0;
          return out;
        }
      };

      // One link of the chain: delayed wet path -> all-pass notches -> frequency shift, averaged with a delayed dry path.
      struct Stage {
        DelayLine wet, dry;
        Biquad allpass[kNumAllpass];
        FreqShifter::Hilbert hilbert;
        float tick(float x, float wet_delay, float dry_delay, float shift_amount, float cosine, float sine);
        void clear();
      };

      // Linkwitz-Riley 4th order split into low | mid | high.
      struct Crossover {
        Biquad low_a, low_b, high_a, high_b;      // split at the low cut
        Biquad mid_low_a, mid_low_b, mid_high_a, mid_high_b;   // split of the upper part at the high cut
        void split(float x, float& low, float& mid, float& high);
        void reset();
      };

      struct Channel {
        Crossover crossover;
        std::vector<Stage> stages;
        float pre_power = 0.0f, post_power = 0.0f, post_fast = 0.0f, gain = 1.0f;
        float dc_x = 0.0f, dc_y = 0.0f;   // DC blocker on the processed band
        float wet_delay = 0.0f, dry_delay = 0.0f;
      };

      void allocate(int sample_rate);

      Channel channels_[2];
      bool stage_active_[kMaxStages];
      int allocated_rate_ = 0;

      double phase_ = 0.0;
      float shift_ = 0.0f, shift_fade_ = 0.0f, strength_ = 1.0f, multiplier_ = 1.0f;
      float phasing_ = 0.0f, low_cut_ = 30.0f, high_cut_ = 22000.0f;
      bool first_block_ = true;
  };
} // namespace vital
