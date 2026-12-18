// 0x06030000-0x06030FFF.
#include "game/fixed.h"
#include "game/functions.h"
#include "game/game.h"
#include "game/rate.h"

namespace spe::game {

namespace {

// 0x060302c6's pedals: the accelerator +0x74 rises by 4 to 0xbc at most (+0x6c = 1) or falls by 2 to 0x38 (+0x6c = 0);
// the brake +0x90 (old value in +0x8c) rises by 5 to 0xbd at most, +0x88 = 1, or 0x38 when the accelerator is up, or
// falls by 5 to 0x38 (+0x88 = 0).
void pedals(std::uint32_t obj, bool gas, bool brake) {
    // (At 60, D0007: every sub-step, the steps by thirds.)
    int pressed = 1;
    if (gas) {
        G<int>(obj + 0x6c) = 1;
        if (G<int>(obj + 0x74).get() <= 0xb8) G<int>(obj + 0x74) = G<int>(obj + 0x74).get() + rate::integrate(obj, &rate::Car::throttle, 4);
    } else {
        pressed = 0x38;
        G<int>(obj + 0x74) = std::max(G<int>(obj + 0x74).get() - rate::integrate(obj, &rate::Car::throttle, 2), 0x38);
        G<int>(obj + 0x6c) = 0;
    }
    const int b = G<int>(obj + 0x90);
    G<int>(obj + 0x8c) = b;
    if (brake) {
        G<int>(obj + 0x88) = pressed;
        G<int>(obj + 0x90) = b <= 0xb8 ? b + rate::integrate(obj, &rate::Car::brake, 5) : b;
    } else {
        G<int>(obj + 0x90) = std::max(b - rate::integrate(obj, &rate::Car::brake, 5), 0x38);
        G<int>(obj + 0x88) = 0;
    }
}

}  // namespace

// 0x060302c6: the player's controls (0x0607e944). Replaying a ghost (0x0607ed8c): the record byte at 0x0607ed90 +
// 0x0607ed88 (index += 2) gives the gear (bits 0-1, +0xde), accelerator (0x80) and brake (0x40). Live: with the
// shift-up/down buttons (0x0608188a / 0x06081888) configured the gear +0xde steps within 0..3, else the four gear
// buttons 0x06081896/94/92/90 pick 3/2/1/0 (pad edges 0x06063d9a); the accelerator 0x0608188c and brake 0x0608188e
// held (0x06063d98); the byte (gear | 0x80 | 0x40) is recorded at 0x0607ed90 + 0x0607ed88, the index stepping by 2
// below 0x2af6.
void f_060302c6() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    // At 60 (D0007) the controls act every sub-step and the record moves on sub-step 0, as the race's 0x0602fda4.
    const bool tick = rate::full();
    if (G<ushort>(0x0607ed8c).get() != 0) {
        std::uint8_t b = 0, w = 0;
        replay_pair(b, w);
        if (tick) G<uint>(0x0607ed88) = G<uint>(0x0607ed88).get() + 2;
        G<ushort>(obj + 0xde) = ushort(b & 3);
        pedals(obj, (b & 0x80) != 0, (b & 0x40) != 0);
        return;
    }
    const std::uint32_t edge = G<ushort>(0x06063d9a);
    const std::uint16_t held = G<ushort>(0x06063d98);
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
    std::uint8_t b = std::uint8_t(G<ushort>(obj + 0xde).get());
    const bool gas = (held & G<ushort>(0x0608188c).get()) != 0;
    const bool brake = (held & G<ushort>(0x0608188e).get()) != 0;
    if (gas) b |= 0x80;
    if (brake) b |= 0x40;
    pedals(obj, gas, brake);
    if (!tick) {
        record_sub(b, 0);
        return;
    }
    const std::uint32_t index = G<uint>(0x0607ed88);
    G<byte>(0x0607ed90 + index) = b;
    record_tick(index);
    G<uint>(0x0607ed88) = int(index + 2) < 0x2af6 ? index + 2 : index;
}

