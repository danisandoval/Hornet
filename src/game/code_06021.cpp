// 0x06021000-0x06021FFF.
#include "game/functions.h"

namespace spe::game {

// 0x060210f6: selects scroll screen 8 (0x0603850c), turns its flag byte 0x06087c87 off and applies the screen record
// at 0x06087c84 (0x06038120), ends the selection (0x06038520).
void f_060210f6() {
    f_0603850c(8);
    G<byte>(0x06087c87) = 0;
    f_06038120(P<byte>(0x06087c84));
    f_06038520();
}

// 0x06021128: selects scroll screen 8 (0x0603850c), turns its flag byte 0x06087c87 on and applies the screen record at
// 0x06087c84 (0x06038120), ends the selection (0x06038520); then clears the bytes 0x06089594, 0x06089595 and the
// word 0x06089598.
void f_06021128() {
    f_0603850c(8);
    G<byte>(0x06087c87) = 1;
    f_06038120(Ptr<byte>(0x06087c84));
    f_06038520();
    G<byte>(0x06089594) = 0;
    G<byte>(0x06089595) = 0;
    G<uint>(0x06089598) = 0;
}

namespace {

// One value of the trajectory table, by the routine's own soft-float calls: int((c * j - 4.9 * j * j) * scale), c the
// constant (hi, lo), scale the high word of a double whose low word is 0.
int trajectory(std::uint32_t j, std::uint32_t c_hi, std::uint32_t c_lo, std::uint32_t scale_hi) {
    SatStack frame;
    const auto t = frame.alloc<uint>(10);
    auto word = [&](std::uint32_t k) { return t.addr + k * 4; };
    auto rd = [&](std::uint32_t k) { return G<uint>(word(k)).get(); };
    f_06035bc8(j, Ptr<uint>(word(0)));                                                // j
    f_060359e4(Ptr<uint>(word(0)), c_hi, c_lo, rd(0), rd(1));                       // c * j
    f_06035bc8(j, Ptr<uint>(word(2)));                                                // j
    f_06035bc8(j, Ptr<uint>(word(4)));                                                // j
    f_060359e4(Ptr<uint>(word(4)), rd(4), rd(5), rd(2), rd(3));                      // j * j
    f_060359e4(Ptr<uint>(word(4)), 0x40139999, 0x9999999a, rd(4), rd(5));          // * 4.9
    f_06035460(Ptr<uint>(word(6)), rd(4), rd(5), rd(0), rd(1));                      // c * j - j * j * 4.9
    f_060359e4(Ptr<uint>(word(6)), scale_hi, 0, rd(6), rd(7));                       // * scale
    return f_060357b8(rd(6), rd(7));
}

}  // namespace

// 0x06021178: course 1's scenery palette switch by the current object's place (0x0607e940: x +0x10, z +0x18, course
// position +0x1ec). The flag word 0x0608959c: bit 0 = the second set is in, bit 1 = a change is due. Inside the box
// x 0x760001..0x14affff, z -0xc4ffff..0xcfffff, a position within 0x58..0x79 brings the second set in; outside it, the
// three corners (x below -0x1660000 / -0x16b0000 / -0x1710000 with z below -0x2330000 / -0x22d0000 / -0x2280000) bring
// it in and anywhere else takes it out. A due change loads that set's palettes by SCU DMA (0x0602766c): the 0x25f00400
// palette (0x060039f2 for the second set, 0x060039c8 for the first), 0x200 bytes (0x0604d608 / 0x0604d408) at the
// colour base (0x06059ffc * 8 + 0x06063f5c), 0x17c0 bytes (0x0604efc8 / 0x0604d808) at base + 0x3c0, and the cars'
// colours: without 0x06083255 0xc0 bytes of the table 0x0605d084 / 0x0605d05c for 0x06078868 at base + 0x40 and for the
// byte 0x0607ed91 at base + 0x100; with it 0x20 bytes of 0x0605d0b4 / 0x0605d0ac for 0x0607eab8 at the slot (byte
// 0x060448b5 + course, + 0x0607886c) * 32 + 0x06059ffc * 8 + 0x06063f5c. Then bit 1 is cleared. The SH-2's r0 is not
// used by its caller.
uint f_06021178() {
    constexpr std::uint32_t kFlags = 0x0608959c;
    const std::uint32_t obj = G<uint>(0x0607e940);
    const int x = G<int>(obj + 0x10), z = G<int>(obj + 0x18), at = G<int>(obj + 0x1ec);
    auto bring_in = [] {
        if ((G<ushort>(kFlags).get() & 1) == 0) G<ushort>(kFlags) = ushort(G<ushort>(kFlags).get() | 3);
    };
    if (x > 0x760000 && x < 0x14b0000 && z < 0xd00000 && z > -0xc50000) {
        if (at > 87 && at < 122) bring_in();
    } else if ((x < -0x1660000 && z < -0x2330000) || (x < -0x16b0000 && z < -0x22d0000) ||
               (x < -0x1710000 && z < -0x2280000)) {
        bring_in();
    } else if ((G<ushort>(kFlags).get() & 1) != 0) {
        G<ushort>(kFlags) = ushort((G<ushort>(kFlags).get() & 0xfffe) | 2);
    }
    if ((G<ushort>(kFlags).get() & 2) == 0) return 0;
    const bool second = (G<ushort>(kFlags).get() & 1) != 0;
    const std::uint32_t base = G<uint>(0x06059ffc) * 8 + G<uint>(0x06063f5c);
    if (second) f_060039f2();
    else f_060039c8();
    f_0602766c(base, second ? 0x0604d608 : 0x0604d408, 0x200);
    f_0602766c(base + 0x3c0, second ? 0x0604efc8 : 0x0604d808, 0x17c0);
    if (G<byte>(0x06083255).get() == 0) {
        const std::uint32_t table = second ? 0x0605d084 : 0x0605d05c;
        f_0602766c(base + 0x40, G<uint>(table + G<uint>(0x06078868) * 4), 0xc0);
        f_0602766c(base + 0x100, G<uint>(table + uint(G<byte>(0x0607ed91).get()) * 4), 0xc0);
    } else {
        const std::uint32_t table = second ? 0x0605d0b4 : 0x0605d0ac;
        const std::uint32_t at_slot = (uint(G<byte>(0x060448b5 + G<uint>(0x0607ead8)).get()) +
                                       uint(G<ushort>(0x0607886c).get())) * 32 + G<uint>(0x06059ffc) * 8 +
                                      G<uint>(0x06063f5c);
        f_0602766c(at_slot, G<uint>(table + G<uint>(0x0607eab8) * 4), 0x20);
    }
    G<ushort>(kFlags) = ushort(G<ushort>(kFlags).get() & 0xfffd);
    return 0;
}

// 0x06021450: the course's object-set tables. Per course (0x0607ead8): the 12 words at 0x06089d98.. (pointers into the
// course data loaded at 0x00200000 and sizes, 0x06089e24 the count); the 24-byte records at 0x060897d0 from the
// course's position tables (x, y, -z, then zeros and the angle step 360-divided: +0x14, +0x16 halfwords) with their
// per-record words at 0x060896b8, 0x0608962c, 0x06089744 (0) and 0x060895a0 (the group number); then the 8-byte
// entries of 0x06089b18 (four fixed ones, then a word and two halfwords each): the jump heights int((83.3 j - 4.9 j j)
// * scale) (soft-float routines 0x06035bc8 / 0x060359e4 / 0x06035460 / 0x060357b8) for the first 36 and the
// 63.7-based ones at +0x140, and the rest of the table (to 0x06089d98) set to 0 with the halfwords 0xfa13 and 0.
void f_06021450() {
    constexpr std::uint32_t kRec = 0x060897d0, kA = 0x060896b8, kB = 0x0608962c, kC = 0x06089744, kGroup = 0x060895a0;
    constexpr std::uint32_t kHead = 0x06089d98;
    const std::uint32_t course = G<uint>(0x0607ead8);
    // copies one record from `src` (x, y, z at +0, +4, +8) to record i, and clears its words; the angle halfwords
    // are given by the caller. The per-record words are 0 with the group `group`.
    auto record = [&](std::uint32_t i, std::uint32_t src, int group) {
        const std::uint32_t d = kRec + i * 0x18;
        G<uint>(d) = G<uint>(src).get();
        G<uint>(d + 4) = G<uint>(src + 4).get();
        G<int>(d + 8) = -G<int>(src + 8).get();
        G<uint>(d + 12) = 0;
        G<uint>(d + 16) = 0;
        G<ushort>(d + 20) = 0;
        G<ushort>(d + 22) = 0;
        G<uint>(kA + i * 4) = 0;
        G<uint>(kB + i * 4) = 0;
        G<uint>(kC + i * 4) = 0;
        G<uint>(kGroup + i * 4) = std::uint32_t(group);
    };
    auto angle = [&](std::uint32_t i, std::uint32_t offset, std::uint32_t value) {
        G<ushort>(kRec + i * 0x18 + offset) = ushort(f_06034fe0(360, int(value)));
    };
    if (course == 0) {
        G<uint>(kHead) = 0x00237f08;
        G<uint>(kHead + 0x1c) = 0xc;
        G<uint>(kHead + 0x38) = 0x00237f98;
        G<uint>(kHead + 0x54) = 9;
        G<uint>(kHead + 0x70) = 0x10000;
        G<uint>(kHead + 0x8c) = 10;
        for (std::uint32_t i = 0; i < 10; ++i) {
            record(i, 0x060507a4 + i * 16, 0);
            angle(i, 0x16, std::uint32_t(std::int32_t(G<short>(0x060507a4 + i * 16 + 12).get())));
        }
    } else if (course == 1) {
        G<uint>(kHead + 4) = 0x00289364;
        G<uint>(kHead + 0x20) = 0x12;
        G<uint>(kHead + 0x3c) = 0x0028943c;
        G<uint>(kHead + 0x58) = 0xb;
        G<uint>(kHead + 0x74) = 0x10000;
        G<uint>(kHead + 8) = 0x00289124;
        G<uint>(kHead + 0x24) = 0x1c;
        G<uint>(kHead + 0x40) = 0x00289274;
        G<uint>(kHead + 0x5c) = 10;
        G<uint>(kHead + 0x78) = 0xcccc;
        G<uint>(kHead + 0xc) = 0x00289544;
        G<uint>(kHead + 0x28) = 0x34;
        G<uint>(kHead + 0x44) = 0x002897b4;
        G<uint>(kHead + 0x60) = 0x1c;
        G<uint>(kHead + 0x7c) = 0xf333;
        G<uint>(kHead + 0x8c) = 0xf;
        for (std::uint32_t i = 0; i < 4; ++i) record(i, 0x06050844 + i * 12, 1);
        for (std::uint32_t k = 0; k < 8; ++k) {
            const std::uint32_t src = 0x06050874 + ((k * 20) & 0xff);
            record(4 + k, src, 2);
            angle(4 + k, 0x14, G<uint>(src + 12));
            angle(4 + k, 0x16, G<uint>(src + 16));
        }
        for (std::uint32_t k = 0; k < 3; ++k) {
            const std::uint32_t src = 0x06050914 + k * 16;
            record(12 + k, src, 3);
            angle(12 + k, 0x16, G<uint>(src + 12));
        }
    } else {
        G<uint>(kHead) = 0x002be1f8;
        G<uint>(kHead + 0x1c) = 0xc;
        G<uint>(kHead + 0x38) = 0x002be288;
        G<uint>(kHead + 0x54) = 9;
        G<uint>(kHead + 0x70) = 0x10000;
        G<uint>(kHead + 8) = 0x002be360;
        G<uint>(kHead + 0x24) = 0x1c;
        G<uint>(kHead + 0x40) = 0x002be4b0;
        G<uint>(kHead + 0x5c) = 10;
        G<uint>(kHead + 0x78) = 0xcccc;
        G<uint>(kHead + 0x10) = 0x002bdbf8;
        G<uint>(kHead + 0x2c) = 0x20;
        G<uint>(kHead + 0x48) = 0x002bdd78;
        G<uint>(kHead + 0x64) = 0xe;
        G<uint>(kHead + 0x80) = 0xf333;
        G<uint>(kHead + 0x14) = 0x002bdec8;
        G<uint>(kHead + 0x30) = 0xe;
        G<uint>(kHead + 0x4c) = 0x002bdf70;
        G<uint>(kHead + 0x68) = 10;
        G<uint>(kHead + 0x84) = 0xcccc;
        G<uint>(kHead + 0x18) = 0x002be060;
        G<uint>(kHead + 0x34) = 0xe;
        G<uint>(kHead + 0x50) = 0x002be108;
        G<uint>(kHead + 0x6c) = 10;
        G<uint>(kHead + 0x88) = 0xcccc;
        G<uint>(kHead + 0x8c) = 0x23;
        for (std::uint32_t i = 0; i < 9; ++i)
            record(i, 0x06050ae4 + std::uint32_t(std::int32_t(std::int8_t(i * 12))), 0);
        std::uint32_t i = 9;
        for (std::uint32_t k = 0; k < 12; ++k, ++i) {
            record(i, 0x06050974 + k * 16, 2);
            angle(i, 0x16, G<uint>(0x06050974 + k * 16 + 12));
        }
        for (std::uint32_t k = 0; k < 3; ++k, ++i) {
            record(i, 0x06050944 + k * 16, 4);
            angle(i, 0x16, G<uint>(0x06050944 + k * 16 + 12));
        }
        for (std::uint32_t k = 0; k < 5; ++k, ++i) {
            record(i, 0x06050a34 + k * 16, 5);
            angle(i, 0x16, G<uint>(0x06050a34 + k * 16 + 12));
        }
        for (std::uint32_t k = 0; k < 6; ++k, ++i) {
            record(i, 0x06050a84 + k * 16, 6);
            angle(i, 0x16, G<uint>(0x06050a84 + k * 16 + 12));
        }
    }

    constexpr std::uint32_t kTable = 0x06089b18;
    auto entry = [&](std::uint32_t addr, std::uint32_t word, std::uint32_t h4, std::uint32_t h6) {
        G<uint>(addr) = word;
        G<ushort>(addr + 4) = ushort(h4);
        G<ushort>(addr + 6) = ushort(h6);
    };
    entry(kTable, 0, 0xf6b0, 0x4000);
    entry(kTable + 8, 0, 0, 0x8000);
    entry(kTable + 16, 0, 0, 0x8000);
    entry(kTable + 24, 0, 0, 0x8000);
    for (std::uint32_t n = 4; n < 22; ++n)
        entry(kTable + n * 8, std::uint32_t(trajectory(n - 4, 0x4054d333, 0x33333333, 0x40680000)), 0xe39, 0x800);
    for (std::uint32_t n = 22; n < 40; ++n)
        entry(kTable + n * 8, std::uint32_t(trajectory(n - 22, 0x4054d333, 0x33333333, 0x40580000)), 0xaa9, 0x400);
    for (std::uint32_t n = 0; n < 14; ++n)
        entry(kTable + 0x140 + n * 8, std::uint32_t(trajectory(n, 0x404fd999, 0x9999999a, 0x40700000)), 0xedb7, 0);
    for (std::uint32_t n = 14; n < 28; ++n)
        entry(kTable + 0x140 + n * 8, std::uint32_t(trajectory(n - 14, 0x404fd999, 0x9999999a, 0x40600000)), 0, 0);
    for (std::uint32_t a = kTable + 0x140 + 28 * 8; a < kTable + 0x280; a += 8) entry(a, 0, 0xfa13, 0);
}

}  // namespace spe::game
