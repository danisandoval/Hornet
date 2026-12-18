// 0x0602C000-0x0602CFFF.
#include "game/functions.h"
#include "game/rate.h"

namespace spe::game {

namespace {

constexpr std::uint32_t kKeys = 0x060a17a8;     // the keys, copied (words)
constexpr std::uint32_t kCounts = 0x060a2428;   // 32 bucket counts (words)
constexpr std::uint32_t kBuckets = 0x06094fa8;  // 32 buckets of 800 words (0x640 bytes)

void clear_counts() {
    for (std::uint32_t k = 0; k < 32; ++k) G<ushort>(kCounts + 2 * k) = 0;
}

void put(std::uint32_t bucket, std::uint16_t value) {
    const std::uint16_t n = G<ushort>(kCounts + 2 * bucket).get();
    G<ushort>(kCounts + 2 * bucket) = std::uint16_t(n + 1);
    G<ushort>(kBuckets + bucket * 0x640 + std::uint32_t(n) * 2) = value;
}

// The buckets back into `list`, in bucket order.
void gather(std::uint32_t list) {
    std::uint32_t out = list;
    for (std::uint32_t b = 0; b < 32; ++b) {
        const std::uint32_t n = G<ushort>(kCounts + 2 * b).get();
        for (std::uint32_t k = 0; k < n; ++k) {
            G<ushort>(out) = G<ushort>(kBuckets + b * 0x640 + 2 * k).get();
            out += 2;
        }
    }
}

}  // namespace

// 0x0602c494 (r4 = the count, r5 = the list of word sort keys): a radix sort of the keys, 5 bits per pass (bits 0-4,
// 5-9, 10-14), leaving in `list` the indexes of the keys in ascending order (stable). The keys are copied to 0x060a17a8,
// the buckets are 32 x 800 words at 0x06094fa8 (their start kept at 0x060a2468), the counts 32 words at 0x060a2428
// (cleared before each pass, the last pass's left). Each pass takes at least one element, as the SH-2's loops do.
// A bucket of more than 800 runs into the next one, as on the SH-2.
void f_0602c494(uint param_1, Ptr<ushort> param_2) {
    const std::uint32_t list = param_2.addr;
    G<uint>(0x060a2468) = kBuckets;
    std::uint32_t i = 0;
    do {
        G<ushort>(kKeys + 2 * i) = G<ushort>(list + 2 * i).get();
        ++i;
    } while (i < param_1);

    clear_counts();
    i = 0;
    do {
        put(G<ushort>(kKeys + 2 * i).get() & 0x1f, std::uint16_t(i));
        ++i;
    } while (i < param_1);
    gather(list);

    clear_counts();
    i = 0;
    do {
        const std::uint16_t idx = G<ushort>(list + 2 * i).get();
        put((G<ushort>(kKeys + 2 * std::uint32_t(idx)).get() >> 5) & 0x1f, idx);
        ++i;
    } while (i < param_1);
    gather(list);

    clear_counts();
    i = 0;
    do {
        const std::uint16_t idx = G<ushort>(list + 2 * i).get();
        put((G<ushort>(kKeys + 2 * std::uint32_t(idx)).get() >> 10) & 0x1f, idx);
        ++i;
    } while (i < param_1);
    gather(list);
}

namespace {

// 0x0602c7fc (no Ghidra function; r4 in and out): an axle's grip factor from its two wheels' surface flags `flags`:
// 1.0 at speeds (+8) up to 10; else each flag adds a surface value (1: 0xee, 4: 0xb4, 2: 0xd2, 0x10: 0xf6, 0x20: 0xfa,
// any other bit 0x96) and their mean indexes the curve 0x06045aec (no flags: 0).
int axle_grip(std::uint32_t obj, std::uint32_t flags) {
    if (G<int>(obj + 8).get() <= 10) return 0x10000;
    std::uint32_t sum = 0, n = 0;
    static constexpr std::uint32_t kBits[5][2] = {{1, 0xee}, {4, 0xb4}, {2, 0xd2}, {0x10, 0xf6}, {0x20, 0xfa}};
    for (const auto& b : kBits) {
        if ((flags & b[0]) != 0) {
            sum += b[1];
            ++n;
        }
        flags &= ~b[0];
    }
    if (flags != 0) {
        sum += 0x96;
        ++n;
    }
    if (n == 0) return 0;
    std::uint32_t index;
    if (n == 1) index = sum;
    else if (n == 2) index = sum >> 1;
    else if (n == 4) index = sum >> 2;
    else index = std::uint32_t(f_0602eccc(int(n), int(sum)));
    return G<int>(0x06045aec + index * 4);
}

}  // namespace

// 0x0602c690: the tyre loads: the front and rear axle grips (axle_grip of the wheel words +0x120|+0x124 and
// +0x128|+0x12c) times the axle loads (weight 0x370 / 0x2d0 by the heading cosine +0x104, the side forces -(+0x60) /
// -(+0x64) by the heading sine +0x100 (0 when it opposes the first force), the pitch term sin(+0x1c / 2) x 0x645
// spread over the axles with +0xfc, scaled by 0x251b1285 and 2.5), each clamped (front 0x160..0xc08, rear
// 0x120..0x9d8, 16.16) and eased by a quarter into +0x140 / +0x144.
void f_0602c690() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    const int front = axle_grip(obj, G<uint>(obj + 0x120).get() | G<uint>(obj + 0x124).get());
    const int rear = axle_grip(obj, G<uint>(obj + 0x128).get() | G<uint>(obj + 0x12c).get());
    const int side_front = -G<int>(obj + 0x60).get();
    const int side_rear = -G<int>(obj + 0x64).get();
    int s = G<int>(obj + 0x100);
    if ((s ^ side_front) < 0) s = 0;
    const int c = G<int>(obj + 0x104);
    const int load_front = int(f_06027552(c, 0x03700000));
    const int load_rear = int(f_06027552(c, 0x02d00000));
    int pitch = G<int>(obj + 0x1c);
    if (pitch < 0) pitch = 0;
    const int lift = int(f_06027552(f_06027348(pitch >> 1), 0x645));
    const int fc = G<int>(obj + 0xfc);
    const int front_lift = int(f_06027552(0x251b1285, fc + lift));
    const int rear_lift = int(f_06027552(0x251b1285, lift * 2 + fc));
    int f = int(f_06027552(s, side_front)) + load_front - front_lift;
    f = int(f_06027552(int(f_06027552(front, f)), 0x28000));
    int r = int(f_06027552(side_rear, s)) + load_rear + rear_lift;
    r = int(f_06027552(int(f_06027552(r, rear)), 0x28000));
    if (f > 0x01600000) {
        if (f > 0x0c080000) f = 0x0c080000;
    } else {
        f = 0x01600000;
    }
    if (r > 0x01200000) {
        if (r > 0x09d80000) r = 0x09d80000;
    } else {
        r = 0x01200000;
    }
    const int old_f = G<int>(obj + 0x140), old_r = G<int>(obj + 0x144);
    if (rate::thirds()) {  // (D0007: the quarter easing by its cube root)
        G<int>(obj + 0x140) = old_f + rate::ease(0x4000, f - old_f);
        // While the launch timer +0x172 runs, 0x0602c8e2 halves +0x144 after this each tick: together a relaxation
        // toward r / 5 by 5/8 a tick (x' = 3x/8 + r/8), stepped here every sub-step (0x0602c8e2 skips its half).
        if (G<short>(obj + 0x172).get() > 0) G<int>(obj + 0x144) = old_r + rate::ease(0xa000, r / 5 - old_r);
        else G<int>(obj + 0x144) = old_r + rate::ease(0x4000, r - old_r);
        return;
    }
    G<int>(obj + 0x140) = old_f + ((f - old_f) >> 2);
    G<int>(obj + 0x144) = old_r + ((r - old_r) >> 2);
}

