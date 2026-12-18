// 0x0602f000-0x0602ffff (0x0602eff0 starts just before).
#include "game/functions.h"
#include "game/rate.h"

namespace spe::game {

namespace {

// A value clamped to [lo, hi].
int clamp_to(int v, int lo, int hi) { return v > hi ? hi : v < lo ? lo : v; }

// The engine sound's speed parameter (type 2): |+0x5c| >> 10, at most 7.
void speed_sound(std::uint32_t obj) {
    std::uint32_t v = G<uint>(obj + 0x5c);
    if (int(v) < 0) v = 0u - v;
    v >>= 10;
    f_0601d5f4(2, v > 7 ? 7 : v);
}

}  // namespace

// 0x0602eff0: the player's (0x0607e944) pedal and wheel scaling: the steering +0xac (dead zone 5, at most 0x4b, its
// sign kept) * 0xff / 0x96 into +0xb0 (old value to +0xb4); the accelerator +0x74 (0x38..0xb8) - 0x38, * 0xff / 0x80
// into +0x78; the brake +0x90 (0x38..0x98) - 0x38, * 0xff / 0x60 into +0x94.
void f_0602eff0() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    const int wheel = G<int>(obj + 0xac);
    int s = (wheel < 0 ? -wheel : wheel) - 5;
    if (s < 0) {
        s = 0;
    } else {
        if (s >= 0x4b) s = 0x4b;
        if (wheel < 0) s = -s;
    }
    const int steer = f_0602eccc(0x96, int(std::int16_t(s)) * 0xff);
    G<int>(obj + 0xb4) = G<int>(obj + 0xb0).get();
    G<int>(obj + 0xb0) = steer;
    const int gas = clamp_to(G<int>(obj + 0x74), 0x38, 0xb8) - 0x38;
    G<int>(obj + 0x78) = f_0602eccc(0x80, int(std::uint32_t(std::uint16_t(gas)) * 0xff));
    const int brake = clamp_to(G<int>(obj + 0x90), 0x38, 0x98) - 0x38;
    G<int>(obj + 0x94) = f_0602eccc(0x60, int(std::uint32_t(std::uint16_t(brake)) * 0xff));
}

// 0x0602f0e8: the player's input filter: +0xd0 = (+0xb0 * 0x100 + +0xd0) / 2; with no crash (+0xb8) or spin
// (+0x1bc) the brake +0x84 = +0x94 and the revs +0x68 = +0x78; otherwise +0x166 = 0, the pedals +0x90 and +0x74 at
// rest (0x38) and +0xd0 eased by 0x71c (to 0 once it would cross).
void f_0602f0e8() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    // (At 60, D0007 "Handling at 60": the half-way filter following its moving target, the wheel +0xb0 (its last
    // step's in +0xb4), as the tick follows it (rate::follow); the ease to 0 by thirds.)
    if (rate::thirds()) {
        const int filtered = G<int>(obj + 0xd0);
        const int wheel = G<int>(obj + 0xb0).get() * 0x100;
        int previous = G<int>(obj + 0xb4).get() * 0x100;
        // The digital wheel restarts at centre on a reversal. Only its
        // new ramp contributes velocity. Extend the linear part back
        // through the five-unit dead zone to the ramp's starting point.
        if (G<short>(obj + 0x9e).get() == 0) {
            if (wheel == 0) previous = 0;
            else if (previous == 0 || (previous < 0) != (wheel < 0)) {
                constexpr int dead = (5 * 0xff / 0x96) * 0x100;
                previous = wheel > 0 ? -dead : dead;
            }
        }
        G<int>(obj + 0xd0) = rate::follow(0x8000, filtered, wheel, previous);
    } else {
        G<int>(obj + 0xd0) = (G<int>(obj + 0xb0).get() * 0x100 + G<int>(obj + 0xd0).get()) >> 1;
    }
    if (G<int>(obj + 0xb8).get() == 0 && G<int>(obj + 0x1bc).get() == 0) {
        G<int>(obj + 0x84) = G<int>(obj + 0x94).get();
        G<int>(obj + 0x68) = G<int>(obj + 0x78).get();
        return;
    }
    G<short>(obj + 0x166) = 0;
    G<int>(obj + 0x90) = 0x38;
    G<int>(obj + 0x74) = 0x38;
    int v = G<int>(obj + 0xd0);
    v += rate::integrate(obj, &rate::Car::steering, v < 0 ? 0x71c : -0x71c);
    G<int>(obj + 0xd0) = v < 0 ? v : 0;
}

namespace {

// The engine revs +0xe4 move toward the target revs (+0xe0 + +0xc0) by at most the gear's step (the pair of words at
// 0x0602f3cc + 8 * gear: the most down, the most up).
// At 60 (D0007) the limits take a third a sub-step, so three compose to the tick's: the gap closes when it can.
int rev_step(std::uint32_t obj) {
    int d = G<int>(obj + 0xe0).get() + G<int>(obj + 0xc0).get() - G<int>(obj + 0xe4).get();
    const std::uint32_t pair = 0x0602f3cc + std::uint32_t(G<short>(obj + 0xdc).get() * 8);
    const int lo = rate::integrate(obj, &rate::Car::rev_down, G<int>(pair));
    const int hi = rate::integrate(obj, &rate::Car::rev_up, G<int>(pair + 4));
    if (d > lo) {
        if (hi < d) d = hi;
    } else {
        d = lo;
    }
    return d;
}

// The 16.16 product's high half as an unsigned 16-bit value (xtrct then shlr16).
std::uint32_t mul_hi(int a, int b) { return f_06027552(a, b) >> 16; }

}  // namespace

