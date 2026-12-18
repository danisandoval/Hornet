// 0x06034000-0x06034FFF (SDK library range).
#include "game/fixed.h"
#include "game/functions.h"
#include "game/rate.h"
#include "game/sh2_div.h"

namespace spe::game {

// Course 2's moving objects (0x06033bc8; 0x2c-byte records from 0x06082a7c built by 0x06033aac): +1 the kind (1-4),
// +2 the heading (halfword), +4/+8/+0xc the position, +0x10 the frame timer, +0x11 the frame, +0x12 the heading step,
// +0x14/+0x18/+0x1c the base position, +0x20 the radius, +0x24 the bob (halfword), +0x26 the state, +0x28 the speed.
// The SH-2 passes the record in r14 and the player's car (0x0607e944) in r10.

namespace {

// The ground height under (x, z) through the work vector 0x06083238 (x, y, z; the face to 0x06083244).
int course_object_ground(std::uint32_t rec) {
    G<int>(0x06083238) = G<int>(rec + 4).get();
    G<int>(0x06083240) = G<int>(rec + 0xc).get();
    f_06027ede(f_06006838(G<int>(rec + 4).get(), G<int>(rec + 0xc).get()), Ptr<int>(0x06083238u),
               Ptr<undefined2>(0x06083244u));
    return G<int>(0x0608323c).get();
}

// push, translate to (x, y, z), turn by `heading` about the vertical axis (0x06026ede).
void course_object_place(int x, int y, int z, int heading) {
    f_06026dbc();
    f_06026e2e(uint(x), uint(y), uint(z));
    f_06026ede(heading);
}

}  // namespace

// 0x06034000: moves a course object along its circle: kind 3 only moves its base z (+0x1c) by the step (+0x12). Else
// the heading (+2) turns by the step and x = base x + radius * sin, z = base z + radius * cos (16.16); kind 2 stands on
// the ground (0x06027ede), the others at base y plus, when the bob (+0x24) is set, radius * (cos / sin of bob * sin)
// (0x0602755c).
void f_06034000(uint rec) {
    // (At 60 a third of the tick's step each sub-step, D0007 step 10.)
    if (G<char>(rec + 1).get() == 3) {
        G<int>(rec + 0x1c) = G<int>(rec + 0x1c).get() + rate::advance(rec + 0x1c, G<short>(rec + 0x12).get());
        return;
    }
    const int angle = int(G<short>(rec + 2).get()) + rate::advance(rec + 2, G<short>(rec + 0x12).get());
    G<short>(rec + 2) = short(angle);
    const int s = f_06027344(angle);
    const int radius = G<int>(rec + 0x20).get();
    G<int>(rec + 4) = sh2::fixmul(s, radius) + G<int>(rec + 0x14).get();
    G<int>(rec + 0xc) = sh2::fixmul(f_06027348(angle), radius) + G<int>(rec + 0x1c).get();
    if (G<char>(rec + 1).get() == 2) {
        G<int>(rec + 8) = course_object_ground(rec);
        return;
    }
    int y = 0;
    const int bob = G<short>(rec + 0x24).get();
    if (bob != 0) {
        const int b = sh2::fixmul(s, bob);
        y = sh2::fixmul(f_0602755c(f_06027348(b), f_06027344(b)), radius);
    }
    G<int>(rec + 8) = y + G<int>(rec + 0x18).get();
}

// 0x06034168: draws a course object by kind: 1 and 4 with model 0x0600a5b2, 2 (turned half a turn) and 3 (at its
// base position) with 0x0600a4ca, at the object's frame (+0x11). Kind 4 draws two more copies once 0x06083250 reaches
// 0x4ec (offset -0x280000, -0x3e0000 in x, z) and 0x627 (offset -0x190000, -0x1c0000, heading + 2).
void f_06034168(uint rec) {
    const int kind = G<char>(rec + 1).get();
    const int x = G<int>(rec + 4).get(), y = G<int>(rec + 8).get(), z = G<int>(rec + 0xc).get();
    const int heading = G<short>(rec + 2).get();
    const int frame = G<char>(rec + 0x11).get();
    if (kind == 1) {
        course_object_place(x, y, z, heading);
        f_0600a5b2(frame);
        f_06026df8();
    } else if (kind == 2) {
        course_object_place(x, y, z, short(heading + 0x8000));
        f_0600a4ca(frame);
        f_06026df8();
    } else if (kind == 3) {
        course_object_place(G<int>(rec + 0x14).get(), G<int>(rec + 0x18).get(), G<int>(rec + 0x1c).get(), heading);
        f_0600a4ca(frame);
        f_06026df8();
    } else if (kind == 4) {
        course_object_place(x, y, z, heading);
        f_0600a5b2(frame);
        f_06026df8();
        if (G<int>(0x06083250).get() < 0x4ec) return;
        course_object_place(x - 0x280000, y, z - 0x3e0000, heading);
        f_0600a5b2(frame);
        f_06026df8();
        if (G<int>(0x06083250).get() < 0x627) return;
        course_object_place(x - 0x190000, y, z - 0x1c0000, heading + 2);
        f_0600a5b2(frame);
        f_06026df8();
    }
}

// 0x0603446c: clears the state (+0x26) of the first five course objects.
void f_0603446c() {
    for (std::uint32_t k = 0; k < 5; ++k) G<byte>(0x06082a7c + k * 0x2c + 0x26) = 0;
}

// 0x0603449c: a kind-2 object near the player: the object's x, z and the car's x (+0x10), z (+0x18) go to
// 0x06083238..0x06083244, dx * dx (16.16) to 0x06083248; when the distance (0x06027476, the sum halved twice and the
// root doubled when it overflows) is below 8.0 the state (+0x26) becomes 1.
void f_0603449c(uint rec, uint player) {
    if (G<char>(rec + 1).get() != 2) return;
    const int ox = G<int>(rec + 4).get(), oz = G<int>(rec + 0xc).get();
    const int px = G<int>(player + 0x10).get(), pz = G<int>(player + 0x18).get();
    G<int>(0x06083238) = ox;
    G<int>(0x0608323c) = oz;
    G<int>(0x06083240) = px;
    G<int>(0x06083244) = pz;
    G<int>(0x06083248) = sh2::fixmul(px - ox, px - ox);
    const std::uint32_t sum = std::uint32_t(G<int>(0x06083248).get()) + std::uint32_t(sh2::fixmul(pz - oz, pz - oz));
    const int dist = int(sum) < 0 ? f_06027476(sum >> 2) << 1 : f_06027476(sum);
    if (dist < 0x80000) G<byte>(rec + 0x26) = 1;
}

// 0x06034560: an object starts to follow the player: its heading (+2) takes the car's +0x28 (low halfword), its speed
// (+0x28) twice the car's +0xc, and its state (+0x26) becomes 2.
void f_06034560(uint rec, uint player) {
    G<ushort>(rec + 2) = ushort(G<uint>(player + 0x28).get());
    G<int>(rec + 0x28) = G<int>(player + 0xc).get() << 1;
    G<byte>(rec + 0x26) = 2;
}

// 0x0603458c: a following object moves on by its speed (+0x28) along heading + 0x4000 and stands on the ground.
void f_0603458c(uint rec) {
    const int angle = int(G<short>(rec + 2).get()) + 0x4000;
    const int speed = G<int>(rec + 0x28).get();
    G<int>(rec + 4) = G<int>(rec + 4).get() + rate::advance(rec + 4, sh2::fixmul(f_06027344(angle), speed));  // (thirds at 60)
    G<int>(rec + 0xc) = G<int>(rec + 0xc).get() + rate::advance(rec + 0xc, sh2::fixmul(f_06027348(angle), speed));
    G<int>(rec + 8) = course_object_ground(rec);
}

// 0x06034640: draws a following object with 0x0600a4ca at its frame.
void f_06034640(uint rec) {
    course_object_place(G<int>(rec + 4).get(), G<int>(rec + 8).get(), G<int>(rec + 0xc).get(), G<short>(rec + 2).get());
    f_0600a4ca(G<char>(rec + 0x11).get());
    f_06026df8();
}

// 0x060346c0: steps a course object's animation: the timer (+0x10) counts to the kind's period (the byte at
// 0x060631b3 + kind), then the frame (+0x11) moves on, wrapping at the kind's frame count (0x060631b7 + kind).
void f_060346c0(uint rec) {
    if (!rate::full()) return;  // (the timer counts ticks: sub-step 0 at 60, D0007 step 10)
    const int kind = G<char>(rec + 1).get();
    const int period = G<char>(0x060631b4 + std::uint32_t(kind - 1)).get();
    const int frames = G<char>(0x060631b8 + std::uint32_t(kind - 1)).get();
    const int t = G<char>(rec + 0x10).get() + 1;
    G<byte>(rec + 0x10) = byte(t);
    if (t < period) return;
    G<byte>(rec + 0x10) = 0;
    int f = G<char>(rec + 0x11).get() + 1;
    if (f >= frames) f = 0;
    G<byte>(rec + 0x11) = byte(f);
}

// 0x06034708: the horse's gait (the record `rec`, 0x0607eb8c; called while 0x06083255 is set): the previous step +0xc
// is kept at +0x10, then the step advances (0x06034754), the two legs' frames (0x060347a8) and the hoof sound
// (0x06034848). The three helpers take the record in r14 (inlined here). The SH-2's r0 is not read.
void f_06034708(int rec) {
    const std::uint32_t r = std::uint32_t(rec);
    G<uint>(r + 0x10) = G<uint>(r + 0xc).get();
    // 0x06034754: the phase +8 grows by speed << 16 / 300.0 (0x0602755c, the speed is the car's +8), wrapping to 0 at
    // 6.0; the step +0xc is its whole part & 7.
    const int step = f_0602755c(G<int>(G<uint>(0x0607e944).get() + 8).get() << 16, 0x012c0000);
    // (At 60 the phase grows by thirds and the legs' counters count ticks, sub-step 0; D0007 step 10.)
    int phase = G<int>(r + 8).get() + rate::advance(r + 8, step);
    if (phase >= 0x00060000) phase = 0;
    G<int>(r + 8) = phase;
    G<uint>(r + 0xc) = (std::uint32_t(phase) >> 16) & 7;
    // 0x060347a8: entering step 1 starts the front legs (+1 = 0xff, +2 = 0), entering step 5 the back legs (+4, +5);
    // each pair's counter (+2, +5) counts, its frame (+0, +3) is the count & 3 and the flag (+1, +4) clears at 3.
    const std::uint32_t now = G<uint>(r + 0xc), before = G<uint>(r + 0x10);
    if (now == 1 && before != 1) {
        G<byte>(r + 1) = 0xff;
        G<byte>(r + 2) = 0;
    }
    if (now == 5 && before != 5) {
        G<byte>(r + 4) = 0xff;
        G<byte>(r + 5) = 0;
    }
    for (std::uint32_t leg = 0; leg <= 3 && rate::full(); leg += 3) {
        const byte count = byte(G<byte>(r + leg + 2).get() + 1);
        G<byte>(r + leg + 2) = count;
        G<byte>(r + leg) = byte(count & 3);
        if ((count & 3) == 3) G<byte>(r + leg + 1) = 0;
    }
    // 0x06034848: a hoof sound (0x0601d5f4 type 0) when the step changed, with the horse (0x06083255) and bits 0x28000
    // of the mode word 0x0607ebc4: steps 0 and 5 0xae113dff, 3 0xae113bff, 4 0xae113cff below speed 0x104; from 0x104
    // on step 5 is silent.
    if (G<byte>(0x06083255).get() == 0) return;
    if ((G<uint>(0x0607ebc4).get() & 0x28000) == 0) return;
    if (now == before) return;
    const bool slow = G<int>(G<uint>(0x0607e944).get() + 8).get() < 0x104;
    std::uint32_t call = 0;
    if (now == 0 || (now == 5 && slow)) call = 0xae113dff;
    else if (now == 3) call = 0xae113bff;
    else if (now == 4) call = 0xae113cff;
    if (call != 0) f_0601d5f4(0, call);
}

// 0x06034900: the player's car sounds in Saturn mode (0x06083255): the crash call 0xae1128ff at +0xb8 = 0x2c or
// +0x1bc = 0x28, then the speed parameter (type 2): |+0x5c| >> 10, at most 7.
void f_06034900() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    if (G<int>(obj + 0xb8).get() == 0x2c || G<int>(obj + 0x1bc).get() == 0x28) f_0601d5f4(0, 0xae1128ff);
    std::uint32_t v = G<uint>(obj + 0x5c);
    if (int(v) < 0) v = 0u - v;
    v >>= 10;
    f_0601d5f4(2, v > 7 ? 7 : v);
}

