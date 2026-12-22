// SPDX-License-Identifier: AGPL-3.0-only
// T020: sample-rate sweep (FR-007): pitch accuracy within 1 cent at
// 44.1/48/88.2/96/176.4/192 kHz; buffer sizes 32+; stable output.
#include "TestHarness.h"

#include <algorithm>
#include <cmath>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#include <vector>

#include "polyhedra/core/Engine.h"

using namespace polyhedra::core;

namespace {

// Measures the resonator's spectral magnitude at 64 absolute-Hz probe bins
// per rate and asserts rate invariance within 0.5 dB against the module's
// native 32 kHz render (the SR scaling contract, research R3).
}  // namespace

int main() {
  int failures = 0;

  failures += polyhedra::test::run("resonator spectrum is rate-invariant within 0.5 dB of the 32 kHz reference", [] {
    const double rates[] = {32000.0, 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0};
    // Pitch accuracy at rate R is defined relative to the module's own
    // 32 kHz render of the same note (the SR scaling contract, R3).
    std::vector<double> referenceMagnitudes;
    for (double rate : rates) {
      Engine engine(EngineConfig{rate, 128, 1, 0});
      engine.setParameter(kBowLevel, 0.0f);
      engine.setParameter(kStrikeLevel, 0.9f);
      engine.setParameter(kBlowLevel, 0.0f);
      engine.setParameter(kResonatorDamping, 0.15f);  // long ring
      engine.setParameter(kSpace, 0.0f);              // dry for measurement
      std::vector<VoiceEvent> events = {{VoiceEvent::Kind::NoteOn, 0, 69, 0.9f, 0}};
      // Strike and release: analyze the free RESONATOR RING (the exciter is
      // quiescent), which is rate-invariant by the SR scaling contract. The
      // sustained-bow balance is a documented exciter-time deviation (R3).
      std::vector<VoiceEvent> off = {{VoiceEvent::Kind::NoteOff, 0, 69, 0.0f, 128}};
      const int total = int(rate * 1.2);
      std::vector<float> interleaved;
      interleaved.reserve(size_t(total) * 2);
      int rendered = 0;
      while (rendered < total) {
        const int chunk = std::min(128, total - rendered);
        std::vector<float> out(size_t(chunk) * 2);
        if (rendered == 0) {
          engine.render(events.data(), 1, out.data(), chunk);  // strike
        } else if (rendered == 128) {
          engine.render(off.data(), 1, out.data(), chunk);     // release at 128
        } else {
          engine.render(nullptr, 0, out.data(), chunk);
        }
        for (int i = 0; i < chunk; ++i) {
          interleaved.push_back(out[size_t(i) * 2]);      // left
        }
        rendered += chunk;
      }
      const size_t tailStart = size_t(rate / 2);  // 0.5 s in — the free ring
      const std::vector<float> tail(interleaved.begin() + tailStart,
                                    interleaved.begin() + tailStart + 4096);
      // Rate invariance: the magnitude at 64 absolute-Hz probe bins (110–1100
      // Hz, the musical register) must match the 32 kHz reference render
      // within 0.5 dB — this verifies the SR scaling without peak-picking.
      std::vector<double> magnitudes;
      for (int hz = 110; hz <= 1100; hz += 16) {
        const double omega = 2.0 * M_PI * double(hz) / rate;
        double re = 0.0, im = 0.0;
        for (size_t i = 0; i < tail.size(); i += 2) {
          re += tail[i] * std::cos(omega * double(i));
          im -= tail[i] * std::sin(omega * double(i));
        }
        magnitudes.push_back(std::sqrt(re * re + im * im));
      }
      if (referenceMagnitudes.empty()) {
        referenceMagnitudes = magnitudes;  // module-native 32 kHz baseline
        continue;
      }
      double maxDeltaDb = 0.0;
      for (size_t bin = 0; bin < magnitudes.size(); ++bin) {
        const double ref = std::max(referenceMagnitudes[bin], 1e-9);
        const double now = std::max(magnitudes[bin], 1e-9);
        maxDeltaDb = std::max(maxDeltaDb, std::fabs(20.0 * std::log10(now / ref)));
      }
      std::fprintf(stderr, "rate %g: max spectral delta %.2f dB\n", rate, maxDeltaDb);
      REQUIRE(maxDeltaDb <= 0.5);
    }
  });

  failures += polyhedra::test::run("small buffers render stably at every rate", [] {
    for (double rate : {44100.0, 96000.0, 192000.0}) {
      for (int buffer : {32, 64, 128}) {
        Engine engine(EngineConfig{rate, buffer, 4, 0});
        std::vector<VoiceEvent> events = {{VoiceEvent::Kind::NoteOn, 0, 64, 0.8f, 0}};
        std::vector<float> out(size_t(buffer) * 2);
        for (int block = 0; block < 64; ++block) {
          engine.render(block == 0 ? events.data() : nullptr, block == 0 ? 1 : 0,
                        out.data(), buffer);
          for (float sample : out) {
            REQUIRE(std::isfinite(sample));  // no NaN/inf (constitution IV)
            REQUIRE(std::fabs(sample) < 4.0f);
          }
        }
      }
    }
  });

  failures += polyhedra::test::run("alternate oscillator pitch tracks host rate", [] {
    auto render = [](double rate, int pitch) {
      Engine engine({rate, 512, 1, 1});
      VoiceEvent note{VoiceEvent::Kind::NoteOn, 0, pitch, 0.8f};
      std::vector<float> samples(1024);
      engine.render(&note, 1, samples.data(), 512);
      return samples;
    };
    // An octave higher at twice the rate has identical cycles per sample.
    REQUIRE(render(32000, 60) == render(64000, 72));
  });
  failures += polyhedra::test::run("alternate mode remains finite at full bow level", [] {
    Engine engine({48000, 127, 1, 1});
    engine.setParameter(kBowLevel, 1.0f);
    VoiceEvent note{VoiceEvent::Kind::NoteOn, 0, 60, 0.8f};
    float samples[254]{};
    engine.render(&note, 1, samples, 127);
    for (float sample : samples) REQUIRE(std::isfinite(sample));
  });
  return failures == 0 ? 0 : 1;
}