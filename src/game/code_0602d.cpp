// 0x0602d000-0x0602dfff.
#include "game/functions.h"
#include "game/fixed.h"
#include "game/rate.h"

namespace spe::game {

// 0x0602d9f0: the wrong-way check of the player (0x0607e944), before the last lap (+0x228 below 0x06063f28 - 1), not
// on course 1 beyond z 0xff000000, not spinning (+0x1bc), with +0x150, +0x250 and +0xb8 clear and all four probes
// (+0x120..+0x12c ANDed) on 0x41 road: when the car (0x0607e940) faces 0x2801..0x47ff from the road's direction
// (+0x28 - +0x25c, a halfword, + 0x3fff), the first frame (flag 8 of +0 clear, 0x06083260 clear) sets flag 0x20000,
// 0x0607eac8 = 60 and 0x0605a1c4 = 1; while facing so 0x06083260 = 0xff, otherwise it is cleared.
void f_0602d9f0() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    const auto clear = [] { G<byte>(0x06083260) = 0; };
    if (G<int>(obj + 0x228).get() >= int(G<uint>(0x06063f28).get() - 1)) return clear();
    if (G<uint>(0x0607ead8).get() == 1 && G<int>(obj + 0x18).get() >= int(0xff000000u)) return clear();
    if (G<uint>(obj + 0x1bc).get() != 0) return clear();
    const std::uint32_t busy = std::uint32_t(int(G<short>(obj + 0x150).get())) |
                               std::uint32_t(int(G<short>(obj + 0x250).get())) | G<uint>(obj + 0xb8).get();
    if (busy != 0) return clear();
    const std::uint32_t faces = G<uint>(obj + 0x120).get() & G<uint>(obj + 0x124).get() & G<uint>(obj + 0x128).get() &
                                G<uint>(obj + 0x12c).get();
    if (faces != 0x41) return clear();
    const std::uint32_t car = G<uint>(0x0607e940);
    const int d = int(std::int16_t(G<uint>(car + 0x28).get() - G<uint>(car + 0x25c).get())) + 0x3fff;
    if (d <= 0x2800 || d > 0x47ff) return clear();
    if ((G<uint>(car).get() & 8) != 0 || G<byte>(0x06083260).get() != 0) {
        G<byte>(0x06083260) = 0xff;
        return;
    }
    G<uint>(car) = G<uint>(car).get() | 0x20000;
    G<uint>(0x0607eac8) = 60;
    G<uint>(0x0605a1c4) = 1;
    clear();
}

namespace {

// muls.w: the product of the low halves, signed.
int muls_w(int a, int b) { return int(std::int16_t(a)) * int(std::int16_t(b)); }

// dmuls.l then MACH << 8 | MACL >> 24: bits 55..24 of the product.
int mul_shr24(int a, int b) { return int(std::uint32_t(std::uint64_t(std::int64_t(a) * b) >> 24)); }

// The angle of a load against the speed squared (0x06027378 of the 16.16 quotient, by the divide unit), or the
// object's byte `fallback` (signed) when that is 0.
int load_angle(std::uint32_t obj, int load, int speed2, std::uint32_t fallback) {
    const int a = f_06027378(sh2::div64(sh2::widen(load), speed2));
    return a != 0 ? a : int(std::int8_t(G<byte>(obj + fallback).get()));
}

}  // namespace