// 0x0602f17c: the automatic gearbox: the shift timer +0xd8 eases toward 0; with the car moving (+8) and the target
// revs +0xe0 above the gear's up limit (0x060477ac[gear]) the gear +0xdc goes up (+0xd8 = 5, +0xe0 scaled by the
// old gear's ratio 0x060477cc); at or below the down limit (0x0604779c[gear]) it goes down (+0xd8 = -5, +0xe0
// divided by the new gear's ratio); then the revs +0xe4 step toward the target (rev_step, no clamp).
void f_0602f17c() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    int t = G<int>(obj + 0xd8);
    if (t != 0 && rate::elapsed(obj + 0xd8, t)) t = t >= 0 ? t - 1 : t + 1;
    G<int>(obj + 0xd8) = t;
    const int gear = G<short>(obj + 0xdc);
    const int target = G<int>(obj + 0xe0);
    bool up = false;
    if (G<int>(obj + 8).get() != 0) up = target > G<int>(0x060477ac + std::uint32_t(gear * 4)).get();
    if (up) {
        G<int>(obj + 0xd8) = 5;
        G<short>(obj + 0xdc) = short(gear + 1);
        G<uint>(obj + 0xe0) = mul_hi(G<int>(0x060477cc + std::uint32_t(gear * 4)), int(std::uint32_t(target) << 16));
    } else if (G<int>(0x0604779c + std::uint32_t(gear * 4)).get() >= target) {
        G<int>(obj + 0xd8) = -5;
        const int down = short(gear - 1);
        G<short>(obj + 0xdc) = short(down);
        G<uint>(obj + 0xe0) = std::uint32_t(f_0602755c(int(std::uint32_t(target) << 16),
                                                     G<int>(0x060477cc + std::uint32_t(down * 4)))) >> 16;
    }
    G<int>(obj + 0xe4) = G<int>(obj + 0xe4).get() + rev_step(obj);
}

// 0x0602f270: the manual gearbox: the shift timer +0xd8 eases toward 0 (from below it also sets +0xe0 to +0xc4 and
// +0xc4 drops by 0xfa); a requested gear +0xde other than +0xdc shifts up (unless in 4th, gear 3) or down (unless in
// 1st): the target revs +0xe0 = (+0xe0 x ratio 0x060477bc[old]) / ratio[new], +0xd8 = 5 up or -5 down (down also sets
// +0xc4 = the new revs + 0x4e2). Revs at or above 0x2134 are held there with the brake +0x84 = 0xff; the revs +0xe4
// step toward the target (rev_step) within 0..0x2134.
void f_0602f270() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    int t = G<int>(obj + 0xd8);
    if (t < 0 && rate::thirds()) {
        const int c4 = G<int>(obj + 0xc4);
        G<int>(obj + 0xe0) = c4;
        G<int>(obj + 0xc4) = c4 - rate::integrate(obj, &rate::Car::clutch, 0xfa);
    }
    if (t != 0 && rate::elapsed(obj + 0xd8, t)) {
        if (t >= 0) {
            G<int>(obj + 0xd8) = t - 1;
        } else {
            G<int>(obj + 0xd8) = t + 1;
            if (!rate::thirds()) {
                const int c4 = G<int>(obj + 0xc4);
                G<int>(obj + 0xe0) = c4;
                G<int>(obj + 0xc4) = c4 - 0xfa;
            }
        }
    }
    const int gear = G<short>(obj + 0xdc), want = G<short>(obj + 0xde);
    const auto shifted = [&]() {
        G<short>(obj + 0xdc) = short(want);
        const int scaled = int(f_06027552(G<int>(0x060477bc + std::uint32_t(gear * 4)),
                                          int(G<uint>(obj + 0xe0).get() << 16)));
        const int revs = int(std::uint32_t(f_0602755c(scaled, G<int>(0x060477bc + std::uint32_t(want * 4)))) >> 16);
        G<int>(obj + 0xe0) = revs;
        return revs;
    };
    if (want != gear) {
        if (want > gear) {
            if (gear != 3) {
                shifted();
                G<int>(obj + 0xd8) = 5;
            }
        } else if (gear != 0) {
            const int revs = shifted();
            G<int>(obj + 0xc4) = revs + 0x4e2;
            G<int>(obj + 0xd8) = -5;
        }
    }
    if (G<int>(obj + 0xe0).get() >= 0x2134) {
        G<int>(obj + 0xe0) = 0x2134;
        G<int>(obj + 0x84) = 0xff;
    }
    int revs = G<int>(obj + 0xe4).get() + rev_step(obj);
    if (revs > 0) {
        if (revs > 0x2134) revs = 0x2134;
    } else {
        revs = 0;
    }
    G<int>(obj + 0xe4) = revs;
}

