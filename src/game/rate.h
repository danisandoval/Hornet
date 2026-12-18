// D0009. An enhanced race runs one simulation update per field. Its
// velocities retain the disc's units per 50 ms. Only authored scripts,
// counters and replay packing use the three-field clock.
#pragma once

#include <cstdint>

#include "game/fixed.h"
#include "sat/machine.h"

namespace spe::game::rate {

inline sat::Machine::Rate& state() { return sat::machine().rate; }

// The scene's pacing byte (0x06059f58 + scene): 3 for a 20 Hz scene, 1 for a 60 Hz one. Read live: the game rewrites
// scene 0x17's.
int pacing_fields();

// The one-field loop runs now: the latched rate (60, or the debug full step) in a 20 Hz scene.
inline bool one_field() { return state().one_field && pacing_fields() == 3; }
// Steps are thirds of a tick: the one-field loop at 60 (not the full step).
inline bool thirds() {
    const sat::Machine::Rate& r = state();
    return r.one_field && !r.full_step && pacing_fields() == 3;
}

// The sub-step: 0, 1 or 2; always 0 unless steps are thirds.
inline int sub() { return thirds() ? state().sub : 0; }
// Sub-step 0, and every step unless steps are thirds: where the 20 Hz bookkeeping runs.
inline bool full() { return sub() == 0; }
// Sub-step 2, and every step unless steps are thirds: where a count read by the tick's earlier steps moves on.
inline bool last() { return !thirds() || state().sub == 2; }

inline bool elapsed(std::uint32_t address, int value) {
    return !thirds() || state().motion.timers[address].step(value);
}

inline int advance(std::uint32_t address, int velocity) {
    return thirds() ? state().motion.channels[address].advance(velocity) : velocity;
}
// A per-step difference as the per-tick rate the game uses it as.
inline std::int32_t thrice(std::int32_t x) { return thirds() ? std::int32_t(std::uint32_t(x) * 3u) : x; }

// The cube root of the 16.16 factor k (0 < k < 8.0) with 32 fraction bits, computed from the game's own constant at
// its first use and cached (rate.cpp).
std::uint64_t root_q32(std::int32_t k);
// 1 - cbrt(1 - k) with 32 fraction bits (0 <= k <= 1.0): the per-step share of a per-tick easing share k.
std::uint64_t ease_q32(std::int32_t k);

// v times a factor with 32 fraction bits (floored, as the SH-2's products are).
inline std::int32_t mul_q32(std::int32_t v, std::uint64_t q) {
    const std::int64_t whole = std::int64_t(v) * std::int64_t(q >> 32);
    const std::int64_t part = (std::int64_t(v) * std::int64_t(q & 0xffffffffu)) >> 32;
    return std::int32_t(std::uint32_t(std::uint64_t(whole + part)));
}

// v damped by the per-tick factor k (16.16): sh2::fixmul(k, v) per tick, v times cbrt(k) per third.
inline std::int32_t scale(std::int32_t k, std::int32_t v) {
    return thirds() ? mul_q32(v, root_q32(k)) : sh2::fixmul(k, v);
}
// The share of the difference d an easing filter (x += d * k per tick) takes this step: sh2::fixmul(d, k) per tick.
// A unit share reaches the target immediately at either rate.
inline std::int32_t ease(std::int32_t k, std::int32_t d) {
    if (!thirds()) return sh2::fixmul(d, k);
    if (k == 0x10000) return d;
    return mul_q32(d, ease_q32(k));
}

// An easing filter x += (t - x) * k a tick (k 16.16, 0 < k < 1.0) whose target t moves with the input it follows, as
// one step of 60 (D0007 "Handling at 60"; call it only when steps are thirds). The tick updates its target first, so a
// move of the target within the tick is followed at once by k (the original's lag behind a target moving 3r a tick
// is 3r q / (1 - q), q = 1 - k); ease()'s cube root follows a move made in the field before by its smaller share and
// lags about 2.3 times as far behind a moving target (k = 7/8). Here the error to the target decays by c = cbrt(q) a
// step and the target's move since the last step (from t0) leaves f = 3 q (1 - c) / (1 - q) of it behind, so a target
// moving steadily is followed as far behind as the tick follows it, and a held one decays as three thirds compose.
struct Follow {
    std::uint64_t keep, lag;  // c and f with 32 fraction bits
};
Follow follow_q32(std::int32_t k);
inline std::int32_t follow(std::int32_t k, std::int32_t x, std::int32_t t, std::int32_t t0) {
    const Follow q = follow_q32(k);
    return std::int32_t(std::uint32_t(t + mul_q32(x - t0, q.keep) - mul_q32(t - t0, q.lag)));
}

// The main loop's scene change (0x06003000): a scene takes the host's tick when it starts; the rate never changes
// within a scene. A new choice of the host's (next_tick) waits for a scene outside a race: the race's scenes from
// the start 0x10 to the ending 0x17 and the pit stop 0x1c / 0x1d keep the rate the race intro took.
inline void enter_scene(int scene) {
    sat::Machine::Rate& r = state();
    const bool in_race = (scene >= 0x10 && scene <= 0x17) || scene == 0x1c || scene == 0x1d;
    if (r.next_tick != 0 && !in_race) {
        r.tick = r.next_tick;
        r.next_tick = 0;
    }
    r.one_field = r.tick == 60 || r.full_step;
    r.sub = 0;
    r.motion = {};
    r.effect_edge = 0;
}
// A frame ended (0x06007268) after a one-field step: the next sub-step.
inline void end_step() {
    if (!one_field()) return;
    state().sub = std::uint8_t((state().sub + 1) % 3);
    for (auto& car : state().motion.cars) car.finish();
}
// D0009. Keep fractional state per quantity and per object. The original
// path returns before touching any native state.
inline std::uint32_t slot(std::uint32_t obj) { return (obj - 0x06078900u) / 0x268u; }
using Car = sat::Motion::Car;
inline int integrate(std::uint32_t obj, sat::Motion::Integral Car::*channel, int velocity) {
    if (!thirds()) return velocity;
    const auto i = slot(obj);
    if (i >= state().motion.cars.size()) return velocity / 3;
    return (state().motion.cars[i].*channel).advance(velocity);
}

inline bool impact(std::uint32_t obj, int other) {
    if (!thirds() || slot(obj) >= state().motion.cars.size()) return true;
    return state().motion.cars[slot(obj)].impact(other);
}
inline bool pair_impact(std::uint32_t a, std::uint32_t b) {
    if (a > b) return pair_impact(b, a);
    return slot(b) >= 40 || impact(a, int(slot(b)));
}

// The height an object is drawn and viewed at (its +0x14): at 60 a car that follows the course (0x0600c5d6,
// 0x0600c74e, stepped in the same field) stands on the drawn road, which the collision faces leave on banked bends
// (wide::car_height, D0007 step 14); else +0x14 itself.
int drawn_height(std::uint32_t obj);

}  // namespace spe::game::rate