// 0x06034e58: restarts the slave SH-2: SMPC command 0x03 (SSHOFF, from 0x06059cad), the slave's BIOS entry vector
// (the pointer at 0x06063580, 0x06000250) set to the slave loop 0x06034f08, then 0x02 (SSHON, from 0x06059cac). The
// SMPC register addresses come from the library's pointers at 0x0606358c (SF) and 0x06063584 (COMREG). A busy
// delay between the two commands is dropped (docs/porting.md rule 3). The port runs slave jobs where they are posted,
// so the slave loop itself never runs. Returns SF & 1 after the last command (0).
byte f_06034e58() {
    G<uint>(0x06063578) = 0;
    const Ptr<byte> sf(G<uint>(0x0606358c).get());
    const Ptr<byte> comreg(G<uint>(0x06063584).get());
    while ((*sf & 1) == 1) {
    }
    *sf = 1;
    *comreg = G<byte>(0x06059cad);
    while ((*sf & 1) == 1) {
    }
    G<uint>(G<uint>(0x06063580).get()) = 0x06034f08;
    *sf = 1;
    *comreg = G<byte>(0x06059cac);
    while ((*sf & 1) == 1) {
    }
    return byte(*sf & 1);
}

// 0x06034f78: sets a bit field in the word at `addr`: the low `width` bits of `value` go to the field whose position
// is counted from the most significant bit (field = position << 8 | width). The loops are the SH-2's, so a width of
// 0 behaves as it does there. Callers use it as a "changed" flag (value 1, width 1) on a word of dirty bits.
void f_06034f78(uint value, uint field, uint addr) {
    const int width = int(field & 0xff);
    const int pos = int((field & 0xff00) >> 8);
    uint mask = 0;  // the low `width` ones
    uint keep = 0xffffffffu;
    int n = width;
    for (;;) {
        mask = mask * 2 + 1;
        keep <<= 1;
        if (--n <= 0) break;
        mask = mask * 2 + 1;
        keep <<= 1;
        if (--n <= 0) break;
    }
    uint field_bits = value & mask;
    n = 32 - width - pos;
    if (n != 0) {
        for (;;) {
            keep = keep * 2 + 1;  // the bits outside the field
            field_bits <<= 1;
            if (--n <= 0) break;
            keep = keep * 2 + 1;
            field_bits <<= 1;
            if (--n <= 0) break;
        }
    }
    G<uint>(addr) = field_bits | (keep & G<uint>(addr).get());
}