// 0x0602f3ec: the speed and the steering limits: +8 = the integer part of +0xc x 72 (0..0x158); the lock change
// (+8 x 64, 0 when negative, 0x2aaa above 0x2aaa, else at most 0xaaa) comes off +0x48, and off +0x50 too (0x2aaa
// instead while +0xc0 is set).
void f_0602f3ec() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    int v = std::int16_t(mul_hi(G<int>(obj + 0xc), 0x00480000));
    if (v <= 0) v = 0;
    else if (v >= 0x158) v = 0x158;
    G<int>(obj + 8) = v;
    int d = int(std::uint32_t(v << 8) >> 2);
    if (d < 0) d = 0;
    else if (d > 0x2aaa) d = 0x2aaa;
    else if (d > 0xaaa) d = 0xaaa;
    G<int>(obj + 0x48) = G<int>(obj + 0x48).get() - rate::integrate(obj, &rate::Car::roll, d);  // (the wheels' roll: thirds at 60)
    if (G<int>(obj + 0xc0).get() != 0) d = 0x2aaa;
    G<int>(obj + 0x50) = G<int>(obj + 0x50).get() - rate::integrate(obj, &rate::Car::rear_roll, d);
}

// 0x0602f474: the bump step: the halfword +0xd4 counts down; +0x114 = the word 0x060477d8[k], k = 0 when it was
// already 0, else 1, 2 or 3 for a new count of 0, 1 or 2, and 4 above.
void f_0602f474() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    int k = 0;
    int n = G<short>(obj + 0xd4);
    if (n != 0) {
        if (rate::elapsed(obj + 0xd4, n)) G<short>(obj + 0xd4) = short(n - 1);
        --n;
        k = n == 0 ? 1 : n == 1 ? 2 : n == 2 ? 3 : 4;
    }
    G<uint>(obj + 0x114) = G<uint>(0x060477d8 + std::uint32_t(k) * 4).get();
}

// 0x0602f4b4: the slipstream check (not when 0x0607eae0 is set): the halfword +0xd6 counts down; a car among the
// 0x0607ea98 objects from 0x0607e948 (0x268 bytes each) nearer than 0x1e0000 (the larger axis distance plus half the
// smaller) and within 0x71c of the player's heading +0x28 (the angle 0x0602744c of the offset, negated) sets it to 20.
void f_0602f4b4() {
    if (G<uint>(0x0607eae0).get() != 0) return;
    const std::uint32_t obj = G<uint>(0x0607e944);
    const int timer = G<short>(obj + 0xd6);
    if (timer > 0 && rate::elapsed(obj + 0xd6, timer)) G<short>(obj + 0xd6) = short(timer - 1);
    const int x = G<int>(obj + 0x10), z = G<int>(obj + 0x18);
    std::uint32_t other = G<uint>(0x0607e948);
    std::uint32_t n = G<uint>(0x0607ea98);
    do {
        const int ox = G<int>(other + 0x10), oz = G<int>(other + 0x18);
        int dx = x - ox, dz = z - oz;
        if (dx <= 0) dx = -dx;
        if (dz <= 0) dz = -dz;
        const int dist = dx >= dz ? (dz >> 1) + dx : (dx >> 1) + dz;
        if (dist < 0x1e0000) {
            int a = std::int16_t(-f_0602744c(ox - x, oz - z));
            a = std::int16_t(a - G<int>(obj + 0x28).get());
            if (a < 0) a = -a;
            if (a < 0x71c) {
                G<short>(obj + 0xd6) = 20;
                return;
            }
        }
        other += 0x268;
    } while (--n != 0);
}

// 0x0602f5b6: the drive and drag forces: +0x11c = the gear's torque (table +0xc8 at the revs +0xe0 / 128, x ratio
// 0x060477bc[gear]) x the throttle curve (0x06045aec[+0x68] x 1.4 - 0.4) - +0xe8 / 1.6; the brake curve squared
// (0x06045aec[+0x84]) x 0xb40 into +0xec and x 0x780 into +0xf0; +0xf4 = sin(+0x1c / 2 when positive) x 0x640 / 2;
// +0xf8 = (the grip 0x060454cc[+8], x 0.9 in the slipstream +0xd6, + the surface grip 0x0602f71c) / 2.
void f_0602f5b6() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    const int throttle = int(f_06027552(0x00016666, G<int>(0x06045aec + G<uint>(obj + 0x68).get() * 4))) - 0x6666;
    int revs = G<int>(obj + 0xe0);
    if (revs > 0) {
        if (revs > 0x2134) revs = 0x2134;
    } else {
        revs = 0;
    }
    const std::uint32_t row = (std::uint32_t(revs) >> 7) * 4;
    const int gear = G<short>(obj + 0xdc);
    const int torque = int(f_06027552(G<int>(0x060477bc + std::uint32_t(gear * 4)), G<int>(G<uint>(obj + 0xc8).get() + row)));
    const int drive = int(f_06027552(torque, throttle));
    const int drag = f_0602755c(int(G<uint>(obj + 0xe8).get() << 16), 0x00019999);
    G<int>(obj + 0x11c) = drive - drag;
    const int brake = G<int>(0x06045aec + G<uint>(obj + 0x84).get() * 4);
    const int sq = int(f_06027552(brake, brake));
    G<int>(obj + 0xec) = int(f_06027552(sq, 0x0b400000));
    G<int>(obj + 0xf0) = int(f_06027552(sq, 0x07800000));
    int pitch = G<int>(obj + 0x1c);
    if (pitch > 0) pitch >>= 1;
    G<int>(obj + 0xf4) = int(f_06027552(f_06027348(pitch), 0x06400000)) >> 1;
    int grip = G<int>(0x060454cc + G<uint>(obj + 8).get() * 4);
    if (G<short>(obj + 0xd6).get() > 0) grip = int(f_06027552(0x7333, grip));
    G<int>(obj + 0xf8) = (f_0602f71c() + grip) >> 1;
}

