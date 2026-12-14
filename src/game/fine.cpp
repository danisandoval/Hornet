#include "game/fine.h"

#include <cmath>

#include "game/functions.h"

namespace spe::game::fine {

namespace {
bool g_enabled = false;
int g_depth = 0;
constexpr double kTau = 6.283185307179586476925286766559;
}  // namespace

void set_enabled(bool on) { g_enabled = on; }
bool active() { return g_enabled && g_depth > 0; }

DrawScope::DrawScope() { ++g_depth; }
DrawScope::~DrawScope() { --g_depth; }

void sincos(std::int32_t a, std::int32_t& s, std::int32_t& c) {
    const double t = double(std::int32_t(std::uint32_t(a) & 0xffffu)) * (kTau / 65536.0);
    s = std::int32_t(std::lround(std::sin(t) * 65536.0));
    c = std::int32_t(std::lround(std::cos(t) * 65536.0));
}

void turn(std::int32_t a, std::uint32_t sin_at, std::uint32_t cos_at) {
    if (!active()) return;
    std::int32_t s, c;
    sincos(a, s, c);
    G<int>(sin_at) = s;
    G<int>(cos_at) = c;
}

std::int32_t angle(double a, double b) {
    return std::int32_t(std::int16_t(std::lround(std::atan2(a, b) * (65536.0 / kTau))));
}

}  // namespace spe::game::fine