// 0x0602c8e2: the skid and slide timers: +0x16c = 10 when fast (+8 above 70) with the side forces +0x60 / +0x64
// opposed and +0xd0 above -0x1000, or 20 when pitched (+0x1c above 0x500) with a rear wheel on bit 4 on the slope's
// side (+0x40); +0x170 = 16 while bumping (+0xd4); the halfword timers +0x16a..+0x174 count down, each with its effect:
// +0x16a (one longer while sliding: +8 of 100 or more and the slip angle |+0x40| at least 0xe00 when it agrees with
// +0x5c) caps the drive +0x11c by the rear grip share; +0x16c clears +0x168; +0x16e scales the halfword at +0x144 by
// 1.1; +0x170 sets +0x144 = 0x9d8 (16.16); +0x172 halves +0x144 and clears +0xf4; +0x174 sets +0xf4 = -(+0x11c).
void f_0602c8e2() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    bool sliding = false;
    int slip = 0;
    const int slope = G<int>(obj + 0x40);
    if ((slope ^ G<int>(obj + 0x5c).get()) >= 0) slip = slope < 0 ? -slope : slope;
    const int speed = G<int>(obj + 8);
    if (speed > 70 && (G<int>(obj + 0x60).get() ^ G<int>(obj + 0x64).get()) < 0 && G<int>(obj + 0xd0).get() > -0x1000) {
        G<short>(obj + 0x16c) = 10;
    }
    if (speed >= 100 && slip >= 0xe00) sliding = true;
    if (G<short>(obj + 0xd4).get() != 0) G<short>(obj + 0x170) = 16;
    if (G<int>(obj + 0x1c).get() > 0x500) {
        bool hit = false;
        if ((G<uint>(obj + 0x128).get() & 4) != 0 && G<int>(obj + 0x40).get() < 0) hit = true;
        else if ((G<uint>(obj + 0x12c).get() & 4) != 0 && G<int>(obj + 0x40).get() >= 0) hit = true;
        if (hit) G<short>(obj + 0x16c) = 20;
    }
    int n = G<short>(obj + 0x16a);
    if (sliding && !rate::thirds()) ++n;
    if (n >= 0) {
        if ((!sliding || !rate::thirds()) && rate::elapsed(obj + 0x16a, n + 1))
            G<short>(obj + 0x16a) = short(n - 1);
        const auto hi = [](int v) { return int((std::int64_t(v) * v) >> 32); };
        const int drive = G<int>(obj + 0x11c);
        const int share = f_0602eccc(hi(G<int>(obj + 0x64)) + hi(G<int>(obj + 0x144)), hi(drive));
        int cap = int(f_06027552(int(std::uint32_t(share) << 16), drive));
        if (cap < 0) cap = 0;
        int v = drive;
        if (v > 0) {
            if (cap < v) v = cap;
        } else {
            v = 0;
        }
        G<int>(obj + 0x11c) = v;
    }
    n = G<short>(obj + 0x16c);
    if (n >= 0) {
        if (rate::elapsed(obj + 0x16c, n + 1)) G<short>(obj + 0x16c) = short(n - 1);
        G<short>(obj + 0x168) = 0;
    }
    n = G<short>(obj + 0x16e);
    if (n > 0) {
        if (rate::elapsed(obj + 0x16e, n)) G<short>(obj + 0x16e) = short(n - 1);
        if (rate::thirds()) G<int>(obj + 0x144) = rate::scale(0x11999, G<int>(obj + 0x144));
        else G<short>(obj + 0x144) = short(f_06027552(G<int>(obj + 0x144), 0x00011999));
    }
    n = G<short>(obj + 0x170);
    if (n > 0) {
        if (rate::elapsed(obj + 0x170, n)) G<short>(obj + 0x170) = short(n - 1);
        G<int>(obj + 0x144) = 0x09d80000;
    }
    n = G<short>(obj + 0x172);
    if (n > 0) {
        if (rate::elapsed(obj + 0x172, n)) {
            G<short>(obj + 0x172) = short(n - 1);
            if (!rate::thirds()) G<int>(obj + 0x144) = G<int>(obj + 0x144).get() >> 1;  // (at 60: 0x0602c690)
        }
        G<int>(obj + 0xf4) = 0;
    }
    n = G<short>(obj + 0x174);
    if (n > 0) {
        if (rate::elapsed(obj + 0x174, n)) G<short>(obj + 0x174) = short(n - 1);
        const int d = G<int>(obj + 0x11c);
        if (d >= 0) G<int>(obj + 0xf4) = -d;
    }
}