// 0x0602f71c: the surface grip (r4) from the four wheel words +0x120..+0x12c: 0 when no wheel has bit 4, when any
// has bit 0x10, or on surfaces +0x7c of 10 and above, 4 or 5; surfaces 8 and 9 give 0x0604679c[+8] x 2; else
// 0x06046f9c[+8] / 2 with at most two wheels on bit 4, 0x0604679c[+8] / 2 with more.
int f_0602f71c() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    int count = 0;
    std::uint32_t any = 0;
    for (std::uint32_t k = 0; k < 4; ++k) {
        const std::uint32_t w = G<uint>(obj + 0x120 + k * 4);
        any |= w;
        if ((w & 4) != 0) ++count;
    }
    if (count == 0 || (any & 0x10) != 0) return 0;
    const int surface = G<short>(obj + 0x7c);
    const std::uint32_t speed = G<uint>(obj + 8).get() * 4;
    if (surface >= 10) return 0;
    if (surface >= 8) return G<int>(0x0604679c + speed).get() << 1;
    if (surface == 4 || surface == 5) return 0;
    if (count <= 2) return G<int>(0x06046f9c + speed).get() >> 1;
    return G<int>(0x0604679c + speed).get() >> 1;
}

// 0x0602f99c: the announcer. The countdown bytes 0x0602fd98..9a play 0xae1103ff / 0xae1104ff / 0xae1104ff as they
// reach 2; 0x0602fd9b (else 0x0602fd9c) plays 0xae1110ff / 0xae1112ff at 4 and 0xae1111ff / 0xae1113ff at 0. On the
// first course (0x0607ead8 = 0) a section +0x1ec of 1..30 calls 0xae1119ff once (0x0602fd9d set, 20 frames held in
// 0x0602fd9e), and leaving it 0xae111aff (0xae113eff with 0x0605d241). Then, unless a call is still sounding
// (0x06086054 counts down) or the player has flag 8: overtaking (the second car with flags 0x1800000 or 0x1400000 no
// faster: 0xae1135ff, 10 frames' rest in 0x0602fda1; else cars with 0x2c00000 ahead: 0xae113aff, 0xae1130ff at 0x8e38
// faster, 3 in 0x0602fda0); a spin +0x1bc = 1: 0xae1132ff; one of 0x0602fd9b / 9c at 1: 0xae1137ff; the course's
// section calls (0x0602fd54: count and offset into 0x0602fd60 of section/type pairs): type 2 fast in a slide
// (0xae1136ff), 3 fast (0xae112cff), others on odd laps with no spin or crash (the word 0x0602fd30[type]); +0xb8 = 1
// fast: 0xae1131ff; course 1 sections 0xe0 / 0xe1 high: 0xae112eff. Each call holds 0x06086054 = 60.
void f_0602f99c() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    const auto count = [](std::uint32_t at, int hit, uint sound) {
        int v = std::int8_t(G<byte>(at).get());
        if (v == 0) return;
        --v;
        G<byte>(at) = byte(v);
        if (v == hit) f_0601d5f4(0, sound);
    };
    count(0x0602fd98, 2, 0xae1103ff);
    count(0x0602fd99, 2, 0xae1104ff);
    count(0x0602fd9a, 2, 0xae1104ff);
    const auto pair = [](std::uint32_t at, uint at4, uint at0) {
        int v = std::int8_t(G<byte>(at).get()) - 1;
        G<byte>(at) = byte(v);
        if (v == 4) f_0601d5f4(0, at4);
        else if (v == 0) f_0601d5f4(0, at0);
    };
    if (G<byte>(0x0602fd9b).get() != 0) pair(0x0602fd9b, 0xae1110ff, 0xae1111ff);
    else if (G<byte>(0x0602fd9c).get() != 0) pair(0x0602fd9c, 0xae1112ff, 0xae1113ff);
    if (G<uint>(0x0607ead8).get() == 0) {
        const int section = G<int>(obj + 0x1ec);
        int called = std::int8_t(G<byte>(0x0602fd9d).get());
        int hold = std::int8_t(G<byte>(0x0602fd9e).get());
        if (hold > 0) {
            --hold;
        } else if (section != 0 && section <= 30) {
            f_0601d5f4(0, 0xae1119ff);
            hold = 20;
            called = 1;
        } else if (called != 0) {
            f_0601d5f4(0, G<byte>(0x0605d241).get() != 0 ? 0xae113eff : 0xae111aff);
            called = 0;
        }
        G<byte>(0x0602fd9d) = byte(called);
        G<byte>(0x0602fd9e) = byte(hold);
    }
    const std::uint16_t busy = G<ushort>(0x06086054);
    if (busy != 0) {
        G<ushort>(0x06086054) = ushort(busy - 1);
        return;
    }
    if ((G<uint>(obj).get() & 8) != 0) return;
    const auto say = [](uint sound) {
        f_0601d5f4(0, sound);
        G<ushort>(0x06086054) = 60;
    };
    if (G<uint>(0x0607eae0).get() == 0) {
        std::uint32_t n = G<uint>(0x0607ea98).get() - 1;
        std::uint32_t car = G<uint>(0x0607e948);
        int passing = 0, ahead = 0;
        bool second = false;
        for (;;) {
            const std::uint32_t f = G<uint>(car);
            if ((f & 0x1800000) == 0x1800000 || (f & 0x1400000) == 0x1400000) {
                if (++passing == 2) {
                    second = true;
                    break;
                }
            } else if ((f & 0x2c00000) == 0x2c00000) {
                ++ahead;
            }
            if (--n == 0) break;
            car += 0x268;
        }
        if (second) {
            const int rest = std::int8_t(G<byte>(0x0602fda1).get());
            if (rest != 0) {
                G<byte>(0x0602fda1) = byte(rest - 1);
            } else if (G<int>(obj + 0xc).get() >= G<int>(car + 0xc).get()) {
                G<byte>(0x0602fda1) = 10;
                return say(0xae1135ff);
            }
        } else if (ahead > 0) {
            const int rest = std::int8_t(G<byte>(0x0602fda0).get());
            if (rest != 0) {
                G<byte>(0x0602fda0) = byte(rest - 1);
            } else {
                const int d = G<int>(car + 0xc).get() - G<int>(obj + 0xc).get();
                if (d >= 0) {
                    G<byte>(0x0602fda0) = 3;
                    return say(d < 0x8e38 ? 0xae113aff : 0xae1130ff);
                }
            }
        }
    }
    if (G<int>(obj + 0x1bc).get() == 1) return say(0xae1132ff);
    if (std::int8_t(G<byte>(0x0602fd9b).get()) + std::int8_t(G<byte>(0x0602fd9c).get()) == 1) return say(0xae1137ff);
    const std::uint32_t course = G<uint>(0x0607ead8);
    const std::uint32_t entry = 0x0602fd54 + course * 4;
    int left = G<short>(entry);
    std::uint32_t p = 0x0602fd60 + std::uint32_t(int(G<short>(entry + 2).get()));
    const int section = G<int>(obj + 0x1ec);
    bool found = false;
    for (;;) {
        const int s = G<short>(p);
        p += 2;
        if (s == section) {
            found = true;
            break;
        }
        if (--left == 0) break;
        p += 2;
    }
    if (found) {
        const int type = G<short>(p);
        if (type == 2) {
            if (G<int>(obj + 8).get() >= 200 && G<int>(obj + 0x5c).get() >= 0x1800) return say(0xae1136ff);
        } else if (type == 3) {
            if (G<int>(obj + 8).get() >= 0xf0) return say(0xae112cff);
        } else {
            const int sum = G<short>(obj + 0x250).get() + G<short>(obj + 0x150).get() + G<int>(obj + 0x1bc).get() +
                            G<int>(obj + 0xb8).get();
            if (sum == 0 && (G<uint>(obj + 0x228).get() & 1) != 0) return say(G<uint>(0x0602fd30 + std::uint32_t(type) * 4));
        }
    }
    if (G<int>(obj + 0xb8).get() == 1 && G<int>(obj + 0xc).get() > 0x28000) return say(0xae1131ff);
    if (course == 1 && (section == 0xe0 || section == 0xe1) && G<int>(obj + 0x14).get() > 0xa0000) say(0xae112eff);
}

