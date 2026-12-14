// The game's logic rate (D0007, D0005 step 6): `[game] tick = original | 60`. Daytona's race steps every third field
// (the scenes whose pacing byte at 0x06059f58 reads 3: the attract race, the race load, the race, the pause, the
// goal, 0x17, the results, 0x1d); its menus already step every field. At 60 the 20 Hz scenes' own step runs every
// field and the state keeps its 20 Hz units, so each step is a third of a tick:
//   - an integrator adds a third of its per-tick increment (third(x): x / 3, x / 3 and the rest, adding up to x
//     exactly over the three sub-steps);
//   - a per-tick factor k becomes its cube root (scale(k, v); ease(k, d) for an easing share);
//   - a per-tick difference used as a rate is tripled (thrice(x));
//   - bookkeeping (clocks, counters, sound gates) runs on sub-step 0 only (full()).
// The switch is host side (sat::Machine::rate), never in game RAM. Outside a 20 Hz scene's one-field loop, at the
// original tick and in the debug full step (D0007 check 2) every helper is the identity and full() is true: the
// original path is unchanged.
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
// Steps are thirds of a tick: the one-field loop at 60 (not the full step), outside a WholeTicks scope.
inline bool thirds() {
    const sat::Machine::Rate& r = state();
    return r.one_field && !r.full_step && !r.whole && pacing_fields() == 3;
}

// While alive, work run on sub-step 0 only (the objects not converted yet) takes whole 20 Hz ticks: every helper is
// the identity, as at the original rate.
class WholeTicks {
public:
    WholeTicks() : was_(state().whole) { state().whole = true; }
    ~WholeTicks() { state().whole = was_; }
    WholeTicks(const WholeTicks&) = delete;
    WholeTicks& operator=(const WholeTicks&) = delete;

private:
    bool was_;
};
// The sub-step: 0, 1 or 2; always 0 unless steps are thirds.
inline int sub() { return thirds() ? state().sub : 0; }
// Sub-step 0, and every step unless steps are thirds: where the 20 Hz bookkeeping runs.
inline bool full() { return sub() == 0; }
// Sub-step 2, and every step unless steps are thirds: where a count read by the tick's earlier steps moves on.
inline bool last() { return !thirds() || state().sub == 2; }

// The three parts of a per-tick increment x: x / 3 (toward zero), x / 3, and x - 2 * (x / 3); they add up to x.
inline std::int32_t third_of(std::int32_t x, int sub) {
    const std::int32_t a = x / 3;
    return sub < 2 ? a : std::int32_t(std::uint32_t(x) - 2u * std::uint32_t(a));
}
// This sub-step's part of the per-tick increment x (x itself unless steps are thirds).
inline std::int32_t third(std::int32_t x) { return thirds() ? third_of(x, state().sub) : x; }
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
// A whole share (k = 1: the tick snaps onto its target) has no cube root short of 1, which would put the whole snap
// on sub-step 0; by thirds it is spread over the tick instead, a third of what is left, a half, then the rest, so
// sub-step 2 lands on the tick's value (the course-line cars' heading at low speed, 0x0600c7d4: the rolling
// start's camera turned 2.8 degrees in one field at each course record).
inline std::int32_t ease(std::int32_t k, std::int32_t d) {
    if (!thirds()) return sh2::fixmul(d, k);
    if (k == 0x10000) return d / (3 - sub());
    return mul_q32(d, ease_q32(k));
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
    r.paid.fill(0);
}
// A frame ended (0x06007268) after a one-field step: the next sub-step.
inline void end_step() {
    if (!one_field()) return;
    state().sub = std::uint8_t((state().sub + 1) % 3);
    if (state().sub == 0) state().paid.fill(0);
}
// A contact's per-tick part (a speed loss or transfer, a hit's cue) at 60 (D0007 step 9: contacts every sub-step):
// true the first time object `obj` pays `what` (0..39: a car slot met; 63: a wall) in this tick, false after; always
// true unless steps are thirds. The contact's push (geometric) runs at every sub-step that finds it.
inline bool pay_once(std::uint32_t obj, int what) {
    if (!thirds()) return true;
    const std::uint32_t i = (obj - 0x06078900u) / 0x268u;
    if (i >= state().paid.size()) return true;
    const std::uint64_t bit = std::uint64_t(1) << what;
    if ((state().paid[i] & bit) != 0) return false;
    state().paid[i] |= bit;
    return true;
}
// The same for a contact between cars a and b (paid by a, for b's slot).
inline bool pay_once_pair(std::uint32_t a, std::uint32_t b) {
    return pay_once(a, int(std::min<std::uint32_t>((b - 0x06078900u) / 0x268u, 39u)));
}

// The yaw an object is drawn and viewed by (its +0x20): at 60 a course-line car's (0x0600c74e) turns smoothly through
// its course's corners (code_0600c.cpp, D0007 step 12), set by the step in the same field; else +0x20 itself.
int drawn_yaw(std::uint32_t obj);
// The height an object is drawn and viewed at (its +0x14): at 60 a car that follows the course (0x0600c5d6,
// 0x0600c74e, stepped in the same field) stands on the drawn road, which the collision faces leave on banked bends
// (wide::car_height, D0007 step 14); else +0x14 itself.
int drawn_height(std::uint32_t obj);

}  // namespace spe::game::rate