// 0x06034fe0: signed 32-bit divide, r1 / r0, on the SH-2's on-chip divide unit (DVSR 0xffffff00 = divisor, DVDNT
// 0xffffff04 = dividend, quotient read at DVDNTL 0xffffff14). The kit does not model the unit, so the quotient is
// computed natively with its documented results: truncation toward zero; a divisor of 0, or the overflow of
// 0x80000000 / -1, gives 0x7fffffff for a non-negative dividend and 0x80000000 for a negative one (OVF is not kept).
int f_06034fe0(int divisor, int dividend) {
    if (divisor == 0) return dividend < 0 ? INT32_MIN : INT32_MAX;
    if (divisor == -1) return dividend == INT32_MIN ? INT32_MIN : -dividend;
    return dividend / divisor;
}

// 0x06034ffc: signed 32-bit divide, r1 / r0 (DIV0S/DIV1 sequence). A divisor of 0 stores 0x44e at 0x060a246c and
// returns 0.
int f_06034ffc(int divisor, int dividend) {
    if (divisor == 0) {
        G<uint>(0x060a246c) = 0x44e;
        return 0;
    }
    Sh2Div d;
    uint r1 = uint(dividend);
    d.div0s(r1, 0);                // div0s r2,r1 with r2 = 0
    const uint r3_sign = d.subc(0, 0);  // subc r3,r3: -T, the dividend's sign
    r1 = d.subc(r1, 0);            // subc r2,r1
    uint r3 = r3_sign;
    d.div0s(r3, uint(divisor));    // div0s r0,r3
    for (int i = 0; i < 32; ++i) {
        r1 = d.rotcl(r1);
        r3 = d.div1(r3, uint(divisor));
    }
    r1 = d.rotcl(r1);
    r1 = d.addc(r1, 0);
    return int(r1);
}

}  // namespace spe::game
