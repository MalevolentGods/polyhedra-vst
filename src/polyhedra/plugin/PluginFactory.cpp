// SPDX-License-Identifier: AGPL-3.0-only
// VST3 module factory (FR-001): "Polyhedra" by "Malevolent Gods",
// instrument category, processor + controller pair.
#include "polyhedra/plugin/Vst3Controller.h"
#include "polyhedra/plugin/Vst3Processor.h"
#include "polyhedra/plugin/PluginIds.h"
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wpointer-bool-conversion"
#include "public.sdk/source/main/pluginfactory_constexpr.h"
#pragma clang diagnostic pop

using namespace Steinberg;
using namespace Steinberg::Vst;
using namespace polyhedra::plugin;

static_assert(sizeof(kProcessorUid) == 16, "uid must be 16 bytes");
static_assert(sizeof(kControllerUid) == 16, "uid must be 16 bytes");

#define PACK_UID_BYTES(b0, b1, b2, b3)                                        \
  (uint32(uint8(b0)) | (uint32(uint8(b1)) << 8) | (uint32(uint8(b2)) << 16) | \
   (uint32(uint8(b3)) << 24))

static DECLARE_UID(processorClass, PACK_UID_BYTES(kProcessorUid[0], kProcessorUid[1],
                                                 kProcessorUid[2], kProcessorUid[3]),
                   PACK_UID_BYTES(kProcessorUid[4], kProcessorUid[5], kProcessorUid[6],
                                  kProcessorUid[7]),
                   PACK_UID_BYTES(kProcessorUid[8], kProcessorUid[9], kProcessorUid[10],
                                  kProcessorUid[11]),
                   PACK_UID_BYTES(kProcessorUid[12], kProcessorUid[13], kProcessorUid[14],
                                  kProcessorUid[15]))

static DECLARE_UID(controllerClass,
                   PACK_UID_BYTES(kControllerUid[0], kControllerUid[1], kControllerUid[2],
                                  kControllerUid[3]),
                   PACK_UID_BYTES(kControllerUid[4], kControllerUid[5], kControllerUid[6],
                                  kControllerUid[7]),
                   PACK_UID_BYTES(kControllerUid[8], kControllerUid[9], kControllerUid[10],
                                  kControllerUid[11]),
                   PACK_UID_BYTES(kControllerUid[12], kControllerUid[13], kControllerUid[14],
                                  kControllerUid[15]))

BEGIN_FACTORY_DEF(kVendor, "", "", 2)

DEF_CLASS(processorClass, PClassInfo::kManyInstances, kVstAudioEffectClass, kPluginName,
          0, "Instrument|Generator", kPluginVersion, kVstVersionString,
          Vst3Processor::create, nullptr)

DEF_CLASS(controllerClass, PClassInfo::kManyInstances, kVstComponentControllerClass,
          "Polyhedra Controller", 0, "", kPluginVersion, kVstVersionString,
          Vst3Controller::create, nullptr)

END_FACTORY