// 0x06030a06: the current object's (0x0607e940) halfword timer +0x250 counts down; when it reaches 0, +0x80 is set to
// 0xffff0000 and, if flag 0x00200000 of the word at +0x160 is set, +0x1e4 = +0x1ec and +0x28 = +0x30.
void f_06030a06() {
    const std::uint32_t obj = G<uint>(0x0607e940);
    short timer = G<short>(obj + 0x250).get();
    if (timer == 0) return;
    // The original decrements before spin_move reads the drag curve.
    // Enter sample 9 on the first update after impact, then spend 50 ms
    // on each sample. A new hit restarts the curve at any replay phase.
    if (timer == 10 && rate::thirds()) rate::state().motion.timers.erase(obj + 0x250);
    else if (!rate::elapsed(obj + 0x250, timer)) return;
    G<short>(obj + 0x250) = --timer;
    if (timer != 0) return;
    G<uint>(obj + 0x80) = 0xffff0000;
    if ((G<uint>(obj + 0x160).get() & 0x00200000) != 0) {
        G<uint>(obj + 0x1e4) = G<uint>(obj + 0x1ec).get();
        G<uint>(obj + 0x28) = G<uint>(obj + 0x30).get();
    }
}

namespace {

// 0x0603053c's turn word for the wall continuation 0x06030b68: the probe's angle (+0x10), turned half a circle when
// the object's angle +0x30 (plus `bias`) differs from it (plus 0x4000) by 0x4000..0xc000 (absolute, low 16 bits),
// plus `add`, as a word at 0x06030fbc.
void set_turn(std::uint32_t obj, std::uint32_t probe, std::int32_t bias, std::int32_t add) {
    std::int32_t angle = G<int>(probe + 0x10).get();
    std::int32_t d = G<int>(obj + 0x30).get() + bias - (angle + 0x4000);
    if (d < 0) d = -d;
    const std::int32_t low = std::int32_t(std::uint32_t(d) & 0xffff);
    if (low >= 0x4000 && low <= 0xc000) angle += 0x8000;
    G<ushort>(0x06030fbc) = ushort(angle + add);
}

}  // namespace

// 0x0603053c (r4 = a word kept at 0x06030fbe): the wall contact of the current object (0x0607e940) from the face flags
// its four probes left in +0x120..+0x12c (by 0x06027ca4: probes 0x06063e9c, 0x06063eb0, 0x06063ec4, 0x06063ed8). With
// no probe on a flag-0x80 face nothing happens, nor when all four share flag 1. All four with flag 0x80: 0x06030a9c on
// probe 0x06063ec4. All four with flag 4: the word +0x16c = 15. Otherwise +0x208 = 8 and, by which probes have flag
// 0x80 (bits 1, 2, 4, 8 for +0x120..+0x12c), the turn word 0x06030fbc is set from one probe's angle and 0x06030b68 runs
// for it: probes 0+1 (3): 0x06063e9c (index 0, the object's angle biased by 0x8000); 2+3 (12): 0x06063ec4 (index 2);
// else a mask with 2 or 8 (and not 1 and 4 both, or neither): 0x06063eb0 (1) when bit 2, else 0x06063ed8 (3), +0x4000;
// otherwise 0x06063e9c (0) when bit 1, else 0x06063ec4 (2), -0x4000. 0x06030a9c and 0x06030b68 are continuations of
// this routine (entered by bra with its frame and r14 = the object).
void f_0603053c(undefined2 param_1) {
    G<ushort>(0x06030fbe) = param_1;
    const std::uint32_t obj = G<uint>(0x0607e940).get();
    const std::uint32_t f0 = G<uint>(obj + 0x120).get(), f1 = G<uint>(obj + 0x124).get();
    const std::uint32_t f2 = G<uint>(obj + 0x128).get(), f3 = G<uint>(obj + 0x12c).get();
    if (((f0 | f1 | f2 | f3) & 0x80) == 0) return;
    const std::uint32_t all = f3 & f2 & f1 & f0;
    if ((all & 1) != 0) return;
    if ((all & 0x80) != 0) {
        f_06030a9c(P<int>(0x06063ec4), G<int>(0x06063ec4 + 0x10).get());
        return;
    }
    if ((all & 4) != 0) {
        G<ushort>(obj + 0x16c) = 15;
        return;
    }
    std::uint32_t bits = 0;
    if ((f0 & 0x80) != 0) bits += 1;
    if ((f1 & 0x80) != 0) bits += 2;
    if ((f2 & 0x80) != 0) bits += 4;
    if ((f3 & 0x80) != 0) bits += 8;
    G<uint>(obj + 0x208) = 8;
    std::uint32_t probe;
    int index;
    if (bits == 3) {
        probe = 0x06063e9c;
        index = 0;
        set_turn(obj, probe, 0x8000, 0x4000);
    } else if (bits == 12) {
        probe = 0x06063ec4;
        index = 2;
        set_turn(obj, probe, 0, 0x4000);
    } else {
        const bool side = (bits & 5) != 5 && ((bits & 5) == 0 || (bits & 10) != 0);
        if (side) {
            const bool b2 = (bits & 2) != 0;
            probe = b2 ? 0x06063eb0 : 0x06063ed8;
            index = b2 ? 1 : 3;
            set_turn(obj, probe, 0x4000, 0x4000);
        } else {
            const bool b1 = (bits & 1) != 0;
            probe = b1 ? 0x06063e9c : 0x06063ec4;
            index = b1 ? 0 : 2;
            set_turn(obj, probe, 0x4000, std::int32_t(0xc000));
        }
    }
    f_06030b68(index, G<int>(probe + 0x10).get(), P<int>(probe));
}