// 0x0602ca84: the tyre forces: the front and rear lateral loads (the side forces +0x60 / +0x64 by -cos +0x104, plus
// the weights 0x370 / 0x2d0 by -sin +0x100 against them; the rear into +0x148) combine with the longitudinal demands
// (brake +0xec against the grip +0xf8 at the front; the drive +0x11c against +0xf0 at the rear) as max + min / 4; over
// the axle grips +0x140 / +0x144 the grip factors +0x108 / +0x10c drop below 1.0 (a rear one under 0.8 from the drive,
// with the gear timer +0xd8 not positive, starts a wheelspin 0x0602ccd0); a spin (+0x150) or a crash (+0x250) clears
// the slip state; 0x0602ccec; then the net force +0xfc = (front demand x +0x108 + rear demand x +0x10c - drag +0x114)
// x 0x140 (0x100 off surfaces 4 and 5) / 256.
void f_0602ca84() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    const int nc = -G<int>(obj + 0x104).get();
    const int ns = -G<int>(obj + 0x100).get();
    int wf = int(f_06027552(0x03700000, ns));
    int wr = int(f_06027552(0x02d00000, ns));
    const int sf = int(f_06027552(G<int>(obj + 0x60), nc));
    const int sr = int(f_06027552(G<int>(obj + 0x64), nc));
    if ((sf ^ wf) >= 0) wf = -wf;
    int front = wf + sf;
    if ((sr ^ wr) >= 0) wr = -wr;
    int rear = wr + sr;
    G<int>(obj + 0x148) = rear;
    const int brake = G<int>(obj + 0xec), grip = G<int>(obj + 0xf8);
    int lon = brake - grip;
    if (lon < 0) lon = -lon;
    if (front < 0) front = -front;
    int demand = lon >= front ? (front >> 2) + lon : front + (lon >> 2);
    const int g140 = G<int>(obj + 0x140);
    G<int>(obj + 0x108) = g140 > demand ? 0x10000 : f_0602755c(g140, demand);
    const int pitch = G<int>(obj + 0xf4).get() + grip;
    const int front_force = -brake - pitch;
    const int drive = G<int>(obj + 0xf0).get() - G<int>(obj + 0x11c).get();
    bool spin = false;
    if (rear < 0) rear = -rear;
    int d = drive - grip;
    if (d >= 0) {
        if (d >= rear) {
            spin = true;
            d += rear >> 2;
        } else {
            d = (d >> 2) + rear;
        }
    } else {
        d = -d;
        d = d >= rear ? d + (rear >> 2) : (d >> 2) + rear;
    }
    const int g144 = G<int>(obj + 0x144);
    const int rf = g144 >= d ? 0x10000 : f_0602755c(g144, d);
    G<int>(obj + 0x10c) = rf;
    if (spin && rf <= 0xcccc && G<int>(obj + 0xd8).get() <= 0) f_0602ccd0();
    const int rear_force = -drive - pitch;
    G<int>(obj + 0x40) = (-G<int>(obj + 0xd0).get()) >> 3;
    if (G<short>(obj + 0x150).get() != 0) {
        const int r5c = G<int>(obj + 0x5c);
        const int ease = rate::thirds() ? rate::ease(0x4000, -r5c) : (-r5c) >> 2;  // (D0007)
        G<int>(obj + 0x58) = G<int>(obj + 0x58).get() + ease;
        G<int>(obj + 0x5c) = r5c + ease;
        G<int>(obj + 0x60) = 0;
        G<int>(obj + 0x64) = 0;
    }
    if (G<short>(obj + 0x250).get() != 0) {
        G<int>(obj + 0x40) = 0;
        G<int>(obj + 0x58) = 0;
        G<int>(obj + 0x5c) = 0;
        G<int>(obj + 0x60) = 0;
        G<int>(obj + 0x64) = 0;
        G<uint>(obj + 0x110) = 0xffff0000u;
    }
    f_0602ccec();
    const int surface = G<short>(obj + 0x7c);
    const int k = surface == 4 || surface == 5 ? 0x140 : 0x100;
    const int net = int(f_06027552(G<int>(obj + 0x108), front_force)) + int(f_06027552(rear_force, G<int>(obj + 0x10c))) -
                    G<int>(obj + 0x114).get();
    G<int>(obj + 0xfc) = int(f_06027552(net, k)) >> 8;
}

