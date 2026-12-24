#ifndef SIMDJSON_GENERIC_BIT_INDEXES_H

#ifndef SIMDJSON_CONDITIONAL_INCLUDE
#define SIMDJSON_GENERIC_BIT_INDEXES_H
#include "simdjson/generic/base.h"
#endif // SIMDJSON_CONDITIONAL_INCLUDE

namespace simdjson {
namespace SIMDJSON_IMPLEMENTATION {
namespace {

// Implementations with a faster way to write the indexes of set bits define
// SIMDJSON_CUSTOM_BIT_INDEXES in their begin.h and provide write_bit_indexes;
// those that also mark entries faster than mark_bit_indexes define
// SIMDJSON_CUSTOM_MARKED_BIT_INDEXES and provide its marked overload too.
#ifndef SIMDJSON_CUSTOM_BIT_INDEXES

simdjson_inline uint32_t next_bit_index(uint32_t base, uint64_t &bits) {
  const int index = trailing_zeroes(bits);
  bits &= bits - 1;
  return base + uint32_t(index);
}

// Writes entries START to START + 3 and, while count goes past them, the
// next STEPS - 1 groups of four, each behind a branch of its own.
template <int START, int STEPS>
simdjson_inline void write_bit_index_steps(uint32_t *out, uint32_t base, uint64_t &bits, int count) {
  out[START] = next_bit_index(base, bits);
  out[START + 1] = next_bit_index(base, bits);
  out[START + 2] = next_bit_index(base, bits);
  out[START + 3] = next_bit_index(base, bits);
  SIMDJSON_IF_CONSTEXPR (STEPS > 1) {
    if (simdjson_unlikely(START + 4 < count)) {
      write_bit_index_steps<START + 4, (STEPS > 1 ? STEPS - 1 : 1)>(out, base, bits, count);
    }
  }
}

/**
 * Writes base plus the index of every set bit of bits, lowest first, to out
 * and returns out + count_ones(bits).
 *
 * FIRST is the number of set bits the caller expects in a typical word: that
 * many entries are written unconditionally. With STEPS, the next STEPS groups
 * of four are written each behind a branch of its own, which predicts counts
 * that vary from one word to the next, and the rare rest one by one; without,
 * the rest go by groups of four in a loop, whose one branch costs less where
 * the counts repeat. It may write garbage past the end: out needs room for
 * max(FIRST, count) + 4 entries.
 */
template <int FIRST = 4, int STEPS = 0>
simdjson_inline uint32_t *write_bit_indexes(uint32_t *out, uint32_t base, uint64_t bits) {
  const int count = static_cast<int>(count_ones(bits));
  for (int i = 0; i < FIRST; i++) {
    out[i] = next_bit_index(base, bits);
  }
  SIMDJSON_IF_CONSTEXPR (STEPS > 0) {
    if (simdjson_unlikely(FIRST < count)) {
      write_bit_index_steps<FIRST, (STEPS > 0 ? STEPS : 1)>(out, base, bits, count);
    }
    if (simdjson_unlikely(FIRST + 4 * STEPS < count)) {
      for (int i = FIRST + 4 * STEPS; i < count; i++) {
        out[i] = next_bit_index(base, bits);
      }
    }
  } else {
    for (int i = FIRST; i < count; i += 4) {
      out[i] = next_bit_index(base, bits);
      out[i + 1] = next_bit_index(base, bits);
      out[i + 2] = next_bit_index(base, bits);
      out[i + 3] = next_bit_index(base, bits);
    }
  }
  return out + count;
}

#endif // SIMDJSON_CUSTOM_BIT_INDEXES

simdjson_inline void mark_all_bit_indexes(uint32_t *out, int count) {
  for (int i = 0; i < count; i += 8) {
    for (int j = 0; j < 8; j++) {
      out[i + j] |= uint32_t(1) << 31;
    }
  }
}

/**
 * Sets the top bit of the entries write_bit_indexes wrote to out for the bits
 * of bits that are also set in marked, which must be a subset of bits. When
 * every entry is marked it goes over them eight at a time, so out needs room
 * for count_ones(bits) + 7 entries; otherwise it touches the marked ones only.
 */
simdjson_inline void mark_bit_indexes(uint32_t *out, uint64_t bits, uint64_t marked) {
  if (marked == bits) {
    mark_all_bit_indexes(out, static_cast<int>(count_ones(bits)));
    return;
  }
  for (; marked; marked &= marked - 1) {
    out[count_ones(bits & ((marked & (0 - marked)) - 1))] |= uint32_t(1) << 31;
  }
}

#ifndef SIMDJSON_CUSTOM_MARKED_BIT_INDEXES

simdjson_inline uint32_t next_marked_bit_index(uint32_t base, uint64_t &bits, uint64_t marked) {
  const int index = trailing_zeroes(bits);
  bits &= bits - 1;
  return (base + uint32_t(index)) | uint32_t((marked >> (index & 63)) << 31);
}

/**
 * write_bit_indexes, where the entries of the bits that are also set in
 * marked, a subset of bits, get their top bit set; base + 64 must stay below
 * 2^31. When every entry is marked it writes them plainly and then sets the
 * bit eight entries at a time; otherwise it sets the bit while writing, since
 * marking entries one by one after a vector store stalls on store forwarding.
 * out needs room for max(FIRST, count) + 16 entries.
 */
template <int FIRST = 4>
simdjson_inline uint32_t *write_bit_indexes(uint32_t *out, uint32_t base, uint64_t bits, uint64_t marked) {
#if defined(__BMI2__)
  const uint64_t order = _pext_u64(marked, bits);
  const int count = static_cast<int>(count_ones(bits));
  for (int i = 0; i < FIRST; i++) {
    out[i] = next_bit_index(base, bits) | (uint32_t(order >> i) << 31);
  }
  for (int i = FIRST; i < count; i += 4) {
    out[i] = next_bit_index(base, bits) | (uint32_t(order >> i) << 31);
    out[i + 1] = next_bit_index(base, bits) | (uint32_t(order >> (i + 1)) << 31);
    out[i + 2] = next_bit_index(base, bits) | (uint32_t(order >> (i + 2)) << 31);
    out[i + 3] = next_bit_index(base, bits) | (uint32_t(order >> (i + 3)) << 31);
  }
  return out + count;
#else
  if (marked == bits) {
    uint32_t *const end = write_bit_indexes<FIRST>(out, base, bits);
    mark_all_bit_indexes(out, static_cast<int>(end - out));
    return end;
  }
  const int count = static_cast<int>(count_ones(bits));
  for (int i = 0; i < FIRST; i++) {
    out[i] = next_marked_bit_index(base, bits, marked);
  }
  for (int i = FIRST; i < count; i += 4) {
    out[i] = next_marked_bit_index(base, bits, marked);
    out[i + 1] = next_marked_bit_index(base, bits, marked);
    out[i + 2] = next_marked_bit_index(base, bits, marked);
    out[i + 3] = next_marked_bit_index(base, bits, marked);
  }
  return out + count;
#endif
}

#endif // SIMDJSON_CUSTOM_MARKED_BIT_INDEXES

} // unnamed namespace
} // namespace SIMDJSON_IMPLEMENTATION
} // namespace simdjson

#endif // SIMDJSON_GENERIC_BIT_INDEXES_H