// 0x0602d43c: the steering response (normal handling, +0x9e clear): a sharp yaw +0x154 (beyond 0x2f8) at speed (+8 of
// 0xf0 or more) with the wheels turned and the rear grip +0x10c at most 0x6800 starts a slide +0x168 (4..10 frames);
// a running slide scales +0x10c down by (10 - frames) / 10 (faster with no drive +0x11c) and squeals (0x0602d7e4);
// the rear slip +0x5c follows the rear load angle (+0x144 x +0x10c x +0xce against the speed squared; 0x4000 when
// slow, else the byte +0x7f when 0), damped during a squeal at low speed, limited to 3x it, less the yaw term, the step
// +0x178 within +-0x300; the front slip +0x58 follows the steer +0x40 through the front load angle (+0x140 x +0x108 x
// +0xcc; the byte +0x7e) scaled by speed; above +8 0x41 a slip beyond 0x3280 sets the spin flags of +0, and the rear
// slip is held within 0x3400 (+0xd4 = 1 when held).
namespace {

// The slide start and length of the two steering responses (0x0602d43c digital, 0x0602d08a analog); the rest of the
// two bodies is the same code.
struct SlideRule {
    bool analog;
    int min_speed;      // +8 at least this
    int sharp;          // |yaw +0x154| beyond this starts a slide
    int max_frames;     // the slide's length, 4 up to this
};

void steering_response(const SlideRule& rule) {
    const std::uint32_t obj = G<uint>(0x0607e944);
    // At 60 (D0007 "Handling at 60") the yaw step +0x154 is read a tick late, as the tick reads the one its geometry
    // left a tick before: the yaw fed back into the rear slip a field late made the slip and the yaw feed each other
    // three times as fast (issue #3: the rear slip's change 1.4-2 times the original's in a held turn).
    int yaw = G<int>(obj + 0x154);
    auto& rs = rate::state();
    const std::uint64_t field = sat::machine().field;
    const bool steady = rs.steer_field != 0 && rs.steer_field + 1 == field;  // (the last step was the field before)
    if (rate::thirds()) {
        auto& late = rs.yaw_late;
        if (!steady) late.fill(yaw);
        late[0] = late[1];
        late[1] = late[2];
        late[2] = yaw;
        yaw = late[0];
    }
    bool may_start = G<short>(obj + 0x166).get() <= 0 && G<int>(obj + 8).get() >= rule.min_speed;
    if (may_start) {
        if (rule.analog) {
            const int r = G<int>(obj + 0x5c);
            may_start = r <= 0x300 && r >= -0x300;
        } else {
            may_start = G<int>(obj + 0x40).get() != 0 && G<int>(obj + 0x10c).get() <= 0x6800;
        }
    }
    if (may_start) {
        int m = yaw;
        bool sharp = true;
        if (yaw <= rule.sharp) {
            if (yaw >= -rule.sharp) sharp = false;
            else m = -yaw;
        }
        if (sharp) {
            m -= rule.sharp;
            if (m > 4) {
                if (m >= rule.max_frames) m = rule.max_frames;
            } else {
                m = 4;
            }
            G<short>(obj + 0x168) = short(m);
            if (rate::thirds() && rate::slot(obj) < 40) rs.motion.cars[rate::slot(obj)].grip = 0;
        }
    }
    int n = G<short>(obj + 0x168);
    if (n > 0) {
        const int drive = G<int>(obj + 0x11c);
        const int dec = (rule.analog ? drive < 0 : drive == 0) ? 3 : 1;
        const int full = rule.max_frames << 16;
        int fraction = 0;
        if (rate::thirds() && rate::slot(obj) < 40) {
            auto& consumed = rs.motion.cars[rate::slot(obj)].grip;
            consumed += dec;
            n -= consumed / 3;
            consumed %= 3;
            fraction = consumed * 0x10000 / 3;
        } else {
            n -= dec;
        }
        G<short>(obj + 0x168) = short(n);
        const int left = full - n * 0x10000 + fraction;
        int g = 0;
        if (left >= 0) g = sh2::div64(sh2::widen(sh2::fixmul(left, G<int>(obj + 0x10c))), full);
        G<int>(obj + 0x10c) = g;
        f_0602d7e4();
    }
    const int c = f_06027344(G<int>(obj + 0x5c));
    const int yaw_term = -int(std::int16_t(std::uint32_t(sh2::fixmul(c, int(std::uint32_t(yaw) << 16))) >> 16));
    const int rear_load = mul_shr24(G<short>(obj + 0xce), sh2::fixmul(G<int>(obj + 0x144), G<int>(obj + 0x10c)));
    const int speed = G<int>(obj + 0xc);
    int speed2 = 0;
    int a;
    if (speed < 0x100) {
        a = rear_load >= 0 ? 0x4000 : -0x4000;
    } else {
        speed2 = sh2::fixmul(speed, speed);
        a = load_angle(obj, rear_load, speed2, 0x7f);
    }
    if (G<short>(obj + 0x166).get() > 0 && G<int>(obj + 8).get() < 70 &&
        (G<int>(obj + 0x40).get() ^ G<int>(obj + 0x5c).get()) < 0) {
        const int k = f_06027344(muls_w(G<int>(obj + 0x40).get() >> 1, 9));
        a = std::int16_t(std::uint32_t(sh2::fixmul(k, int(std::uint32_t(a) << 16))) >> 16);
        if (a < 0) a = 0;
    }
    int lim = muls_w(3, a);
    const int want = -G<int>(obj + 0x5c).get();
    if (want >= 0) {
        if (lim > want) lim = want;
    } else {
        lim = -lim;
        if (want > lim) lim = want;
    }
    const bool relax = lim == want;  // (the slip's pull back to 0 not limited by 3a)
    int step = lim + yaw_term;
    bool clipped = true;
    if (step > -0x300) {
        if (step >= 0x300) step = 0x300;
        else clipped = !relax;
    } else {
        step = -0x300;
    }
    G<int>(obj + 0x178) = step;
    const int r5c = G<int>(obj + 0x5c);
    const int moved = r5c + step;
    // At 60 (D0007): unclipped, the tick moves the rear slip 7/8 of the way to the yaw term (a relaxation: its cube
    // root a sub-step, so three compose to the tick's); clipped (the pull back by 3a, or the step by 0x300), a rate:
    // a third. The front slip below eases by the cube root.
    if (rate::thirds() && !clipped) G<int>(obj + 0x5c) = r5c + rate::ease(0xe000, step);
    else G<int>(obj + 0x5c) = r5c + rate::integrate(obj, &rate::Car::slip, moved - ((moved - r5c) >> 3) - r5c);

    const int front_load = mul_shr24(G<short>(obj + 0xcc), sh2::fixmul(G<int>(obj + 0x140), G<int>(obj + 0x108)));
    const int fa = speed2 == 0 ? 0x4000 : load_angle(obj, front_load, speed2, 0x7e);
    int v = G<int>(obj + 8);
    if (v > 50) {
        if (v >= 0xfa) v = 0xfa;
    } else {
        v = 50;
    }
    // The analog response weighs the speed by 4 (digital 3) and shifts the front term arithmetically (shar x 8;
    // digital shlr8).
    const int scale = muls_w(f_0602eccc(200, (v - 50) << 8), rule.analog ? 4 : 3) + 0x200;
    const int steer = G<int>(obj + 0x40);
    const int rear = G<int>(obj + 0x5c);
    const int diff = steer - rear;
    int f = rule.analog ? muls_w(fa, scale) >> 8 : int(std::uint32_t(muls_w(fa, scale)) >> 8);
    if ((diff ^ steer) < 0) {
        const int edge = steer >= 0 ? 0xfe0 : -0xfe0;
        const int room = edge - steer;
        f = f_0602eccc(edge, int(std::int64_t(room) * f));
    }
    if (diff >= 0) {
        if (f > diff) f = diff;
    } else {
        f = -f;
        if (diff > f) f = diff;
    }
    int front = f_0602eccc(scale, f << 8) - diff;
    const int r58 = G<int>(obj + 0x58);
    // At 60 (D0007 "Handling at 60") the front slip follows its target (which cancels most of the steer) as the tick
    // does, 7/8 of a move at once (rate::follow); by the cube root it let each step of the steer through half
    // uncancelled, and the car turned and slid more while the steer moved.
    if (rate::thirds()) {
        const int target = front;
        front = steady ? rate::follow(0xe000, r58, target, rs.front_target) : r58 + rate::ease(0xe000, front - r58);
        rs.front_target = target;
        rs.steer_field = field;
    } else {
        rs.steer_field = 0;
        front -= (front - r58) >> 3;
    }
    G<int>(obj + 0x58) = front;
    if (G<int>(obj + 8).get() > 0x41) {
        const int s = G<int>(obj + 0x5c);
        if (s <= -0x3280) G<uint>(obj) = G<uint>(obj).get() | 0x10000000u | 0x40000000u;
        else if (s >= 0x3280) G<uint>(obj) = G<uint>(obj).get() | 0x20000000u | 0x40000000u;
    }
    int s = G<int>(obj + 0x5c);
    if (s <= -0x3400) {
        s = -0x3400;
        G<short>(obj + 0xd4) = 1;
    } else if (s > 0x3400) {
        s = 0x3400;
        G<short>(obj + 0xd4) = 1;
    }
    G<int>(obj + 0x5c) = s;
}

}  // namespace

