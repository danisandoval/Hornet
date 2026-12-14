// The game's fixed-point maths: the SH-2 multiply-accumulate and divide-unit behaviour its 16.16 code is built on.
// Modelled on Stratos's src/game/fixed.h (the owner's own code). Game helpers, not hardware access.
#pragma once

#include <cstdint>
#include <climits>

namespace spe::game::sh2 {

// The middle 32 bits of a 64-bit MAC sum (xtrct MACH,MACL with S = 0): bits 47..16 of the sum.
inline std::int32_t mid(std::int64_t sum) { return std::int32_t(std::uint32_t(std::uint64_t(sum) >> 16)); }

// dmuls.l a,b then xtrct MACH,MACL: the middle 32 bits of the product (a 16.16 multiply).
inline std::int32_t fixmul(std::int32_t a, std::int32_t b) { return mid(std::int64_t(a) * b); }

// dmuls.l a,b then sts MACH: the high 32 bits of the product.
inline std::int32_t mul_high(std::int32_t a, std::int32_t b) { return std::int32_t((std::int64_t(a) * b) >> 32); }

// The division unit (DVSR 0xFFFFFF00, DVDNTH/DVDNTL 0xFFFFFF10/14): signed 64 / 32, quotient truncated towards zero.
// An overflow (or a zero divisor) leaves the largest value of the dividend's sign, as the unit does.
inline std::int32_t div64(std::int64_t dividend, std::int32_t divisor) {
    const bool negative = (dividend < 0) != (divisor < 0);
    if (divisor == 0) return negative ? INT32_MIN : INT32_MAX;
    const std::int64_t q = dividend / divisor;
    if (q > INT32_MAX) return INT32_MAX;
    if (q < INT32_MIN) return INT32_MIN;
    return std::int32_t(q);
}

// A 16.16 value shifted up 16 bits for the division unit (the dividend of a 16.16 divide).
inline std::int64_t widen(std::int32_t v) { return std::int64_t(v) * 65536; }

}  // namespace spe::game::sh2
