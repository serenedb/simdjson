#ifndef SIMDJSON_SRC_GENERIC_STAGE1_UTF8_CHECKER_H

#ifndef SIMDJSON_CONDITIONAL_INCLUDE
#define SIMDJSON_SRC_GENERIC_STAGE1_UTF8_CHECKER_H
#include <generic/stage1/base.h>
#include <generic/dom_parser_implementation.h>
#endif // SIMDJSON_CONDITIONAL_INCLUDE

namespace simdjson {
namespace SIMDJSON_IMPLEMENTATION {
namespace {
namespace utf8_validation {

// Stage 1 checks UTF-8 with simdutf's checker for the same instruction set,
// one 64-byte block at a time: each implementation's source includes it as
// simdutf_checker, with simdutf_input to hand it a block.
struct utf8_checker {
  simdutf_checker checker{};

  simdjson_inline void check_eof() { checker.check_eof(); }

  simdjson_inline void check_next_input(const simd::simd8x64<uint8_t> &input) {
    checker.check_next_input(simdutf_input(input));
  }

  simdjson_warn_unused simdjson_inline error_code errors() {
    return checker.errors() ? error_code::UTF8_ERROR : error_code::SUCCESS;
  }
};

} // namespace utf8_validation
} // unnamed namespace
} // namespace SIMDJSON_IMPLEMENTATION
} // namespace simdjson

#endif // SIMDJSON_SRC_GENERIC_STAGE1_UTF8_CHECKER_H