namespace {

// 0x0602fda4's pedals: the accelerator +0x74 rises by 10 (to 0xb8 from 0xa0 up; not above 0xb8) with +0x6c = 1, or
// falls (by 1 from 0xb0 up, else by a sixteenth, to 0x38 below 0x6f) with +0x6c = 0; the brake +0x90 (old value in
// +0x8c) rises by 40 while at most 0xb8 (+0x88 = 1) or halves down to 0x38 (+0x88 = 0).
// Preserve fractional pedal travel between samples. A write by another
// controller (crash, replay, pit) replaces the corresponding accumulator.
void race_pedals(std::uint32_t obj, bool gas, bool brake) {
    int a = G<int>(obj + 0x74);
    if (rate::thirds() && rate::slot(obj) < 40) {
        auto& car = rate::state().motion.cars[rate::slot(obj)];
        const int b = G<int>(obj + 0x90);
        auto& x = car.gas_q16;
        auto& y = car.brake_q16;
        constexpr int unit = 65536;
        if ((x + unit / 2) / unit != a) x = a * unit;
        if ((y + unit / 2) / unit != b) y = b * unit;
        if (gas) {
            x += car.throttle.advance(10 * unit);
            if (x >= 0xa0 * unit) x = 0xb8 * unit;
        } else if (x > 0xaf * unit) {
            // Finish the slow release through the first integer below 0xb0.
            x += car.throttle.advance(-unit);
        } else {
            // The original subtracts floor(a / 16). Centre the decay
            // on the midpoint of the discarded four bits.
            constexpr int centre = 15 * unit / 2;
            x = centre + rate::scale(0xf000, x - centre);
            if (x < 0x6f * unit) x = 0x38 * unit;
        }
        if (brake) {
            if (y <= 0xb8 * unit) y += car.brake.advance(40 * unit);
        } else {
            y = std::max(0x38 * unit, rate::scale(0x8000, y));
        }
        G<int>(obj + 0x6c) = int(gas);
        G<int>(obj + 0x88) = int(brake);
        G<int>(obj + 0x8c) = b;
        G<int>(obj + 0x74) = (x + unit / 2) / unit;
        G<int>(obj + 0x90) = (y + unit / 2) / unit;
        return;
    }
    if (gas) {
        G<int>(obj + 0x6c) = 1;
        if (a <= 0xb8) {
            a += 10;
            if (a >= 0xa0) a = 0xb8;
        }
    } else {
        if (a < 0xb0) {
            a -= int(std::uint32_t(a) >> 4);
            if (a < 0x6f) a = 0x38;
        } else {
            a -= 1;
        }
        G<int>(obj + 0x6c) = 0;
    }
    G<int>(obj + 0x74) = a;
    int b = G<int>(obj + 0x90);
    G<int>(obj + 0x8c) = b;
    if (brake) {
        G<int>(obj + 0x88) = 1;
        if (b <= 0xb8) b += 40;
    } else {
        b -= int(std::uint32_t(b) >> 1);
        if (b < 0x38) b = 0x38;
        G<int>(obj + 0x88) = 0;
    }
    G<int>(obj + 0x90) = b;
}

// 0x0602fda4's digital steering: left (+0xa0 = 1) moves +0xac a seventh of the way to -112, right (+0xa4 = 1) to
// +112, each from 0 when it was on the other side; neither clears +0xa8, and +0xac, +0xa0, +0xa4 when +0xac was set.
// At 60 (D0007) every sub-step: the seventh of the way as its cube-root share, rounded (truncated, three steps fell a
// unit a tick short of the tick's truncated seventh: 15 of the first tick's 16 from the centre, the steer 0.94 of the
// original's; D0007 "Handling at 60"), and at least 1 while the seventh would still move: the wheel stops at the
// original's 6 short of the end, on either side.
int toward(int s, int target) {
    if (!rate::thirds()) return s + f_0602eccc(7, target - s);
    const int d = target - s;
    const std::uint64_t share = rate::ease_q32(0x2492);
    // A new turn starts at centre with an exact 112 / 7 in the
    // original. Round the first step to nearest so 6 + 5 + 5 reaches 16.
    const std::int64_t rounding = s == 0 ? 0x80000000LL : 0x55555555LL;
    const std::int64_t m = (std::int64_t(d < 0 ? -d : d) * std::int64_t(share) + rounding) >> 32;
    int step = int(d < 0 ? -m : m);
    if (step == 0 && (d >= 7 || d <= -7)) step = d > 0 ? 1 : -1;
    return s + step;
}

void race_steer(std::uint32_t obj, bool left, bool right) {
    if (left) {
        G<int>(obj + 0xa4) = 0;
        G<int>(obj + 0xa0) = 1;
        int s = G<int>(obj + 0xac);
        if (s > 0) {
            s >>= 1;
            if (-50 > s) {
                G<int>(obj + 0xac) = s;
                return;
            }
            s = 0;
        }
        G<int>(obj + 0xac) = toward(s, -112);
    } else if (right) {
        G<int>(obj + 0xa0) = 0;
        G<int>(obj + 0xa4) = 1;
        int s = G<int>(obj + 0xac);
        if (s < 0) {
            s >>= 1;
            if (s > 50) {
                G<int>(obj + 0xac) = s;
                return;
            }
            s = 0;
        }
        G<int>(obj + 0xac) = toward(s, 112);
    } else {
        G<int>(obj + 0xa8) = 0;
        if (G<int>(obj + 0xac).get() == 0) return;
        G<int>(obj + 0xac) = 0;
        G<int>(obj + 0xa0) = 0;
        G<int>(obj + 0xa4) = 0;
    }
}

}  // namespace

