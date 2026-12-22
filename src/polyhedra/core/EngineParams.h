// SPDX-License-Identifier: AGPL-3.0-only
// Append-only parameter registry — contracts/parameters.md is canonical.
// Registry order == PatchState serialization order; append-only across versions.
#pragma once
#include <cstddef>

namespace polyhedra::core {

struct ParameterInfo {
  int id;
  const char* name;
  float min;
  float max;
  float def;
};

enum ParameterId {
  kExciterEnvelopeShape = 0,
  kBowLevel = 1,
  kBowTimbre = 2,
  kBowTimbreDepth = 3,
  kBlowLevel = 4,
  kBlowMeta = 5,
  kBlowMetaDepth = 6,
  kBlowTimbre = 7,
  kBlowTimbreDepth = 8,
  kStrikeLevel = 9,
  kStrikeMeta = 10,
  kStrikeMetaDepth = 11,
  kStrikeTimbre = 12,
  kStrikeTimbreDepth = 13,
  kSignature = 14,
  kResonatorGeometry = 15,
  kGeometryDepth = 16,
  kResonatorBrightness = 17,
  kBrightnessDepth = 18,
  kResonatorDamping = 19,
  kDampingDepth = 20,
  kResonatorPosition = 21,
  kPositionDepth = 22,
  kResonatorModel = 23,
  kCoarseTransposition = 24,
  kModulationSpeed = 25,
  kModulationStrength = 26,
  kSpace = 27,
  kSpaceDepth = 28,
  kReverbDiffusion = 29,
  kReverbLowPass = 30,
  kPolyphony = 31,
  kEngineMode = 32,
  kPitchBendRange = 33,
  kVelocityDepth = 34,
  kPressureDepth = 35,
  kModWheelRouting = 36,
  kMpeMode = 37,
  kFineTune = 38,
  kPitchFm = 39,
};

inline constexpr int kParameterCount = 40;
inline constexpr int kMaxVoices = 4;

// Frozen registry: contracts/parameters.md table, in serialization order.
inline constexpr ParameterInfo kParameterTable[kParameterCount] = {
    {0, "Exciter Envelope Shape", 0.0f, 1.0f, 0.5f},
    {1, "Bow Level", 0.0f, 1.0f, 0.8f},
    {2, "Bow Timbre", 0.0f, 1.0f, 0.5f},
    {3, "Bow Timbre Depth", -1.0f, 1.0f, 0.0f},
    {4, "Blow Level", 0.0f, 1.0f, 0.0f},
    {5, "Blow Meta", 0.0f, 1.0f, 0.2f},
    {6, "Blow Meta Depth", -1.0f, 1.0f, 0.0f},
    {7, "Blow Timbre", 0.0f, 1.0f, 0.3f},
    {8, "Blow Timbre Depth", -1.0f, 1.0f, 0.0f},
    {9, "Strike Level", 0.0f, 1.0f, 0.8f},
    {10, "Strike Meta", 0.0f, 1.0f, 0.2f},
    {11, "Strike Meta Depth", -1.0f, 1.0f, 0.0f},
    {12, "Strike Timbre", 0.0f, 1.0f, 0.5f},
    {13, "Strike Timbre Depth", -1.0f, 1.0f, 0.0f},
    {14, "Signature", 0.0f, 1.0f, 0.5f},
    {15, "Resonator Geometry", 0.0f, 1.0f, 0.35f},
    {16, "Geometry Depth", -1.0f, 1.0f, 0.0f},
    {17, "Resonator Brightness", 0.0f, 1.0f, 0.5f},
    {18, "Brightness Depth", -1.0f, 1.0f, 0.0f},
    {19, "Resonator Damping", 0.0f, 1.0f, 0.6f},
    {20, "Damping Depth", -1.0f, 1.0f, 0.0f},
    {21, "Resonator Position", 0.0f, 1.0f, 0.3f},
    {22, "Position Depth", -1.0f, 1.0f, 0.0f},
    {23, "Resonator Model", 0.0f, 2.0f, 0.0f},
    {24, "Coarse Transposition", -24.0f, 24.0f, 0.0f},
    {25, "Modulation Speed", 0.0f, 1.0f, 0.5f},
    {26, "Modulation Strength", 0.0f, 1.0f, 0.0f},
    {27, "Space", 0.0f, 2.0f, 0.5f},
    {28, "Space Depth", -1.0f, 1.0f, 0.0f},
    {29, "Reverb Diffusion", 0.0f, 1.0f, 0.65f},
    {30, "Reverb Low-Pass", 0.0f, 1.0f, 0.5f},
    {31, "Polyphony", 1.0f, 4.0f, 4.0f},
    {32, "Engine Mode", 0.0f, 1.0f, 0.0f},
    {33, "Pitch Bend Range", 0.0f, 24.0f, 2.0f},
    {34, "Velocity Depth", 0.0f, 1.0f, 0.8f},
    {35, "Pressure Depth", 0.0f, 1.0f, 0.7f},
    {36, "Mod-Wheel Routing", 0.0f, 2.0f, 0.0f},
    {37, "MPE Mode", 0.0f, 1.0f, 0.0f},
    {38, "Fine Tune", -2.0f, 2.0f, 0.0f},
    {39, "Pitch FM", -60.0f, 60.0f, 0.0f},
};

}  // namespace polyhedra::core