void f_0602d43c() { steering_response({false, 0xf0, 0x2f8, 10}); }

// 0x0602d08a: the steering response with the analog pad (+0x9e = the pad type 0x10, kept at the car select): as
// 0x0602d43c, but a slide starts at speed 0x104 or more with the rear slip +0x5c within +-0x300 (the wheels and the
// rear grip not checked) and a yaw beyond 0x2e0, runs 4..15 frames (the grip scaled by (15 - frames) / 15), and runs
// out faster when the drive +0x11c is negative rather than 0; the front slip's speed scale is 4 x (digital 3 x) the
// speed term + 0x200, and its load term is shifted arithmetically.
void f_0602d08a() { steering_response({true, 0x104, 0x2e0, 15}); }

// 0x0602d7e4: the tyre squeal: when moving (+8), a halfword +0x166 of 3 or less is set to 10 (7 if it was running).
void f_0602d7e4() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    if (G<int>(obj + 8).get() <= 0) return;
    const int t = G<short>(obj + 0x166);
    if (t > 3) return;
    G<short>(obj + 0x166) = short(t == 0 ? 10 : 7);
}

// 0x0602d814: the speed and the revs: +0xc += the net force +0xfc (both 0 when it goes negative); the revs from the
// speed, +0xe0 = (+0xc x ratio 0x060477bc[gear] x 0x0221ac91) >> 16 within 0..0x2134, and +0xe8 = the excess over
// that (0 or more).
void f_0602d814() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    const int before = G<int>(obj + 0xc);
    const int speed = before + rate::integrate(obj, &rate::Car::speed, G<int>(obj + 0xfc).get());  // (thirds at 60)
    G<int>(obj + 0xc) = speed;
    if (speed < 0) {
        G<int>(obj + 0xc) = 0;
        G<int>(obj + 0xfc) = 0;
    }
    const int gear = G<short>(obj + 0xdc);
    const int wheel = int(f_06027552(G<int>(obj + 0xc), G<int>(0x060477bc + std::uint32_t(gear * 4))));
    const int raw = int(f_06027552(wheel, 0x0221ac91) >> 16);
    int revs = raw;
    if (revs > 0) {
        if (revs > 0x2134) revs = 0x2134;
    } else {
        revs = 0;
    }
    G<int>(obj + 0xe0) = revs;
    const int excess = raw - revs;
    G<int>(obj + 0xe8) = excess >= 0 ? excess : 0;
}

