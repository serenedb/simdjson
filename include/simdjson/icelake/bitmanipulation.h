#ifndef SIMDJSON_ICELAKE_BITMANIPULATION_H
#define SIMDJSON_ICELAKE_BITMANIPULATION_H

#ifndef SIMDJSON_CONDITIONAL_INCLUDE
#include "simdjson/icelake/base.h"
#include "simdjson/icelake/intrinsics.h"
#endif // SIMDJSON_CONDITIONAL_INCLUDE

namespace simdjson {
namespace icelake {
namespace {

// We sometimes call trailing_zero on inputs that are zero,
// but the algorithms do not end up using the returned value.
// Sadly, sanitizers are not smart enough to figure it out.
SIMDJSON_NO_SANITIZE_UNDEFINED
// This function can be used safely even if not all bytes have been
// initialized.
// See issue https://github.com/simdjson/simdjson/issues/1965
SIMDJSON_NO_SANITIZE_MEMORY
simdjson_inline int trailing_zeroes(uint64_t input_num) {
#if SIMDJSON_REGULAR_VISUAL_STUDIO
  return (int)_tzcnt_u64(input_num);
#else // SIMDJSON_REGULAR_VISUAL_STUDIO
  ////////
  // You might expect the next line to be equivalent to
  // return (int)_tzcnt_u64(input_num);
  // but the generated code differs and might be less efficient?
  ////////
  return __builtin_ctzll(input_num);
#endif // SIMDJSON_REGULAR_VISUAL_STUDIO
}

/* result might be undefined when input_num is zero */
simdjson_inline uint64_t clear_lowest_bit(uint64_t input_num) {
  return _blsr_u64(input_num);
}

/* result might be undefined when input_num is zero */
simdjson_inline int leading_zeroes(uint64_t input_num) {
  return int(_lzcnt_u64(input_num));
}

#if SIMDJSON_REGULAR_VISUAL_STUDIO
simdjson_inline unsigned __int64 count_ones(uint64_t input_num) {
  // note: we do not support legacy 32-bit Windows
  return __popcnt64(input_num);// Visual Studio wants two underscores
}
#else
simdjson_inline long long int count_ones(uint64_t input_num) {
  return _popcnt64(input_num);
}
#endif

// Under GCC 12, _mm512_extracti32x4_epi32 may raise 'maybe uninitialized'.
SIMDJSON_PUSH_DISABLE_ALL_WARNINGS
template <bool MARKED>
simdjson_inline void store_bit_indexes(uint32_t *out, __m128i indexes, __m512i start) {
  const __m512i entries = MARKED
      ? _mm512_and_si512(_mm512_cvtepi8_epi32(indexes), _mm512_set1_epi32(int32_t(0x8000007f)))
      : _mm512_cvtepu8_epi32(indexes);
  _mm512_storeu_si512(out, _mm512_add_epi32(entries, start));
}

/**
 * write_bit_indexes from simdjson/generic/bit_indexes.h, with AVX-512 VBMI2:
 * it compresses the byte indexes of the set bits, then widens and stores them
 * sixteen at a time. A marked index gets 0x80 added before the compress; sign
 * extension then sets bits 7 to 31 of its entry, and the mask in
 * store_bit_indexes keeps bit 31.
 */
template <bool MARKED>
simdjson_inline uint32_t *compress_bit_indexes(uint32_t *out, uint32_t base, uint64_t bits, uint64_t marked) {
  __m512i bytes = _mm512_set_epi32(
    0x3f3e3d3c, 0x3b3a3938, 0x37363534, 0x33323130,
    0x2f2e2d2c, 0x2b2a2928, 0x27262524, 0x23222120,
    0x1f1e1d1c, 0x1b1a1918, 0x17161514, 0x13121110,
    0x0f0e0d0c, 0x0b0a0908, 0x07060504, 0x03020100
  );
  SIMDJSON_IF_CONSTEXPR (MARKED) {
    bytes = _mm512_mask_add_epi8(bytes, marked, bytes, _mm512_set1_epi8(char(0x80)));
  }
  const __m512i indexes = _mm512_maskz_compress_epi8(bits, bytes);
  const __m512i start = _mm512_set1_epi32(int32_t(base));
  const int count = int(count_ones(bits));
  store_bit_indexes<MARKED>(out, _mm512_castsi512_si128(indexes), start);
  if (count > 16) {
    store_bit_indexes<MARKED>(out + 16, _mm512_extracti32x4_epi32(indexes, 1), start);
    if (count > 32) {
      store_bit_indexes<MARKED>(out + 32, _mm512_extracti32x4_epi32(indexes, 2), start);
      if (count > 48) {
        store_bit_indexes<MARKED>(out + 48, _mm512_extracti32x4_epi32(indexes, 3), start);
      }
    }
  }
  return out + count;
}
SIMDJSON_POP_DISABLE_WARNINGS

template <int FIRST = 4, int STEPS = 0>
simdjson_inline uint32_t *write_bit_indexes(uint32_t *out, uint32_t base, uint64_t bits) {
  return compress_bit_indexes<false>(out, base, bits, 0);
}

template <int FIRST = 4>
simdjson_inline uint32_t *write_bit_indexes(uint32_t *out, uint32_t base, uint64_t bits, uint64_t marked) {
  return compress_bit_indexes<true>(out, base, bits, marked);
}


} // unnamed namespace
} // namespace icelake
} // namespace simdjson

#endif // SIMDJSON_ICELAKE_BITMANIPULATION_H
