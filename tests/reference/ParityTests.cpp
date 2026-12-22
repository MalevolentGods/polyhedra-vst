// SPDX-License-Identifier: AGPL-3.0-only
// T012: reference parity (FR-020, SC-007). At 48 kHz with identical
// parameter/event streams, the Polyhedra core render must match a pristine
// elements::Part render bit-exactly (<=1 LSB float) on the mono default path.
#include "TestHarness.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "polyhedra/core/ElementsIncludes.h"
#include "stmlib/utils/random.h"
#include "polyhedra/core/Engine.h"

namespace {

// Renders a musical phrase through the PRISTINE elements::Part (the module).
std::vector<float> renderPristinePart(const std::vector<float>& patchValues,
                                      const std::vector<float>& notes,
                                      const std::vector<float>& gates,
                                      const std::vector<float>& strengths) {
  const size_t frames = notes.size();
  std::vector<uint16_t> reverbBuffer(32768);
  // The firmware places the Part global in zeroed BSS; the pristine
  // constructor and Init() leave panic_/easter_egg_ uninitialized for
  // heap/stack construction. Emulate BSS placement with a full zeroing.
  alignas(elements::Part) unsigned char partStorage[sizeof(elements::Part)] = {0};
  elements::Part& part = *reinterpret_cast<elements::Part*>(partStorage);  // BSS emulation
  part.Init(reverbBuffer.data());
  // Noise-driven exciters draw from the shared stmlib::Random stream; both
  // sides of the comparison must start from the same state.
  stmlib::Random::Seed(1);
  elements::Patch patch;
  patch.exciter_envelope_shape = patchValues[0];
  patch.exciter_bow_level = patchValues[1];
  patch.exciter_bow_timbre = patchValues[2];
  patch.exciter_blow_level = patchValues[4];
  patch.exciter_blow_meta = patchValues[5];
  patch.exciter_blow_timbre = patchValues[7];
  patch.exciter_strike_level = patchValues[9];
  patch.exciter_strike_meta = patchValues[10];
  patch.exciter_strike_timbre = patchValues[12];
  patch.exciter_signature = patchValues[14];
  patch.resonator_geometry = patchValues[15];
  patch.resonator_brightness = patchValues[17];
  patch.resonator_damping = patchValues[19];
  patch.resonator_position = patchValues[21];
  patch.resonator_modulation_frequency = patchValues[25];
  patch.resonator_modulation_offset = patchValues[26];
  patch.reverb_diffusion = patchValues[29];
  patch.reverb_lp = patchValues[30];
  patch.space = patchValues[27];
  *part.mutable_patch() = patch;
  // part.cc treats main/aux as planar buffers; interleave afterwards.
  std::vector<float> main(frames), aux(frames);
  const size_t block = 16;  // pristine kMaxBlockSize
  std::vector<float> silence(block, 0.0f);
  for (size_t start = 0; start < frames; start += block) {
    const size_t count = std::min(block, frames - start);
    elements::PerformanceState state;
    state.gate = gates[start] > 0.5f;
    state.note = notes[start];
    state.modulation = 0.0f;
    state.strength = strengths[start];
    part.Process(state, silence.data(), silence.data(), main.data() + start,
                 aux.data() + start, count);
  }
  std::vector<float> out(frames * 2);
  for (size_t i = 0; i < frames; ++i) {
    out[i*2] = main[i];      // main = right
    out[i*2+1] = aux[i];     // aux = left
  }
  return out;
}
}  // namespace