namespace {

// A wall line of the course table 0x060a6000 (52-byte records, by a probe's word +14): a = +16, c = +20; flag 0x01000000
// of +0 clear: the line a*x + z + c = 0, set: a*x + c = 0 (x = -c / a); bit 8 of +0 says which side is inside.
struct WallLine {
    std::uint32_t at;
    std::int32_t a, c;
    bool z_line;
};

WallLine wall_line(std::int16_t index) {
    const std::uint32_t at = 0x060a6000 + std::uint32_t(std::int32_t(index) * 52);
    return {at, G<int>(at + 16).get(), G<int>(at + 20).get(), (G<uint>(at).get() & 0x01000000) == 0};
}

// 1 when the object (+0x10, +0x18) is on the line's wrong side (the sign of a*x + c [+ z] against bit 8 of +0).
int wall_side(std::uint32_t obj, const WallLine& w) {
    std::int32_t v = std::int32_t(std::uint32_t(sh2::fixmul(w.a, G<int>(obj + 0x10).get())) + std::uint32_t(w.c));
    if (w.z_line) v = std::int32_t(std::uint32_t(v) + std::uint32_t(G<int>(obj + 0x18).get()));
    const int below = v > 0 ? 0 : 1;
    const int inside = int((G<uint>(w.at).get() >> 8) & 1);
    return below != inside ? 1 : 0;
}

// The object's distance to the line (0x06030cbe..0x06030dfa): |z + c| for a = 0, |x + c / a| for an x line, else the
// foot of the perpendicular (in 1/256 units when the product is large) and max + min / 4 of the two offsets.
std::int32_t wall_dist(std::uint32_t obj, const WallLine& w) {
    const std::int32_t x = G<int>(obj + 0x10).get(), z = G<int>(obj + 0x18).get();
    auto absv = [](std::int32_t v) { return v > 0 ? v : std::int32_t(0u - std::uint32_t(v)); };
    if (w.a == 0) return absv(std::int32_t(std::uint32_t(z) + std::uint32_t(w.c)));
    if (!w.z_line) {
        const std::int32_t at = f_0602755c(std::int32_t(0u - std::uint32_t(w.c)), w.a);
        return absv(std::int32_t(std::uint32_t(x) - std::uint32_t(at)));
    }
    const std::int32_t na = std::int32_t(0u - std::uint32_t(w.a));
    const std::int64_t p = std::int64_t(std::int32_t(std::uint32_t(z) + std::uint32_t(w.c))) * na;
    const std::int32_t mach = std::int32_t(p >> 32);
    const std::int32_t den = std::int32_t(0x10000u + std::uint32_t(sh2::fixmul(na, na)));
    std::int32_t px;
    if (mach < 0x7fff && mach > -0x7fff) {
        px = f_0602755c(std::int32_t(std::uint32_t(x) + std::uint32_t(sh2::mid(p))), den);
    } else {
        const std::int32_t t = std::int32_t(std::uint32_t(std::uint64_t(p) >> 24));
        px = std::int32_t(std::uint32_t(f_0602755c(std::int32_t(std::uint32_t(x >> 8) + std::uint32_t(t)), den)) << 8);
    }
    const std::int32_t pz =
        std::int32_t(std::uint32_t(sh2::fixmul(na, px)) - std::uint32_t(w.c));
    const std::int32_t dx = absv(std::int32_t(std::uint32_t(px) - std::uint32_t(x)));
    const std::int32_t dz = absv(std::int32_t(std::uint32_t(pz) - std::uint32_t(z)));
    return dz > dx ? dz + (dx >> 2) : (dz >> 2) + dx;
}

// The heading fold of the hard hits (0x0603072e, 0x06030a9c): the heading +0x28 against `angle`, folded into a
// quarter turn and grown by a quarter, kept at +0x24c; the heading less it at +0x248 (returned), +0x250 = 10.
std::int32_t bounce_heading(std::uint32_t obj, std::int32_t angle) {
    const std::int32_t heading = G<int>(obj + 0x28).get();
    std::int32_t d = std::int16_t(heading - angle);
    if (d < 0) d += 0x8000;
    if (d > 0x4000) d -= 0x8000;
    d += d >> 2;
    G<int>(obj + 0x24c) = d;
    const std::int32_t out = std::int32_t(std::uint32_t(heading) - std::uint32_t(d));
    G<int>(obj + 0x248) = out;
    G<short>(obj + 0x250) = 10;
    return out;
}

}  // namespace