// 0x0602fda4: the player's controls in the race (0x0607e944). Replaying (0x0607ed8c): the record byte at 0x0607ed90 +
// 0x0607ed88 gives the gear +0xde (bits 0-1), accelerator 0x80, brake 0x40 and, unless the record's first byte is set
// (analog: the next byte - 128 is the wheel +0xac), left 0x20 / right 0x10; the index moves past the byte(s). Live:
// the gear as 0x060302c6; the accelerator 0x0608188c and brake 0x0608188e held (0x06063d98); the wheel: with the analog
// pad (+0x9e) +0xac = the byte 0x06063d9c (inverted when 0x06078663 is 0) - 128, else the buttons 0x06063f48 (left) /
// 0x06063f4a (right); the byte (gear | 0x80 | 0x40 | 0x20 | 0x10) and, analog, the wheel byte are recorded, the index
// stepping by 2 up to 0x2af6.
// The race record at 60 (D0007): the game keeps one byte pair a tick at 0x0607ed90 + index; the pairs of sub-steps 1
// and 2 go to Machine::Rate::sub_record (snapshotted), checked against the tick's pair when played back, so a record
// made at 30, or rewritten since, plays its tick's pair on all three sub-steps.
namespace {

std::array<std::uint8_t, 8>* sub_entry(std::uint32_t slot, bool grow) {
    auto& v = rate::state().sub_record;
    const std::size_t i = slot / 2;
    if (i >= v.size()) {
        if (!grow) return nullptr;
        v.resize(i + 1);
    }
    return &v[i];
}

}  // namespace