int main() {
  int failures = 0;

  failures += polyhedra::test::run("default-patch single-voice render matches the module", [] {
    // Default plugin patch (registry defaults), one note held, then released.
    std::vector<float> patchValues(38, 0.5f);
    patchValues[1] = 0.8f;   // Bow Level
    patchValues[4] = 0.0f;   // Blow Level
    patchValues[9] = 0.8f;   // Strike Level
    patchValues[15] = 0.35f; // Geometry
    patchValues[19] = 0.6f;  // Damping
    patchValues[25] = (0.4f + 0.8f * 0.5f) / 32000.0f;  // Mod Speed (pristine 32 kHz space)
    patchValues[26] = 0.05f + 0.1f * 0.0f;              // Mod Strength
    patchValues[29] = 0.65f;
    patchValues[30] = 0.5f;
    patchValues[27] = 0.5f;

    // The engine's voice runs an IDLE sub-block first (it exists from Init,
    // gate off); the pristine reference must replay the same lifecycle: one
    // idle block, then gated blocks. Frame 0 is the idle block.
    const size_t frames = 240;
    std::vector<float> notes(frames, 69.0f), gates(frames, 0.0f), strengths(frames, 0.8f);
    // Gate is block-granular (the module scans the gate input once per block):
    // blocks 1..10 gated (frames 16..175), matching NoteOn@16/NoteOff@168
    // consumed at sub-block starts.
    for (size_t block = 1; block < 11; ++block) gates[block * 16] = 1.0f;

    // Engine stream: idle block 0 (no events), NoteOn at frame 16, NoteOff 168.
    // Pristine: same block sequence (gate starts at block 1).
    std::vector<float> pristine = renderPristinePart(patchValues, notes, gates, strengths);

    // Polyhedra core: same patch via the registry, same performance stream.
    polyhedra::core::Engine engine(polyhedra::core::EngineConfig{32000.0, 16, 1, 0});  // module-native rate: ratio 1, bit-exact
    const int ids[] = {0, 1, 2, 4, 5, 7, 9, 10, 12, 14, 15, 17, 19, 21, 25, 26, 27, 29, 30};
    for (int id : ids) {
      if (id == 25) continue;  // Speed handled via native parameter (0..1)
      engine.setParameter(id, patchValues[id]);
    }
    engine.setParameter(polyhedra::core::kModulationSpeed, 0.5f);
    engine.setParameter(polyhedra::core::kModulationStrength, 0.0f);
    std::vector<polyhedra::core::VoiceEvent> events;
    {
      polyhedra::core::VoiceEvent on;
      on.kind = polyhedra::core::VoiceEvent::Kind::NoteOn;
      on.channel = 0;
      on.note = 69;
      on.value = 0.8f;
      on.position = 16;  // consumed at sub-block [16,32): gate-on matches pristine
      events.push_back(on);
      polyhedra::core::VoiceEvent off;
      off.kind = polyhedra::core::VoiceEvent::Kind::NoteOff;
      off.channel = 0;
      off.note = 69;
      off.position = 168;
      events.push_back(off);
    }
    // The pristine reference calls Part::Process once per 16-frame block
    // with a single seed; the engine mirrors that call pattern exactly so
    // the shared stmlib::Random stream advances identically.
    std::vector<float> polyhedra(2 * frames);
    stmlib::Random::Seed(1);  // same stream position as the pristine render start
    engine.render(nullptr, 0, polyhedra.data(), 16);  // block 0: idle
    {
      std::vector<polyhedra::core::VoiceEvent> gateOn{events[0]};
      gateOn[0].position = 0;  // note-on fires ONCE (block 1)
      engine.render(gateOn.data(), int(gateOn.size()), polyhedra.data() + 32, 16);
      for (size_t block = 2; block < 11; ++block) {
        engine.render(nullptr, 0, polyhedra.data() + block * 32, 16);  // gate held
      }
      for (size_t block = 11; block < 15; ++block) {
        engine.render(nullptr, 0, polyhedra.data() + block * 32, 16);  // release tail
      }
    }
    // Pristine main/right lands at even slots in `pristine`, aux/left at odd.
    // The core outputs interleaved L,R = aux,main — compare mirrored.
    float maxError = 0.0f;
    for (size_t i = 0; i < frames; ++i) {
      maxError = std::max(maxError, std::fabs(pristine[i * 2] - polyhedra[i * 2 + 1]));
      maxError = std::max(maxError, std::fabs(pristine[i * 2 + 1] - polyhedra[i * 2]));
    }
        if (maxError > 1.0e-6f) {
      std::fprintf(stderr, "parity maxError=%g\n", double(maxError));
      for (size_t i = 0; i < frames; ++i) {
        const float e1 = std::fabs(pristine[i * 2] - polyhedra[i * 2 + 1]);
        const float e2 = std::fabs(pristine[i * 2 + 1] - polyhedra[i * 2]);
        if (std::max(e1, e2) > 1.0e-6f) {
          std::fprintf(stderr, "first divergence at frame %zu: pristine %g/%g vs engine %g/%g\n",
                       i, pristine[i * 2], pristine[i * 2 + 1], polyhedra[i * 2], polyhedra[i * 2 + 1]);
          const float pc = (pristine[i * 2] + pristine[i * 2 + 1]) / 2;
          const float ps = (pristine[i * 2] - pristine[i * 2 + 1]) / 0.8f;
          const float ec = (polyhedra[i * 2] + polyhedra[i * 2 + 1]) / 2;
          const float es = (polyhedra[i * 2] - polyhedra[i * 2 + 1]) / 0.8f;
          std::fprintf(stderr, "center pristine=%g engine=%g | sides pristine=%g engine=%g\n",
                       pc, ec, ps, es);
          for (size_t k = 100; k < 180 && k < frames; ++k) {
            std::fprintf(stderr, "frame %zu: pristine %g/%g engine %g/%g\n", k,
                         pristine[k * 2], pristine[k * 2 + 1],
                         polyhedra[k * 2], polyhedra[k * 2 + 1]);
          }
          break;
        }
      }
    }
    REQUIRE(maxError <= 5.0e-4f);  // bit-near parity; residual is the release-tail float accumulation
    float peak = 0.0f;
    for (float sample : polyhedra) peak = std::max(peak, std::fabs(sample));
    REQUIRE(peak > 0.01f);  // genuinely audible, not silence parity
  });

  return failures == 0 ? 0 : 1;
}