// 0x06030dfe (a continuation; r14 = the current object): the wall push. `amount` is 0x13333, or for a hard hit
// 0x38000 times |sin(+0x30 - angle)|; on the wrong side (`side`) the distance is taken off it (none left: no push),
// else added. The object moves by it along minus the turn word 0x06030fbc (old position kept at +0x38/+0x3c), and its
// speed +0xc is scaled by 0xdeb8, or 0xfae1 (+0x7c 6..7), or 0xc000 (+0x7c 8 and up).
void f_06030dfe(int side, int hard, int angle, int dist) {
    const std::uint32_t obj = G<uint>(0x0607e940);
    std::int32_t amount = 0x13333;
    if (hard != 0) {
        std::int32_t s = f_06027348(G<int>(obj + 0x30).get() - angle);
        if (s < 0) s = -s;
        amount = sh2::fixmul(s, 0x38000);
    }
    if (side > 0) {
        amount -= dist;
        if (amount <= 0) return;
    } else {
        amount += dist;
    }
    const std::int32_t turn = -std::int32_t(G<short>(0x06030fbc).get());
    const std::int32_t x = G<int>(obj + 0x10).get(), z = G<int>(obj + 0x18).get();
    G<int>(obj + 0x38) = x;
    G<int>(obj + 0x3c) = z;
    const std::int32_t c = f_06027344(turn);
    const std::int32_t s = f_06027348(turn);
    G<int>(obj + 0x10) = x + sh2::fixmul(s, amount);
    G<int>(obj + 0x18) = z + sh2::fixmul(c, amount);
    const std::int16_t k = G<short>(obj + 0x7c).get();
    const std::int32_t m = k >= 8 ? 0xc000 : k >= 6 ? 0xfae1 : 0xdeb8;
    // A scrape starts its own loss interval on contact.
    if (rate::impact(obj, 63)) G<int>(obj + 0xc) = sh2::fixmul(m, G<int>(obj + 0xc).get());
}

// 0x06030a9c (a continuation of 0x0603053c; r7 = the probe, r6 = its angle): all four probes on a wall face. The
// bounce heading (+0x248, +0x24c, +0x250), the crash cue 0x0607866d = 15, 0x06089595 = 1, +0x214 |= 0xcc; the hit
// (0x06008460) unless 0x06030fbe is set (then flag 0x08000000); the turn word 0x06030fbc = the new heading; then the
// push from the probe's wall line (0x06030dfe, not hard, inside).
void f_06030a9c(Ptr<int> probe, int angle) {
    const std::uint32_t obj = G<uint>(0x0607e940);
    const std::int32_t heading = bounce_heading(obj, angle);
    G<byte>(0x0607866d) = 15;
    G<byte>(0x06089595) = 1;
    G<uint>(obj + 0x214) = G<uint>(obj + 0x214).get() | 0xcc;
    const WallLine w = wall_line(G<short>(probe.addr + 14).get());
    if (G<short>(0x06030fbe).get() != 0) G<uint>(obj) = G<uint>(obj).get() | 0x08000000;
    else if (rate::impact(obj, 62)) f_06008460(0);
    G<ushort>(0x06030fbc) = ushort(heading);
    f_06030dfe(0, 0, angle, wall_dist(obj, w));
}

