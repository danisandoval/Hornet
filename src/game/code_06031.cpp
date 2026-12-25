// 0x06031000-0x06031FFF.
#include <algorithm>

#include "game/fixed.h"
#include "game/functions.h"
#include "game/poly_writers.h"
#include "game/rate.h"
#include "game/wide.h"

namespace spe::game {

// 0x060316c4: the collision of two race objects A and B that are closer than the sum of their extents: `dist` is the
// distance measure the caller computed. The faster of the two (+0xc) is the first one. The angle `a` is minus the
// direction from the first to the second (0x0602744c); the extents are the 0x0605bcc8 table entries (by the object's
// heading +0x20 relative to a, in 0x200 steps, halved above 0x8000): `depth` = extent A + extent B - dist; no overlap
// ends it. If the headings +0x28 are less than a quarter turn apart (or more than three quarters), the second gets
// flag 0x08000000 (both, when A is the slower) when the speed difference is above 0x1638e, and the speeds are
// exchanged along the line of the impact (the second takes the first's heading; the slower gets the share
// (difference * cos) of the faster's speed); opposed headings set the flag(s) when the speeds add up to more than
// 0x1638e. Each car is then pushed out along the line by half the depth (their old positions saved at +0x38, +0x3c).
void f_060316c4(Ptr<uint> a_, Ptr<uint> b_, int dist) {
    const std::uint32_t A = a_.addr, B = b_.addr;
    const bool aFaster = G<int>(A + 0xc).get() > G<int>(B + 0xc).get();
    // `first` is the object whose speed is the larger (A); the other is `second`.
    const std::uint32_t f1 = aFaster ? A : B;  // the position the angle is measured from
    const std::uint32_t f2 = aFaster ? B : A;
    const int a = int(std::int16_t(-int(f_0602744c(G<int>(f2 + 0x10).get() - G<int>(f1 + 0x10).get(),
                                                    G<int>(f2 + 0x18).get() - G<int>(f1 + 0x18).get()))));
    auto fold = [&](std::uint32_t obj) {
        std::uint32_t v = (G<uint>(obj + 0x20).get() - std::uint32_t(a)) & 0xffff;
        if (v >= 0x8000) v -= 0x8000;
        return v;
    };
    const std::uint32_t ia = fold(A), ib = fold(B);
    int depth = G<int>(0x0605bcc8 + (ia >> 9) * 4).get() - dist;
    depth += G<int>(0x0605bcc8 + (ib >> 9) * 4).get();
    if (depth <= 0) return;

    const std::uint32_t headings = (G<uint>(A + 0x28).get() - G<uint>(B + 0x28).get()) & 0xffff;
    const bool opposed = headings > 0x4000 && headings < 0xc000;
    if (aFaster) {
        // A (r14) is the faster; only B gets the flag.
        if (opposed) {
            if (G<int>(A + 0xc).get() + G<int>(B + 0xc).get() > 0x1638e) G<uint>(B) = G<uint>(B).get() | 0x08000000u;
        } else {
            if (G<int>(A + 0xc).get() - G<int>(B + 0xc).get() > 0x1638e) G<uint>(B) = G<uint>(B).get() | 0x08000000u;
            const std::uint32_t r3 = (G<uint>(A + 0x28).get() - std::uint32_t(a)) & 0xffff;
            if ((r3 <= 0x4000 || r3 >= 0xc000) && rate::pair_impact(A, B)) {
                G<uint>(B + 0x20) = G<uint>(A + 0x20).get();
                const int share = int(f_06027552(G<int>(A + 0xc).get() - G<int>(B + 0xc).get(), f_06027344(int(r3))));
                G<int>(B + 0xc) = G<int>(B + 0xc).get() + share;
                G<int>(A + 0xc) = G<int>(A + 0xc).get() - share;
            }
        }
    } else {
        // B (r13) is the faster (or equal); both get the flag.
        if (opposed) {
            if (G<int>(A + 0xc).get() + G<int>(B + 0xc).get() > 0x1638e) {
                G<uint>(B) = G<uint>(B).get() | 0x08000000u;
                G<uint>(A) = G<uint>(A).get() | 0x08000000u;
            }
        } else {
            if (G<int>(B + 0xc).get() - G<int>(A + 0xc).get() > 0x1638e) {
                G<uint>(B) = G<uint>(B).get() | 0x08000000u;
                G<uint>(A) = G<uint>(A).get() | 0x08000000u;
            }
            const std::uint32_t r3 = (G<uint>(B + 0x28).get() - std::uint32_t(a)) & 0xffff;
            if ((r3 <= 0x4000 || r3 >= 0xc000) && rate::pair_impact(A, B)) {
                const std::uint32_t heading = G<uint>(B + 0x20).get();
                G<uint>(A + 0x20) = heading;
                G<uint>(A + 0x28) = heading;
                const int share = int(f_06027552(G<int>(B + 0xc).get() - G<int>(A + 0xc).get(), f_06027344(int(r3))));
                G<int>(A + 0xc) = G<int>(A + 0xc).get() + share;
                G<int>(B + 0xc) = G<int>(B + 0xc).get() - share;
            }
        }
    }
    // Push both out along the line by half the depth: the second one (r13 for A faster, else the first) along -a.
    const int half = int(std::uint32_t(depth) >> 1);
    auto push = [&](std::uint32_t obj, int angle) {
        const int x = G<int>(obj + 0x10).get(), z = G<int>(obj + 0x18).get();
        G<int>(obj + 0x38) = x;
        G<int>(obj + 0x3c) = z;
        const int c = int(f_06027344(-angle));
        const int s = int(f_06027348(-angle));
        G<int>(obj + 0x10) = x + int(f_06027552(half, s));
        G<int>(obj + 0x18) = z + int(f_06027552(half, c));
    };
    if (aFaster) {
        push(B, a);
        push(A, a + 0x8000);
    } else {
        push(A, a);
        push(B, a + 0x8000);
    }
}

// 0x06031340 (r1 = a heading difference, 0..0xffff): the word 0x06031a24 = 1 when it is below 0xc000, else 0. The
// SH-2 code also compares with 0x4000 first, but its `shll` overwrites T before the branch, so that test has no effect.
void f_06031340(uint diff) { G<ushort>(0x06031a24) = diff < 0xc000 ? 1 : 0; }

// 0x0603136e: 0x06030fc0's case for B at least as fast as the player's car A (entered by a branch, the same frame and
// registers). As 0x06030fc0 with the roles turned: `a` from B to A, the sides from B's heading +0x30 (read as a
// halfword), the second extent by A's +0x30. Opposed headings above 0x42aaa set B's flag 0x08000000 (no hit call);
// aligned, a difference above 0x42aaa sets it and ends the exchange; else, not glancing with the difference at least
// 0x21555, B gets flag 0x10000000 / 0x20000000; else with B's heading +0x28 within a quarter turn of a, glancing gives
// A B's heading +0x20 at +0x30 and B's +0x208 = 8, and the difference times sin, halved, goes from B's speed (to its
// +0x194) to A's. A glancing contact sets A's flag by the side, the opposition and 0x06031a24 (0x40/0x80/0x100/0x200)
// and its sound byte, and pushes along B's heading + a quarter turn. By A's +0x7c (8 and up: A only; 6-7: B 1.5x;
// less: A 1/4, B 9/8 x 3/4) both are pushed apart, A first.
void f_0603136e(Ptr<uint> a_, Ptr<uint> b_, int dist) {
    const std::uint32_t A = a_.addr, B = b_.addr;
    const int a = short(-f_0602744c(G<int>(A + 0x10).get() - G<int>(B + 0x10).get(),
                                    G<int>(A + 0x18).get() - G<int>(B + 0x18).get()));
    const int a_old = short(-f_0602744c(G<int>(A + 0x38).get() - G<int>(B + 0x38).get(),
                                        G<int>(A + 0x3c).get() - G<int>(B + 0x3c).get()));
    auto diff = [](int heading, int angle) {
        std::int32_t r = std::int32_t(std::uint32_t(heading) - ((std::uint32_t(angle) & 0xffff) | 0x10000u));
        if (r <= 0) r = -r;
        return std::uint32_t(r) & 0xffff;
    };
    const int b30 = G<short>(B + 0x32).get();
    std::uint32_t r1 = diff(b30, a_old);
    const bool side_old = r1 < 0x8000;
    r1 = diff(b30, a);
    f_06031340(r1);
    bool side = true;
    if (r1 >= 0x8000) {
        r1 -= 0x8000;
        side = false;
    }
    const bool swap = side_old != side;
    const int c = f_06027348(int(r1));
    std::uint32_t r2 = (G<uint>(A + 0x30).get() - std::uint32_t(a)) & 0xffff;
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
    const bool opposed = headings > 0x4000 && headings < 0xc000;
    if (opposed) {
        if (G<int>(A + 0xc).get() + G<int>(B + 0xc).get() > 0x42aaa) G<uint>(B) = G<uint>(B).get() | 0x08000000u;
    } else if (G<int>(B + 0xc).get() - G<int>(A + 0xc).get() > 0x42aaa) {
        G<uint>(B) = G<uint>(B).get() | 0x08000000u;
    } else if (!glance && !(0x21555 > G<int>(B + 0xc).get() - G<int>(A + 0xc).get())) {
        G<uint>(B) = G<uint>(B).get() | (side ? 0x10000000u : 0x20000000u);
    } else {
        const std::uint32_t r3 = (G<uint>(B + 0x28).get() - std::uint32_t(a)) & 0xffff;
        if (r3 <= 0x4000 || r3 >= 0xc000) {
            if (glance) {
                G<uint>(A + 0x30) = G<uint>(B + 0x20).get();
                G<uint>(B + 0x208) = 8;
            }
            if (rate::pair_impact(A, B)) {
                const int s = f_06027344(int(r3));
                const int share = sh2::fixmul(s, G<int>(B + 0xc).get() - G<int>(A + 0xc).get()) >> 1;
                G<int>(A + 0xc) = G<int>(A + 0xc).get() + share;
                G<int>(B + 0x194) = G<int>(B + 0xc).get() - share;
            }
        }
    }
    int angle = a;
    if (!glance) {
        if (G<byte>(0x0602fd9a).get() == 0) G<byte>(0x0602fd9a) = 3;
    } else {
        const bool second = G<ushort>(0x06031a24).get() != 0;
        std::uint32_t sound, bit;
        if (opposed == side) {
            sound = 0x0602fd98;
            bit = (side ? second : !second) ? 0x100u : 0x40u;
        } else {
            sound = 0x0602fd99;
            bit = (side ? !second : second) ? 0x200u : 0x80u;
        }
        G<uint>(A) = G<uint>(A).get() | bit;
        if (G<byte>(sound).get() == 0) G<byte>(sound) = 3;
        angle = int(G<uint>(B + 0x30).get() & 0xffff) + (side ? 0x4000 : 0xc000);
        amount = sh2::fixmul(c, amount);
        if (swap) amount += 0xd999;
    }
    int to_a, pushed;
    const int lag = G<short>(A + 0x7c).get();
    if (lag >= 8) {
        to_a = amount;
        pushed = 0;
    } else if (lag >= 6) {
        to_a = 0;
        pushed = amount;
    } else {
        const std::uint32_t half = std::uint32_t(amount) >> 1;
        to_a = int(half >> 1);
        pushed = int(half + (half >> 1));
    }
    const int to_b = int(std::uint32_t(pushed) + (std::uint32_t(pushed) >> 1));
    auto push = [](std::uint32_t obj, int ang, int by) {
        const int x = G<int>(obj + 0x10).get(), z = G<int>(obj + 0x18).get();
        G<int>(obj + 0x38) = x;
        G<int>(obj + 0x3c) = z;
        const int s = f_06027344(-ang);
        const int co = f_06027348(-ang);
        G<int>(obj + 0x10) = x + sh2::fixmul(co, by);
        G<int>(obj + 0x18) = z + sh2::fixmul(s, by);
    };
    push(A, angle, to_a);
    push(B, angle + 0x8000, to_b);
}

namespace {

// 0x060320e6 (the range check of a projected point, r1 = x, r2 = y): false when x is beyond -400..400 or y beyond
// -400..200. The SH-2 leaf branches straight to its caller's reject, so it is a helper here, not a call.
bool in_projected_range(std::int32_t x, std::int32_t y) {
    return !(x > 400 || x < -400 || y > 200 || y < -400);
}

// The addresses of one copy of the projection writer: the slave's 0x06031df4 and the master's 0x06031a28 differ only in
// these.
struct Projector {
    std::uint32_t vertices;    // the transformed vertices (0x06032158 / 0x06031d8c output)
    std::uint32_t points;      // 4 projected points
    std::uint32_t depths;      // 4 depths
    std::uint32_t normal;      // the rotated normal
    std::uint32_t matrix_ptr;  // the matrix stack pointer
    std::uint32_t counter;     // the output counter
    std::uint32_t key_table;   // the sort-key jump table
};
constexpr Projector kSlave{0x060961a8, 0x06032108, 0x06032128, 0x06032138, 0x0608a52c, 0x060620d4, 0x06032144};
constexpr Projector kMaster{0x06094fa8, 0x06031d3c, 0x06031d5c, 0x06031d6c, 0x06089edc, 0x060620d0, 0x06031d78};

// The 12-byte vertex entry (x, y, z) of the 16-bit index at record + off (mulu.w: the low 16 bits of the index).
std::uint32_t vertex_entry(const Projector& w, std::uint32_t rec, std::uint32_t off) {
    return w.vertices + 12u * std::uint32_t(G<ushort>(rec + off).get());
}

// The back-face test of a record (0x06031e54-0x06031e9e): the point rotated by the matrix on the stack (no
// translation) is stored at the normal buffer; the record is culled unless its dot product with vertex 0 is positive.
bool back_face_visible(const Projector& w, std::uint32_t rec, std::uint32_t v0) {
    const std::uint32_t m = G<uint>(w.matrix_ptr).get();
    std::int32_t rot[3];
    for (std::uint32_t row = 0; row < 3; ++row) {
        std::uint64_t sum = 0;
        for (std::uint32_t k = 0; k < 3; ++k)
            sum += std::uint64_t(std::int64_t(G<int>(rec + 4 * k).get()) * G<int>(m + 12 * row + 4 * k).get());
        rot[row] = sh2::mid(std::int64_t(sum));
        G<int>(w.normal + 4 * row) = rot[row];
    }
    std::uint64_t dot = 0;
    for (std::uint32_t k = 0; k < 3; ++k) dot += std::uint64_t(std::int64_t(G<int>(v0 + 4 * k).get()) * rot[k]);
    return sh2::mid(std::int64_t(dot)) > 0;
}

// The sort key of a record by its mode (the jump table at 0x06032144): 0 the sum of the four depths shifted right by
// two (logical), 1 the least depth, 2 the greatest, 3 and 4 the greatest plus 0x200000 and 0x400000. Modes 5-7 jump
// into the table's own bytes (data, not code), so they stop the run here.
std::uint32_t sort_key(const Projector& w, unsigned mode, const std::int32_t (&z)[4]) {
    const std::int32_t lo = std::min(std::min(z[0], z[1]), std::min(z[2], z[3]));
    const std::int32_t hi = std::max(std::max(z[0], z[1]), std::max(z[2], z[3]));
    switch (mode) {
    case 0: return (std::uint32_t(z[0]) + std::uint32_t(z[1]) + std::uint32_t(z[2]) + std::uint32_t(z[3])) >> 2;
    case 1: return std::uint32_t(lo);
    case 2: return std::uint32_t(hi);
    case 3: return std::uint32_t(hi) + 0x00200000u;
    case 4: return std::uint32_t(hi) + 0x00400000u;
    default: unported(w.key_table + 4 * mode);
    }
}

// The body of 0x06031df4 for one 24-byte record at `rec`: the four vertices (indexes at +16..+22) are depth-tested,
// back-face tested (unless the mode word's 0x8 is set) and projected on the division unit (q = 0xa0 << 32 / z, the
// projected x = mul_high(x, q), y = mul_high(-y, q)), each range checked in turn. The depths go to 0x06032128 and the
// projected points to 0x06032108 as they are reached, so a culled record leaves the same partial state. Returns false
// when the record is culled; on true, z and xy hold the depths and the eight projected words.
// `range_drop` (issue #2): with the modern capture and the wide sides, a record the range check dropped whose four
// points (the rest projected here, reads only) lie wholly off the 4:3 screen: the wide sides keep it by its corners.
bool walk_record(const Projector& w, std::uint32_t rec, std::int32_t (&z)[4], std::int32_t (&xy)[8],
                 bool& screen_drop, bool& range_drop) {
    screen_drop = false;
    range_drop = false;
    const std::uint32_t vx[4] = {vertex_entry(w, rec, 16), vertex_entry(w, rec, 18), vertex_entry(w, rec, 20),
                                 vertex_entry(w, rec, 22)};
    const std::uint16_t mode_word = G<ushort>(rec + 12).get();
    for (std::uint32_t k = 0; k < 4; ++k) z[k] = G<int>(vx[k] + 8).get();
    if (z[0] <= 0) return false;
    for (std::uint32_t k = 0; k < 4; ++k) {
        // Each vertex after the first: its depth is tested after the previous point's range check (0x06031ee6, ...).
        if (k > 0 && z[k] <= 0) return false;
        G<int>(w.depths + 4 * k) = z[k];
        if (k == 0 && (mode_word & 8) == 0 && !back_face_visible(w, rec, vx[0])) return false;
        const std::int32_t q = sh2::div64(std::int64_t(0xa0) << 32, z[k]);
        const std::int32_t x = G<int>(vx[k]).get();
        const std::int32_t y = G<int>(vx[k] + 4).get();
        xy[2 * k] = sh2::mul_high(x, q);
        xy[2 * k + 1] = sh2::mul_high(std::int32_t(0u - std::uint32_t(y)), q);
        G<int>(w.points + 8 * k) = xy[2 * k];
        G<int>(w.points + 4 + 8 * k) = xy[2 * k + 1];
        if (!in_projected_range(xy[2 * k], xy[2 * k + 1])) {
            if (!wide::modern() || wide::margin() == 0) return false;
            for (std::uint32_t j = k + 1; j < 4; ++j) {
                if (z[j] <= 0) return false;
                const std::int32_t qj = sh2::div64(std::int64_t(0xa0) << 32, z[j]);
                xy[2 * j] = sh2::mul_high(G<int>(vx[j]).get(), qj);
                xy[2 * j + 1] = sh2::mul_high(std::int32_t(0u - std::uint32_t(G<int>(vx[j] + 4).get())), qj);
            }
            const auto past = [&xy](auto test) { return test(0) && test(1) && test(2) && test(3); };
            range_drop = past([&xy](int j) { return xy[2 * j] < -176; }) || past([&xy](int j) { return xy[2 * j] >= 176; }) ||
                         past([&xy](int j) { return xy[2 * j + 1] < -127; }) ||
                         past([&xy](int j) { return xy[2 * j + 1] >= 81; });
            return false;
        }
    }
    // Screen clip (all four points on the far side of one edge culls): left at -176, right (the listing's last test is
    // a `bt` to the reject, so it is kept literally: x0..x2 at or past 176 and x3 short of it culls), top at -127 and
    // bottom at 81 (all four at or past it).
    const std::int32_t x0 = xy[0], y0 = xy[1], x1 = xy[2], y1 = xy[3];
    const std::int32_t x2 = xy[4], y2 = xy[5], x3 = xy[6], y3 = xy[7];
    screen_drop = true;  // (from here a drop is at the screen's edges: the widescreen capture's, game/wide.h)
    if (x0 < -176 && x1 < -176 && x2 < -176 && x3 < -176) return false;
    if (!(176 > x0) && !(176 > x1) && !(176 > x2) && 176 > x3) return false;
    if (y0 < -127 && y1 < -127 && y2 < -127 && y3 < -127) return false;
    if (!(81 > y0) && !(81 > y1) && !(81 > y2) && !(81 > y3)) return false;
    screen_drop = false;
    return true;
}

void project_records(const Projector& w, int param_1, ushort param_2, int param_3) {
    std::uint32_t rec = std::uint32_t(param_1) + 24u * std::uint32_t(param_3);
    std::uint32_t left = std::uint32_t(param_3);  // dt r14
    do {
        rec -= 24;
        std::int32_t z[4];
        std::int32_t xy[8];
        bool screen_drop = false, range_drop = false;
        const bool kept = walk_record(w, rec, z, xy, screen_drop, range_drop);
        // The modern capture's corners (game/wide.h): the camera vertices the record indexes (read only). The projector
        // drops a record with a vertex at depth 0 or behind: its near depth is the least positive one.
        wide::Corners cn;
        if (wide::modern() && (kept || screen_drop || range_drop)) {
            for (std::uint32_t k = 0; k < 4; ++k) {
                const std::uint32_t v = vertex_entry(w, rec, 16 + 2 * k);
                for (std::uint32_t c = 0; c < 3; ++c) cn.c[k][c] = G<int>(v + 4 * c).get();
            }
            cn.near_depth = 1;
        }
        if (!kept && (screen_drop || range_drop) && wide::margin() != 0) {
            const std::uint16_t mode_word = G<ushort>(rec + 12).get();
            if ((mode_word & 7u) <= 4)
                wide::dropped(w.counter == 0x060620d4, G<uint>(w.counter).get(), xy, mode_word,
                              G<ushort>(rec + 14).get(), std::uint8_t(param_2), sort_key(w, mode_word & 7u, z), cn,
                              range_drop);
        }
        if (kept && wide::modern()) wide::kept(w.counter == 0x060620d4, G<uint>(w.counter).get(), cn);
        if (kept) {
            const std::uint32_t counter = G<uint>(w.counter).get();
            const std::uint32_t out = 0x0608ac20u + 24u * counter;
            for (std::uint32_t i = 0; i < 8; ++i) G<ushort>(out + 8 + 2 * i) = std::uint16_t(xy[i]);
            const std::uint16_t mode_word = G<ushort>(rec + 12).get();
            G<ushort>(out + 6) = G<ushort>(rec + 14).get();
            G<byte>(out + 4) = std::uint8_t((mode_word >> 4) & 0xf);
            G<byte>(out + 5) = std::uint8_t(param_2);
            const std::uint32_t key = sort_key(w, mode_word & 7u, z);
            G<ushort>(0x0606a4f8 + 2 * counter) = std::uint16_t((0u - key) >> 12);
            G<uint>(w.counter) = counter + 1;
        }
    } while (--left != 0);
}

}  // namespace

// 0x06031a28 (r4 = the record table, r5 = the flag word, r6 = the record count): the master's copy of 0x06031df4, the
// same walk with the master's transformed vertices 0x06094fa8 (0x06031d8c), matrix stack 0x06089edc and counter
// 0x060620d0, and its own buffers (points 0x06031d3c, depths 0x06031d5c, normal 0x06031d6c, key table 0x06031d78). The
// SH-2 returns nothing useful in r0; the callers ignore it.
Ptr<undefined> f_06031a28(int param_1, ushort param_2, int param_3) {
    project_records(kMaster, param_1, param_2, param_3);
    return Ptr<undefined>(0u);
}

// 0x06031d8c (r4 = the vertices, r5 = the count): the master's copy of 0x06032158, through the master's matrix
// (0x06089edc) into 0x06094fa8.
void f_06031d8c(Ptr<uint> param_1, int param_2) {
    poly::transform_vertices(G<uint>(0x06089edc).get(), param_1.addr, 0x06094fa8, param_2);
}

// 0x06031df4 (r4 = the record table, r5 = a flag byte, r6 = the record count): walks the records from the last down.
// Each record that survives walk_record is written as an output record (24 bytes at 0x0608ac20 + 24 * counter: the four
// projected points as words at +8..+22, the word at the record's +14 at +6, the mode word's bits 4-7 at +4, the flag's
// low byte at +5), its sort key (the mode's key, low 16 bits of its -key >> 12) is stored at 0x0606a4f8[counter], and
// the counter (0x060620d4) advances. The SH-2 returns nothing useful in r0 here, and the callers ignore it.
void f_06031df4(int param_1, ushort param_2, int param_3) {
    project_records(kSlave, param_1, param_2, param_3);
}

}  // namespace spe::game
