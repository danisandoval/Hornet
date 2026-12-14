// 0x06027000-0x06027FFF.
#include "game/functions.h"
#include "game/fine.h"
#include "game/fixed.h"

namespace spe::game {

// 0x060270d0: the slave's current matrix (*0x0608a52c) set to the identity.
void f_060270d0() {
    const std::uint32_t m = G<uint>(0x0608a52c);
    for (std::uint32_t i = 0; i < 12; ++i) G<uint>(m + i * 4) = i % 4 == 0 ? 0x10000 : 0;
}

// 0x060270c6: resets the slave matrix stack (as 0x06026e02): the pointer 0x0608a52c points at 0x0608a530, an identity.
void f_060270c6() {
    G<uint>(0x0608a52c) = 0x0608a530;
    for (std::uint32_t i = 0; i < 12; ++i) G<uint>(0x0608a530 + i * 4) = i % 4 == 0 ? 0x10000 : 0;
}

// 0x06027080: pushes the matrix stack: the 12 words at the stack pointer (0x0608a52c) are copied 0x30 bytes up and the
// pointer moves up to the copy.
void f_06027080() {
    const std::uint32_t sp = G<uint>(0x0608a52c).get();
    const std::uint32_t top = sp + 0x30;
    G<uint>(0x0608a52c) = top;
    for (std::uint32_t i = 0; i < 12; ++i) G<uint>(top + 4 * i) = G<uint>(sp + 4 * i).get();
}

// The 3 x 3 matrix on the stack (rows 12 bytes apart, the translation column at +0x24) times the vector at 0x0608a6b0;
// the MAC sums are 64-bit, the middle 32 bits of each are kept, and the translation is added.
// 0x060270f2: the vector (r4, r5, r6) is stored at 0x0608a6b0 and multiplied by the matrix; returns the vector's address.
Ptr<undefined4> f_060270f2(uint param_1, uint param_2, uint param_3) {
    const std::uint32_t v = 0x0608a6b0;
    G<uint>(v) = param_1;
    G<uint>(v + 4) = param_2;
    G<uint>(v + 8) = param_3;
    const std::uint32_t m = G<uint>(0x0608a52c).get();
    for (std::uint32_t row = 0; row < 3; ++row) {
        const std::uint32_t r = m + 12 * row;
        std::int64_t sum = 0;
        for (std::uint32_t k = 0; k < 3; ++k) sum += std::int64_t(G<int>(r + 4 * k).get()) * G<int>(v + 4 * k).get();
        const std::uint32_t t = m + 36 + 4 * row;
        G<int>(t) = sh2::mid(sum) + G<int>(t).get();
    }
    return P<undefined4>(v);
}

// 0x06027124: scales the matrix's rows by three factors: row 0 by r4, row 1 by r5, row 2 by r6 (16.16 products).
void f_06027124(int scale0, int scale1, int scale2) {
    const std::uint32_t m = G<uint>(0x0608a52c).get();
    const int scale[3] = {scale0, scale1, scale2};
    for (std::uint32_t col = 0; col < 3; ++col) {
        for (std::uint32_t row = 0; row < 3; ++row) {
            const std::uint32_t e = m + 12 * row + 4 * col;
            G<int>(e) = f_06027552(G<int>(e).get(), scale[row]);
        }
    }
}

// The rotation of the matrix on the stack about two of its columns (a, b) by sine s and cosine c, row by row:
// the new column a is c*a - s*b, the new column b is s*a + c*b (16.16, the middle 32 bits of 64-bit sums).
static void rotate_columns(std::uint32_t m, std::uint32_t a, std::uint32_t b, std::int32_t s, std::int32_t c) {
    for (std::uint32_t row = 0; row < 3; ++row) {
        const std::uint32_t r = m + 12 * row;
        const std::int32_t va = G<int>(r + 4 * a).get();
        const std::int32_t vb = G<int>(r + 4 * b).get();
        G<int>(r + 4 * a) = sh2::mid(std::int64_t(c) * va - std::int64_t(s) * vb);
        G<int>(r + 4 * b) = sh2::mid(std::int64_t(s) * va + std::int64_t(c) * vb);
    }
}

// The sine and cosine of the angle (r4) from the table, stored in the vector at 0x0608a6b0 as the rotations below use them:
// 0x06027158: rotates columns 1 and 2 about the x axis (vector [cos, -sin, sin, cos]).
void f_06027158(int angle) {
    const std::uint32_t v = 0x0608a6b0;
    Ptr<undefined4> sin_out = P<undefined4>(v + 8), cos_out = P<undefined4>(v);
    f_06027358(angle, sin_out, cos_out);
    fine::turn(angle, v + 8, v);  // (the enhanced picture's draw: game/fine.h)
    const std::int32_t s = G<int>(v + 8).get(), c = G<int>(v).get();
    G<int>(v + 4) = -s;
    G<int>(v + 12) = c;
    rotate_columns(G<uint>(0x0608a52c).get(), 1, 2, s, c);
}

// 0x060271a2: rotates columns 0 and 2 about the y axis (vector [cos, sin, -sin, cos]).
void f_060271a2(int angle) {
    const std::uint32_t v = 0x0608a6b0;
    f_06027358(angle, P<undefined4>(v + 4), P<undefined4>(v));
    fine::turn(angle, v + 4, v);
    const std::int32_t s = G<int>(v + 4).get(), c = G<int>(v).get();
    G<int>(v + 8) = -s;
    G<int>(v + 12) = c;
    rotate_columns(G<uint>(0x0608a52c).get(), 0, 2, -s, c);
}

// 0x060271ee: rotates columns 0 and 1 about the z axis (vector [cos, -sin, sin, cos]).
void f_060271ee(int angle) {
    const std::uint32_t v = 0x0608a6b0;
    f_06027358(angle, P<undefined4>(v + 8), P<undefined4>(v));
    fine::turn(angle, v + 8, v);
    const std::int32_t s = G<int>(v + 8).get(), c = G<int>(v).get();
    G<int>(v + 4) = -s;
    G<int>(v + 12) = c;
    rotate_columns(G<uint>(0x0608a52c).get(), 0, 1, s, c);
}

// 0x06027344: the table entry (0x002f2f20, 4-byte entries) for angle + 0x4000 (65536 = a full turn): entry
// (((angle + 0x4000) >> 2) + 2) & 0x3ffc.
int f_06027344(int angle) {
    return G<int>(0x002f2f20 + ((((uint(angle) + 0x4000u) >> 2) + 2u) & 0x3ffcu)).get();
}

// 0x06027348: the table entry for `angle`: entry ((angle >> 2) + 2) & 0x3ffc.
int f_06027348(int angle) {
    return G<int>(0x002f2f20 + (((uint(angle) >> 2) + 2u) & 0x3ffcu)).get();
}

// 0x06027358: sine and cosine of the angle `angle` (65536 = a full turn) from the table at 0x002f2f20 (loaded from the
// disc; 4-byte entries): `a` gets the entry for angle + 8, `b` the entry for angle + 0x4008.
void f_06027358(int angle, Ptr<undefined4> a, Ptr<undefined4> b) {
    a[0] = G<uint>(0x002f2f20 + (((uint(angle) + 8u) >> 2) & 0x3ffc)).get();
    b[0] = G<uint>(0x002f2f20 + (((uint(angle) + 0x4000u + 8u) >> 2) & 0x3ffc)).get();
}

// 0x06027378: arc tangent of a 16.16 ratio as an angle (0x4000 = a quarter turn, signed): below 16.0 a table at 0x002f0000
// (halfwords, index (|x| + 0x80) >> 8), above it a piecewise-linear fit by the magnitude (steps at 16, 30, 40, 50, 70,
// 100, 150, 250, 500; 0x4000 from 1000).
int f_06027378(int x) {
    const bool positive = x >= 0;
    const std::uint32_t mag = std::uint32_t(positive ? x : -x) + 0x80;
    int r;
    if (mag < 0x100000u) {
        r = G<short>(0x002f0000 + (mag >> 8) * 2).get();
        return positive ? r : -r;
    }
    const std::uint32_t k = mag >> 16;
    if (k >= 1000) return positive ? 0x4000 : -0x4000;
    int slope, base;
    std::uint32_t start;
    if (k < 100) {
        if (k < 0x32) {
            if (k < 0x1e) { slope = 0x15b6db; base = 0x3d74; start = 16; }
            else if (k < 0x28) { slope = 0x8b333; base = 0x3ea4; start = 30; }
            else { slope = 0x53333; base = 0x3efb; start = 40; }
        } else if (k < 0x46) { slope = 0x2f333; base = 0x3f2f; start = 50; }
        else { slope = 0x18000; base = 0x3f6a; start = 70; }
    } else if (k < 0xfa) {
        if (k < 0x96) { slope = 0xb333; base = 0x3f97; start = 100; }
        else { slope = 0x47ae; base = 0x3fba; start = 150; }
    } else if (k < 0x1f4) { slope = 0x1581; base = 0x3fd6; start = 250; }
    else { slope = 0xac0; base = 0x3feb; start = 500; }
    const std::int64_t product = std::int64_t(slope) * std::int64_t(std::int32_t(mag - (start << 16)));
    r = int(std::int16_t(product >> 32)) + base;
    return positive ? r : -r;
}

// 0x0602744c: the angle (signed halfword, 0x4000 = a quarter turn) of the vector (a, b): 0x4000 or -0x4000 when b is 0
// (by the sign of a), else the arc tangent of the 16.16 ratio a / b (0x0602755c, 0x06027378), minus 0x8000 when b < 0.
int f_0602744c(int a, int b) {
    if (b == 0) return a >= 0 ? 0x4000 : -0x4000;
    int r = f_06027378(int(f_0602755c(a, b)));
    if (b < 0) r += 0x8000;
    return int(std::int16_t(r));
}

// 0x06027552: 16.16 fixed-point multiply: the middle 32 bits of the signed 64-bit product.
uint f_06027552(int a, int b) {
    return uint(std::uint64_t(std::int64_t(a) * std::int64_t(b)) >> 16);
}

// 0x0602754c: the integer part of a 16.16 value: its high word, sign-extended (swap.w, exts.w).
int f_0602754c(undefined4 param_1) { return std::int16_t(param_1 >> 16); }

// 0x06027476: the 16.16 square root of a 32.0 value: the largest r (bits 0x8000 down to 1, stopping early on an exact
// square) with r * r (low 32 bits, unsigned compare) not above the value, returned << 8. 0 for a value not above 0.
int f_06027476(uint value) {
    std::uint32_t r = 0;
    if (int(value) > 0) {
        for (std::uint32_t bit = 0x8000; bit != 0; bit >>= 1) {
            r += bit;
            if (r * r == value) break;
            if (r * r > value) r -= bit;
        }
    }
    return int(r << 8);
}

// 0x0602755c: 16.16 fixed-point divide a / b on the on-chip divide unit (64-bit dividend a << 16 over the divisor b, the
// low 32 bits of the quotient returned). The unit is not modelled, so it is done natively: truncating toward zero; a
// zero divisor or a quotient that does not fit in 32 bits gives 0x7fffffff for a non-negative dividend sign and
// 0x80000000 for a negative one (the unit's overflow result; the OVF flag is not kept).
int f_0602755c(int a, int b) { return sh2::div64(sh2::widen(a), b); }

// 0x0602760c: copies r6 bytes one by one from r5 to r4 (at least one byte goes, as on the SH-2).
void f_0602760c(int param_1, int param_2, int param_3) {
    int i = 0;
    const int last = param_3 - 1;
    do {
        G<byte>(uint(param_1 + i)) = G<byte>(uint(param_2 + i)).get();
        ++i;
    } while (last > i - 1);
}

// 0x0602761e: copies r6 bytes as halfwords from r5 to r4 (at least one halfword goes, as on the SH-2).
void f_0602761e(int dst, int src, int bytes) {
    int off = 0;
    const int last = bytes - 2;
    do {
        G<ushort>(uint(dst + off)) = G<ushort>(uint(src + off)).get();
        off += 2;
    } while (last > off - 2);
}

// 0x06027630: copies r6 bytes as words from r5 to r4 (at least one word goes).
void f_06027630(int dst, int src, int bytes) {
    int off = 0;
    const int last = bytes - 4;
    do {
        G<uint>(uint(dst + off)) = G<uint>(uint(src + off)).get();
        off += 4;
    } while (last > off - 4);
}

// 0x0602766c: starts SCU DMA level 0: waits until the DMA status (0x25fe007c) shows no transfer in progress, then
// writes the destination (r4), the source (r5) and the byte count (r6), the mode (0x0101), the enable (7) and the
// start (0x0101).
void f_0602766c(undefined4 dst, undefined4 src, undefined4 count) {
    while ((G<uint>(0x25fe007c).get() & 0x272e) != 0) {
    }
    G<uint>(0x25fe0004) = dst;
    G<uint>(0x25fe0000) = src;
    G<uint>(0x25fe0008) = count;
    G<uint>(0x25fe000c) = 0x0101;
    G<uint>(0x25fe0014) = 7;
    G<uint>(0x25fe0010) = 0x0101;
}

// 0x060276cc (r4 = four camera-space vertices of 12 bytes, r5 = their four near flags): the near clipper of a polygon
// with one vertex at or behind the near depth 0x06063f04. The flagged vertex (the first of 0-2 with flag 1, else 3) is
// pulled towards its deeper neighbour (the previous one when its depth is greater than the next one's, else the next):
// each coordinate becomes 0.9 of its own plus 0.1 of the neighbour's (16.16 products by 0xe666 and 0x1999, middle
// words), the depth then gains 4, until the depth is at least the near depth (checked after each step, so it moves
// at least once). r0 is 1, or the flag of vertex 2 when vertex 3 was moved; the writers do not read it.
int f_060276cc(Ptr<int> param_1, Ptr<short> param_2) {
    const std::uint32_t v = param_1.addr, flags = param_2.addr;
    const std::int32_t near = G<int>(0x06063f04).get();
    std::uint32_t i = 3;
    int result = 1;
    for (std::uint32_t k = 0; k < 3; ++k) {
        if (G<short>(flags + 2 * k).get() == 1) {
            i = k;
            break;
        }
    }
    if (i == 3) result = G<short>(flags + 4).get();
    const std::uint32_t next = (i + 1) & 3, prev = (i + 3) & 3;
    const std::uint32_t j = G<int>(v + 12 * next + 8).get() < G<int>(v + 12 * prev + 8).get() ? prev : next;
    const std::uint32_t a = v + 12 * i, b = v + 12 * j;
    std::int32_t z;
    do {
        G<int>(a) = sh2::fixmul(G<int>(b).get(), 0x1999) + sh2::fixmul(G<int>(a).get(), 0xe666);
        G<int>(a + 4) = sh2::fixmul(G<int>(b + 4).get(), 0x1999) + sh2::fixmul(G<int>(a + 4).get(), 0xe666);
        z = sh2::fixmul(G<int>(b + 8).get(), 0x1999) + sh2::fixmul(G<int>(a + 8).get(), 0xe666) + 4;
        G<int>(a + 8) = z;
    } while (z < near);
    return result;
}

// 0x060279b0 (r4 = four camera-space vertices of 12 bytes, r5 = their four near flags): the near clipper of a polygon
// with two vertices at or behind the near depth 0x06063f08. Each flagged vertex (a working copy of the flags) is pulled
// towards a neighbour, the next one when the next one's original flag is clear, else the previous one: each coordinate
// becomes 0.9 of its own plus 0.1 of the neighbour's (16.16 products by 0xe666 and 0x1999, middle words), the depth
// then gains 4, and the copy's flag clears once the depth is beyond the near depth. Vertices are moved in place, in
// order 0-3, and the passes repeat until no copy flag is left.
void f_060279b0(Ptr<int> param_1, Ptr<short> param_2) {
    const std::uint32_t v = param_1.addr, flags = param_2.addr;
    const std::int32_t near = G<int>(0x06063f08).get();
    std::int16_t left[4];
    for (std::uint32_t i = 0; i < 4; ++i) left[i] = G<short>(flags + 2 * i).get();
    for (;;) {
        for (std::uint32_t i = 0; i < 4; ++i) {
            if (left[i] != 1) continue;
            const std::uint32_t next = (i + 1) & 3, prev = (i + 3) & 3;
            const std::uint32_t j = G<short>(flags + 2 * next).get() == 0 ? next : prev;
            const std::uint32_t a = v + 12 * i, b = v + 12 * j;
            for (std::uint32_t c = 0; c < 3; ++c) {
                std::int32_t r = sh2::fixmul(G<int>(b + 4 * c).get(), 0x1999) + sh2::fixmul(G<int>(a + 4 * c).get(), 0xe666);
                if (c == 2) r += 4;
                G<int>(a + 4 * c) = r;
            }
            if (G<int>(a + 8).get() > near) left[i] = 0;
        }
        if (std::int16_t(left[0] + left[1] + left[2] + left[3]) == 0) return;
    }
}

// 0x06027ca4 (r4 = a probe point: x +0, z +8; r5 = the probe number 0-3): the collision face under one of the camera
// object's four probe points. The cell is ((x + 0x4000000) >> 21) + 64 * ((0x3ffffff - z) >> 21) (logical shifts); its
// run of faces is taken as in 0x06027ede (course 2's override list 0x06061270 / 0x06061240 when the object
// *0x0607e940's +0x1ec is at most 70, else the table 0x060c2000; the run's start is a byte offset into 0x060bf000). The
// first face whose four plane tests pass (as 0x06027ede's; a test with the negate flag fails only when positive) gives
// the probe's word +0xc = its flags' low byte, +0x10 = its word +0x30 (longword), +0xe = its index (0x0602eccc,
// offset / 52); probe 0 (r5 < 1) also puts the +0x30 word in the object's +0x25c. No face: +0xc = 0. The low byte (or
// 0) goes in the object's longword at the offset 0x0606128a[r5] (a word).
void f_06027ca4(Ptr<uint> param_1, int param_2) {
    const std::uint32_t pt = param_1.addr;
    const std::uint32_t x = G<uint>(pt).get(), z = G<uint>(pt + 8).get();
    const std::uint32_t cell = ((x + 0x4000000u) >> 21) + ((0x3ffffffu - z) >> 21) * 64u;
    std::uint32_t run = 0;
    std::int32_t count = 0;
    if (G<uint>(0x0607ead8).get() == 2) {
        std::uint32_t k = 0;
        for (std::uint32_t p = 0x06061270;; p += 2, k += 2) {
            const std::int32_t c = G<short>(p).get();
            if (c == 0) break;
            if (std::uint32_t(c) == cell) {
                if (G<int>(G<uint>(0x0607e940).get() + 0x1ec).get() <= 70) {
                    const std::uint16_t start = G<ushort>(0x06061240 + k * 2).get();
                    count = G<short>(0x06061242 + k * 2).get();
                    G<ushort>(0x06063f50) = start;
                    run = std::uint32_t(std::int32_t(std::int16_t(start)));
                }
                break;
            }
        }
    }
    if (count == 0) {
        run = G<ushort>(0x060c2000 + cell * 4).get();
        count = G<short>(0x060c2000 + cell * 4 + 2).get();
    }
    std::uint32_t low = 0;
    for (; count > 0; run += 2, --count) {
        const std::int32_t offset = std::int32_t(G<short>(0x060bf000 + run).get()) * 52;
        const std::uint32_t face = 0x060a6000 + std::uint32_t(offset);
        const std::uint32_t flags = G<uint>(face).get();
        bool inside = true;
        for (std::uint32_t plane = 0; plane < 4 && inside; ++plane) {
            std::int32_t v = sh2::fixmul(G<int>(face + 0x10 + plane * 8).get(), int(x)) +
                             G<int>(face + 0x14 + plane * 8).get();
            if ((flags & (0x01000000u << plane)) == 0) v += int(z);
            inside = (flags & (0x100u << plane)) != 0 ? v <= 0 : v >= 0;
        }
        if (!inside) continue;
        low = flags & 0xff;
        G<ushort>(pt + 0xc) = ushort(low);
        const std::int32_t height = G<short>(face + 0x30).get();
        G<int>(pt + 0x10) = height;
        G<ushort>(pt + 0xe) = ushort(f_0602eccc(52, offset));
        if (param_2 < 1) G<int>(G<uint>(0x0607e940).get() + 0x25c) = height;
        G<uint>(G<uint>(0x0607e940).get() + G<ushort>(0x0606128a + std::uint32_t(param_2) * 2).get()) = low;
        return;
    }
    G<ushort>(pt + 0xc) = 0;
    G<uint>(G<uint>(0x0607e940).get() + G<ushort>(0x0606128a + std::uint32_t(param_2) * 2).get()) = 0;
}

// 0x06027ede: finds the collision face under a point. `cell` (0x06006838) picks a run of face indexes (count and first
// index from the table at 0x060c2000, 0x060bf000 holds the indexes, 0x060a6000 the 0x34-byte faces; on course 2 the
// cells listed at 0x06061270 may take the run from 0x06061240 when the object's +0x1ec is at most 70). A face
// matches when its four plane tests (16.16 dot with the point's x, plus the offset, plus z unless the "no z" flag
// bit 24..27 is set, negated by the flag bit 8..11) are all non-negative. On a match the point's y (+4) is set from
// the face's plane and, when `face_out` is given, the face's index goes there.
void f_06027ede(int cell, Ptr<int> point, Ptr<undefined2> face_out) {
    const std::uint32_t pt = point.addr;
    const int x = G<int>(pt).get();
    const int z = G<int>(pt + 8).get();
    int count = 0;
    std::uint32_t index;
    bool found = false;
    int k = 0;
    if (G<uint>(0x0607ead8) == 2) {
        for (std::uint32_t p = 0x06061270;; p += 2, k += 2) {
            const int c = G<short>(p).get();
            if (c == 0) break;
            if (c == cell) {
                if (G<int>(G<uint>(0x0607e940) + 0x1ec).get() <= 70) {
                    G<ushort>(0x06063f50) = G<ushort>(0x06061240 + std::uint32_t(k) * 2).get();
                    count = G<short>(0x06061242 + std::uint32_t(k) * 2).get();
                    found = true;
                }
                break;
            }
        }
    }
    if (found && count != 0) {
        index = std::uint32_t(std::int32_t(G<short>(0x06063f50).get())) >> 1;
    } else {
        count = G<short>(0x060c2000 + std::uint32_t(cell) * 4 + 2).get();
        index = std::uint32_t(std::int32_t(G<short>(0x060c2000 + std::uint32_t(cell) * 4).get())) >> 1;
    }
    auto mul = [](int a, int b) { return int(std::int64_t(a) * std::int64_t(b) >> 16); };
    int n = 0;
    std::uint32_t face = 0;
    do {
        face = 0x060a6000 + std::uint32_t(G<ushort>(0x060bf000 + index * 2).get()) * 0x34;
        const std::uint32_t flags = G<uint>(face).get();
        bool inside = true;
        for (int plane = 0; plane < 4 && inside; ++plane) {
            int v = mul(G<int>(face + 0x10 + std::uint32_t(plane) * 8).get(), x) + G<int>(face + 0x14 + std::uint32_t(plane) * 8).get();
            if ((flags & (0x01000000u << plane)) == 0) v += z;
            if ((flags & (0x100u << plane)) != 0) v = -v;
            if (v < 0) inside = false;
        }
        if (inside) break;
        ++n;
        ++index;
    } while (n < count);
    if (face_out.addr != 0 && n != count) {
        G<int>(pt + 4) = mul(G<int>(face + 4).get(), x) + mul(G<int>(face + 8).get(), z) + G<int>(face + 0xc).get();
        G<ushort>(face_out.addr) = G<ushort>(0x060bf000 + index * 2).get();
    }
}

}  // namespace spe::game
