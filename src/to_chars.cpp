#ifndef SIMDJSON_SRC_TO_CHARS_CPP
#define SIMDJSON_SRC_TO_CHARS_CPP

#include <base.h>

#include <zmij-inl.h>

#include <cstdint>
#include <cstring>

namespace simdjson {
namespace internal {

/*!
The digits are Zmij's shortest round-trip digits (https://github.com/vitaut/zmij),
laid out into the printf("%g")-style
text simdjson has always emitted (for example "1.5", "123.0", "0.001", "1e+20",
"1.5e-07").
@note The input number must be finite, i.e. NaN's and Inf's are not supported.
@note The buffer must have at least to_chars_buffer_size (40) writable bytes:
  the layout writes past the logical end with fixed-size copies.
@note The result is NOT null-terminated.
*/
char *to_chars(char *first, const char *last, double value) {
  static_cast<void>(last); // maybe unused - fix warning
  std::uint64_t bits;
  std::memcpy(&bits, &value, sizeof(bits));
  *first = '-';
  first += bits >> 63;
  if ((bits << 1) == 0) {
    // Make it look like a floating-point number (#362, #378)
    std::memcpy(first, "0.0", 3);
    return first + 3;
  }

  const auto dec = zmij::detail::to_decimal_digits(value);
  const auto dig =
      zmij::to_digits<64>(dec.hi * 100000000 + dec.lo, zmij::static_data);
  // The 16 digits, the 17th, then zeros, so that every copy below can have a
  // fixed size.
  char digits[32];
  std::memcpy(digits, &dig.digits, 16);
  std::memcpy(digits + 16, "0000000000000000", 16);
  digits[16] = dec.extra;
  // All 16 or 17 digits when the last one is known, else up to the last
  // non-zero one.
  const int num_digits = dec.num_digits != 0 ? dec.num_digits : dig.num_digits;

  // Fixed notation for 1e-4 <= |value| < 1e15, else exponential.
  const int point = dec.exponent + 1; // digits before the decimal point
  if (point >= 1 && point <= 15) {
    // dig.its or digits[000].0: write the digits, then write them again from
    // position point on, one byte to the right, and put the point in the gap.
    std::memcpy(first, digits, 16);
    std::memcpy(first + point + 1, digits + point, 16);
    first[point] = '.';
    return first + 1 + (num_digits > point ? num_digits : point + 1);
  }
  if (point <= 0 && point > -4) {
    // 0.[000]digits
    std::memcpy(first, "0.000000", 8);
    char *p = first + 2 - point;
    std::memcpy(p, digits, 17);
    return p + num_digits;
  }
  // d[.igits]e+NN
  std::memcpy(first + 1, digits, 17);
  first[0] = digits[0];
  first[1] = '.';
  char *p = first + num_digits + (num_digits > 1 ? 1 : 0);
  return zmij::write_exp<double>(p, dec.exponent);
}

} // namespace internal
} // namespace simdjson

#endif // SIMDJSON_SRC_TO_CHARS_CPP