// 0x0602ccd0: a wheelspin: unless the timer +0x152 is above 4 or the speed +8 is 20 or less, +0x152 = 10.
void f_0602ccd0() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    if (G<short>(obj + 0x152).get() > 4) return;
    if (G<int>(obj + 8).get() <= 20) return;
    G<short>(obj + 0x152) = 10;
}

// 0x0602ccec: the traction limit: when moving, the drive's share of the rear grip (+0x11c x (1 - +0xe0 / 0x2134) /
// (+0x10c x +0x144)) against the surface and gear threshold 0x0602e938[surface][gear] (surfaces 10 and up, 2 and 3 only
// from 4th gear; +0x264 = threshold / share) puts the tyres over the limit (0x0602d7e4) and, unless +0x16c runs, cuts
// the rear grip +0x110 = +0xe0 / 0x2328 and sets +0xc0 = 2 x +0xe0 (else +0xc0 = 0, or the gear when skipped by the
// surface); +0x10c -= +0x110 within 0x2b85..1.0; +0x110 decays by 0x5c2 while not negative.
void f_0602ccec() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    int c0 = 0;
    if (G<int>(obj + 8).get() > 0) {
        const int drive = G<int>(obj + 0x11c);
        const int left = f_0602755c(int(0x21340000u - (G<uint>(obj + 0xe0).get() << 16)), 0x21340000);
        const int top = int(f_06027552(left, drive));
        const int bottom = int(f_06027552(G<int>(obj + 0x144), G<int>(obj + 0x10c)));
        const int gear = G<short>(obj + 0xdc);
        c0 = gear;
        const int share = f_0602755c(top, bottom);
        const int surface = G<short>(obj + 0x7c);
        const bool special = surface >= 10 || surface == 2 || surface == 3;
        if (!special || gear > 2) {
            const int threshold = G<ushort>(0x0602e938 + std::uint32_t(surface * 8 + gear * 2));
            c0 = 0;
            G<int>(obj + 0x264) = f_0602755c(threshold, share);
            if (threshold <= share) {
                f_0602d7e4();
                if (G<short>(obj + 0x16c).get() <= 0) {
                    const std::uint32_t e0 = G<uint>(obj + 0xe0);
                    c0 = int(e0 << 1);
                    G<int>(obj + 0x110) = f_0602755c(int(e0 << 16), 0x23280000);
                }
            }
        }
    }
    const int cut = G<int>(obj + 0x110);
    int g = G<int>(obj + 0x10c).get() - cut;
    if (g > 0x2b85) {
        if (g > 0x10000) g = 0x10000;
    } else {
        g = 0x2b85;
    }
    if (cut >= 0) G<int>(obj + 0x110) = cut - rate::integrate(obj, &rate::Car::spin, 0x5c2);
    G<int>(obj + 0x10c) = g;
    G<int>(obj + 0xc0) = c0;
}

