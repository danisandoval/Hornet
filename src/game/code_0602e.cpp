// 0x0602e000-0x0602efff.
#include "game/functions.h"

namespace spe::game {

// 0x0602e5e4: copies the current object's two words +0x238 and +0x23c to 0x06083264 and 0x06083268.
void f_0602e5e4() {
    G<uint>(0x06083264) = G<uint>(G<uint>(0x0607e944) + 0x238).get();
    G<uint>(0x06083268) = G<uint>(G<uint>(0x0607e944) + 0x23c).get();
}

namespace {

// 0x0602e610's distance of a car from the player: the square root (0x06027476) of dx^2 + dz^2 (16.16; on overflow a
// quarter of the sum, rooted and doubled), made positive.
int car_distance(std::uint32_t obj, std::uint32_t car) {
    const int dx = G<int>(car + 0x10).get() - G<int>(obj + 0x10).get();
    const int dz = G<int>(car + 0x18).get() - G<int>(obj + 0x18).get();
    const std::uint32_t sum = f_06027552(dx, dx) + f_06027552(dz, dz);
    int r = int(sum) < 0 ? f_06027476(sum >> 2) << 1 : f_06027476(sum);
    return r < 0 ? -r : r;
}

}  // namespace

// 0x0602e610: the passing whoosh: when the car just ahead of the player (+0x238) or just behind (+0x23c) changes from
// last frame's (0x06083264 / 0x06083268) and the car that swapped is within 15.0, the whoosh plays on the side it is
// (the bearing against the heading +0x28; mirrored with 0x06078663): 0xae1105ff / 0xae1106ff, or 0xae1109ff /
// 0xae110aff when the speeds +8 differ by 0x50 or more. The two cars are kept.
void f_0602e610() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    std::uint32_t car = G<uint>(obj + 0x238);
    const auto keep = [&]() {
        G<uint>(0x06083264) = G<uint>(obj + 0x238).get();
        G<uint>(0x06083268) = G<uint>(obj + 0x23c).get();
    };
    if (G<uint>(0x06083264).get() == car) return keep();
    if (G<uint>(0x06083268).get() != car) {
        car = G<uint>(obj + 0x23c);
        if (car != G<uint>(0x06083264).get()) return keep();
    }
    int dv = G<int>(car + 8).get() - G<int>(obj + 8).get();
    if (dv < 0) dv = -dv;
    if (car_distance(obj, car) >= 0x000f0000) return keep();
    const int a = std::int16_t(-f_0602744c(G<int>(car + 0x10).get() - G<int>(obj + 0x10).get(),
                                           G<int>(car + 0x18).get() - G<int>(obj + 0x18).get()));
    const std::uint32_t bearing = (std::uint32_t(a) & 0xffff) | 0x10000;
    int d = int(G<uint>(obj + 0x28).get() - bearing);
    if (d <= 0) d = -d;
    const bool front_half = (std::uint32_t(d) & 0xffff) < 0x8000;
    const bool left = G<byte>(0x06078663).get() == 0 ? front_half : !front_half;
    if (left) f_0601d5f4(0, dv < 0x50 ? 0xae1105ff : 0xae1109ff);
    else f_0601d5f4(0, dv < 0x50 ? 0xae1106ff : 0xae110aff);
    keep();
}

namespace {

// The player's physics step after its first part (0x0602eec2..0x0602efba, shared by both jump-table targets of
// 0x0602ecf2). The module is hand-written assembly: r0 and r14 hold the player's object (0x0607e944) throughout.
void physics_body(std::uint32_t obj) {
    f_0602eff0();
    G<uint>(0x0607eac8) = 0;
    G<ushort>(obj + 0x252) = G<ushort>(obj + 0x250).get();
    f_0602f3ec();
    f_0602f7bc();
    f_0602f0e8();
    if (G<ushort>(obj + 0x9c).get() != 0) f_0602f270();
    else f_0602f17c();
    f_0602f474();
    f_0602f4b4();
    f_0602f5b6();
    f_0602efcc();
    f_0602c690();
    f_0602c8e2();
    f_0602ca84();
    if (G<ushort>(obj + 0x9e).get() != 0) f_0602d08a();
    else f_0602d43c();
    f_0602cdf6();
    f_0602d814();
    f_0602d8bc();
    G<uint>(obj) = G<uint>(obj).get() & 0xfffffc3fu;
}

}  // namespace

// 0x0602ecf2: the player's driving physics: a jump through the table 0x0602ed0c by the step 0x0607eae4.
//   0x0602ed18 (steps 0 and 1): the first frame: the byte 0x0602fda1 = 0x50, the step counts up, the car's state set
//     (+0x5c = 0; +0x108, +0x10c = 1.0; the wheel words +0x120..+0x12c = 1; +0x80 = 0xffff0000), the two bytes
//     +0x7e/+0x7f from 0x0602ee90 by the surface halfword +0x7c, +0xc8 the torque table of 0x0602ede8, +0xcc/+0xce
//     from 0x0602ee20 (or 0x0602ee58 when +0x9e is set); the controls 0x060302c6; then the body;
//   0x0602eeac (later steps): 0x0602fda4, then the body (above).
void f_0602ecf2() {
    const std::uint32_t target = G<uint>(0x0602ed0c + G<uint>(0x0607eae4).get() * 4);
    const std::uint32_t obj = G<uint>(0x0607e944);
    if (target == 0x0602ed18) {
        G<byte>(0x0602fda1) = 0x50;
        G<uint>(0x0607eae4) = G<uint>(0x0607eae4).get() + 1;
        G<uint>(obj + 0x5c) = 0;
        G<uint>(obj + 0x108) = 0x10000;
        G<uint>(obj + 0x10c) = 0x10000;
        for (std::uint32_t k = 0; k < 4; ++k) G<uint>(obj + 0x120 + k * 4) = 1;
        G<uint>(obj + 0x80) = 0xffff0000u;
        const std::int32_t surface = G<short>(obj + 0x7c).get();
        G<byte>(obj + 0x7e) = G<byte>(0x0602ee90 + std::uint32_t(surface * 2)).get();
        G<byte>(obj + 0x7f) = G<byte>(0x0602ee90 + std::uint32_t(surface * 2) + 1).get();
        G<uint>(obj + 0xc8) = G<uint>(0x0602ede8 + std::uint32_t(surface * 4)).get();
        const std::uint32_t t = (G<ushort>(obj + 0x9e).get() == 0 ? 0x0602ee20u : 0x0602ee58u) + std::uint32_t(surface * 4);
        G<ushort>(obj + 0xcc) = G<ushort>(t).get();
        G<ushort>(obj + 0xce) = G<ushort>(t + 2).get();
        f_060302c6();
    } else if (target == 0x0602eeac) {
        f_0602fda4();
    } else {
        unported(target);
    }
    physics_body(obj);
}

// 0x0602efcc: the player's heading sine and cosine (0x06027358 of +0x24 into +0x100 / +0x104).
void f_0602efcc() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    f_06027358(G<int>(obj + 0x24).get(), Ptr<undefined4>(obj + 0x100), Ptr<undefined4>(obj + 0x104));
}

// 0x0602eccc: signed 32-bit divide r1 / r0 on the divide unit with interrupts masked (DVSR 0xffffff00 = r0, DVDNT
// 0xffffff04 = r1, the quotient read at DVDNTL 0xffffff14; r1 gets it too). Computed natively as 0x06034fe0.
int f_0602eccc(int divisor, int dividend) { return f_06034fe0(divisor, dividend); }

}  // namespace spe::game