void record_tick(std::uint32_t slot) {
    rate::state().record_slot = slot;
    if (!rate::thirds()) {
        if (auto* e = sub_entry(slot, false)) (*e)[6] = 0;
        return;
    }
    *sub_entry(slot, true) = {G<byte>(0x0607ed90 + slot).get(), G<byte>(0x0607ed90 + slot + 1).get(), 0, 0, 0, 0, 0, 0};
}

void record_sub(std::uint8_t rec, std::uint8_t wheel) {
    const int sub = rate::sub();
    auto* e = sub_entry(rate::state().record_slot, false);
    if (sub == 0 || !e) return;
    (*e)[2 * sub] = rec;
    (*e)[2 * sub + 1] = wheel;
    (*e)[6] = std::uint8_t((*e)[6] | (1 << (sub - 1)));
}

void replay_pair(std::uint8_t& rec, std::uint8_t& wheel) {
    sat::Machine::Rate& r = rate::state();
    const int sub = rate::sub();
    if (sub == 0) {
        const std::uint32_t slot = G<uint>(0x0607ed88);
        r.replay_slot = slot;
        rec = G<byte>(0x0607ed90 + slot);
        wheel = G<byte>(0x0607ed90 + slot + 1);
        r.replay_sub = {};
        if (const auto* e = sub_entry(slot, false); e && (*e)[0] == rec && (*e)[1] == wheel) r.replay_sub = *e;
        return;
    }
    rec = G<byte>(0x0607ed90 + r.replay_slot);
    wheel = G<byte>(0x0607ed90 + r.replay_slot + 1);
    if ((r.replay_sub[6] & (1 << (sub - 1))) != 0) {
        rec = r.replay_sub[2 * sub];
        wheel = r.replay_sub[2 * sub + 1];
    }
}

void f_0602fda4() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    // At 60 (D0007) the controls act every sub-step (the ramps in race_pedals / race_steer); the record's index moves
    // on sub-step 0 (record_tick / replay_pair).
    const bool tick = rate::full();
    if (G<ushort>(0x0607ed8c).get() != 0) {
        std::uint8_t b = 0, w = 0;
        replay_pair(b, w);
        G<ushort>(obj + 0xde) = ushort(b & 3);
        race_pedals(obj, (b & 0x80) != 0, (b & 0x40) != 0);
        if (G<byte>(0x0607ed90).get() != 0) {
            G<int>(obj + 0xac) = int(w) - 0x80;
        } else {
            race_steer(obj, (b & 0x20) != 0, (b & 0x10) != 0);
        }
        if (tick) G<uint>(0x0607ed88) = G<uint>(0x0607ed88).get() + 2;
        return;
    }
    const std::uint32_t edge = G<ushort>(0x06063d9a), held = G<ushort>(0x06063d98);
    const short up = G<short>(0x0608188a);
    if (up > 0) {
        const short gear = G<short>(obj + 0xde);
        if ((edge & std::uint32_t(int(up))) != 0) {
            G<short>(obj + 0xde) = short(gear != 0 ? gear - 1 : gear);
        } else if ((edge & std::uint32_t(int(G<short>(0x06081888).get()))) != 0) {
            G<short>(obj + 0xde) = short(gear != 3 ? gear + 1 : gear);
        }
    } else if ((edge & std::uint32_t(int(G<short>(0x06081896).get()))) != 0) {
        G<short>(obj + 0xde) = 3;
    } else if ((edge & std::uint32_t(int(G<short>(0x06081894).get()))) != 0) {
        G<short>(obj + 0xde) = 2;
    } else if ((edge & std::uint32_t(int(G<short>(0x06081892).get()))) != 0) {
        G<short>(obj + 0xde) = 1;
    } else if ((edge & std::uint32_t(int(G<short>(0x06081890).get()))) != 0) {
        G<short>(obj + 0xde) = 0;
    }
    std::uint8_t rec = std::uint8_t(G<ushort>(obj + 0xde).get());
    const bool gas = (held & std::uint32_t(int(G<short>(0x0608188c).get()))) != 0;
    const bool brake = (held & std::uint32_t(int(G<short>(0x0608188e).get()))) != 0;
    if (gas) rec |= 0x80;
    if (brake) rec |= 0x40;
    race_pedals(obj, gas, brake);
    bool analog = false;
    std::uint8_t wheel = 0;
    if (G<short>(obj + 0x9e).get() != 0) {
        analog = true;
        std::uint32_t v = G<ushort>(0x06063d9c);
        if (G<byte>(0x06078663).get() == 0) v = ~v;
        wheel = std::uint8_t(v);
        G<int>(obj + 0xac) = int(wheel) - 0x80;
    } else {
        const bool left = (held & std::uint32_t(int(G<short>(0x06063f48).get()))) != 0;
        const bool right = !left && (held & G<ushort>(0x06063f4a).get()) != 0;
        if (left) rec |= 0x20;
        if (right) rec |= 0x10;
        race_steer(obj, left, right);
    }
    if (!tick) {
        record_sub(rec, wheel);
        return;
    }
    std::uint32_t index = G<uint>(0x0607ed88);
    G<byte>(0x0607ed90 + index) = rec;
    if (analog) G<byte>(0x0607ed90 + index + 1) = wheel;
    record_tick(index);
    index += 2;
    if (int(index) > 0x2af6) index -= 2;
    G<uint>(0x0607ed88) = index;
}

