// SPDX-License-Identifier: AGPL-3.0-only
// Warning-isolation wrapper for pristine Elements headers: first-party TUs
// compile with -Werror, the vendored 2014-era code does not. Pristine sources
// themselves compile untouched (their own target has no strict warnings).
#pragma once

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-parameter"
#pragma clang diagnostic ignored "-Wshadow"
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#pragma clang diagnostic ignored "-Wunused-local-typedef"

#include "elements/dsp/fx/reverb.h"
#include "elements/dsp/ominous_voice.h"
#include "elements/dsp/part.h"
#include "elements/dsp/voice.h"
#include "elements/resources.h"
#include "stmlib/dsp/dsp.h"

#pragma clang diagnostic pop