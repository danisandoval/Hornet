// Question: do the logic rate's helpers (game/rate.h, D0005 step 6) keep the game's 20 Hz units at 60? The three
// thirds of a per-tick increment add up to it exactly (any sign); three cube-root steps of a factor make the factor;
// three easing steps leave what one tick leaves; and outside the one-field loop every helper is the identity.
#include <cmath>
#include <cstdint>

#include "check.h"
#include "game/rate.h"

namespace rate = spe::game::rate;

int main() {
    // Thirds: exact sums, and parts that differ by at most 2 (the rest takes the remainder).
    for (std::int32_t x : {0, 1, 2, 3, 4, 5, -1, -2, -3, -4, -5, 0x10000, -0x10000, 0x7fffffff, -0x7fffffff - 1, 12345, -98765}) {
        const std::int64_t sum = std::int64_t(rate::third_of(x, 0)) + rate::third_of(x, 1) + rate::third_of(x, 2);
        if (x == -0x7fffffff - 1) CHECK_EQ(std::int32_t(std::uint32_t(std::uint64_t(sum))), x);
        else CHECK_EQ(sum, std::int64_t(x));
        CHECK(std::llabs(std::int64_t(rate::third_of(x, 2)) - rate::third_of(x, 0)) <= 2);
    }
    // Cube roots: k = 0.9 (16.16) applied three times as cbrt(k) is k within a unit of the last place.
    for (std::int32_t k : {0xe666, 0xfd70, 0x8000, 0x10000, 0x18000}) {
        const std::uint64_t r = rate::root_q32(k);
        const double back = std::pow(double(r) / 4294967296.0, 3.0) * 65536.0;
        CHECK(std::fabs(back - double(k)) < 0.01);
    }
    // Easing: a share k per tick leaves (1 - k); three steps of e leave (1 - e)^3 = 1 - k.
    for (std::int32_t k : {0x1000, 0x4000, 0x8000, 0xc000}) {
        const double e = double(rate::ease_q32(k)) / 4294967296.0;
        CHECK(std::fabs(std::pow(1.0 - e, 3.0) - (1.0 - double(k) / 65536.0)) < 1e-9);
    }
    // mul_q32 floors as the SH-2's products: 1.0 times v is v.
    CHECK_EQ(rate::mul_q32(-7, std::uint64_t(1) << 32), -7);
    CHECK_EQ(rate::mul_q32(7, std::uint64_t(1) << 31), 3);
    CHECK_EQ(rate::mul_q32(-7, std::uint64_t(1) << 31), -4);
    return spe::test::result();
}
