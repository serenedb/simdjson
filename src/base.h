#ifndef SIMDJSON_SRC_BASE_H
#define SIMDJSON_SRC_BASE_H

#include <simdjson/base.h>

// simdjson checks UTF-8 with simdutf, and stage 1 with simdutf's block
// checkers: its instruction sets come in its own order, before any target
// region of simdjson, which would also apply to their inline functions.
// They declare helpers that simdjson leaves unused.
#include <simdutf.h>
SIMDJSON_PUSH_DISABLE_UNUSED_WARNINGS
// clang-format off
#include "simdutf/arm64.h"
#include "simdutf/icelake.h"
#include "simdutf/haswell.h"
#include "simdutf/westmere.h"
#include "simdutf/ppc64.h"
#include "simdutf/lasx.h"
#include "simdutf/lsx.h"
// clang-format on
SIMDJSON_POP_DISABLE_UNUSED_WARNINGS

#endif // SIMDJSON_SRC_BASE_H
