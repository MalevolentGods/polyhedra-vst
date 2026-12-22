// SPDX-License-Identifier: AGPL-3.0-only
#include "TestHarness.h"
#include "polyhedra/core/Engine.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>
#include <vector>

using namespace polyhedra::core;
namespace {
using Audio = std::vector<float>;
constexpr double tau = 2 * std::numbers::pi;
constexpr int rates[] = {32000, 44100, 48000, 88200, 96000, 176400, 192000};

Audio strike(int rate) {
  Engine engine({double(rate), 128, 1, 0});
  engine.setParameter(kBowLevel, 0);
  engine.setParameter(kResonatorDamping, 0.88f);
  engine.setParameter(kSpace, 0);
  Audio stereo(rate * 2);
  VoiceEvent on{VoiceEvent::Kind::NoteOn, 0, 69, 0.8f};
  VoiceEvent off{VoiceEvent::Kind::NoteOff, 0, 69, 0};
  for (int i = 0; i < rate; i += 128) {
    auto* event = i == 0 ? &on : i == 128 ? &off : nullptr;
    engine.render(event, event ? 1 : 0, stereo.data() + i * 2, std::min(128, rate - i));
  }
  return stereo;
}

// Measure phase advance between two equal-duration Hann windows on main/right.
// Space zero sends the raw exciter to left and the resonator to right.
std::complex<double> fundamental(const Audio& audio, int rate, int start) {
  const int n = rate / 5;
  std::complex<double> sum{};
  for (int i = 0; i < n; ++i) {
    const double sample = audio[2 * (start + i) + 1];
    sum += sample * (1 - std::cos(tau * i / n)) * std::polar(1.0, -tau * 440 * i / rate);
  }
  REQUIRE(std::abs(sum) / n > 1e-5);
  return sum / double(n);
}
}

int main() {
  int failures = 0;
  failures += polyhedra::test::run("converter delay, channel isolation and image rejection", [] {
    for (int rate : rates) {
      StereoOutput converter;
      converter.setRate(rate);
      float left[16]{1}, right[16]{};
      int peakAt = -1;
      float peak = 0;
      for (int i = 0; i < 512; ++i) {
        if (converter.needsBlock()) {
          converter.push(left, right);
          left[0] = 0;
        }
        float frame[2];
        converter.read(frame);
        REQUIRE(frame[1] == 0);
        if (frame[0] > peak) {
          peak = frame[0];
          peakAt = i;
        }
      }
      REQUIRE(peak > 0.8f && peakAt == converter.latencySamples());
      if (rate == 32000) continue;
      converter.reset();
      // A 12 kHz signal produces a 20 kHz image without proper interpolation.
      std::complex<double> fundamental{}, image{};
      int sample = 0;
      for (int i = 0; i < rate / 5; ++i) {
        if (converter.needsBlock()) {
          for (auto& x : left) x = float(std::sin(tau * 12000 * sample++ / 32000));
          converter.push(left, right);
        }
        float frame[2];
        converter.read(frame);
        if (i < rate / 10) continue;
        fundamental += double(frame[0]) * std::polar(1.0, -tau * 12000 * i / rate);
        image += double(frame[0]) * std::polar(1.0, -tau * 20000 * i / rate);
      }
      REQUIRE(std::abs(std::abs(fundamental) * 20 / rate - 1) < 0.001);
      REQUIRE(std::abs(image) / std::abs(fundamental) < 0.0001);
    }
  });
  failures += polyhedra::test::run("audible resonator tracks A440 within one cent", [] {
    double reference = 0;
    for (int rate : rates) {
      auto audio = strike(rate);
      const auto a = fundamental(audio, rate, rate / 2);
      const auto b = fundamental(audio, rate, rate * 7 / 10);
      const double hz = 440 + std::arg(b / a) * 5 / tau;
      REQUIRE(std::abs(1200 * std::log2(hz / 440)) < 1);
      if (rate == 32000) reference = std::abs(a);
      REQUIRE(std::abs(20 * std::log10(std::abs(a) / reference)) < 0.5);
    }
  });
  failures += polyhedra::test::run("raw strike duration is stable in seconds", [] {
    for (int rate : rates) {
      auto audio = strike(rate);
      int end = 0;
      for (int i = 0; i < rate; ++i)
        if (std::abs(audio[2 * i]) > 0.0001f) end = i;
      REQUIRE(std::abs(double(end) / rate - 0.4742) < 0.003);
    }
  });
  failures += polyhedra::test::run("Alternate tracks low notes including high host rates", [] {
    for (int rate : {32000, 48000, 96000, 192000}) {
      for (int key : {12, 18, 69}) {
        Engine engine({double(rate), rate, 1, 1});
        engine.setParameter(kSpace, 0);
        engine.setParameter(kBowLevel, 1);
        engine.setParameter(kBowTimbre, 0);
        engine.setParameter(kBlowTimbre, 0);
        engine.setParameter(kBlowLevel, 1);
        engine.setParameter(kStrikeLevel, 0);
        VoiceEvent note{VoiceEvent::Kind::NoteOn, 0, key, 0.8f};
        Audio audio(rate);
        engine.render(&note, 1, audio.data(), rate / 2);
        double first = 0, last = 0;
        int count = 0;
        for (int i = rate / 10; i < rate / 2; ++i) {
          const double x = audio[2 * i], prev = audio[2 * i - 2];
          REQUIRE(std::isfinite(x));
          if (x > 0 && prev <= 0) {
            last = i - x / (x - prev);
            if (count++ == 0) first = last;
          }
        }
        REQUIRE(count > 4);
        const double expected = 440 * std::exp2((key - 69) / 12.0);
        const double measured = (count - 1) * rate / (last - first);
        REQUIRE(std::abs(1200 * std::log2(measured / expected)) < 1);
      }
    }
  });
  failures += polyhedra::test::run("small blocks and full detune remain finite", [] {
    for (int mode : {0, 1}) {
      for (double rate : {44100., 96000., 192000.}) {
        Engine engine({rate, 127, 4, mode});
        engine.setParameter(kBowLevel, 1);
        engine.dispatch({VoiceEvent::Kind::NoteOn, 0, 64, 0.8f});
        for (int frames : {32, 64, 127}) {
          Audio out(2 * frames);
          for (int i = 0; i < 64; ++i) {
            engine.render(nullptr, 0, out.data(), frames);
            for (float sample : out) REQUIRE(std::isfinite(sample) && std::abs(sample) < 4);
          }
        }
      }
    }
  });
  return failures ? 1 : 0;
}