// 0x0602d82a (r0 = the car, 0x0607e940 at its callers): the revs from the speed alone, as 0x0602d814's second half:
// +0xe0 = (+0xc x ratio 0x060477bc[gear +0xdc] x 0x0221ac91) >> 16 (logical) within 0..0x2134, +0xe8 = the excess.
void f_0602d82a() {
    const std::uint32_t obj = G<uint>(0x0607e940);
    const int gear = G<short>(obj + 0xdc);
    const int wheel = int(f_06027552(G<int>(obj + 0xc), G<int>(0x060477bc + std::uint32_t(gear * 4))));
    const int raw = int(f_06027552(wheel, 0x0221ac91) >> 16);
    const int revs = raw > 0 ? (raw > 0x2134 ? 0x2134 : raw) : 0;
    G<int>(obj + 0xe0) = revs;
    const int excess = raw - revs;
    G<int>(obj + 0xe8) = excess >= 0 ? excess : 0;
}

// 0x0602d88e: register-saving wrapper for the player's move.
void f_0602d88e() {
    f_0602d8bc();
}

// 0x0602d8bc: the move: the old position into +0x38 / +0x3c; normally +0x20 = the heading +0x30 and the car moves
// by the speed +0xc along the direction +0x28 (the steps kept in +0x18c / +0x190); in a spin (+0x250 set) the heading
// +0x30 turns by +0x24c / 15 (left with flags 0x300 of +0, else right), the direction is +0x248, the speed is scaled by
// 0x0602e8b8[+0x250] and the step is that speed (0x6aaa at speeds +8 of 40 and below).
namespace {

// The common move of 0x0602d8bc / 0x0602d924 / 0x0602e450: the old position into +0x38 / +0x3c, then the position
// steps by `step` along `dir` (the steps kept in +0x18c / +0x190). At 60 (D0007) the position takes a third of the
// tick's step; +0x18c / +0x190 keep the whole tick's (a per-tick velocity, read as one).
void move_along(std::uint32_t obj, int dir, int step) {
    const int x = G<int>(obj + 0x10), z = G<int>(obj + 0x18);
    G<int>(obj + 0x38) = x;
    G<int>(obj + 0x3c) = z;
    const int c = f_06027344(dir), s = f_06027348(dir);
    const int sx = int(f_06027552(s, step));
    G<int>(obj + 0x18c) = sx;
    G<int>(obj + 0x10) = x + rate::integrate(obj, &rate::Car::x, sx);
    const int sz = int(f_06027552(c, step));
    G<int>(obj + 0x190) = sz;
    G<int>(obj + 0x18) = z + rate::integrate(obj, &rate::Car::z, sz);
}

// The original spin advances by the damped speed k*v each 50 ms.
// With c = cbrt(k), native speeds are c*v, c^2*v, c^3*v. The coupled
// displacement operator multiplies each by c^2/(1+c+c^2), so three
// updates cover k*v even though the first two are faster. Each field
// uses only the speed and drag at that instant. move_along divides by 3.
int spin_travel(int speed, int drag) {
    if (!rate::thirds() || drag == 0x10000) return speed;
    constexpr std::int64_t unit = 1LL << 24;
    const auto c = std::int64_t(rate::root_q32(drag) >> 8);
    const auto square = c * c / unit;
    return int(3 * square * speed / (unit + c + square));
}

// 0x0602d924 (r0 = the object, no Ghidra function of its own as a branch): the move in a spin (+0x250 set): the
// heading +0x30 (and +0x20) turns by +0x24c / 15 (left with flags 0x300 of +0, else right), the direction +0x28 is
// +0x248, the speed +0xc is scaled by 0x0602e8b8[+0x250] and the step is that speed (0x6aaa at speeds +8 of 40 and
// below).
void spin_move(std::uint32_t obj) {
    const int turn = rate::integrate(obj, &rate::Car::yaw, f_0602eccc(15, G<int>(obj + 0x24c)));
    int heading = G<int>(obj + 0x30);
    heading = (G<uint>(obj).get() & 0x300) != 0 ? heading + turn : heading - turn;
    G<int>(obj + 0x30) = heading;
    G<int>(obj + 0x20) = heading;
    const int d = G<int>(obj + 0x248);
    G<int>(obj + 0x28) = d;
    const int scale = G<int>(0x0602e8b8 + std::uint32_t(G<short>(obj + 0x250).get() * 4));
    const int speed = rate::scale(scale, G<int>(obj + 0xc));
    G<int>(obj + 0xc) = speed;
    const int step = G<int>(obj + 8).get() <= 40 ? 0x6aaa : spin_travel(speed, scale);
    move_along(obj, -d, step);
}

}  // namespace

