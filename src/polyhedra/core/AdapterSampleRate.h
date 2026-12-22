// SPDX-License-Identifier: AGPL-3.0-only
// Sample-rate adaptation helpers (research R3).
//
// The pristine Elements DSP is a 32 kHz machine: `kSampleRate = 32000.0f`
// (elements/dsp/dsp.h) and every generated lookup table divides by 32000.
// All normalized-frequency quantities are multiplied by kReferenceRate / sr
// before they reach pristine code, restoring absolute Hz at any host rate.
//
// Documented deviations (accepted under constitution Principle V):
// - The exciter envelope's segment-increment LUT is set from inside pristine
//   Voice::Process, so envelope real-time duration scales with the host rate
//   (1.5x faster at 48 kHz than on the module). Curve shape is preserved.
// - The reverb's delay network uses fixed sample counts (FxEngine<32768>), so
//   its reverb time scales inversely with the host rate (0.67x at 48 kHz).
//   Pitch, LFO, and resonator tuning are exact at every rate.
#pragma once
#include <cstddef>

namespace polyhedra::core {

// The pristine module's native processing rate.
inline constexpr double kReferenceRate = 32000.0;
inline constexpr int kEngineBlockSize = 16;  // pristine kMaxBlockSize

// Multiplier applied to normalized-frequency quantities at ingest.
inline double rateRatio(double sampleRate) { return kReferenceRate / sampleRate; }

// The reverb network reserves exactly 32768 words regardless of host rate
// (FxEngine template constant); delay times are sample-fixed.
inline size_t reverbBufferSize(double) { return 32768u; }

}  // namespace polyhedra::core