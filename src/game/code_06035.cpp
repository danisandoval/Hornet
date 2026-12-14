// 0x06035000-0x06035FFF (SDK library range): byte copy, shift helper, software double-precision helpers, divide.
#include <cstring>

#include "game/functions.h"
#include "game/sh2_div.h"

namespace spe::game {

namespace {

double as_double(std::uint32_t hi, std::uint32_t lo) {
    const std::uint64_t bits = (std::uint64_t(hi) << 32) | lo;
    double d;
    std::memcpy(&d, &bits, sizeof d);
    return d;
}

std::uint64_t as_bits(double d) {
    std::uint64_t bits;
    std::memcpy(&bits, &d, sizeof bits);
    return bits;
}

}  // namespace

// 0x06035168: copies r0 bytes as words from the address in r2 to the address in r1 (a count that is a multiple of 4;
// counts up to 64 by a jump table of word moves, longer ones by a loop; a partial last word is not copied).
void f_06035168(uint count, uint dst, uint src) {
    for (uint i = 0; i + 4 <= count; i += 4) G<uint>(dst + i) = G<uint>(src + i).get();
}

// 0x06035228: copies r0 bytes from the address in r2 to the address in r1 (a count of 0 copies nothing).
void f_06035228(uint count, uint dst, uint src) {
    for (uint i = 0; i < count; ++i) G<byte>(dst + i) = G<byte>(src + i).get();
}

// 0x06035280: r0 shifted left by r1 (a negative count leaves it, a count of 32 or more gives 0). The SH-2 does it
// with a jump table into a cascade of single shifts.
uint f_06035280(uint value, uint shift) {
    const int s = int(shift);
    if (s < 0) return value;
    if (s >= 32) return 0;
    return value << s;
}

// 0x06035340: r0 shifted right arithmetically by r1 (a negative count leaves it, a count of 32 or more gives the
// sign). The SH-2 does it with a jump table into a cascade of single shifts (counts above 8 of a positive value
// through 0x06036068, the same result).
uint f_06035340(uint value, uint shift) {
    const int s = int(shift);
    if (s < 0) return value;
    if (s >= 32) return int(value) < 0 ? 0xffffffffu : 0u;
    return uint(int(value) >> s);
}

// 0x06035438: the absolute value of r4 (0x80000000 stays itself).
int f_06035438(int v) { return v > 0 ? v : int(0u - std::uint32_t(v)); }

// 0x06035460: double subtract. The result address is followed by two doubles (high, low) on the stack; the routine
// flips the sign of the first (the top one) and adds, so the result (high word, then low word) is the second minus
// the first. The routine is a libgcc-style soft-float add (three guard bits and a sticky bit, then round to nearest
// even: checked in its rounding tail), so finite results equal the native IEEE subtract used here. Its special
// cases (infinities, NaNs, denormal operands) were not compared.
void f_06035460(Ptr<uint> dest, uint a_hi, uint a_lo, uint b_hi, uint b_lo) {
    const std::uint64_t bits = as_bits(as_double(b_hi, b_lo) - as_double(a_hi, a_lo));
    dest[0] = uint(bits >> 32);
    dest[1] = uint(bits);
}

// 0x060357b8: a double (high and low word on the stack) truncated to a 32-bit integer. The value is 0 below 1.0 and
// from 2^84 up; otherwise the integer part, kept to its low 32 bits, with the sign applied.
int f_060357b8(uint hi, uint lo) {
    int e = int((hi >> 20) & 0x7ff) - 0x3ff;
    if (e < 0 || e > 83) return 0;
    uint r0 = (hi & 0xfffff) | 0x100000;  // mantissa high part with the hidden bit
    uint r1 = lo;
    e -= 20;
    if (e >= 0) {
        if (e >= 32) {
            r0 = r1;
            e -= 32;
            for (; e > 0; --e) r0 <<= 1;
        } else {
            for (; e > 0; --e) {
                r0 = (r0 << 1) | (r1 >> 31);
                r1 <<= 1;
            }
        }
    } else {
        for (int k = -e; k > 0; --k) r0 >>= 1;
    }
    if ((hi & 0x80000000u) != 0) r0 = 0u - r0;
    return int(r0);
}

// 0x060359e4: double multiply. The two doubles (high, low) are on the stack after the result address, which gets
// the product's high word, then its low word. Infinities and NaNs follow the routine's rules (NaN is
// 0x7ff00000:00000001, an infinity takes the sign of the product), a zero operand or an exponent below -53 gives
// the routine's zero (high word = the sign bit as 0 or 1, low word 0); other products round to nearest even as
// IEEE does.
void f_060359e4(Ptr<uint> dest, uint a_hi, uint a_lo, uint b_hi, uint b_lo) {
    const uint sign = (a_hi ^ b_hi) >> 31;
    const int ea = int((a_hi >> 20) & 0x7ff);
    const int eb = int((b_hi >> 20) & 0x7ff);
    const bool a_mant = ((a_hi & 0xfffff) | a_lo) != 0;
    const bool b_mant = ((b_hi & 0xfffff) | b_lo) != 0;
    uint hi = 0, lo = 0;
    auto nan = [&] { hi = 0x7ff00000; lo = 1; };
    auto inf = [&] { hi = 0x7ff00000 | (sign << 31); lo = 0; };
    auto zero = [&] { hi = sign; lo = 0; };
    if (ea == 0x7ff) {
        if (a_mant) nan();
        else if (eb == 0x7ff) { if (b_mant) nan(); else inf(); }
        else if (eb != 0 || b_mant) inf();
        else nan();
    } else if (eb == 0x7ff) {
        if (b_mant) nan();
        else if (ea != 0 || a_mant) inf();
        else nan();
    } else if (ea == 0 && !a_mant) {
        zero();
    } else if (eb == 0 && !b_mant) {
        zero();
    } else {
        const int e = ea + eb - 0x3ff;
        if (e >= 0x7ff) inf();
        else if (e < -53) zero();
        else {
            const std::uint64_t bits = as_bits(as_double(a_hi, a_lo) * as_double(b_hi, b_lo));
            hi = uint(bits >> 32);
            lo = uint(bits);
        }
    }
    dest[0] = hi;
    dest[1] = lo;
}

// 0x06035bc8: r0 (an unsigned integer) converted to a double; the high word goes to the address on the stack, the
// low word after it. 0 gives 0.
void f_06035bc8(uint value, Ptr<uint> dest) {
    const std::uint64_t bits = value == 0 ? 0 : as_bits(double(value));
    dest[0] = uint(bits >> 32);
    dest[1] = uint(bits);
}

// 0x06035c08: strcpy, the string at src with its 0 byte to dst (the callee 0x06035fec copies by words when both
// addresses are aligned, bytes otherwise; the result is the same).
void f_06035c08(Ptr<char> dst, Ptr<char> src) {
    for (std::uint32_t i = 0;; ++i) {
        const std::uint8_t c = G<byte>(src.addr + i);
        G<byte>(dst.addr + i) = c;
        if (c == 0) break;
    }
}

// 0x06035c1c: strlen.
int f_06035c1c(Ptr<char> s) {
    int n = 0;
    while (G<byte>(s.addr + std::uint32_t(n)) != 0) ++n;
    return n;
}

// 0x06035c2c: signed 32-bit remainder on the on-chip divide unit (r0 divisor to DVSR, DVCR cleared, r1 dividend to
// DVDNT, then DVDNTH read back: the remainder, with the dividend's sign). The unit is not modelled; a zero divisor
// (an overflow on the unit) returns 0 here.
int f_06035c2c(int divisor, int dividend) {
    if (divisor == 0 || (divisor == -1 && dividend == INT32_MIN)) return 0;
    return dividend % divisor;
}

// 0x060350b0: unsigned 32-bit remainder, r1 % r0 (DIV0U/DIV1 sequence, the partial remainder corrected at the end).
// A divisor of 0 stores 0x44e at 0x060a246c and returns 0.
uint f_060350b0(uint divisor, uint dividend) {
    if (divisor == 0) {
        G<uint>(0x060a246c) = 0x44e;
        return 0;
    }
    return dividend % divisor;
}

// 0x06035f44: unsigned 32-bit divide, r1 / r0 (DIV0U/DIV1 sequence). A divisor of 0 stores 0x44e at 0x060a246c and
// returns 0.
uint f_06035f44(uint divisor, uint dividend) {
    if (divisor == 0) {
        G<uint>(0x060a246c) = 0x44e;
        return 0;
    }
    Sh2Div d;
    d.div0u();
    uint r1 = dividend;
    uint r2 = 0;
    for (int i = 0; i < 32; ++i) {
        r1 = d.rotcl(r1);
        r2 = d.div1(r2, divisor);
    }
    return d.rotcl(r1);
}

}  // namespace spe::game