void f_0602d8bc() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    if (G<short>(obj + 0x250).get() == 0) {
        G<int>(obj + 0x20) = G<int>(obj + 0x30).get();
        move_along(obj, -G<int>(obj + 0x28).get(), G<int>(obj + 0xc));
    } else {
        spin_move(obj);
    }
}

// 0x0602d924 as a call: the spin move of the current car (0x0607e940).
void f_0602d924() { spin_move(G<uint>(0x0607e940)); }

// The pit stop (scenes 0x1c / 0x1d): 0x0602db00 sets it up, 0x0602dc18 steps it; both run the state 0x06082a30 from
// the table 0x0602dc44 (0x0602dc58, 0x0602dd10, 0x0602de60, 0x0602e078, 0x0602e108; no Ghidra functions) and then the
// common tail 0x0602e16c, the car's frame. The camera moves through the course's script 0x0602ecbc[course] (32-byte
// records: a mask of the values to move, the frame count, then the targets of 0x06082a70, 0x06082a78, the camera
// angle 0x06063eec, the yaw 0x06063ef0 and the distance 0x06063e24; a mask of -1 ends it).
namespace {

std::uint32_t pit_course() { return G<uint>(0x0607ead8).get() * 4; }

// The step of a camera value: |(target - current) / frames| by 0x06034ffc, read from its r1 (which a zero divisor
// leaves at 0x060a246c, the address the routine stores its error code to).
int pit_step(int target, int current, int frames) {
    const int q = frames == 0 ? (f_06034ffc(0, target - current), int(0x060a246c)) : f_06034ffc(frames, target - current);
    return q >= 0 ? q : -q;
}

// A camera value moves `step` towards `target`, landing on it.
// (At 60 a third of the step each sub-step, D0007 step 11.)
void pit_approach(std::uint32_t target, std::uint32_t current, std::uint32_t step) {
    const int t = G<int>(target), c = G<int>(current), s = rate::advance(current, G<int>(step));
    if (t >= c) {
        const int n = c + s;
        G<int>(current) = t >= n ? n : t;
    } else {
        const int n = c - s;
        G<int>(current) = n >= t ? n : t;
    }
}

void pit_state1();

// 0x0602dc58: state 0, the car rolls in: 0x06082a2c counts; at 40 the crew is set up (0x060321c0) and 0x06082a26 = 1;
// the yaw 0x06063ef0 climbs by 0x100 towards the course's 0x0602ecac[course]; once the car stands (+8 of 0x0607e940 is
// 0) 0x06082a24 = 0xff, 0x06082a26 = 2 and state 1.
// At 60 (D0007 step 11): the count and the stand check once a tick (sub-step 0, the tick's start as the 20 Hz step
// sees it), the yaw's climb by thirds.
void pit_state0() {
    const bool tick = rate::full();
    if (tick) {
        const int n = G<int>(0x06082a2c).get() + 1;
        G<int>(0x06082a2c) = n;
        if (n == 0x28) {
            f_060321c0();
            G<byte>(0x06082a26) = 1;
        }
    }
    const int target = G<int>(0x0602ecac + pit_course());
    const int yaw = G<int>(0x06063ef0);
    const int climb = rate::advance(0x06063ef0, 0x100);
    if (target > yaw && target > yaw + climb) G<int>(0x06063ef0) = yaw + climb;
    else G<int>(0x06063ef0) = target;
    if (tick && G<int>(G<uint>(0x0607e940).get() + 8).get() == 0) {
        G<byte>(0x06082a24) = 0xff;
        G<byte>(0x06082a26) = 2;
        G<uint>(0x06082a30) = 1;
    }
}

// 0x0602de60: state 2, a camera move: the screen text step 0x06012afa; while frames remain (0x06082a40 counts down)
// each value of the mask 0x06082a3c moves a step; at 0 the next record (0x06082a38) in state 1.
// At 60 (D0007 step 11): the text's blink and the frame count once a tick (sub-step 0), the moves a third of their
// step on every sub-step.
void pit_state2() {
    if (rate::full()) {
        f_06012afa();
        const std::uint32_t left = G<uint>(0x06082a40);
        if (left == 0) {
            G<uint>(0x06082a38) = G<uint>(0x06082a38).get() + 1;
            G<uint>(0x06082a30) = 1;
            pit_state1();
            return;
        }
        G<uint>(0x06082a40) = left - 1;
    }
    const std::uint32_t mask = G<uint>(0x06082a3c);
    if ((mask & 0x10) != 0) pit_approach(0x06082a54, 0x06082a70, 0x06082a6c);
    if ((mask & 8) != 0) pit_approach(0x06082a58, 0x06082a78, 0x06082a74);
    if ((mask & 4) != 0) pit_approach(0x06082a44, 0x06063eec, 0x06082a5c);
    if ((mask & 2) != 0) pit_approach(0x06082a48, 0x06063ef0, 0x06082a60);
    if ((mask & 1) != 0) pit_approach(0x06082a50, 0x06063e24, 0x06082a68);
}

// 0x0602dd10: state 1, the next camera record (0x06082a38 of 0x0602ecbc[course]): a mask of -1 ends the moves
// (0x06082a38 = 0, state 3); else state 2 with the mask, the frame count and the five targets taken and the steps of
// the masked values computed (the angle 0x06063eec first cut to its low halfword), then state 2's first step.
void pit_state1() {
    const std::uint32_t rec = G<uint>(0x0602ecbc + pit_course()).get() + G<uint>(0x06082a38).get() * 32;
    const std::uint32_t mask = G<uint>(rec);
    if (mask == 0xffffffffu) {
        G<uint>(0x06082a38) = 0;
        G<uint>(0x06082a30) = 3;
        return;
    }
    G<uint>(0x06082a30) = 2;
    G<uint>(0x06082a3c) = mask;
    const int frames = G<int>(rec + 4);
    G<int>(0x06082a40) = frames;
    G<uint>(0x06082a54) = G<uint>(rec + 8).get();
    G<uint>(0x06082a58) = G<uint>(rec + 12).get();
    G<uint>(0x06082a44) = G<uint>(rec + 16).get();
    G<uint>(0x06082a48) = G<uint>(rec + 20).get();
    G<uint>(0x06082a50) = G<uint>(rec + 24).get();
    if ((mask & 0x10) != 0) G<int>(0x06082a6c) = pit_step(G<int>(0x06082a54), G<int>(0x06082a70), frames);
    if ((mask & 8) != 0) G<int>(0x06082a74) = pit_step(G<int>(0x06082a58), G<int>(0x06082a78), frames);
    if ((mask & 4) != 0) {
        G<uint>(0x06063eec) = G<uint>(0x06063eec).get() & 0xffff;
        G<int>(0x06082a5c) = pit_step(G<int>(0x06082a44), G<int>(0x06063eec), frames);
    }
    if ((mask & 2) != 0) G<int>(0x06082a60) = pit_step(G<int>(0x06082a48), G<int>(0x06063ef0), frames);
    if ((mask & 1) != 0) G<int>(0x06082a68) = pit_step(G<int>(0x06082a50), G<int>(0x06063e24), frames);
    pit_state2();
}

// 0x0602e078: state 3, the camera lands: the text rows blanked (0x06012ac4), every value on its last target (the yaw
// as a signed halfword), 0x06063e34 = 0xf300, 0x06063e28 = 0x6e0000, state 4.
void pit_state3() {
    f_06012ac4();
    G<uint>(0x06082a70) = G<uint>(0x06082a54).get();
    G<uint>(0x06082a78) = G<uint>(0x06082a58).get();
    G<uint>(0x06063eec) = G<uint>(0x06082a44).get();
    G<int>(0x06063ef0) = int(std::int16_t(G<uint>(0x06082a48).get()));
    G<uint>(0x06063e24) = G<uint>(0x06082a50).get();
    G<uint>(0x06082a30) = 4;
    G<uint>(0x06063e34) = 0xf300;
    G<uint>(0x06063e28) = 0x006e0000;
}

// 0x0602e108: state 4, the end: 0x0605a1c4 = 0 (scene 0x1d returns to the race), 0x0605a1d0 = 0x10000, the view
// 0x06063e20 back from 0x06082a34, state 0, 0x0607eac8 = 1, the car's +0x1b4 = 0 and the gear words +0xdc / +0xde = 0.
void pit_state4() {
    G<uint>(0x0605a1c4) = 0;
    G<uint>(0x0605a1d0) = 0x10000;
    G<uint>(0x06063e20) = G<uint>(0x06082a34).get();
    G<uint>(0x06082a30) = 0;
    G<uint>(0x0607eac8) = 1;
    const std::uint32_t car = G<uint>(0x0607e940);
    G<uint>(car + 0x1b4) = 0;
    G<ushort>(car + 0xdc) = 0;
    G<ushort>(car + 0xde) = 0;
}

// The state through the jump table 0x0602dc44 (read from the image, as the SH-2 does).
// At 60 (D0007 step 11) states 1, 3 and 4 (the record, the landing, the end) run on sub-step 0 only, so each comes
// at the tick the 20 Hz game has it; 0 and 2 run every sub-step (their moves by thirds).
void pit_dispatch() {
    const std::uint32_t state = G<uint>(0x06082a30);
    if (!rate::full() && state != 0 && state != 2) return;
    const std::uint32_t target = G<uint>(0x0602dc44 + state * 4);
    switch (target) {
        case 0x0602dc58: pit_state0(); break;
        case 0x0602dd10: pit_state1(); break;
        case 0x0602de60: pit_state2(); break;
        case 0x0602e078: pit_state3(); break;
        case 0x0602e108: pit_state4(); break;
        default: unported(target);
    }
}

// 0x0602e16c: the car's frame in the pit: the 0x0608325c countdown of 0x06083258 (from 0x0602ec54); 0x0600db64; with
// +0x244 (the pit-road waypoint) at 7 or more the stop ends (0x0605a1d0 = 0x10000, the view back, state 0, 0x0605a1c4
// = 0, +0x1b4 = 0; the SH-2 then writes 1 at the car's address + 0x0607eac8, its r0 left on the car: outside work
// RAM, no effect on the oracle's memories), else 0x0607eac8 counts down (at 0x28 the low byte of +0x214 is cleared);
// +0x208 counts down, +0xc0 = 0; the car's physics without the driver (0x0602f3ec, 0x0602f7bc, 0x06030a06, 0x06030ee0,
// 0x060085b8, 0x0600c4f8, the revs 0x0602d82a, 0x0602f17c), the engine pitch (type 1, as 0x0602f7ea's); the move
// along +0x28 (0x0602e450), the pit-road steering 0x0602e4bc, 0x0600ce66, 0x0603053c(0), 0x0600d780(0), +0x20 = +0x30;
// after 40 frames (0x06082a2c) the crew's step 0x0603226c, or 0x06082a26 = 0 once flag 4 of 0x06082a25 is set.
// At 60 (D0007 step 11) every sub-step, as the race's car: its countdowns (0x0608325c, 0x0607eac8, +0x208) and the
// engine pitch command once a tick (sub-step 0); the physics, the move and the steering by thirds (their own
// conversions); the crew's frame every sub-step (it draws), its scripts and frames once a tick (0x06032304).
void pit_tail() {
    const bool tick = rate::full();
    const std::uint32_t n = G<uint>(0x0608325c);
    if (tick && n != 0) {
        G<uint>(0x06083258) = G<uint>(0x0602ec54 + n * 4).get();
        G<uint>(0x0608325c) = n - 1;
    }
    f_0600db64();
    std::uint32_t car = G<uint>(0x0607e940);
    if (G<int>(car + 0x244).get() >= 7) {
        G<uint>(0x0605a1d0) = 0x10000;
        G<uint>(0x06063e20) = G<uint>(0x06082a34).get();
        G<uint>(0x06082a30) = 0;
        G<uint>(0x0605a1c4) = 0;
        const std::uint32_t stray = car + 0x0607eac8u;
        if (mem().host(stray, 4) != nullptr) G<uint>(stray) = 1;
        G<uint>(car + 0x1b4) = 0;
    } else if (tick) {
        const int t = G<int>(0x0607eac8).get() - 1;
        if (t == 0x28) G<uint>(car + 0x214) = G<uint>(car + 0x214).get() & ~0xffu;
        G<int>(0x0607eac8) = t;
    }
    if (tick && G<int>(car + 0x208).get() != 0) G<int>(car + 0x208) = G<int>(car + 0x208).get() - 1;
    G<uint>(car + 0xc0) = 0;
    f_0602f3ec();
    f_0602f7bc();
    f_06030a06();
    f_06030ee0();
    f_060085b8();
    f_0600c4f8();
    f_0602d82a();
    f_0602f17c();
    car = G<uint>(0x0607e940);
    int pitch = G<int>(car + 0xe4);
    pitch = pitch > 0x708 ? (pitch < 0x2134 ? pitch : 0x2134) : 0x708;
    const int note = f_0602eccc(0x14b4, int(std::uint32_t((pitch - 0x708) << 8) >> 1));
    if (tick) f_0601d5f4(1, std::uint32_t(note > 1 ? (note < 0x7f ? note : 0x7f) : 1));
    car = G<uint>(0x0607e940);
    f_0602e450(G<int>(car + 0x28));
    f_0602e4bc();
    f_0600ce66();
    f_0603053c(0);
    f_0600d780(0);
    car = G<uint>(0x0607e940);
    G<uint>(car + 0x20) = G<uint>(car + 0x30).get();
    if (G<int>(0x06082a2c).get() >= 0x28) {
        if ((G<byte>(0x06082a25).get() & 4) != 0) G<byte>(0x06082a26) = 0;
        else f_0603226c();
    }
}

}  // namespace

