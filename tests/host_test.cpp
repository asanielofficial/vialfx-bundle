// VialFX - Licensed under GPL-3.0-or-later.
// Minimal VST3 host used in CI: loads a built plugin, checks parameters, processes audio,
// checks bypass and state round-trips. Usage: host_test <path-to.vst3> [--editor]
#include <JuceHeader.h>
#include <cmath>
#include <complex>
#include <atomic>
#include <thread>
#include <chrono>
#include <cstdio>
#include <vector>

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { std::printf("FAIL: %s\n", msg); ++failures; } else std::printf("ok:   %s\n", msg); } while (0)

static bool allFinite(const AudioBuffer<float>& b) {
  for (int c = 0; c < b.getNumChannels(); ++c)
    for (int i = 0; i < b.getNumSamples(); ++i)
      if (!std::isfinite(b.getSample(c, i))) return false;
  return true;
}

int main(int argc, char** argv) {
  ScopedJuceInitialiser_GUI juce_init;
  if (argc < 2) { std::printf("usage: host_test plugin.vst3 [--editor]\n"); return 2; }
  const bool test_editor = argc > 2 && String(argv[2]) == "--editor";
  const bool keytrack_test = argc > 2 && String(argv[2]) == "--keytrack";   // filter plugin: MIDI note -> cutoff
  const bool pitch_test = argc > 2 && String(argv[2]) == "--pitch";   // pitch shifter: measured pitch per mode
  const bool utility_test = argc > 2 && String(argv[2]) == "--utility";   // utility: gain/pan/invert/swap/width/haas/mono bass
  const bool shifter_test = argc > 2 && String(argv[2]) == "--shifter";   // freq shifter: sideband, units, stereo, feedback
  const bool vibrato_test = argc > 2 && String(argv[2]) == "--vibrato";   // vibrato: depth, rate, sum of A+B, bounded
  const bool tremolo_test = argc > 2 && String(argv[2]) == "--tremolo";   // tremolo: depth, rate, A+B sum, bounded
  const bool ultracomb_test = argc > 2 && String(argv[2]) == "--ultracomb";   // ultracomb: transparent default, comb, shift, crossover, bounded
  const bool ucstress_test = argc > 2 && String(argv[2]) == "--ultracomb-stress";
  const bool ucjump_test = argc > 2 && String(argv[2]) == "--ultracomb-jump";
  const bool morph_test = argc > 2 && String(argv[2]) == "--morph";   // morph: every spectral/warp mode finite + audible, latency
  const bool resonator_test = argc > 2 && String(argv[2]) == "--resonator";   // resonator: pitch, MIDI note, MPE bend, polyphony
  const bool modes_test = argc > 2 && String(argv[2]) == "--modes";   // new filter models / distortion types: finite + audible
  const bool editor_only = argc > 2 && String(argv[2]) == "--editor-only";   // keep window up ~15 s for screenshots

  AudioPluginFormatManager formats;
  formats.addFormat(new VST3PluginFormat());
  OwnedArray<PluginDescription> found;
  VST3PluginFormat vst3;
  vst3.findAllTypesForFile(found, File(argv[1]).getFullPathName());
  CHECK(found.size() == 1, "plugin file exposes exactly one VST3 plugin");
  if (found.size() != 1) return 1;
  std::printf("      name='%s' manufacturer='%s' category='%s' midi=%d\n",
              found[0]->name.toRawUTF8(), found[0]->manufacturerName.toRawUTF8(),
              found[0]->category.toRawUTF8(), (int) found[0]->isInstrument);

  String error;
  std::unique_ptr<AudioPluginInstance> plugin(formats.createPluginInstance(*found[0], 48000.0, 512, error));
  CHECK(plugin != nullptr, ("instantiates: " + error).toRawUTF8());
  if (!plugin) return 1;

  CHECK(!found[0]->isInstrument, "reported as an effect, not an instrument");
  CHECK(plugin->getTotalNumInputChannels() == 2 && plugin->getTotalNumOutputChannels() == 2, "stereo in / stereo out");

  auto& params = plugin->getParameters();
  std::printf("      %d host parameters\n", params.size());
  CHECK(params.size() > 5, "exposes parameters to the host");
  bool has_volume = false, has_bypass = false;
  AudioProcessorParameter* mix = nullptr;
  for (auto* p : params) {
    String n = p->getName(64);
    if (n.equalsIgnoreCase("Volume")) has_volume = true;
    if (n.containsIgnoreCase("bypass")) has_bypass = true;
    if ((n.containsIgnoreCase("dry") && n.containsIgnoreCase("wet")) || (n.endsWithIgnoreCase(" mix") && found[0]->name.containsIgnoreCase("pitch"))) mix = p;
  }
  CHECK(has_volume, "volume is a host parameter");
  CHECK(has_bypass, "bypass is a host parameter");

  if (std::getenv("VFX_VERBOSE"))
    for (auto* p : params) std::printf("      param %-40s = %.4f  (%s)\n", p->getName(64).toRawUTF8(), p->getValue(), p->getText(p->getValue(), 32).toRawUTF8());

  if (editor_only) {
    // "--set Name=0.5;Other=0.2" (normalized host values) sets parameters before the editor opens, for screenshots.
    for (int k = 3; k + 1 < argc; ++k) {
      if (String(argv[k]) != "--set") continue;
      StringArray items = StringArray::fromTokens(String(argv[k + 1]), ";", "");
      for (auto& item : items) {
        String name = item.upToFirstOccurrenceOf("=", false, false).trim();
        for (auto* p : params)
          if (p->getName(64).equalsIgnoreCase(name)) p->setValue(item.fromFirstOccurrenceOf("=", false, false).getFloatValue());
      }
    }
    std::unique_ptr<AudioProcessorEditor> editor(plugin->createEditor());
    if (!editor) { std::printf("FAIL: no editor\n"); return 1; }
    std::printf("editor size %d x %d\n", editor->getWidth(), editor->getHeight());
    editor->setTopLeftPosition(40, 40);
    editor->addToDesktop(ComponentPeer::windowHasTitleBar);
    editor->setVisible(true);
    // "--audio": run a 220 Hz tone through the plugin in real time so meters and viewers have something to show.
    std::atomic<bool> stop{false};
    std::thread audio;
    if (argc > 3 && String(argv[3]) == "--audio") {
      plugin->setPlayConfigDetails(2, 2, 48000.0, 512);
      plugin->prepareToPlay(48000.0, 512);
      audio = std::thread([&] {
        AudioBuffer<float> buf(2, 512); MidiBuffer midi; double ph = 0;
        while (!stop) {
          for (int i = 0; i < 512; ++i) {
            float v = 0.35f * (float) std::sin(ph) * (0.6f + 0.4f * (float) std::sin(ph * 0.004));
            ph += 2 * MathConstants<double>::pi * 220.0 / 48000.0;
            buf.setSample(0, i, v); buf.setSample(1, i, v * 0.7f);
          }
          plugin->processBlock(buf, midi);
          std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
      });
    }
    // VFX_RESIZE="ms:WxH,ms:WxH": resize the editor after the given delays (for screenshots of the dynamic scaling).
    if (const char* resize_env = std::getenv("VFX_RESIZE")) {
      StringArray steps = StringArray::fromTokens(String(resize_env), ",", "");
      for (const String& step : steps) {
        int ms = step.upToFirstOccurrenceOf(":", false, false).getIntValue();
        String size = step.fromFirstOccurrenceOf(":", false, false);
        MessageManager::getInstance()->runDispatchLoopUntil(ms);
        editor->setSize(size.upToFirstOccurrenceOf("x", false, false).getIntValue(),
                        size.fromFirstOccurrenceOf("x", false, false).getIntValue());
      }
    }
    MessageManager::getInstance()->runDispatchLoopUntil(60000);
    stop = true;
    if (audio.joinable()) audio.join();
    editor->removeFromDesktop();
    return 0;
  }


  if (pitch_test) {
    auto find = [&](const char* name) -> AudioProcessorParameter* {
      for (auto* p : params) if (p->getName(64).equalsIgnoreCase(name)) return p;
      return nullptr;
    };
    auto *mode = find("Pitch Shifter Mode"), *pitch = find("Pitch Shifter Pitch"), *fc = find("Pitch Shifter Formant Control"),
         *formant = find("Pitch Shifter Formant"), *wet = find("Pitch Shifter Mix");
    CHECK(mode && pitch && fc && formant && wet, "pitch shifter parameters found");
    if (!(mode && pitch && fc && formant && wet)) return 1;
    const int block = 512;
    plugin->setPlayConfigDetails(2, 2, 48000.0, block);
    plugin->prepareToPlay(48000.0, block);
    wet->setValue(1.0f);

    // Plays a tone (sine or vowel-like harmonic series) and returns the output spectrum peak (Hz) and centroid (Hz).
    auto run = [&](int m, float semis, float formant_semis, bool formant_on, double f0, bool vowel, double& centroid, double& rms_ratio) {
      mode->setValue(m / 3.0f);
      pitch->setValue((semis + 24.0f) / 48.0f);
      formant->setValue((formant_semis + 24.0f) / 48.0f);
      fc->setValue(formant_on ? 1.0f : 0.0f);
      plugin->reset();
      MidiBuffer midi; AudioBuffer<float> buf(2, block);
      const int total_blocks = 120; const int keep_from = 60;
      std::vector<float> out, in_keep;
      double phase = 0, in_sq = 0, out_sq = 0;
      auto env = [](double f) { return std::exp(-std::pow(std::log2(f / 700.0) / 0.6, 2.0)) + 0.5 * std::exp(-std::pow(std::log2(f / 2400.0) / 0.5, 2.0)); };
      for (int b = 0; b < total_blocks; ++b) {
        for (int i = 0; i < block; ++i) {
          double v = 0;
          if (!vowel) v = 0.5 * std::sin(phase);
          else for (int h = 1; h * f0 < 8000; ++h) v += 0.12 * env(h * f0) * std::sin(phase * h);
          phase += 2.0 * MathConstants<double>::pi * f0 / 48000.0;
          buf.setSample(0, i, (float) v); buf.setSample(1, i, (float) v);
          if (b >= keep_from) in_sq += v * v;
        }
        plugin->processBlock(buf, midi);
        if (b >= keep_from) for (int i = 0; i < block; ++i) { out.push_back(buf.getSample(0, i)); out_sq += buf.getSample(0, i) * buf.getSample(0, i); }
      }
      rms_ratio = std::sqrt(out_sq / std::max(in_sq, 1e-12)) / 0.5012;   // plugin volume default is -6 dB
      // Spectrum via dsp::FFT, 16384 points, Hann.
      const int N = 16384;
      std::vector<double> re(N, 0.0), im(N, 0.0), data(N, 0.0);
      for (int i = 0; i < N && i < (int) out.size(); ++i)
        re[i] = out[i] * (0.5 - 0.5 * std::cos(2.0 * MathConstants<double>::pi * i / N));
      for (int i = 1, j = 0; i < N; ++i) {   // in-place radix-2 FFT
        int bit = N >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(re[i], re[j]);
      }
      for (int len = 2; len <= N; len <<= 1) {
        double ang = -2.0 * MathConstants<double>::pi / len;
        for (int i = 0; i < N; i += len)
          for (int k = 0; k < len / 2; ++k) {
            double wr = std::cos(ang * k), wi = std::sin(ang * k);
            double xr = re[i + k + len / 2] * wr - im[i + k + len / 2] * wi, xi = re[i + k + len / 2] * wi + im[i + k + len / 2] * wr;
            re[i + k + len / 2] = re[i + k] - xr; im[i + k + len / 2] = im[i + k] - xi;
            re[i + k] += xr; im[i + k] += xi;
          }
      }
      for (int k = 0; k < N; ++k) data[k] = std::sqrt(re[k] * re[k] + im[k] * im[k]);
      int peak = 1; double sum = 0, wsum = 0;
      for (int k = 1; k < N / 2; ++k) {
        if (data[k] > data[peak]) peak = k;
        double f = k * 48000.0 / N; if (f > 100 && f < 10000) { sum += data[k] * data[k]; wsum += f * data[k] * data[k]; }
      }
      centroid = sum > 0 ? wsum / sum : 0;
      return peak * 48000.0 / N;
    };

    const char* names[] = { "granular", "mb-granular", "retro", "spectral" };
    for (int m = 0; m < 4; ++m) {
      double c, r;
      double f = run(m, 0.0f, 0.0f, false, 440.0, false, c, r);
      std::printf("      %-11s 0 st:  peak %.1f Hz, level ratio %.3f\n", names[m], f, r);
      CHECK(std::abs(f - 440.0) < 6.0 && r > 0.8 && r < 1.2, (String(names[m]) + ": 0 st is transparent").toRawUTF8());
      for (float st : { 7.0f, -5.0f, 12.0f }) {
        f = run(m, st, 0.0f, false, 440.0, false, c, r);
        double expect = 440.0 * std::pow(2.0, st / 12.0);
        std::printf("      %-11s %+.0f st: peak %.1f Hz (expect %.1f), level ratio %.3f\n", names[m], st, f, expect, r);
        CHECK(std::abs(f - expect) < expect * 0.012 + 3.0 && r > 0.15 && r < 2.5, (String(names[m]) + ": shifts by the requested interval").toRawUTF8());
      }
    }
    // Formants: shift a vowel up 7 st. Auto formant keeps the spectral envelope (centroid stays near the original);
    // formant control with +12 st moves the envelope up.
    for (int m : { 0, 1, 3 }) {
      double c0, c_auto, c_up, c_off, r;
      run(m, 0.0f, 0.0f, false, 150.0, true, c0, r);
      run(m, 7.0f, 0.0f, false, 150.0, true, c_auto, r);
      run(m, 7.0f, 12.0f, true, 150.0, true, c_up, r);
      run(m, 7.0f, 0.0f, true, 150.0, true, c_off, r);
      std::printf("      %-11s vowel centroid: original %.0f, +7 st auto %.0f, +7 st formant 0 %.0f, +7 st formant +12 %.0f Hz\n", names[m], c0, c_auto, c_off, c_up);
      CHECK(std::abs(c_auto / c0 - 1.0) < 0.25, (String(names[m]) + ": auto formant keeps the vowel envelope").toRawUTF8());
      CHECK(c_up > c_auto * 1.2, (String(names[m]) + ": formant +12 st moves the envelope up").toRawUTF8());
    }
    std::printf(failures ? "\n%d FAILURE(S)\n" : "\nALL CHECKS PASSED\n", failures);
    return failures ? 1 : 0;
  }

  if (utility_test) {
    auto find = [&](const char* name) -> AudioProcessorParameter* {
      for (auto* p : params) if (p->getName(64).equalsIgnoreCase(name)) return p;
      return nullptr;
    };
    const char* names[] = { "Utility Gain", "Utility Pan", "Utility Spread", "Utility Haas", "Utility Mono Bass Frequency",
                            "Utility Polarity Invert Left", "Utility Polarity Invert Right", "Utility Swap L/R",
                            "Utility DC Filter", "Utility Mono Bass" };
    AudioProcessorParameter* P[10];
    bool all = true;
    for (int i = 0; i < 10; ++i) { P[i] = find(names[i]); all = all && P[i]; if (!P[i]) std::printf("      missing '%s'\n", names[i]); }
    CHECK(all, "utility parameters found");
    if (!all) return 1;
    enum { kGain, kPan, kSpread, kHaas, kFreq, kInvL, kInvR, kSwap, kDc, kBass };
    const int block = 512;
    plugin->setPlayConfigDetails(2, 2, 48000.0, block);
    plugin->prepareToPlay(48000.0, block);
    auto reset = [&]() {
      P[kGain]->setValue(0.5f); P[kPan]->setValue(0.5f); P[kSpread]->setValue(0.5f); P[kHaas]->setValue(0.5f);
      P[kFreq]->setValue((float) ((std::log2(120.0) - 4.321928) / 4.643856));
      for (int i = kInvL; i <= kBass; ++i) P[i]->setValue(0.0f);
    };
    // Plays two sines (left f_l, right f_r, optional DC offset) and returns the settled output channels.
    struct Out { std::vector<float> l, r; };
    auto play = [&](double f_l, double f_r, float amp_l, float amp_r, float dc = 0.0f) {
      plugin->reset();
      Out out; MidiBuffer midi; AudioBuffer<float> buf(2, block);
      double pl = 0, pr = 0;
      for (int b = 0; b < 140; ++b) {
        for (int i = 0; i < block; ++i) {
          buf.setSample(0, i, amp_l * (float) std::sin(pl) + dc); buf.setSample(1, i, amp_r * (float) std::sin(pr) + dc);
          pl += 2 * MathConstants<double>::pi * f_l / 48000.0; pr += 2 * MathConstants<double>::pi * f_r / 48000.0;
        }
        plugin->processBlock(buf, midi);
        if (b >= 100) for (int i = 0; i < block; ++i) { out.l.push_back(buf.getSample(0, i)); out.r.push_back(buf.getSample(1, i)); }
      }
      return out;
    };
    auto rms = [](const std::vector<float>& v) { double s = 0; for (float x : v) s += x * x; return std::sqrt(s / std::max<size_t>(1, v.size())); };
    const double kVol = 0.5012;   // plugin volume default is -6 dB

    reset();
    Out base = play(1000, 1000, 0.4f, 0.2f);
    double bl = rms(base.l), br = rms(base.r);
    std::printf("      neutral: L rms %.4f (in %.4f), R rms %.4f (in %.4f)\n", bl, 0.4 * kVol / 1.4142, br, 0.2 * kVol / 1.4142);
    CHECK(std::abs(bl / (0.4 * kVol / 1.4142) - 1.0) < 0.03 && std::abs(br / (0.2 * kVol / 1.4142) - 1.0) < 0.03, "utility neutral settings pass audio through");

    P[kGain]->setValue((6.0f + 30.0f) / 60.0f);
    Out g = play(1000, 1000, 0.4f, 0.2f);
    std::printf("      gain +6 dB: ratio %.3f (expect 1.995)\n", rms(g.l) / bl);
    CHECK(std::abs(rms(g.l) / bl - 1.995) < 0.06, "gain +6 dB doubles the level");
    reset();

    P[kPan]->setValue(1.0f);
    Out pn = play(1000, 1000, 0.4f, 0.2f);
    std::printf("      pan +100%%: L %.4f R %.4f (neutral R %.4f)\n", rms(pn.l), rms(pn.r), br);
    CHECK(rms(pn.l) < 0.02 * bl && std::abs(rms(pn.r) / br - 1.0) < 0.03, "pan hard right silences the left, keeps the right");
    reset();

    P[kInvL]->setValue(1.0f);
    Out iv = play(1000, 1000, 0.4f, 0.2f);
    double corr = 0, ne = 0; for (size_t i = 0; i < iv.l.size(); ++i) { corr += iv.l[i] * base.l[i]; ne += base.l[i] * base.l[i]; }
    std::printf("      invert L: correlation with neutral %.3f, R rms ratio %.3f\n", corr / ne, rms(iv.r) / br);
    CHECK(corr / ne < -0.97 && std::abs(rms(iv.r) / br - 1.0) < 0.03, "polarity invert flips only the left channel");
    reset();

    P[kSwap]->setValue(1.0f);
    Out sw = play(1000, 1000, 0.4f, 0.2f);
    std::printf("      swap: L rms %.4f (was R %.4f), R rms %.4f (was L %.4f)\n", rms(sw.l), br, rms(sw.r), bl);
    CHECK(std::abs(rms(sw.l) / br - 1.0) < 0.03 && std::abs(rms(sw.r) / bl - 1.0) < 0.03, "swap L/R exchanges the channels");
    reset();

    P[kSpread]->setValue(0.0f);
    Out sp = play(1000, 1000, 0.4f, 0.0f);   // left only -> becomes mono at 0% spread
    std::printf("      spread 0%%: L %.4f R %.4f\n", rms(sp.l), rms(sp.r));
    CHECK(std::abs(rms(sp.l) - rms(sp.r)) < 0.02 * rms(sp.l) + 1e-6, "spread 0% collapses to mono");
    reset();

    P[kHaas]->setValue((10.0f + 20.0f) / 40.0f);   // +10 ms delays the right channel
    Out hs = play(1000, 1000, 0.4f, 0.4f);
    // 1 kHz sine: a 10 ms delay is exactly 10 cycles, so measure with a 1.1 kHz-like phase test instead using 125 Hz (10 ms = 1.25 cycles)
    reset(); P[kHaas]->setValue((10.0f + 20.0f) / 40.0f);
    Out hs2 = play(125, 125, 0.4f, 0.4f);
    double dot = 0, nl = 0, nr = 0;
    for (size_t i = 0; i < hs2.l.size(); ++i) { dot += hs2.l[i] * hs2.r[i]; nl += hs2.l[i] * hs2.l[i]; nr += hs2.r[i] * hs2.r[i]; }
    double c = dot / std::sqrt(nl * nr);
    std::printf("      haas +10 ms @125 Hz: L/R correlation %.3f (expect cos(90 deg) = 0)\n", c);
    CHECK(std::abs(c) < 0.08 && rms(hs.r) > 0.9 * bl, "haas delays the right channel by 10 ms");
    reset();

    P[kBass]->setValue(1.0f);
    Out mb = play(40, 40, 0.4f, -0.4f);   // out-of-phase bass below the crossover must cancel
    Out mh = play(600, 600, 0.4f, -0.4f);   // highs above the 120 Hz crossover are left alone
    std::printf("      mono bass @120 Hz: 40 Hz anti-phase -> L rms %.4f; 600 Hz anti-phase -> L rms %.4f (neutral %.4f)\n",
                rms(mb.l), rms(mh.l), 0.4 * kVol / 1.4142);
    CHECK(rms(mb.l) < 0.15 * 0.4 * kVol / 1.4142, "mono bass cancels out-of-phase lows");
    CHECK(rms(mh.l) > 0.9 * 0.4 * kVol / 1.4142, "mono bass leaves the highs alone");
    reset();

    P[kDc]->setValue(1.0f);
    Out dc = play(1000, 1000, 0.0f, 0.0f, 0.3f);
    double mean = 0; for (float x : dc.l) mean += x; mean /= dc.l.size();
    std::printf("      DC filter: mean after settling %.5f (input 0.3)\n", mean);
    CHECK(std::abs(mean) < 0.01, "DC filter removes a constant offset");
    for (int i = 0; i < 200; ++i) { AudioBuffer<float> b(2, block); MidiBuffer m; plugin->processBlock(b, m); }
    std::printf(failures ? "\n%d FAILURE(S)\n" : "\nALL CHECKS PASSED\n", failures);
    return failures ? 1 : 0;
  }

  if (shifter_test) {
    auto find = [&](const char* name) -> AudioProcessorParameter* {
      for (auto* p : params) if (p->getName(64).equalsIgnoreCase(name)) return p;
      return nullptr;
    };
    auto *shift = find("Freq Shifter Shift"), *unit = find("Freq Shifter Unit"), *range = find("Freq Shifter Range"),
         *period = find("Freq Shifter Range (Seconds)"), *stereo = find("Freq Shifter Stereo"),
         *feedback = find("Freq Shifter Feedback"), *fbdir = find("Freq Shifter Feedback Direction"),
         *mix = find("Freq Shifter Mix"), *quality = find("Freq Shifter Quality");
    CHECK(shift && unit && range && period && stereo && feedback && fbdir && mix && quality, "freq shifter parameters found");
    if (!(shift && unit && range && period && stereo && feedback && fbdir && mix && quality)) return 1;
    const int block = 512;
    plugin->setPlayConfigDetails(2, 2, 48000.0, block);
    plugin->prepareToPlay(48000.0, block);
    const double kVol = 0.5012;
    auto reset = [&]() {
      mix->setValue(1.0f); shift->setValue(0.5f); unit->setValue(0.0f); stereo->setValue(0.5f);
      feedback->setValue(0.0f); fbdir->setValue(0.5f); quality->setValue(1.0f / 3.0f);
      range->setValue((float) (std::log2(400.0) / 13.0));
    };
    struct Out { std::vector<float> l, r; };
    auto play = [&](double freq) {
      plugin->reset();
      Out out; MidiBuffer midi; AudioBuffer<float> buf(2, block);
      double ph = 0;
      for (int b = 0; b < 140; ++b) {
        for (int i = 0; i < block; ++i) {
          float v = 0.4f * (float) std::sin(ph); ph += 2 * MathConstants<double>::pi * freq / 48000.0;
          buf.setSample(0, i, v); buf.setSample(1, i, v);
        }
        plugin->processBlock(buf, midi);
        if (b >= 100) for (int i = 0; i < block; ++i) { out.l.push_back(buf.getSample(0, i)); out.r.push_back(buf.getSample(1, i)); }
      }
      return out;
    };
    auto amp = [](const std::vector<float>& v, double f) {   // single-bin DFT amplitude (Hann)
      std::complex<double> a = 0; double w = 0; const int n = (int) v.size();
      for (int i = 0; i < n; ++i) {
        double h = 0.5 - 0.5 * std::cos(2 * MathConstants<double>::pi * i / n);
        a += h * v[i] * std::polar(1.0, -2 * MathConstants<double>::pi * f * i / 48000.0); w += h;
      }
      return 2.0 * std::abs(a) / w;
    };
    const double in_amp = 0.4 * kVol;

    reset(); shift->setValue(0.5f);   // 0 shift
    Out n0 = play(1000);
    std::printf("      neutral: 1 kHz amplitude %.4f (expect %.4f)\n", amp(n0.l, 1000), in_amp);
    CHECK(std::abs(amp(n0.l, 1000) / in_amp - 1.0) < 0.05, "shift 0 passes the signal through");

    reset(); shift->setValue(0.75f);   // +50% of a 400 Hz range = +200 Hz
    Out up = play(1000);
    std::printf("      +200 Hz: 1200 Hz %.4f, 800 Hz (image) %.4f, 1000 Hz %.4f\n", amp(up.l, 1200), amp(up.l, 800), amp(up.l, 1000));
    CHECK(amp(up.l, 1200) > 0.9 * in_amp && amp(up.l, 800) < 0.03 * in_amp && amp(up.l, 1000) < 0.03 * in_amp,
          "positive shift moves 1 kHz to 1.2 kHz, no mirror image");

    reset(); shift->setValue(0.25f);   // -200 Hz
    Out down = play(1000);
    std::printf("      -200 Hz: 800 Hz %.4f, 1200 Hz (image) %.4f\n", amp(down.l, 800), amp(down.l, 1200));
    CHECK(amp(down.l, 800) > 0.9 * in_amp && amp(down.l, 1200) < 0.03 * in_amp, "negative shift moves 1 kHz to 800 Hz");

    reset(); unit->setValue(0.2f); period->setValue((float) ((std::log2(0.005) + 13.0) / 13.0)); shift->setValue(1.0f);   // +100% of 1/5ms = 200 Hz
    Out sec = play(1000);
    std::printf("      Seconds unit, 5 ms range, +100%%: 1200 Hz %.4f\n", amp(sec.l, 1200));
    CHECK(amp(sec.l, 1200) > 0.9 * in_amp, "Seconds unit: a 5 ms range shifts by 200 Hz");

    reset(); shift->setValue(0.5f); stereo->setValue(1.0f);   // +-100 Hz between channels (25% of 400 Hz)
    Out st = play(1000);
    std::printf("      stereo +100%%: L 1100 Hz %.4f, R 900 Hz %.4f\n", amp(st.l, 1100), amp(st.r, 900));
    CHECK(amp(st.l, 1100) > 0.9 * in_amp && amp(st.r, 900) > 0.9 * in_amp, "stereo offset shifts the channels in opposite directions");

    // Quality (pole count): every setting must shift correctly; image rejection improves with more poles.
    const double limits[4] = { 0.15, 0.05, 0.02, 0.02 };
    const char* names[4] = { "Rough", "Normal", "Better", "Excellent" };
    for (int q = 0; q < 4; ++q) {
      reset(); quality->setValue(q / 3.0f); shift->setValue(0.75f);
      Out hi = play(1000);
      double main_hi = amp(hi.l, 1200) / in_amp, image_hi = amp(hi.l, 800) / in_amp;
      std::printf("      quality %-9s: 1 kHz -> 1200 Hz %.3f, image 800 Hz %.4f\n", names[q], main_hi, image_hi);
      CHECK(std::abs(main_hi - 1.0) < 0.05 && image_hi < limits[q], "quality setting shifts with acceptable image rejection");
    }

    reset(); feedback->setValue(1.0f);
    Out fb = play(1000);
    double peak = 0; for (float x : fb.l) peak = std::max(peak, (double) std::fabs(x));
    std::printf("      feedback 100%%: peak %.3f\n", peak);
    CHECK(std::isfinite(peak) && peak < 2.0, "full feedback stays bounded");
    reset(); feedback->setValue(0.6f); fbdir->setValue(1.0f);
    Out fd = play(1000);
    peak = 0; for (float x : fd.l) peak = std::max(peak, (double) std::fabs(x));
    std::printf("      feedback 60%% with direction +100%%: peak %.3f\n", peak);
    CHECK(std::isfinite(peak) && peak < 2.0, "feedback direction stays bounded");

    std::printf(failures ? "\n%d FAILURE(S)\n" : "\nALL CHECKS PASSED\n", failures);
    return failures ? 1 : 0;
  }

  if (vibrato_test) {
    auto find = [&](const char* name) -> AudioProcessorParameter* {
      for (auto* p : params) if (p->getName(64).equalsIgnoreCase(name)) return p;
      return nullptr;
    };
    auto *mod_a = find("Vibrato Mod Type A"), *mod_b = find("Vibrato Mod Type B"), *rate_a = find("Vibrato Rate A"),
         *rate_b = find("Vibrato Rate B"), *amt_a = find("Vibrato Amount A"), *amt_b = find("Vibrato Amount B"),
         *sync_a = find("Vibrato Rate A Unit");
    CHECK(mod_a && mod_b && rate_a && rate_b && amt_a && amt_b && sync_a, "vibrato parameters found");
    if (!(mod_a && mod_b && rate_a && rate_b && amt_a && amt_b && sync_a)) return 1;
    const int block = 512;
    plugin->setPlayConfigDetails(2, 2, 48000.0, block);
    plugin->prepareToPlay(48000.0, block);
    const double kVol = 0.5012;
    auto hz = [](double f) { return (float) ((std::log2(f) + 3.0) / 8.4); };   // rate knob range -3..5.4 (log2 Hz)
    auto reset = [&]() {
      mod_a->setValue(0.0f); mod_b->setValue(0.0f); sync_a->setValue(0.0f);
      rate_a->setValue(hz(5.0)); rate_b->setValue(hz(5.0));
      amt_a->setValue(0.0f); amt_b->setValue(0.0f);
    };
    auto play = [&](double freq, int blocks) {
      plugin->reset();
      std::vector<float> out; MidiBuffer midi; AudioBuffer<float> buf(2, block);
      double ph = 0;
      for (int b = 0; b < blocks; ++b) {
        for (int i = 0; i < block; ++i) {
          float v = 0.4f * (float) std::sin(ph); ph += 2 * MathConstants<double>::pi * freq / 48000.0;
          buf.setSample(0, i, v); buf.setSample(1, i, v);
        }
        plugin->processBlock(buf, midi);
        if (b >= blocks - 190) for (int i = 0; i < block; ++i) out.push_back(buf.getSample(0, i));   // last ~2 s
      }
      return out;
    };
    auto amp = [](const std::vector<float>& v, double f) {
      std::complex<double> a = 0; double w = 0; const int n = (int) v.size();
      for (int i = 0; i < n; ++i) {
        double h = 0.5 - 0.5 * std::cos(2 * MathConstants<double>::pi * i / n);
        a += h * v[i] * std::polar(1.0, -2 * MathConstants<double>::pi * f * i / 48000.0); w += h;
      }
      return 2.0 * std::abs(a) / w;
    };
    const double in_amp = 0.4 * kVol;

    reset();
    auto n0 = play(1000, 260);
    std::printf("      amount 0: 1 kHz amplitude %.4f (expect %.4f)\n", amp(n0, 1000), in_amp);
    CHECK(std::abs(amp(n0, 1000) / in_amp - 1.0) < 0.05, "amount 0 passes the signal through");

    // 10 cents at 5 Hz on 1 kHz: peak deviation 5.8 Hz, modulation index ~1.16 -> J0 = 0.69, J1 = 0.50.
    reset(); amt_a->setValue(10.0f / 200.0f);
    auto v1 = play(1000, 260);
    double c = amp(v1, 1000) / in_amp, sb = 0.5 * (amp(v1, 1005) + amp(v1, 995)) / in_amp;
    std::printf("      10 cents @5 Hz: carrier %.3f (expect ~0.69), sidebands %.3f (expect ~0.50)\n", c, sb);
    CHECK(std::abs(c - 0.69) < 0.08 && std::abs(sb - 0.50) < 0.12, "10 cents at 5 Hz produces the expected FM spectrum");

    // Doubling the rate moves the sidebands out; the index halves (J1(0.58) = 0.28).
    reset(); amt_a->setValue(10.0f / 200.0f); rate_a->setValue(hz(10.0));
    auto v2 = play(1000, 260);
    double sb2 = 0.5 * (amp(v2, 1010) + amp(v2, 990)) / in_amp;
    std::printf("      10 cents @10 Hz: sidebands at +-10 Hz %.3f (expect ~0.28)\n", sb2);
    CHECK(std::abs(sb2 - 0.28) < 0.1 && amp(v2, 1005) / in_amp < 0.05, "rate sets the sideband spacing");

    // A and B add: 5 cents + 5 cents, same type and rate, equals 10 cents.
    reset(); amt_a->setValue(5.0f / 200.0f); amt_b->setValue(5.0f / 200.0f);
    auto v3 = play(1000, 260);
    double sb3 = 0.5 * (amp(v3, 1005) + amp(v3, 995)) / in_amp;
    std::printf("      5 + 5 cents: sidebands %.3f (expect ~0.50)\n", sb3);
    CHECK(std::abs(sb3 - 0.50) < 0.12, "modulators A and B add");

    // Large depth on every shape must stay bounded and finite.
    for (int type = 0; type < 6; ++type) {
      reset(); mod_a->setValue(type / 5.0f); mod_b->setValue(((type + 3) % 6) / 5.0f);
      amt_a->setValue(1.0f); amt_b->setValue(1.0f); rate_a->setValue(hz(30.0)); rate_b->setValue(hz(0.3));
      auto v = play(300, 140);
      double peak = 0; for (float x : v) peak = std::max(peak, (double) std::fabs(x));
      CHECK(std::isfinite(peak) && peak < 0.6 && peak > 0.05, "extreme settings stay bounded and audible");
    }

    // Tempo sync switch must not break the output.
    reset(); amt_a->setValue(0.25f); sync_a->setValue(1.0f);
    auto v4 = play(1000, 140);
    double peak4 = 0; for (float x : v4) peak4 = std::max(peak4, (double) std::fabs(x));
    CHECK(std::isfinite(peak4) && peak4 > 0.1 && peak4 < 0.6, "tempo sync produces a stable output");

    std::printf(failures ? "\n%d FAILURE(S)\n" : "\nALL CHECKS PASSED\n", failures);
    return failures ? 1 : 0;
  }

  if (resonator_test) {
    auto find = [&](const char* name) -> AudioProcessorParameter* {
      for (auto* p : params) if (p->getName(64).equalsIgnoreCase(name)) return p;
      return nullptr;
    };
    auto *style = find("Resonator Style"), *keytrack = find("Resonator Key Track"), *voices = find("Resonator Voices"),
         *tune = find("Resonator Tune"), *resonance = find("Resonator Resonance"), *mixp = find("Resonator Mix"),
         *bend_range = find("Resonator Bend Range"), *mpe = find("Resonator MPE");
    CHECK(style && keytrack && voices && tune && resonance && mixp && bend_range && mpe, "resonator parameters found");
    if (!(style && keytrack && voices && tune && resonance && mixp && bend_range && mpe)) return 1;
    const int block = 512;
    plugin->setPlayConfigDetails(2, 2, 48000.0, block);
    plugin->prepareToPlay(48000.0, block);
    auto norm = [](double v, double lo, double hi) { return (float) ((v - lo) / (hi - lo)); };
    auto reset = [&]() {
      style->setValue(0.0f);                       // Comb: peaks at exact multiples of the pitch
      keytrack->setValue(0.0f); voices->setValue(norm(2, 0, 3)); tune->setValue(0.5f);
      resonance->setValue(0.9f); mixp->setValue(1.0f); bend_range->setValue(norm(48, 0, 96)); mpe->setValue(0.0f);
    };
    // Plays noise (with optional MIDI events at the start) and returns the last second, mono.
    auto play = [&](const std::vector<MidiMessage>& events) {
      plugin->reset();
      std::vector<float> out; AudioBuffer<float> buf(2, block); Random rnd(7);
      for (int b = 0; b < 140; ++b) {
        MidiBuffer midi;
        if (b == 1) for (auto& m : events) midi.addEvent(m, 0);
        for (int i = 0; i < block; ++i) { float v = 0.3f * (rnd.nextFloat() * 2.0f - 1.0f); buf.setSample(0, i, v); buf.setSample(1, i, v); }
        plugin->processBlock(buf, midi);
        for (int i = 0; i < block; ++i) {
          float v = buf.getSample(0, i);
          if (!std::isfinite(v) || std::abs(v) > 16.0f) { out.assign(48000, 1e9f); return out; }
          if (b >= 140 - 94) out.push_back(v);
        }
      }
      return out;
    };
    // Band energy around f (+-3 Hz) so that a slightly detuned peak still counts.
    auto band = [](const std::vector<float>& v, double f) {
      double best = 0; const int n = (int) v.size();
      for (double q = f - 3.0; q <= f + 3.0; q += 1.0) {
        std::complex<double> a = 0;
        for (int i = 0; i < n; ++i) {
          double h = 0.5 - 0.5 * std::cos(2 * MathConstants<double>::pi * i / n);
          a += h * v[i] * std::polar(1.0, -2 * MathConstants<double>::pi * q * i / 48000.0);
        }
        best = std::max(best, std::abs(a));
      }
      return best;
    };
    auto peaky = [&](const std::vector<float>& v, double on, double off, const char* what) {
      double r = band(v, on) / std::max(1e-9, band(v, off));
      std::printf("      %s: %.1f Hz vs %.1f Hz -> ratio %.2f\n", what, on, off, r);
      return r;
    };
    const double c3 = 130.8128;

    reset();
    auto v0 = play({});
    CHECK(peaky(v0, c3, c3 * 1.5, "Key track off, Tune 0 (C3)") > 3.0, "comb resonates at the C3 pitch with Key track off");
    CHECK(peaky(v0, c3 * 2, c3 * 2.5, "  second harmonic") > 2.5, "comb has the second harmonic too");

    reset(); tune->setValue(norm(12, -24, 24));
    auto v1 = play({});
    CHECK(peaky(v1, c3 * 2, c3 * 3, "Tune +12 st") > 3.0, "Tune +12 semitones moves the resonance up an octave");
    CHECK(band(v1, c3) < 0.5 * band(v1, c3 * 2), "the old fundamental is gone after the tune change");

    reset(); keytrack->setValue(1.0f);
    auto v2 = play({ MidiMessage::noteOn(1, 57, (uint8) 100) });
    CHECK(peaky(v2, 220.0, 330.0, "MIDI note A3 (57)") > 3.0, "a MIDI note sets the resonator pitch");
    CHECK(band(v2, 220.0) > 2.0 * band(v2, c3), "the MIDI pitch replaces the Key track off pitch");

    // Microtonal: MPE note on channel 2 with +2 semitones of bend (bend range 2) -> 246.94 Hz.
    reset(); keytrack->setValue(1.0f); mpe->setValue(1.0f); bend_range->setValue(norm(2, 0, 96));
    auto v3 = play({ MidiMessage::pitchWheel(2, 16383), MidiMessage::noteOn(2, 57, (uint8) 100) });
    CHECK(peaky(v3, 246.94, 370.4, "MPE note A3 + 2 st bend") > 3.0, "per-note pitch bend retunes the resonator");

    // A quarter tone: bend range 2 st, wheel halfway between centre and top -> +1 st... use 25% -> +0.5 st = 226.4 Hz.
    reset(); keytrack->setValue(1.0f); mpe->setValue(1.0f); bend_range->setValue(norm(2, 0, 96));
    auto v4 = play({ MidiMessage::pitchWheel(2, 8192 + 2048), MidiMessage::noteOn(2, 57, (uint8) 100) });
    const double qt = 220.0 * std::pow(2.0, 0.5 / 12.0);
    const double semi_up = 220.0 * std::pow(2.0, 1.0 / 12.0);
    std::printf("      quarter tone %.1f Hz: %.0f, A3 %.0f, A#3 %.0f\n", qt, band(v4, qt), band(v4, 220.0), band(v4, semi_up));
    CHECK(peaky(v4, qt, qt * 1.5, "MPE quarter-tone bend") > 3.0 && band(v4, qt) > 1.4 * band(v4, 220.0) && band(v4, qt) > 1.4 * band(v4, semi_up), "a quarter-tone bend lands between the semitones");

    // Two notes on two MPE channels sound at once (voices = 8).
    reset(); keytrack->setValue(1.0f); mpe->setValue(1.0f); voices->setValue(norm(2, 0, 3));
    auto v5 = play({ MidiMessage::pitchWheel(2, 8192), MidiMessage::pitchWheel(3, 8192), MidiMessage::noteOn(2, 48, (uint8) 100), MidiMessage::noteOn(3, 55, (uint8) 100) });
    const double g3 = 195.9977;
    CHECK(peaky(v5, c3, 163.5, "two notes: C3") > 3.0, "first MPE note resonates");
    CHECK(peaky(v5, g3, 163.5, "two notes: G3") > 3.0, "second MPE note resonates at once");

    // Every style stays finite and audible.
    for (int st = 0; st < 4; ++st) {
      reset(); style->setValue(st / 3.0f);
      auto v = play({});
      double e = 0; bool fin = true; for (float x : v) { e += x * x; if (!std::isfinite(x) || std::abs(x) > 8.0f) fin = false; }
      std::printf("      style %d: energy %.2f\n", st, e);
      CHECK(fin && e > 1e-3, "each style is finite and audible");
    }

    std::printf(failures ? "\n%d FAILURE(S)\n" : "\nALL CHECKS PASSED\n", failures);
    return failures ? 1 : 0;
  }

  if (modes_test) {
    auto find = [&](const char* name) -> AudioProcessorParameter* {
      for (auto* p : params) if (p->getName(64).equalsIgnoreCase(name)) return p;
      return nullptr;
    };
    const int block = 512;
    plugin->setPlayConfigDetails(2, 2, 48000.0, block);
    plugin->prepareToPlay(48000.0, block);
    auto run = [&](float& energy, bool& finite) {
      plugin->reset();
      MidiBuffer midi; AudioBuffer<float> buf(2, block); double ph = 0; energy = 0; finite = true;
      for (int b = 0; b < 100; ++b) {
        for (int i = 0; i < block; ++i) {
          float v = 0.3f * (float) std::sin(ph) + 0.1f * (float) std::sin(ph * 2.7); ph += 2 * MathConstants<double>::pi * 220.0 / 48000.0;
          buf.setSample(0, i, v); buf.setSample(1, i, v);
        }
        plugin->processBlock(buf, midi);
        for (int i = 0; i < block; ++i) {
          float v = buf.getSample(0, i);
          if (!std::isfinite(v) || std::abs(v) > 16.0f) finite = false;
          if (b >= 80) energy += v * v;
        }
      }
    };
    float e; bool fin;
    auto sweep = [&](AudioProcessorParameter* p, const char* what) {
      int n = p->getNumSteps();
      std::printf("      %s: %d values\n", what, n);
      for (int m = 0; m < n; ++m) {
        p->setValue((float) m / (float) (n - 1)); run(e, fin);
        String name = p->getText(p->getValue(), 32);
        std::printf("      %s %2d %-22s energy %.4f\n", what, m, name.toRawUTF8(), e);
        CHECK(fin, (String(what) + " " + name + " stays finite").toRawUTF8());
        CHECK(e > 0.0001f, (String(what) + " " + name + " is audible").toRawUTF8());
      }
    };
    if (auto* model = find("Filter fx Model")) {
      auto* style = find("Filter fx Style");
      auto* blend = find("Filter fx Blend");
      auto* drive = find("Filter fx Drive");
      CHECK(model->getNumSteps() >= 8, "filter models include the Other category");
      if (drive) drive->setValue(0.5f);
      sweep(model, "model");
      // every sub-model of the Other filters, with the blend slider in the middle
      for (int m = 0; m < model->getNumSteps(); ++m) {
        model->setValue((float) m / (float) (model->getNumSteps() - 1));
        if (model->getText(model->getValue(), 32).containsIgnoreCase("other") && style) {
          if (blend) blend->setValue(0.5f);
          sweep(style, "other-style");
        }
      }
    }
    if (auto* type = find("Distortion Type")) {
      CHECK(type->getNumSteps() >= 9, "distortion types include Tube, Saturator and Overdrive");
      sweep(type, "distortion");
    }
    std::printf(failures ? "\n%d FAILURE(S)\n" : "\nALL CHECKS PASSED\n", failures);
    return failures ? 1 : 0;
  }

  if (morph_test) {
    auto find = [&](const char* name) -> AudioProcessorParameter* {
      for (auto* p : params) if (p->getName(64).equalsIgnoreCase(name)) return p;
      return nullptr;
    };
    auto *spec = find("Morph Spectral Mode"), *warp = find("Morph Warp Mode"), *amt = find("Morph Spectral Morph"),
         *wamt = find("Morph Distortion");
    CHECK(spec && warp && amt && wamt, "morph parameters found");
    if (!(spec && warp && amt && wamt)) return 1;
    const int block = 512;
    plugin->setPlayConfigDetails(2, 2, 48000.0, block);
    plugin->prepareToPlay(48000.0, block);
    auto run = [&](float& energy, bool& finite) {
      plugin->reset();
      MidiBuffer midi; AudioBuffer<float> buf(2, block); double ph = 0; energy = 0; finite = true;
      for (int b = 0; b < 120; ++b) {
        for (int i = 0; i < block; ++i) {
          float v = 0.4f * (float) std::sin(ph) + 0.1f * (float) std::sin(ph * 3.1); ph += 2 * MathConstants<double>::pi * 330.0 / 48000.0;
          buf.setSample(0, i, v); buf.setSample(1, i, v);
        }
        plugin->processBlock(buf, midi);
        for (int i = 0; i < block; ++i) {
          float v = buf.getSample(0, i);
          if (!std::isfinite(v) || std::abs(v) > 8.0f) finite = false;
          if (b >= 100) energy += v * v;
        }
      }
    };
    float e; bool fin;
    int n_spec = spec->getNumSteps(), n_warp = warp->getNumSteps();
    std::printf("      %d spectral modes, %d warp modes\n", n_spec, n_warp);
    CHECK(n_spec > 8 && n_warp > 4, "mode lists are populated");
    amt->setValue(0.7f); wamt->setValue(0.7f);
    warp->setValue(0.0f);
    spec->setValue(0.0f); run(e, fin);
    CHECK(fin && e > 0.01f, "None: passes audio, no latency");
    CHECK(plugin->getLatencySamples() == 0, "no latency with spectral mode None");
    for (int m = 1; m < n_spec; ++m) {
      spec->setValue((float) m / (float) (n_spec - 1)); run(e, fin);
      String name = spec->getText(spec->getValue(), 32);
      std::printf("      spectral %2d %-22s energy %.4f latency %d\n", m, name.toRawUTF8(), e, plugin->getLatencySamples());
      CHECK(fin, (String("spectral ") + name + " stays finite").toRawUTF8());
    }
    spec->setValue(1.0f / (float) (n_spec - 1)); run(e, fin);
    CHECK(plugin->getLatencySamples() > 0, "spectral mode reports FFT latency to the host");
    spec->setValue(0.0f);
    for (int m = 1; m < n_warp; ++m) {
      warp->setValue((float) m / (float) (n_warp - 1)); run(e, fin);
      String name = warp->getText(warp->getValue(), 32);
      std::printf("      warp %2d %-22s energy %.4f\n", m, name.toRawUTF8(), e);
      CHECK(fin, (String("warp ") + name + " stays finite").toRawUTF8());
    }
    // The Random Amplitudes seed is an automatable parameter: same seed = same sound, another seed = another pattern.
    {
      auto *seed = find("Morph Random Seed");
      CHECK(seed != nullptr, "seed parameter found");
      int random_mode = -1;
      for (int m = 0; m < n_spec; ++m)
        if (spec->getText((float) m / (float) (n_spec - 1), 32).containsIgnoreCase("Random")) random_mode = m;
      CHECK(random_mode > 0, "Random Amplitudes mode found");
      if (seed && random_mode > 0) {
        spec->setValue((float) random_mode / (float) (n_spec - 1)); amt->setValue(1.0f);
        auto fingerprint = [&](float seed_value) {
          seed->setValue(seed_value / 999.0f);
          plugin->reset();
          std::vector<float> out; MidiBuffer midi; AudioBuffer<float> buf(2, block); Random rnd(99);
          for (int b = 0; b < 60; ++b) {
            for (int i = 0; i < block; ++i) { float v = 0.3f * (rnd.nextFloat() * 2.0f - 1.0f); buf.setSample(0, i, v); buf.setSample(1, i, v); }
            plugin->processBlock(buf, midi);
            if (b >= 56) for (int i = 0; i < block; ++i) out.push_back(buf.getSample(0, i));
          }
          return out;
        };
        auto distance = [](const std::vector<float>& x, const std::vector<float>& y) {
          double d = 0, n = 0;
          for (size_t i = 0; i < x.size(); ++i) { d += (x[i] - y[i]) * (x[i] - y[i]); n += x[i] * x[i]; }
          return std::sqrt(d / std::max(n, 1e-12));
        };
        auto a1 = fingerprint(123), a2 = fingerprint(123), b1 = fingerprint(124), c1 = fingerprint(900);
        std::printf("      seed text '%s'; same-seed difference %.4f, seed 123 vs 124 %.3f, 123 vs 900 %.3f\n",
                    seed->getText(123.0f / 999.0f, 32).toRawUTF8(), distance(a1, a2), distance(a1, b1), distance(a1, c1));
        CHECK(seed->getText(123.0f / 999.0f, 32) == "123", "seed shows as a whole number");
        CHECK(distance(a1, a2) < 0.01, "the same seed gives the same sound");
        CHECK(distance(a1, b1) > 0.2 && distance(a1, c1) > 0.2, "different seeds give different patterns");
        // The dice is a 0/1 switch: flipping it scrambles the seed (a new pattern); setting it to the same value does not.
        if (auto *dice = find("Morph Random Dice")) {
          auto render = [&]() {
            std::vector<float> out; MidiBuffer midi; AudioBuffer<float> buf(2, block); Random rnd(99);
            for (int b = 0; b < 60; ++b) {
              for (int i = 0; i < block; ++i) { float v = 0.3f * (rnd.nextFloat() * 2.0f - 1.0f); buf.setSample(0, i, v); buf.setSample(1, i, v); }
              plugin->processBlock(buf, midi);
              if (b >= 56) for (int i = 0; i < block; ++i) out.push_back(buf.getSample(0, i));
            }
            return out;
          };
          dice->setValue(0.0f); auto base = fingerprint(123);
          dice->setValue(1.0f); auto flipped = render();
          auto again = render();
          dice->setValue(0.0f); auto flipped_back = render();
          std::printf("      dice flip changes sound by %.3f; held %.4f; flip back %.3f\n", distance(base, flipped), distance(flipped, again), distance(flipped, flipped_back));
          CHECK(distance(base, flipped) > 0.2, "flipping the dice switch scrambles the seed");
          CHECK(distance(flipped, again) < 0.01, "holding the dice does not keep scrambling");
          CHECK(distance(flipped, flipped_back) > 0.2, "flipping the dice back scrambles again");
        }
      }
    }
    std::printf(failures ? "\n%d FAILURE(S)\n" : "\nALL CHECKS PASSED\n", failures);
    return failures ? 1 : 0;
  }

  if (ucstress_test) {
    auto find = [&](const char* name) -> AudioProcessorParameter* {
      for (auto* p : params) if (p->getName(64).equalsIgnoreCase(name)) return p;
      return nullptr;
    };
    auto hz = [](double f) { return (float) ((std::log2(f) - 4.906891) / (14.425215 - 4.906891)); };
    auto speed_knob = [](float f) { return 0.5f + 0.5f * std::copysign(std::sqrt(std::fabs(f) / 30.0f), f); };
    struct Cfg { const char* name; float flang, chaos, phasing, speedHz, mult, strength; };
    const Cfg cfgs[] = { {"defaults",0,0,0,0,1,1}, {"flange 5ms",0.5f,0,0,0,1,1}, {"shift 5Hz",0,0,0,5,1,1},
      {"typical",0.2f,0.1f,0.4f,5,3,1}, {"long",0.6f,0.3f,0.6f,12,6,1}, {"max",1,1,1,30,8,1} };
    int bad = 0;
    for (double rate : { 44100.0, 48000.0, 96000.0 })
      for (int block : { 64, 480, 1024 })
        for (auto& c : cfgs) {
          plugin->setPlayConfigDetails(2, 2, rate, block);
          plugin->prepareToPlay(rate, block);
          find("Ultracomb Flanging")->setValue(c.flang); find("Ultracomb Chaos")->setValue(c.chaos);
          find("Ultracomb Phasing")->setValue(c.phasing); find("Ultracomb Speed")->setValue(speed_knob(c.speedHz));
          find("Ultracomb Multiplier")->setValue((c.mult - 1.0f) / 7.0f); find("Ultracomb Strength")->setValue(c.strength);
          find("Ultracomb Low Cut")->setValue(0.0f); find("Ultracomb High Cut")->setValue(1.0f);
          plugin->reset();
          MidiBuffer midi; AudioBuffer<float> buf(2, block); double ph = 0, sum = 0, maxjump = 0, maxabs = 0, last = 0; long n = 0;
          bool finite = true; const int total = (int) (rate * 12 / block);
          for (int b = 0; b < total; ++b) {
            for (int i = 0; i < block; ++i) {
              float v = 0.3f * (float) std::sin(ph) + 0.1f * (float) std::sin(ph * 3.01); ph += 2 * MathConstants<double>::pi * 220.0 / rate;
              buf.setSample(0, i, v); buf.setSample(1, i, v);
            }
            plugin->processBlock(buf, midi);
            if (b * (double) block / rate < 6.0) continue;   // measure the second half
            for (int i = 0; i < block; ++i) {
              double y = buf.getSample(0, i);
              if (!std::isfinite(y)) finite = false;
              sum += y; maxabs = std::max(maxabs, std::fabs(y)); maxjump = std::max(maxjump, std::fabs(y - last)); last = y; ++n;
            }
          }
          double dc = n ? sum / n : 0;
          bool ok = finite && std::fabs(dc) < 0.02 && maxabs < 1.0 && maxjump < 0.8;   // the input peaks at 0.4
          if (!ok) ++bad;
          std::printf("%s rate %6.0f block %4d  %-11s dc %+.4f peak %.3f maxjump %.3f %s\n", ok ? "ok:  " : "FAIL:", rate, block, c.name, dc, maxabs, maxjump, finite ? "" : "NONFINITE");
        }
    return bad ? 1 : 0;
  }

  if (ucjump_test) {
    auto find = [&](const char* name) -> AudioProcessorParameter* {
      for (auto* p : params) if (p->getName(64).equalsIgnoreCase(name)) return p;
      return nullptr;
    };
    const char* names[] = { "Ultracomb Flanging", "Ultracomb Chaos", "Ultracomb Phasing", "Ultracomb Speed", "Ultracomb Multiplier",
                            "Ultracomb Strength", "Ultracomb Low Cut", "Ultracomb High Cut" };
    const double rate = 48000.0; const int block = 256;
    int bad = 0;
    for (const char* name : names) {
      for (int dir = 0; dir < 2; ++dir) {
        plugin->setPlayConfigDetails(2, 2, rate, block); plugin->prepareToPlay(rate, block);
        // a typical working setting
        find("Ultracomb Flanging")->setValue(0.2f); find("Ultracomb Chaos")->setValue(0.0f); find("Ultracomb Phasing")->setValue(0.4f);
        find("Ultracomb Speed")->setValue(0.58f); find("Ultracomb Multiplier")->setValue(0.3f); find("Ultracomb Strength")->setValue(1.0f);
        find("Ultracomb Low Cut")->setValue(0.0f); find("Ultracomb High Cut")->setValue(1.0f);
        plugin->reset();
        auto* target = find(name); const float from = dir ? 1.0f : 0.0f, to = dir ? 0.0f : 1.0f;
        MidiBuffer midi; AudioBuffer<float> buf(2, block); double ph = 0, ph2 = 0, avg = 0, maxdc = 0, peak = 0; int n = 0; bool break_after = false;
        const int total = (int) (rate * 6 / block); const int jump_at = (int) (rate * 2 / block);
        target->setValue(from);
        for (int b = 0; b < total; ++b) {
          if (b == jump_at) target->setValue(to);
          for (int i = 0; i < block; ++i) {
            float v = 0.25f * (float) std::sin(ph) + 0.2f * (float) std::sin(ph2); ph += 2 * MathConstants<double>::pi * 220.0 / rate; ph2 += 2 * MathConstants<double>::pi * 55.0 / rate;
            buf.setSample(0, i, v); buf.setSample(1, i, v);
          }
          plugin->processBlock(buf, midi);
          for (int i = 0; i < block && !break_after; ++i) {
            double y = buf.getSample(0, i);
            avg += (y - avg) * (1.0 - std::exp(-1.0 / (0.05 * rate)));   // 50 ms average: the DC a speaker would see
            if (b > jump_at) { maxdc = std::max(maxdc, std::fabs(avg)); peak = std::max(peak, std::fabs(y)); }
            if (b > jump_at && std::fabs(y) > 1.0 && getenv("UC_DEBUG")) { std::printf("   [%s %s] |y|=%.2f at %.3f s after jump\n", name, dir ? "1->0" : "0->1", std::fabs(y), (b - jump_at) * block / rate); getenv("UC_DEBUG"); break_after = true; }
          }
        }
        bool ok = maxdc < 0.03;
        if (!ok) ++bad;
        std::printf("%s %-22s %s  max dc %.4f  peak %.3f  final dc %.4f\n", ok ? "ok:  " : "FAIL:", name, dir ? "1->0" : "0->1", maxdc, peak, avg);
        (void) n;
      }
    }
    return bad ? 1 : 0;
  }

  if (ultracomb_test) {
    auto find = [&](const char* name) -> AudioProcessorParameter* {
      for (auto* p : params) if (p->getName(64).equalsIgnoreCase(name)) return p;
      return nullptr;
    };
    auto *strength = find("Ultracomb Strength"), *phasing = find("Ultracomb Phasing"), *flanging = find("Ultracomb Flanging"),
         *chaos = find("Ultracomb Chaos"), *speed = find("Ultracomb Speed"), *multiplier = find("Ultracomb Multiplier"),
         *low_cut = find("Ultracomb Low Cut"), *high_cut = find("Ultracomb High Cut");
    bool all = strength && phasing && flanging && chaos && speed && multiplier && low_cut && high_cut;
    CHECK(all, "ultracomb parameters found");
    if (!all) return 1;
    const int block = 512;
    plugin->setPlayConfigDetails(2, 2, 48000.0, block);
    plugin->prepareToPlay(48000.0, block);
    const double kVol = 0.5012, in_amp = 0.4 * kVol;
    auto hz = [](double f) { return (float) ((std::log2(f) - 4.906891) / (14.425215 - 4.906891)); };
    auto reset = [&]() {
      strength->setValue(1.0f); phasing->setValue(0.0f); flanging->setValue(0.0f); chaos->setValue(0.0f);
      speed->setValue(0.5f); multiplier->setValue(0.0f); low_cut->setValue(0.0f); high_cut->setValue(1.0f);
    };
    auto play = [&](double freq, int blocks, bool noise = false) {
      plugin->reset();
      std::vector<float> out; MidiBuffer midi; AudioBuffer<float> buf(2, block);
      double ph = 0; Random rnd(7);
      for (int b = 0; b < blocks; ++b) {
        for (int i = 0; i < block; ++i) {
          float v = noise ? 0.3f * (rnd.nextFloat() * 2.0f - 1.0f) : 0.4f * (float) std::sin(ph);
          ph += 2 * MathConstants<double>::pi * freq / 48000.0;
          buf.setSample(0, i, v); buf.setSample(1, i, v);
        }
        plugin->processBlock(buf, midi);
        if (b >= blocks - 100) for (int i = 0; i < block; ++i) out.push_back(buf.getSample(0, i));
      }
      return out;
    };
    auto amp = [](const std::vector<float>& v, double f) {
      std::complex<double> a = 0; double w = 0; const int n = (int) v.size();
      for (int i = 0; i < n; ++i) {
        double h = 0.5 - 0.5 * std::cos(2 * MathConstants<double>::pi * i / n);
        a += h * v[i] * std::polar(1.0, -2 * MathConstants<double>::pi * f * i / 48000.0); w += h;
      }
      return 2.0 * std::abs(a) / w;
    };
    auto finite_bounded = [](const std::vector<float>& v, float limit) {
      for (float x : v) if (!std::isfinite(x) || std::fabs(x) > limit) return false;
      return true;
    };

    reset();
    auto a = play(1000, 160);
    std::printf("      defaults: 1 kHz amplitude %.4f (expect %.4f)\n", amp(a, 1000), in_amp);
    CHECK(std::abs(amp(a, 1000) / in_amp - 1.0) < 0.05, "default settings pass the signal through");

    // Flanging 1 ms: comb with the first notch at 500 Hz, a peak at 1 kHz.
    reset(); flanging->setValue(0.2236f);
    auto notch = play(500, 160), peak = play(1000, 160);
    std::printf("      flanging 1 ms: 500 Hz %.4f, 1 kHz %.4f\n", amp(notch, 500) / in_amp, amp(peak, 1000) / in_amp);
    CHECK(amp(notch, 500) / in_amp < 0.2 && amp(peak, 1000) / in_amp > 0.8, "flanging makes a comb (notch at 500 Hz)");

    // Strength 0 bypasses the effect.
    strength->setValue(0.0f);
    auto dry = play(500, 160);
    CHECK(std::abs(amp(dry, 500) / in_amp - 1.0) < 0.05, "strength 0 is dry");

    // A low cut above the notch leaves the 500 Hz band untouched.
    strength->setValue(1.0f); low_cut->setValue(hz(2000.0));
    auto split = play(500, 160);
    std::printf("      low cut 2 kHz: 500 Hz %.4f\n", amp(split, 500) / in_amp);
    CHECK(std::abs(amp(split, 500) / in_amp - 1.0) < 0.1, "bands outside the crossover pass unprocessed");

    // Frequency shift: +20 Hz moves the wet path up, the dry path stays; mixing both gives two lines.
    reset(); speed->setValue((float) (0.5 + 0.5 * std::sqrt(20.0 / 30.0)));
    auto sh = play(1000, 260);
    double d0 = amp(sh, 1000), d1 = amp(sh, 1020), d2 = amp(sh, 980);
    std::printf("      speed +20 Hz: 1000 %.3f, 1020 %.3f, 980 %.3f\n", d0 / in_amp, d1 / in_amp, d2 / in_amp);
    CHECK(d0 > 0.3 * in_amp && d1 > 0.3 * in_amp && d2 < 0.1 * in_amp, "speed shifts the wet path up (sideband at +20 Hz only)");
    speed->setValue((float) (0.5 - 0.5 * std::sqrt(20.0 / 30.0)));
    auto sd = play(1000, 260);
    std::printf("      speed -20 Hz: 980 %.3f, 1020 %.3f\n", amp(sd, 980) / in_amp, amp(sd, 1020) / in_amp);
    CHECK(amp(sd, 980) > 0.3 * in_amp && amp(sd, 1020) < 0.1 * in_amp, "negative speed shifts down");

    // Multiplier stacks the comb. Two tones (750 Hz at half a notch, 1 kHz at a peak) keep the gain compensation out of
    // the ratio: one stage gives |cos(pi*750*1ms)| = 0.707, two stages 0.5, a fractional multiplier in between.
    auto two_tone = [&](int blocks) {
      plugin->reset();
      std::vector<float> out; MidiBuffer midi; AudioBuffer<float> buf(2, block);
      double p1 = 0, p2 = 0;
      for (int b = 0; b < blocks; ++b) {
        for (int i = 0; i < block; ++i) {
          float v = 0.2f * (float) std::sin(p1) + 0.2f * (float) std::sin(p2);
          p1 += 2 * MathConstants<double>::pi * 750.0 / 48000.0; p2 += 2 * MathConstants<double>::pi * 1000.0 / 48000.0;
          buf.setSample(0, i, v); buf.setSample(1, i, v);
        }
        plugin->processBlock(buf, midi);
        if (b >= blocks - 100) for (int i = 0; i < block; ++i) out.push_back(buf.getSample(0, i));
      }
      return out;
    };
    reset(); flanging->setValue(0.2236f);
    auto m1 = two_tone(200);
    multiplier->setValue(1.0f / 7.0f);
    auto m2 = two_tone(200);
    multiplier->setValue(0.5f / 7.0f);
    auto m15 = two_tone(200);
    double r1 = amp(m1, 750) / amp(m1, 1000), r2 = amp(m2, 750) / amp(m2, 1000), r15 = amp(m15, 750) / amp(m15, 1000);
    std::printf("      750/1000 Hz ratio: multiplier 1 %.3f (expect 0.707), 2 %.3f (expect 0.5), 1.5 %.3f (in between)\n", r1, r2, r15);
    CHECK(std::abs(r1 - 0.707) < 0.06 && std::abs(r2 - 0.5) < 0.06, "multiplier stacks the comb stages");
    CHECK(r15 < r1 && r15 > r2, "a fractional multiplier blends the extra stage in");

    // Phasing adds all-pass notches (no change in level at defaults, changes the response when raised).
    reset(); phasing->setValue(0.5f); flanging->setValue(0.2236f);
    auto ph = play(1000, 160, true);
    CHECK(finite_bounded(ph, 4.0f), "phasing output is finite");

    // Echoes do not pile up: an impulse through 6 stages of 7.2 ms of Flanging leaves a tail well under the
    // 6 x 7.2 ms an unscaled cascade would have (stages after the first shorten the part beyond 30 ms).
    reset(); flanging->setValue(0.6f); multiplier->setValue(5.0f / 7.0f);
    {
      plugin->reset(); MidiBuffer midi; AudioBuffer<float> buf(2, block); long last = 0, pos = 0;
      for (int b = 0; b < 48000 * 3 / block; ++b) {
        buf.clear(); if (b == 0) { buf.setSample(0, 0, 0.5f); buf.setSample(1, 0, 0.5f); }
        plugin->processBlock(buf, midi);
        for (int i = 0; i < block; ++i, ++pos) if (std::fabs(buf.getSample(0, i)) > 1.0e-4f) last = pos;
      }
      std::printf("      echo tail with multiplier 6, flanging 7.2 ms: %.2f s\n", last / 48000.0);
      CHECK(last / 48000.0 < 0.5 && last / 48000.0 > 0.005, "stacked delays do not build a long echo tail");
    }

    // Everything at the extremes stays finite and bounded.
    reset(); strength->setValue(1.0f); phasing->setValue(1.0f); flanging->setValue(1.0f); chaos->setValue(1.0f);
    speed->setValue(1.0f); multiplier->setValue(1.0f);
    auto worst = play(0, 300, true);
    std::printf("      extremes: peak %.3f\n", *std::max_element(worst.begin(), worst.end()));
    CHECK(finite_bounded(worst, 8.0f), "extreme settings stay finite and bounded");

    // Automation sweep does not blow up.
    reset(); flanging->setValue(0.05f); multiplier->setValue(0.5f);
    {
      plugin->reset(); MidiBuffer midi; AudioBuffer<float> buf(2, block); Random rnd(3); bool ok = true;
      for (int b = 0; b < 400; ++b) {
        phasing->setValue(0.5f + 0.5f * std::sin(b * 0.1f)); speed->setValue(0.5f + 0.5f * std::sin(b * 0.07f));
        multiplier->setValue(0.5f + 0.5f * std::sin(b * 0.05f)); flanging->setValue(0.1f + 0.09f * std::sin(b * 0.13f));
        for (int i = 0; i < block; ++i) { float v = 0.3f * (rnd.nextFloat() * 2.0f - 1.0f); buf.setSample(0, i, v); buf.setSample(1, i, v); }
        plugin->processBlock(buf, midi);
        for (int i = 0; i < block; ++i) if (!std::isfinite(buf.getSample(0, i)) || std::fabs(buf.getSample(0, i)) > 8.0f) ok = false;
      }
      CHECK(ok, "parameter sweeps stay finite and bounded");
    }
    std::printf(failures ? "\n%d FAILURE(S)\n" : "\nALL CHECKS PASSED\n", failures);
    return failures ? 1 : 0;
  }

  if (tremolo_test) {
    auto find = [&](const char* name) -> AudioProcessorParameter* {
      for (auto* p : params) if (p->getName(64).equalsIgnoreCase(name)) return p;
      return nullptr;
    };
    auto *mod_a = find("Tremolo Mod Type A"), *mod_b = find("Tremolo Mod Type B"), *rate_a = find("Tremolo Rate A"),
         *rate_b = find("Tremolo Rate B"), *amt_a = find("Tremolo Amount A"), *amt_b = find("Tremolo Amount B"),
         *unit_a = find("Tremolo Rate A Unit");
    CHECK(mod_a && mod_b && rate_a && rate_b && amt_a && amt_b && unit_a, "tremolo parameters found");
    if (!(mod_a && mod_b && rate_a && rate_b && amt_a && amt_b && unit_a)) return 1;
    const int block = 512;
    plugin->setPlayConfigDetails(2, 2, 48000.0, block);
    plugin->prepareToPlay(48000.0, block);
    const double kVol = 0.5012;
    auto hz = [](double f) { return (float) ((std::log2(f) + 3.0) / 8.4); };   // rate knob range -3..5.4 (log2 Hz)
    auto reset = [&]() {
      mod_a->setValue(0.0f); mod_b->setValue(0.0f); unit_a->setValue(0.0f);
      rate_a->setValue(hz(5.0)); rate_b->setValue(hz(5.0));
      amt_a->setValue(0.0f); amt_b->setValue(0.0f);
    };
    auto play = [&](double freq, int blocks) {
      plugin->reset();
      std::vector<float> out; MidiBuffer midi; AudioBuffer<float> buf(2, block);
      double ph = 0;
      for (int b = 0; b < blocks; ++b) {
        for (int i = 0; i < block; ++i) {
          float v = 0.4f * (float) std::sin(ph); ph += 2 * MathConstants<double>::pi * freq / 48000.0;
          buf.setSample(0, i, v); buf.setSample(1, i, v);
        }
        plugin->processBlock(buf, midi);
        if (b >= blocks - 190) for (int i = 0; i < block; ++i) out.push_back(buf.getSample(0, i));   // last ~2 s
      }
      return out;
    };
    auto amp = [](const std::vector<float>& v, double f) {
      std::complex<double> a = 0; double w = 0; const int n = (int) v.size();
      for (int i = 0; i < n; ++i) {
        double h = 0.5 - 0.5 * std::cos(2 * MathConstants<double>::pi * i / n);
        a += h * v[i] * std::polar(1.0, -2 * MathConstants<double>::pi * f * i / 48000.0); w += h;
      }
      return 2.0 * std::abs(a) / w;
    };
    const double in_amp = 0.4 * kVol;

    reset();
    auto n0 = play(1000, 260);
    std::printf("      amount 0: 1 kHz amplitude %.4f (expect %.4f)\n", amp(n0, 1000), in_amp);
    CHECK(std::abs(amp(n0, 1000) / in_amp - 1.0) < 0.05, "amount 0 passes the signal through");

    // 100% sine at 5 Hz: gain = 0.5 + 0.5 sin -> carrier 0.5, sidebands 0.25 each.
    reset(); amt_a->setValue(1.0f);
    auto v1 = play(1000, 260);
    double c = amp(v1, 1000) / in_amp, sb = 0.5 * (amp(v1, 1005) + amp(v1, 995)) / in_amp;

    std::printf("      100%% @5 Hz: carrier %.3f (expect 0.5), sidebands %.3f (expect 0.25)\n", c, sb);
    CHECK(std::abs(c - 0.5) < 0.04 && std::abs(sb - 0.25) < 0.04, "100% depth gives the expected spectrum");

    // 50%: gain = 0.75 + 0.25 sin -> carrier 0.75, sidebands 0.125.
    reset(); amt_a->setValue(0.5f);
    auto v2 = play(1000, 260);
    c = amp(v2, 1000) / in_amp; sb = 0.5 * (amp(v2, 1005) + amp(v2, 995)) / in_amp;
    std::printf("      50%% @5 Hz: carrier %.3f (expect 0.75), sidebands %.3f (expect 0.125)\n", c, sb);
    CHECK(std::abs(c - 0.75) < 0.04 && std::abs(sb - 0.125) < 0.03, "50% depth gives the expected spectrum");

    // Rate sets the sideband spacing.
    reset(); amt_a->setValue(1.0f); rate_a->setValue(hz(10.0));
    auto v3 = play(1000, 260);
    sb = 0.5 * (amp(v3, 1010) + amp(v3, 990)) / in_amp;
    std::printf("      100%% @10 Hz: sidebands at +-10 Hz %.3f (expect 0.25)\n", sb);
    CHECK(std::abs(sb - 0.25) < 0.04 && amp(v3, 1005) / in_amp < 0.03, "rate sets the sideband spacing");

    // A and B add: 50% + 50% with the same shape and rate equals 100%.
    reset(); amt_a->setValue(0.5f); amt_b->setValue(0.5f);
    auto v4 = play(1000, 260);
    sb = 0.5 * (amp(v4, 1005) + amp(v4, 995)) / in_amp;
    std::printf("      50%% + 50%%: sidebands %.3f (expect 0.25)\n", sb);
    CHECK(std::abs(sb - 0.25) < 0.04, "modulators A and B add");

    for (int type = 0; type < 6; ++type) {
      reset(); mod_a->setValue(type / 5.0f); mod_b->setValue(((type + 3) % 6) / 5.0f);
      amt_a->setValue(1.0f); amt_b->setValue(1.0f); rate_a->setValue(hz(30.0)); rate_b->setValue(hz(0.3));
      auto v = play(300, 140);
      double peak = 0; for (float x : v) peak = std::max(peak, (double) std::fabs(x));
      CHECK(std::isfinite(peak) && peak < 0.25, "extreme settings never exceed the input level");
    }

    reset(); amt_a->setValue(1.0f); unit_a->setValue(1.0f);
    auto v5 = play(1000, 140);
    double peak5 = 0; for (float x : v5) peak5 = std::max(peak5, (double) std::fabs(x));
    CHECK(std::isfinite(peak5) && peak5 > 0.05 && peak5 < 0.25, "tempo unit produces a stable output");

    std::printf(failures ? "\n%d FAILURE(S)\n" : "\nALL CHECKS PASSED\n", failures);
    return failures ? 1 : 0;
  }

  if (keytrack_test) {
    AudioProcessorParameter *kt = nullptr, *cutoff = nullptr, *on = nullptr;
    for (auto* p : params) {
      String n = p->getName(64);
      if (n.containsIgnoreCase("keytrack") || n.containsIgnoreCase("key track")) kt = p;
      else if (n.containsIgnoreCase("cutoff") && !cutoff) cutoff = p;
    }
    CHECK(kt != nullptr, "filter exposes a keytrack parameter");
    CHECK(cutoff != nullptr, "filter exposes a cutoff parameter");
    if (!kt || !cutoff) return 1;
    std::printf("      keytrack param '%s', cutoff param '%s'\n", kt->getName(64).toRawUTF8(), cutoff->getName(64).toRawUTF8());
    const int block = 512;
    plugin->setPlayConfigDetails(2, 2, 48000.0, block);
    plugin->prepareToPlay(48000.0, block);
    cutoff->setValue(0.5f);
    for (auto* p : params) if (p->getName(64).containsIgnoreCase("mix") || p->getName(64).containsIgnoreCase("dry")) p->setValue(1.0f);

    // Brightness of filtered noise (energy of the first difference over total energy) while holding `note`.
    auto brightness = [&](int note, float keytrack_norm) {
      kt->setValue(keytrack_norm);
      plugin->reset();
      Random rng(1234);
      double diff = 0, total = 0;
      for (int b = 0; b < 60; ++b) {
        AudioBuffer<float> buf(2, block);
        MidiBuffer midi;
        if (b == 0 && note >= 0) midi.addEvent(MidiMessage::noteOn(1, note, (juce::uint8) 100), 0);
        for (int c = 0; c < 2; ++c) for (int i = 0; i < block; ++i) buf.setSample(c, i, rng.nextFloat() * 0.5f - 0.25f);
        plugin->processBlock(buf, midi);
        if (b < 20) continue;
        for (int i = 1; i < block; ++i) {
          float x = buf.getSample(0, i), d = x - buf.getSample(0, i - 1);
          total += x * x; diff += d * d;
        }
      }
      return total > 0 ? diff / total : 0.0;
    };
    double off_low = brightness(36, 0.5f), off_high = brightness(96, 0.5f);   // 0.5 = keytrack 0.0
    double on_low = brightness(36, 1.0f), on_high = brightness(96, 1.0f);     // 1.0 = keytrack +1.0
    std::printf("      keytrack 0: note36=%.4f note96=%.4f | keytrack +1: note36=%.4f note96=%.4f\n", off_low, off_high, on_low, on_high);
    std::printf("      keytrack +1, no note: %.4f; cutoff low/high (norm 0.2 / 0.8), keytrack 0: %.4f / %.4f\n",
                brightness(-1, 1.0f), (cutoff->setValue(0.2f), brightness(-1, 0.5f)), (cutoff->setValue(0.8f), brightness(-1, 0.5f)));
    cutoff->setValue(0.5f);
    if (std::getenv("VFX_VERBOSE"))
      for (int n : { 0, 24, 48, 60, 72, 96, 127 }) std::printf("      keytrack +1 note %3d: %.5f\n", n, brightness(n, 1.0f));
    CHECK(std::abs(off_high - off_low) < 0.05 * std::max(off_high, off_low) + 1e-6, "keytrack 0: note does not change the filter");
    CHECK(std::abs(on_high - on_low) > 0.2 * std::max(on_high, on_low), "keytrack +1: higher note opens/moves the filter");
    CHECK(on_high != off_high, "keytrack setting changes the sound");
    std::printf(failures ? "\n%d FAILURE(S)\n" : "\nALL CHECKS PASSED\n", failures);
    return failures ? 1 : 0;
  }

  const int block = 512, blocks = 400;   // ~4.3 s at 48 kHz
  plugin->setPlayConfigDetails(2, 2, 48000.0, block);
  plugin->prepareToPlay(48000.0, block);

  auto render = [&](bool impulse, double& tail_energy, double& total_in, double& total_out, bool& finite) {
    plugin->reset();
    tail_energy = total_in = total_out = 0.0; finite = true;
    MidiBuffer midi;
    AudioBuffer<float> buf(2, block);
    for (int w = 0; w < 60; ++w) { buf.clear(); plugin->processBlock(buf, midi); }   // let ramps settle
    for (int b = 0; b < blocks; ++b) {
      buf.clear();
      if (impulse && b == 0) { buf.setSample(0, 0, 1.0f); buf.setSample(1, 0, 1.0f); }
      for (int c = 0; c < 2; ++c) for (int i = 0; i < block; ++i) total_in += std::abs(buf.getSample(c, i));
      plugin->processBlock(buf, midi);
      finite = finite && allFinite(buf);
      for (int c = 0; c < 2; ++c) for (int i = 0; i < block; ++i) {
        double v = std::abs(buf.getSample(c, i));
        total_out += v;
        if (b >= 2) tail_energy += v;
      }
    }
  };

  double tail, in, out; bool finite;
  if (std::getenv("VFX_PROBE")) {
    AudioProcessorParameter* sw = nullptr;
    for (auto* p : params) if (p->getName(64).containsIgnoreCase("switch")) sw = p;
    for (int on = 0; on <= 1; ++on) {
      if (sw) sw->setValue((float) on);
      render(true, tail, in, out, finite);
      std::printf("      PROBE switch=%d: in=%.4f out=%.6f tail=%.6f\n", on, in, out, tail);
    }
    if (sw) sw->setValue(1.0f);
  }
  {
    // Effect off, 1 kHz sine: the signal must come through at the default -6 dB volume (ratio 0.5).
    AudioProcessorParameter* sw = nullptr;
    for (auto* p : params) if (p->getName(64).containsIgnoreCase("switch")) sw = p;
    if (sw) {
      sw->setValue(0.0f);
      plugin->reset();
      MidiBuffer midi; AudioBuffer<float> buf(2, block);
      double in_sq = 0, out_sq = 0; long n = 0; double phase = 0;
      for (int b = 0; b < 160; ++b) {
        for (int i = 0; i < block; ++i, phase += 2.0 * MathConstants<double>::pi * 1000.0 / 48000.0) {
          float v = 0.5f * (float) std::sin(phase);
          buf.setSample(0, i, v); buf.setSample(1, i, v);
        }
        AudioBuffer<float> ref(buf);
        plugin->processBlock(buf, midi);
        if (b >= 100) for (int c = 0; c < 2; ++c) for (int i = 0; i < block; ++i) {
          in_sq += ref.getSample(c, i) * ref.getSample(c, i);
          out_sq += buf.getSample(c, i) * buf.getSample(c, i); ++n;
        }
      }
      double ratio = std::sqrt(out_sq / in_sq);
      std::printf("      effect off, 1 kHz sine: out/in RMS ratio = %.4f (expect 0.5012)\n", ratio);
      CHECK(std::abs(ratio - 0.5012) < 0.03, "effect off: sine passes at the -6 dB default volume");
      sw->setValue(1.0f);
    }
  }
  render(true, tail, in, out, finite);
  CHECK(finite, "output stays finite (impulse)");
  std::printf("      impulse: in=%.3f out=%.3f tail(after 2 blocks)=%.6f\n", in, out, tail);
  CHECK(out > 1.0, "audio comes out (dry impulse plus reverb tail)");
  // Only time-based effects keep sounding after the input stops.
  const bool has_tail = found[0]->name.containsIgnoreCase("reverb") || found[0]->name.containsIgnoreCase("delay");
  if (has_tail)
    CHECK(tail > 0.5, "tail rings on after the impulse");
  else
    std::printf("      (no tail expected for '%s')\n", found[0]->name.toRawUTF8());

  // Silence in must give silence out (no self-oscillation / DC from a wrongly wired chain).
  render(false, tail, in, out, finite);
  CHECK(finite && out < 1e-3, "silence in -> silence out");

  // Bypass: output must equal input exactly.
  if (auto* bp = [&]{ for (auto* p : params) if (p->getName(64).containsIgnoreCase("bypass")) return p; return (AudioProcessorParameter*) nullptr; }()) {
    bp->setValue(1.0f);
    MidiBuffer midi;
    AudioBuffer<float> buf(2, block), ref(2, block);
    for (int c = 0; c < 2; ++c) for (int i = 0; i < block; ++i) { float v = 0.5f * std::sin(0.05f * i); buf.setSample(c, i, v); ref.setSample(c, i, v); }
    plugin->processBlock(buf, midi);
    float maxdiff = 0; for (int c = 0; c < 2; ++c) for (int i = 0; i < block; ++i) maxdiff = std::max(maxdiff, std::abs(buf.getSample(c, i) - ref.getSample(c, i)));
    CHECK(maxdiff < 1e-6f, "bypass passes audio through untouched");
    bp->setValue(0.0f);
  }

  // Dry/wet at 0 must be (nearly) transparent for non-delay-based effects after settling.
  if (mix && !found[0]->name.containsIgnoreCase("pitch")) {   // impulse-tail heuristic; meaningless for a pitch shifter
    mix->setValue(0.0f);
    render(true, tail, in, out, finite);
    std::printf("      mix=0 tail=%.6f\n", tail);
    mix->setValue(1.0f);
    double wet_tail; render(true, wet_tail, in, out, finite);
    std::printf("      mix=1 tail=%.6f\n", wet_tail);
    CHECK(wet_tail > tail, "wet mix produces more tail than dry");
  }

  // State round trip: change a parameter, save, change again, restore.
  if (!params.isEmpty()) {
    AudioProcessorParameter* target = mix ? mix : params[0];
    if (!mix) for (auto* p : params) if (p->getNumSteps() > 100 && p->getName(64).contains(" ") && !p->getName(64).startsWithIgnoreCase("volume")) { target = p; break; }
    target->setValue(0.3f);
    MemoryBlock state; plugin->getStateInformation(state);
    CHECK(state.getSize() > 100, "state serialises");
    target->setValue(0.9f);
    plugin->setStateInformation(state.getData(), (int) state.getSize());
    CHECK(std::abs(target->getValue() - 0.3f) < 0.02f, "state restores parameter values");
  }

  if (test_editor) {
    std::unique_ptr<AudioProcessorEditor> editor(plugin->createEditor());
    CHECK(editor != nullptr, "editor can be created");
    if (editor) {
      std::printf("      editor size %d x %d\n", editor->getWidth(), editor->getHeight());
      editor->setVisible(true);
      editor->addToDesktop(0);
      MessageManager::getInstance()->runDispatchLoopUntil(1500);
      Image shot = editor->createComponentSnapshot(editor->getLocalBounds(), true, 1.0f);
      File out = File::getCurrentWorkingDirectory().getChildFile(File(argv[1]).getFileNameWithoutExtension().replaceCharacter(' ', '_') + "_editor.png");
      FileOutputStream fos(out); fos.setPosition(0); fos.truncate();
      PNGImageFormat().writeImageToStream(shot, fos);
      std::printf("      snapshot: %s\n", out.getFullPathName().toRawUTF8());
      editor->removeFromDesktop();
    }
  }

  plugin->releaseResources();
  plugin.reset();
  std::printf(failures ? "\n%d FAILURE(S)\n" : "\nALL CHECKS PASSED\n", failures);
  return failures ? 1 : 0;
}