// 0x0603072e (a continuation; r4 = the probe index, r5 = its angle, r7 = the probe): a hard wall hit, once per angle
// (+0x80). The crash cue 0x0607866d (index 0..3: 1, 2, 4, 8; table 0x06030f1c), 0x06089595 = 1, above speed 100 (+8)
// the hit bits 0x88/0x44/0x22/0x11 into +0x214; the bounce heading; unless scripted (+0xbc), by the crash count
// (+0x1d4 & 15) the speed limits 0x06030f74 (big hit, 0x06008460) and 0x06030f98 (small hit, 0x06008418), each replaced
// by flag 0x08000000 when 0x06030fbe is set; then the hard push (0x06030dfe).
void f_0603072e(int index, int angle, Ptr<int> probe) {
    const std::uint32_t obj = G<uint>(0x0607e940);
    if (angle == G<int>(obj + 0x80).get()) return;
    G<int>(obj + 0x80) = angle;
    static constexpr std::uint8_t kCue[4] = {1, 2, 4, 8};
    static constexpr std::uint32_t kBits[4] = {0x88, 0x44, 0x22, 0x11};
    const int i = index & 3;
    G<byte>(0x0607866d) = kCue[i];
    G<byte>(0x06089595) = 1;
    if (G<int>(obj + 8).get() > 100) G<uint>(obj + 0x214) = G<uint>(obj + 0x214).get() | kBits[i];
    bounce_heading(obj, G<int>(probe.addr + 0x10).get());
    const WallLine w = wall_line(G<short>(probe.addr + 14).get());
    if (G<uint>(obj + 0xbc).get() == 0) {
        const std::uint32_t n = (G<uint>(obj + 0x1d4).get() & 0xf) * 2;
        const std::int32_t big = G<short>(0x06030f74 + n).get(), small = G<short>(0x06030f98 + n).get();
        const std::int32_t speed = G<int>(obj + 8).get();
        const bool hit_big = speed >= big, hit_small = !hit_big && speed > small;
        if (hit_big || hit_small) {
            if (G<short>(0x06030fbe).get() != 0) G<uint>(obj) = G<uint>(obj).get() | 0x08000000;
            else if (hit_big) f_06008460(0);
            else f_06008418();
        }
    }
    f_06030dfe(wall_side(obj, w), 1, angle, wall_dist(obj, w));
}

// 0x06030b68 (a continuation of 0x0603053c; r4 = the probe index, r5 = its angle, r7 = the probe): the wall contact.
// Between 0x1000 and 0x6fff off the heading +0x28 (either way) it is a hard hit (0x0603072e). Else a glance:
// 0x06089595 = 1, +0x150 = 4, by index the flag 0x40/0x80/0x100/0x200 on +0, +0x260 = 0/2/1/3, the probe
// 0x06063e9c/eb0/ec4/ed8 and its scrape byte 0x0602fd9b (0, 2) or 0x0602fd9c (1, 3) = 5 when clear; the heading
// +0x28 and +0x30 take the probe's angle (turned half a circle when 0x4000..0xc000 off); then the push (0x06030dfe).
void f_06030b68(int index, int angle, Ptr<int> probe) {
    const std::uint32_t obj = G<uint>(0x0607e940);
    const std::int32_t d = std::int16_t(angle - G<int>(obj + 0x28).get());
    if ((d > 0x1000 && d < 0x6fff) || (d < -0x1000 && d > -0x6fff)) {
        f_0603072e(index, angle, probe);
        return;
    }
    G<byte>(0x06089595) = 1;
    G<short>(obj + 0x150) = 4;
    struct Glance {
        std::uint32_t flag, slot, probe, scrape;
    };
    static constexpr Glance kGlance[4] = {{0x40, 0, 0x06063e9c, 0x0602fd9b},
                                          {0x80, 2, 0x06063eb0, 0x0602fd9c},
                                          {0x100, 1, 0x06063ec4, 0x0602fd9b},
                                          {0x200, 3, 0x06063ed8, 0x0602fd9c}};
    const Glance& g = kGlance[index >= 0 && index <= 2 ? index : 3];
    G<uint>(obj) = G<uint>(obj).get() | g.flag;
    G<uint>(obj + 0x260) = g.slot;
    const std::int16_t line = G<short>(g.probe + 14).get();
    std::int32_t pa = G<int>(g.probe + 0x10).get();
    if (G<byte>(g.scrape).get() == 0) G<byte>(g.scrape) = 5;
    std::int32_t off = G<int>(obj + 0x28).get() - pa;
    if (off < 0) off = -off;
    if (off >= 0x4000 && off <= 0xc000) pa += 0x8000;
    pa = std::int16_t(pa);
    G<int>(obj + 0x30) = pa;
    G<int>(obj + 0x28) = pa;
    const WallLine w = wall_line(line);
    f_06030dfe(wall_side(obj, w), 0, 0, wall_dist(obj, w));
}