// 0x0602f7bc: the timers +0x166, +0x152 (halfwords) and +0x208 count down to 0.
void f_0602f7bc() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    if (G<short>(obj + 0x166).get() != 0 && rate::elapsed(obj + 0x166, G<short>(obj + 0x166).get()))
        G<short>(obj + 0x166) = short(G<short>(obj + 0x166).get() - 1);
    if (G<short>(obj + 0x152).get() != 0 && rate::elapsed(obj + 0x152, G<short>(obj + 0x152).get()))
        G<short>(obj + 0x152) = short(G<short>(obj + 0x152).get() - 1);
    if (G<int>(obj + 0x208).get() != 0 && rate::elapsed(obj + 0x208, G<int>(obj + 0x208).get()))
        G<int>(obj + 0x208) = G<int>(obj + 0x208).get() - 1;
}

// 0x0602f7ea: the player's car sounds (0x0607e944): the course's skid zones (count and offset at 0x0602fd3c[course],
// section ranges from 0x0602fd48) start the skid loop 0xae0601ff (type 4, flag 0x4000 of +0) above speed 0x100000
// and stop it (0xae0600ff) outside them; the engine pitch (type 1) from +0xe4 (0x708..0x2134) as ((p - 0x708) << 7) /
// 0x14b4, 1..0x7f; the gear crunch on +0x166 = 10 (0xae111eff, 0xae1142ff with 0x0605d241) or 3 (0xae111cff /
// 0xae1140ff) without a spin; the crash 0xae111bff / 0xae113fff at +0xb8 = 0x2c; the type-3 flag: 0 when the
// countdown byte 0x0602fd9f runs out, 1 (the byte set to 10) with +0xc moving and the brake +0x84 above 200; the
// speed parameter (type 2).
void f_0602f7ea() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    const std::uint32_t entry = 0x0602fd3c + G<uint>(0x0607ead8).get() * 4;
    int count = G<short>(entry);
    if (count != 0) {
        const int section = G<int>(obj + 0x1ec);
        std::uint32_t range = 0x0602fd48 + std::uint32_t(int(G<short>(entry + 2).get()));
        bool inside = false;
        for (; count != 0; --count, range += 4) {
            if (G<short>(range).get() <= section && section <= G<short>(range + 2).get()) {
                inside = true;
                break;
            }
        }
        const std::uint32_t flags = G<uint>(obj);
        if (inside) {
            if (G<int>(obj + 0x14).get() > 0x100000 && (flags & 0x4000) == 0) {
                G<uint>(obj) = flags | 0x4000;
                f_0601d5f4(4, 0xae0601ff);
            }
        } else if ((flags & 0x4000) != 0) {
            G<uint>(obj) = flags & ~0x4000u;
            f_0601d5f4(4, 0xae0600ff);
        }
    }
    const int pitch = clamp_to(G<int>(obj + 0xe4), 0x708, 0x2134);
    const int note = f_0602eccc(0x14b4, int(std::uint32_t((pitch - 0x708) << 8) >> 1));
    f_0601d5f4(1, std::uint32_t(note > 1 ? (note < 0x7f ? note : 0x7f) : 1));
    const bool alt = G<byte>(0x0605d241).get() != 0;
    if (G<int>(obj + 0x1bc).get() == 0) {
        const short change = G<short>(obj + 0x166);
        if (change == 10)
            f_0601d5f4(0, alt ? 0xae1142ff : 0xae111eff);
        else if (change == 3)
            f_0601d5f4(0, alt ? 0xae1140ff : 0xae111cff);
    }
    if (G<int>(obj + 0xb8).get() == 0x2c) f_0601d5f4(0, alt ? 0xae113fff : 0xae111bff);
    const std::uint8_t timer = G<byte>(0x0602fd9f);
    bool send = false;
    std::uint32_t flag = 0;
    if (timer != 0) {
        G<byte>(0x0602fd9f) = byte(timer - 1);
        send = timer == 1;
    }
    if (!send && G<int>(obj + 0xc).get() != 0 && G<int>(obj + 0x84).get() > 200) {
        G<byte>(0x0602fd9f) = 10;
        send = true;
        flag = 1;
    }
    if (send) f_0601d5f4(3, flag);
    speed_sound(obj);
}

}  // namespace spe::game