// 0x0602cdf6: the steering geometry: from the steer angle +0x40 + +0x58 and the rear +0x5c (each moved a quarter turn
// toward the other side), the turn centre (0x2c000 x sin(rear) / sin(difference), along the front) gives the yaw step
// +0x154 = speed +0xc / radius x 0x28be60db (0 when straight), added to the heading +0x30; the travel direction
// +0x28 = +0x30 + the slip +0x2c (+0x2c kept while +0x252 is 1); the side forces +0x60 / +0x64 ease a quarter toward
// speed x sin(turn) x 0x28d0fa x 0x320; the camera heading 0x06063ef0 averages toward the car's; near the road's
// direction +0x25c (or its reverse, within 0x444) for two frames or more (+0x258 counts) the heading is pulled toward it
// by up to 0x3c a frame.
void f_0602cdf6() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    int quarter = 0x4000;
    bool left = false;
    const int steer = G<int>(obj + 0x40);
    int rear = G<int>(obj + 0x5c);
    if (steer + G<int>(obj + 0x58).get() <= rear) {
        quarter = -0x4000;
        left = true;
    }
    const int front = G<int>(obj + 0x58).get() + steer + quarter;
    rear += quarter;
    int yaw = 0;
    int dir = front;
    const int sd = f_06027348(front - rear);
    const int base = int(f_06027552(0x0002c000, f_06027348(rear)));
    if (sd != 0) {
        int radius = f_0602755c(base, sd);
        if (radius < 0) radius = -radius;
        const int along = int(f_06027552(radius, f_06027348(front)));
        const int across = int(f_06027552(radius, f_06027344(front))) + 0x16000;
        const int a = f_0602744c(along, across);
        const int sa = f_06027348(a);
        if (sa != 0) {
            int r = f_0602755c(along, sa);
            if (r < 0) r = -r;
            if (left) r = -r;
            if (r != 0) {
                int q = f_0602755c(G<int>(obj + 0xc), r);
                const bool neg = q < 0;
                if (neg) q = -q;
                yaw = int(f_06027552(q, 0x28be60db) >> 16);
                if (neg) yaw = -yaw;
                dir = a;
            }
        }
    }
    // The original integrates the end rate over 50 ms. For a linear
    // change in yaw rate the difference between the two right endpoint
    // rules is one field times the rate change. Keep +154 and the tyre
    // load free of this integration correction.
    const int change = rate::thirds() ? yaw - G<int>(obj + 0x154).get() : 0;
    const int rotation = rate::integrate(obj, &rate::Car::yaw, yaw + change);
    G<int>(obj + 0x30) = std::int16_t(G<int>(obj + 0x30).get() + rotation);
    G<int>(obj + 0x154) = yaw;
    if (rear == front) dir = front;
    int slip = dir - quarter;
    if (G<short>(obj + 0x252).get() == 1) slip = G<int>(obj + 0x2c);
    else G<int>(obj + 0x2c) = slip;
    const int travel = std::int16_t(G<int>(obj + 0x30).get() + slip);
    const int old = G<int>(obj + 0x28);
    G<int>(obj + 0x28) = travel;
    const int turn = rate::thirds() ? rate::thrice(int(std::int16_t(travel - old))) - change : travel - old;
    int side = int(f_06027552(G<int>(obj + 0xc), f_06027348(turn)));
    side = int(f_06027552(int(f_06027552(side, 0x0028d0fa)), 0x03200000));
    const int s60 = G<int>(obj + 0x60), s64 = G<int>(obj + 0x64);
    if (rate::thirds()) {
        G<int>(obj + 0x60) = s60 + rate::ease(0x4000, side - s60);
        G<int>(obj + 0x64) = s64 + rate::ease(0x4000, side - s64);
    } else {
        G<int>(obj + 0x60) = s60 + ((side - s60) >> 2);
        G<int>(obj + 0x64) = s64 + ((side - s64) >> 2);
    }
    const int heading = G<int>(obj + 0x30), dir28 = G<int>(obj + 0x28);
    const int want = (int(std::int16_t(heading - dir28)) >> 2) + dir28 + (G<int>(obj + 0xd0).get() >> 5);
    int cam = G<int>(0x06063ef0);
    const int mag = cam < 0 ? -cam : cam;
    if (mag >= 0x4000 && (want ^ cam) < 0) {
        cam = cam >= 0 ? int(std::uint32_t(cam) | 0xffff0000u) : int(std::uint32_t(cam) & 0xffff);
    }
    G<int>(0x06063ef0) = rate::thirds() ? cam + rate::ease(0x8000, want - cam) : (want + cam) >> 1;
    int road = G<int>(obj + 0x25c);
    const auto near = [&](int r) {
        const int d = G<int>(obj + 0x30).get() - r;
        return d <= 0x444 && d > -0x444;
    };
    if (!near(road)) {
        road += road >= 0 ? -0x8000 : 0x8000;
        if (!near(road)) {
            G<int>(obj + 0x258) = 0;
            return;
        }
    }
    const int count = G<int>(obj + 0x258).get() + 1;
    G<int>(obj + 0x258) = count;
    if (count < (rate::thirds() ? 4 : 2)) return;  // Start pulling after 50 ms near the road heading.
    // (At 60, D0007: a pull of at most 0x3c a tick that closes the gap when it can: at most 0x14 a sub-step, so three
    // compose to the tick's.)
    const int most = rate::thirds() ? 0x14 : 0x3c;
    int pull = road - G<int>(obj + 0x28).get();
    if (pull <= -most) pull = -most;
    else if (pull > most) pull = most;
    G<int>(obj + 0x30) = G<int>(obj + 0x30).get() + pull;
}

}  // namespace spe::game