// 0x06030ee0: the current object's halfword +0x150 counts down to 0.
void f_06030ee0() {
    const std::uint32_t obj = G<uint>(0x0607e940);
    const int timer = G<short>(obj + 0x150);
    if (timer > 0 && rate::elapsed(obj + 0x150, timer)) G<short>(obj + 0x150) = short(timer - 1);
}

// 0x06030fc0 (r4 = the player's car A, r5 = another car B, r6 = the caller's distance measure): the contact of the
// player with another car, when A is the faster (+0xc); else 0x0603136e. `a` is minus the direction from A to B now
// (0x0602744c, +0x10/+0x18), `a_old` the same from the old positions (+0x38/+0x3c). From A's heading +0x30: `side_old`
// and `side` (the half-turn side of a_old and a, the latter after 0x06031340), `swap` when they differ; the folded
// difference to a gives the cosine `c` and its 0x200 step `k`; `glance` when k is within 11..54. The extents are the
// 0x0605bcc8 entries by k and by B's heading +0x30 against a: a glancing contact that changed side pushes by `dist`,
// else by the overlap (extents - dist; none ends it). Then by the headings +0x28 (opposed: more than a quarter turn
// apart): above 0x42aaa of closing speed (sum opposed, difference aligned) B gets flag 0x08000000 and the player's hit
// runs (0x06008460, +0x214 = 0xcc); aligned and not glancing, A gets flag 0x10000000 (side) or 0x20000000 when the
// difference reaches half the r2 the SH-2 holds (0x21555, or what 0x06008460 left); else, with A's heading within a
// quarter turn of a, glancing gives B A's heading and +0x208 = 8, and a quarter of the speed difference times
// sin(A28 - a), halved, goes from A's speed to B's +0x194. A glancing contact sets A's flag 0x40/0x100 (side) or
// 0x80/0x200 (by 0x06031a24), its sound byte 0x0602fd98/99 to 3 when clear, and pushes along A's heading + a quarter
// turn on its side (c * amount, + 0xd999 when it changed side); else the byte 0x0602fd9a is set to 3 when clear. By
// A's +0x7c (8 and up: B only; 6-7: A only; less: B 3/4, A 1/4) both are pushed apart along that angle, the old
// positions saved at +0x38/+0x3c.
void f_06030fc0(Ptr<uint> a_, Ptr<uint> b_, int dist) {
    const std::uint32_t A = a_.addr, B = b_.addr;
    if (!(G<int>(A + 0xc).get() > G<int>(B + 0xc).get())) {
        f_0603136e(a_, b_, dist);
        return;
    }
    const int a = short(-f_0602744c(G<int>(B + 0x10).get() - G<int>(A + 0x10).get(),
                                    G<int>(B + 0x18).get() - G<int>(A + 0x18).get()));
    const int a_old = short(-f_0602744c(G<int>(B + 0x38).get() - G<int>(A + 0x38).get(),
                                        G<int>(B + 0x3c).get() - G<int>(A + 0x3c).get()));
    auto diff = [](std::uint32_t heading, int angle) {
        std::int32_t r = std::int32_t(heading - ((std::uint32_t(angle) & 0xffff) | 0x10000u));
        if (r <= 0) r = -r;
        return std::uint32_t(r) & 0xffff;
    };
    std::uint32_t r1 = diff(G<uint>(A + 0x30).get(), a_old);
    bool side_old = true;
    if (r1 >= 0x8000) side_old = false;
    r1 = diff(G<uint>(A + 0x30).get(), a);
    f_06031340(r1);
    bool side = true;
    if (r1 >= 0x8000) {
        r1 -= 0x8000;
        side = false;
    }
    const bool swap = side_old != side;
    const int c = f_06027348(int(r1));
    std::uint32_t r2 = (G<uint>(B + 0x30).get() - std::uint32_t(a)) & 0xffff;
    if (r2 >= 0x8000) r2 -= 0x8000;
    const std::uint32_t k = r1 >> 9;
    const bool glance = k > 10 && k < 55;
    if (swap) side = !side;
    int amount;
    if (swap && glance) {
        amount = dist;
    } else {
        amount = G<int>(0x0605bcc8 + k * 4).get() - dist + G<int>(0x0605bcc8 + (r2 >> 9) * 4).get();
        if (amount <= 0) return;
    }
    const std::uint32_t headings = (G<uint>(A + 0x28).get() - G<uint>(B + 0x28).get()) & 0xffff;
    // The impulse and sound share a per-pair contact clock.
    const bool pay = rate::pair_impact(A, B);
    auto hit = [&](uint held) {
        G<uint>(B) = G<uint>(B).get() | 0x08000000u;
        const uint left = pay ? f_06008460(held) : held;
        G<uint>(A + 0x214) = 0xcc;
        return left;
    };
    if (headings > 0x4000 && headings < 0xc000) {
        if (G<int>(A + 0xc).get() + G<int>(B + 0xc).get() > 0x42aaa) hit(0x42aaa);
    } else {
        uint held = 0x42aaa;
        if (G<int>(A + 0xc).get() - G<int>(B + 0xc).get() > 0x42aaa) held = hit(held);
        if (!glance && !(int(held >> 1) > G<int>(A + 0xc).get() - G<int>(B + 0xc).get())) {
            G<uint>(A) = G<uint>(A).get() | (side ? 0x10000000u : 0x20000000u);
        } else {
            const std::uint32_t r3 = (G<uint>(A + 0x28).get() - std::uint32_t(a)) & 0xffff;
            if (r3 <= 0x4000 || r3 >= 0xc000) {
                if (glance) {
                    G<uint>(B + 0x30) = G<uint>(A + 0x30).get();
                    G<uint>(B + 0x208) = 8;
                }
                if (pay) {
                    const int s = f_06027344(int(r3));
                    const int share =
                        sh2::fixmul(s, int(std::uint32_t(G<int>(A + 0xc).get() - G<int>(B + 0xc).get()) >> 2)) >> 1;
                    G<int>(B + 0x194) = G<int>(B + 0xc).get() + share;
                    G<int>(A + 0xc) = G<int>(A + 0xc).get() - share;
                }
            }
        }
    }
    int angle = a;
    if (!glance) {
        if (G<byte>(0x0602fd9a).get() == 0) G<byte>(0x0602fd9a) = 3;
    } else {
        const bool second = G<ushort>(0x06031a24).get() != 0;
        std::uint32_t sound;
        if (side) {
            sound = 0x0602fd98;
            G<uint>(A) = G<uint>(A).get() | (second ? 0x100u : 0x40u);
        } else {
            sound = 0x0602fd99;
            G<uint>(A) = G<uint>(A).get() | (second ? 0x200u : 0x80u);
        }
        if (G<byte>(sound).get() == 0) G<byte>(sound) = 3;
        angle = int(G<uint>(A + 0x30).get() & 0xffff) + (side ? 0x4000 : 0xc000);
        amount = sh2::fixmul(c, amount);
        if (swap) amount += 0xd999;
    }
    int to_b, to_a;
    const int lag = G<short>(A + 0x7c).get();
    if (lag >= 8) {
        to_b = 0;
        to_a = amount;
    } else if (lag >= 6) {
        to_b = amount;
        to_a = 0;
    } else {
        const std::uint32_t u = std::uint32_t(amount);
        to_b = int((u >> 1) + (u >> 2));
        to_a = int(u >> 2);
    }
    auto push = [](std::uint32_t obj, int ang, int by) {
        const int x = G<int>(obj + 0x10).get(), z = G<int>(obj + 0x18).get();
        G<int>(obj + 0x38) = x;
        G<int>(obj + 0x3c) = z;
        const int s = f_06027344(-ang);
        const int co = f_06027348(-ang);
        G<int>(obj + 0x10) = x + sh2::fixmul(co, by);
        G<int>(obj + 0x18) = z + sh2::fixmul(s, by);
    };
    push(B, angle, to_b);
    push(A, angle + 0x8000, to_a);
}

}  // namespace spe::game