// 0x0602db00: the pit stop's set-up: the car sounds of types 2 and 3 off; the state 0x06082a30, 0x06082a26,
// 0x060788fc, 0x06082a38 and 0x06082a2c cleared; 0x0607eac8 = 200; the car's (0x0607e940) +0x114, +0xd0, +0x40, +0x244,
// +0x58, +0x5c, +0x148 cleared and its headings +0x30 / +0x28 set to the pit's direction +0x25c; the pit-road speed
// 0x378ac (0xfa0000 x 0x38e, 16.16) in +0x194 and, at +8 of 250 or more, in the speed +0xc; 0x0605a1c4 = 2; the view
// 0x06063e1c kept in 0x06082a34 and 0x06063e20 = 2; then the state and the tail as 0x0602dc18.
void f_0602db00() {
    f_0601d5f4(2, 0);
    f_0601d5f4(3, 0);
    G<uint>(0x06082a30) = 0;
    G<byte>(0x06082a26) = 0;
    G<uint>(0x060788fc) = 0;
    G<uint>(0x06082a38) = 0;
    const std::uint32_t car = G<uint>(0x0607e940);
    G<uint>(0x0607eac8) = 200;
    G<uint>(car + 0x114) = 0;
    G<uint>(car + 0xd0) = 0;
    G<uint>(car + 0x40) = 0;
    G<uint>(car + 0x244) = 0;
    G<uint>(0x06082a2c) = 0;
    G<uint>(car + 0x58) = 0;
    G<uint>(car + 0x5c) = 0;
    const std::uint32_t pit = G<uint>(car + 0x25c);
    G<uint>(car + 0x30) = pit;
    G<uint>(car + 0x28) = pit;
    G<uint>(car + 0x148) = 0;
    const int speed = sh2::fixmul(0x00fa0000, 0x38e);
    if (G<int>(car + 8).get() >= 0xfa) G<int>(car + 0xc) = speed;
    G<int>(car + 0x194) = speed;
    G<uint>(0x0605a1c4) = 2;
    G<uint>(0x06082a34) = G<uint>(0x06063e1c).get();
    G<uint>(0x06063e20) = 2;
    pit_dispatch();
    pit_tail();
}

