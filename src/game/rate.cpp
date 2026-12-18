// The logic rate's cube-root factors (D0007, rate.h): computed at run time from the game's constants as they are
// first used, never tabled in the repository.
#include "game/rate.h"

#include <cmath>
#include <unordered_map>

#include "game/functions.h"

namespace spe::game::rate {

namespace {
// round(x * 2^32) for 0 <= x < 8 (std::cbrt is correctly rounded on the toolchain's library for these inputs; the
// result is cached, so one run sees one value per constant).
std::uint64_t q32(double x) { return std::uint64_t(std::llround(x * 4294967296.0)); }
}  // namespace

int pacing_fields() { return G<byte>(0x06059f58 + G<uint>(0x0605ad10).get()).get(); }

std::uint64_t root_q32(std::int32_t k) {
    static std::unordered_map<std::int32_t, std::uint64_t> cache;
    const auto it = cache.find(k);
    if (it != cache.end()) return it->second;
    const std::uint64_t r = k <= 0 ? 0 : q32(std::cbrt(double(k) / 65536.0));
    cache.emplace(k, r);
    return r;
}

std::uint64_t ease_q32(std::int32_t k) {
    static std::unordered_map<std::int32_t, std::uint64_t> cache;
    const auto it = cache.find(k);
    if (it != cache.end()) return it->second;
    const double keep = k >= 0x10000 ? 0.0 : 1.0 - double(k) / 65536.0;
    const std::uint64_t r = k <= 0 ? 0 : q32(1.0 - std::cbrt(keep));
    cache.emplace(k, r);
    return r;
}

Follow follow_q32(std::int32_t k) {
    static std::unordered_map<std::int32_t, Follow> cache;
    const auto it = cache.find(k);
    if (it != cache.end()) return it->second;
    const double q = 1.0 - double(k) / 65536.0, c = std::cbrt(q);
    const Follow r{q32(c), q32(3.0 * q * (1.0 - c) / (1.0 - q))};
    cache.emplace(k, r);
    return r;
}

}  // namespace spe::game::rate