// 0x0602dc18: the pit stop's frame: the state (0x0602dc44[0x06082a30]) and the tail 0x0602e16c.
void f_0602dc18() {
    pit_dispatch();
    pit_tail();
}

// 0x0602e450 (r4 = the direction, r0 = the car 0x0607e940): the pit move: in a spin (+0x250) 0x0602d924's, else the
// position steps by the speed +0xc along -r4 (as 0x0602d8bc's, without its +0x20).
void f_0602e450(int param_1) {
    const std::uint32_t car = G<uint>(0x0607e940);
    if (G<short>(car + 0x250).get() != 0) {
        spin_move(car);
        return;
    }
    move_along(car, -param_1, G<int>(car + 0xc));
}

// 0x0602e4bc (r0 = the car 0x0607e940): the pit-road steering: towards the waypoint +0x244 of the course's list
// 0x0602e8ac[course] (16 bytes: x, z, speed) the heading +0x28 (a halfword) turns at most 0x100 a frame and is written
// to +0x30 and +0x28; the speed limit +0x194 = the waypoint's speed x 0x38e (16.16); above it with 0x0608325c clear,
// 0x0608325c = 16 and 0x0602ccd0; when the bearing to the waypoint, less the pit direction +0x25c, plus 0x3fff turns
// negative as a halfword the next waypoint (+0x244 + 1).
void f_0602e4bc() {
    const std::uint32_t car = G<uint>(0x0607e940);
    const std::uint32_t wp = G<uint>(0x0602e8ac + pit_course()).get() + G<uint>(car + 0x244).get() * 16;
    const int bearing = f_0602744c(G<int>(wp).get() - G<int>(car + 0x10).get(), G<int>(wp + 4).get() - G<int>(car + 0x18).get());
    const int want = std::int16_t(-bearing);
    const int heading = std::int16_t(G<uint>(car + 0x28).get());
    int turn = std::int16_t(want - heading);
    const int most = rate::advance(car + 0x28, 0x100);  // (a third of the tick's turn at 60, D0007 step 11)
    turn = turn > -most ? (turn > most ? most : turn) : -most;
    const int h = std::int16_t(turn + heading);
    G<int>(car + 0x30) = h;
    G<int>(car + 0x28) = h;
    const int limit = sh2::fixmul(0x38e, G<int>(wp + 8));
    G<int>(car + 0x194) = limit;
    if (G<int>(car + 0xc).get() > limit && G<uint>(0x0608325c).get() == 0) {
        G<uint>(0x0608325c) = 0x10;
        f_0602ccd0();
    }
    const int pit = std::int16_t(G<uint>(car + 0x25c).get());
    if (std::int16_t(want - pit + 0x3fff) < 0) G<int>(car + 0x244) = G<int>(car + 0x244).get() + 1;
}

}  // namespace spe::game
