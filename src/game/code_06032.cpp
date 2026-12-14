// 0x06032000-0x06032FFF.
#include "game/functions.h"
#include "game/fixed.h"
#include "game/poly_writers.h"
#include "game/rate.h"

namespace spe::game {

// Transforms `count` vertices (three 16.16 longwords each, from `in`) by the matrix at `m` and its translation column.
// Each output (12 bytes, from `out`) is, per row r, the middle 32 bits of the 64-bit sum of the vertex with the row,
// plus the row's translation. The count runs as the SH-2's dt loop (a count of 0 wraps).
void poly::transform_vertices(std::uint32_t m, std::uint32_t in, std::uint32_t out, int count) {
    int n = count;
    do {
        std::int32_t res[3];
        for (std::uint32_t row = 0; row < 3; ++row) {
            std::int64_t sum = 0;
            for (std::uint32_t k = 0; k < 3; ++k)
                sum += std::int64_t(G<int>(in + 4 * k).get()) * G<int>(m + 12 * row + 4 * k).get();
            res[row] = sh2::mid(sum) + G<int>(m + 36 + 4 * row).get();
        }
        for (std::uint32_t row = 0; row < 3; ++row) G<int>(out + 4 * row) = res[row];
        in += 12;
        out += 12;
    } while (--n != 0);
}

// 0x06032158: transforms `count` vertices from `vertices` by the slave's matrix (0x0608a52c) into 0x060961a8.
void f_06032158(Ptr<uint> vertices, int count) {
    poly::transform_vertices(G<uint>(0x0608a52c).get(), vertices.addr, 0x060961a8, count);
}

// 0x060321c0: sets up the six pit crew objects (pointers at 0x060623b0): each gets its number at +0x2dc, its place on
// the course (0x06032d90), the flags +0xe = 4, the animation 0 (0x06032e18) and the 13 bytes of 0x06062464[i] at
// +0x2de; then 0x06082a20 (long), 0x06082a24 and 0x06082a25 (bytes) are cleared.
void f_060321c0() {
    for (std::uint32_t i = 0; i < 6; ++i) {
        const std::uint32_t obj = G<uint>(0x060623b0 + i * 4);
        G<byte>(obj + 0x2dc) = byte(i);
        f_06032d90(obj);
        G<ushort>(obj + 0xe) = 4;
        f_06032e18(0, obj);
        const std::uint32_t src = G<uint>(0x06062464 + i * 4);
        for (std::uint32_t k = 0; k < 13; ++k) G<byte>(obj + 0x2de + k) = G<byte>(src + k).get();
    }
    G<uint>(0x06082a20) = 0;
    G<byte>(0x06082a24) = 0;
    G<byte>(0x06082a25) = 0;
}

// 0x06032d90: a pit crew object's place: the 16-byte record (signed byte +0x2dc) of the course's list
// 0x060624f8[course]: x, y, z plus the course's offset (0x060624a4 + 12 * course) to +0, +4, +8, its halfword to +0xc,
// its byte +0xe to +0x2dd, and +0x2d8 = the table 0x06062624 at that byte.
void f_06032d90(uint obj) {
    const std::uint32_t course = G<uint>(0x0607ead8);
    const std::uint32_t offset = 0x060624a4 + (course & 0xffff) * 12;
    const std::uint32_t rec = G<uint>(0x060624f8 + course * 4).get() + std::uint32_t(G<sbyte>(obj + 0x2dc).get() * 16);
    for (std::uint32_t k = 0; k < 3; ++k) G<uint>(obj + k * 4) = G<uint>(rec + k * 4).get() + G<uint>(offset + k * 4).get();
    G<ushort>(obj + 0xc) = G<ushort>(rec + 12).get();
    G<byte>(obj + 0x2dd) = G<byte>(rec + 14).get();
    G<uint>(obj + 0x2d8) = G<uint>(0x06062624 + std::uint32_t(G<sbyte>(obj + 0x2dd).get() * 4)).get();
}

// 0x06032e18: starts animation `mode` of a pit crew object: +0x2d0 = mode, +0x2cc / +0x2c8 = the two words of
// 0x060627f8 + 8 * mode (the frames and their count), +0x2c4 = count - 1 when flag 2 of +0xe is set, else 1.
void f_06032e18(int mode, uint obj) {
    G<uint>(obj + 0x2d0) = uint(mode);
    const std::uint32_t rec = 0x060627f8 + std::uint32_t(mode) * 8;
    G<uint>(obj + 0x2cc) = G<uint>(rec).get();
    G<uint>(obj + 0x2c8) = G<uint>(rec + 4).get();
    G<uint>(obj + 0x2c4) = (G<ushort>(obj + 0xe).get() & 2) != 0 ? G<uint>(rec + 4).get() - 1 : 1u;
}

// 0x0603226c: the pit crew's frame: the six crew scripts (0x06032304), then the script clock (0x060322e8).
void f_0603226c() {
    for (int i = 0; i < 6; ++i) f_06032304(i);
    f_060322e8();
}

// 0x060322e8: the crew's script clock 0x06082a20 counts while 0x06082a24 is set.
void f_060322e8() {
    if (!rate::full()) return;  // (ticks at 60, D0007 step 11)
    if (G<byte>(0x06082a24).get() != 0) G<uint>(0x06082a20) = G<uint>(0x06082a20).get() + 1;
}

// 0x06032304: crew member `i` (0x060623b0[i]): every script entry (+0x2d8: 12 bytes, the time, an op, its argument)
// due at the clock 0x06082a20 runs (ops by the table 0x06032334: 0 walk (+0xe flags 3 off), 1 flag 1 on, 2 the crew
// reset 0x060321c0, 3 walk back (+0xe flag 2 on, 1 off), 0 and 3 then start animation `arg` unless it runs (0x06032e18);
// 4 the byte +0x2de + (arg >> 16 & 0xff) = arg & 0xff (a part's model), 5 / 6 +0xe flags `arg` on / off, 7 sound
// type 0 `arg`, 8 the jack up (0x06082a25 flag 1, the lift 0x06082a28 = 0), 9 the jack down, 10 / 11 0x06082a25 flag 2
// off / on, 12 the car released (flag 0x10000 of the player's +0 off, the clock stopped, 0x06082a25 flag 4)); then the
// member's frame: with +0x2dc 0 the pose (0x06032e6c), the animation step (0x0603253c), the skeleton (0x0603268c), the
// model (0x06032584) and the tools (0x06032ea4); with flag 4 of +0x2dc all but the tools; otherwise the model and tools.
void f_06032304(int param_1) {
    const std::uint32_t obj = G<uint>(0x060623b0 + std::uint32_t(param_1) * 4);
    // At 60 (D0007 step 11) the script once a tick (sub-step 0); the frame (it draws) every sub-step.
    for (; rate::full();) {
        const std::uint32_t p = G<uint>(obj + 0x2d8);
        if (G<uint>(p).get() != G<uint>(0x06082a20).get()) break;
        const std::uint32_t op = G<uint>(p + 4), arg = G<uint>(p + 8);
        G<uint>(obj + 0x2d8) = p + 12;
        switch (op) {
        case 0:
        case 3:
            if (op == 0) G<ushort>(obj + 0xe) = ushort(G<ushort>(obj + 0xe).get() & ~3u);
            else G<ushort>(obj + 0xe) = ushort((G<ushort>(obj + 0xe).get() | 2u) & ~1u);
            if (G<uint>(obj + 0x2d0).get() != arg) f_06032e18(int(arg), obj);
            break;
        case 1: G<ushort>(obj + 0xe) = ushort(G<ushort>(obj + 0xe).get() | 1u); break;
        case 2: f_060321c0(); break;
        case 4: G<byte>(obj + 0x2de + ((arg >> 16) & 0xff)) = byte(arg & 0xff); break;
        case 5: G<ushort>(obj + 0xe) = ushort(G<ushort>(obj + 0xe).get() | arg); break;
        case 6: G<ushort>(obj + 0xe) = ushort(G<ushort>(obj + 0xe).get() & ~arg); break;
        case 7: f_0601d5f4(0, arg); break;
        case 8:
            G<byte>(0x06082a25) = byte(G<byte>(0x06082a25).get() | 1);
            G<uint>(0x06082a28) = 0;
            break;
        case 9: G<byte>(0x06082a25) = byte(G<byte>(0x06082a25).get() & ~1u); break;
        case 10: G<byte>(0x06082a25) = byte(G<byte>(0x06082a25).get() & ~2u); break;
        case 11: G<byte>(0x06082a25) = byte(G<byte>(0x06082a25).get() | 2); break;
        case 12: {
            const std::uint32_t player = G<uint>(0x0607e944);
            G<uint>(player) = G<uint>(player).get() & 0xfffeffffu;
            G<byte>(0x06082a24) = 0;
            G<byte>(0x06082a25) = byte(G<byte>(0x06082a25).get() | 4);
            break;
        }
        default: unported(G<uint>(0x06032334 + op * 4));
        }
    }
    const std::uint8_t kind = G<byte>(obj + 0x2dc);
    if (kind == 0) {
        f_06032e6c(obj);
        f_0603253c(obj);
        f_0603268c(obj);
        f_06032584(obj);
        f_06032ea4(obj);
    } else if ((kind & 4) != 0) {
        f_06032e6c(obj);
        f_0603253c(obj);
        f_0603268c(obj);
        f_06032584(obj);
    } else {
        f_06032584(obj);
        f_06032ea4(obj);
    }
}

// 0x0603253c: while the clock runs (0x06082a24) the animation frame +0x2c4 steps: held with flag 1 of +0xe, back with
// flag 2, else forward.
namespace {
int crew_frame_step(uint obj) {
    if (G<byte>(0x06082a24).get() == 0) return 0;
    const std::uint16_t flags = G<ushort>(obj + 0xe);
    if ((flags & 1) != 0) return 0;
    return (flags & 2) != 0 ? -1 : 1;
}
}  // namespace

void f_0603253c(uint obj) {
    if (!rate::full()) return;  // (ticks at 60, D0007 step 11; the pose goes between, 0x06032e6c)
    G<int>(obj + 0x2c4) = G<int>(obj + 0x2c4).get() + crew_frame_step(obj);
}

// 0x06032584: draws a crew member: at its place (+0, +4, +8) turned by +0xc, each of the 13 parts with its matrix
// (the member's own from +0x54 when +0x2dc has bits above 3, else member 0's at 0x06081898 + 0x54; 0x30 bytes each,
// the walk kept in +0x2d4) and its model (0x0600a474 of the byte +0x2de + part).
void f_06032584(uint obj) {
    f_06026dbc();
    f_06026e2e(G<uint>(obj), G<uint>(obj + 4), G<uint>(obj + 8));
    f_06026ede(G<short>(obj + 0xc));
    const bool own = (std::uint32_t(std::int32_t(G<sbyte>(obj + 0x2dc).get())) & 0xfffffffcu) != 0;
    G<uint>(obj + 0x2d4) = own ? obj + 0x54 : 0x06081898u + 0x54;
    for (std::uint32_t part = 0; part < 13; ++part) {
        f_06026dbc();
        f_06026f72(Ptr<uint>(G<uint>(obj + 0x2d4).get()));
        f_0600a474(G<sbyte>(obj + 0x2de + part));
        G<uint>(obj + 0x2d4) = G<uint>(obj + 0x2d4).get() + 0x30;
        f_06026df8();
    }
    f_06026df8();
}

namespace {

// One bone of the crew skeleton (0x0603268c): the stack push before it, its offset in the table 0x060623c8 (the
// translation, three words), its angles (halfwords of the member: about the first axis, the vertical axis and the
// third axis; -1 for none), the matrix slot it is kept in, and the pops after it.
struct Bone {
    bool push;
    std::uint32_t offset;
    int x, y, z;
    std::uint32_t slot;
    int pops;
};

constexpr Bone kBones[] = {
    {true, 0x0c, 0x22, 0x24, 0x26, 0x084, 0},
    {true, 0x18, 0x28, 0x2a, 0x2c, 0x0b4, 0},
    {false, 0x24, -1, -1, 0x2e, 0x0e4, 0},
    {false, 0x30, -1, -1, 0x30, 0x114, 1},
    {false, 0x3c, 0x32, 0x34, 0x36, 0x144, 0},
    {false, 0x48, -1, -1, 0x38, 0x174, 0},
    {false, 0x54, -1, -1, 0x3a, 0x1a4, 1},
    {false, 0x60, 0x3c, 0x3e, 0x40, 0x1d4, 0},
    {true, 0x6c, 0x42, 0x44, 0x46, 0x204, 0},
    {false, 0x78, -1, -1, 0x48, 0x234, 1},
    {false, 0x84, 0x4a, 0x4c, 0x4e, 0x264, 0},
    {false, 0x90, -1, -1, 0x50, 0x294, 1},  // with the root's push: four pushes, four pops
};

void keep_matrix(std::uint32_t obj, std::uint32_t slot) {
    const std::uint32_t cur = G<uint>(0x06089edc);
    for (std::uint32_t i = 0; i < 12; ++i) G<uint>(obj + slot + i * 4) = G<uint>(cur + i * 4).get();
}

}  // namespace

// 0x0603268c: a crew member's skeleton: the root from the identity at the pose's place (+0x10, +0x14, +0x18) turned by
// +0x1e (vertical), +0x1c (first axis), +0x20 (third axis) kept at +0x54, then the 12 bones of the table 0x060623c8
// (kBones: the turns in the order first axis, third axis, vertical), each kept in its 0x30-byte slot.
void f_0603268c(uint obj) {
    f_06026dbc();
    f_06026e0c();
    f_06026e2e(G<uint>(obj + 0x10), G<uint>(obj + 0x14), G<uint>(obj + 0x18));
    f_06026ede(G<short>(obj + 0x1e));
    f_06026e94(G<short>(obj + 0x1c));
    f_06026f2a(G<short>(obj + 0x20));
    keep_matrix(obj, 0x54);
    for (const Bone& b : kBones) {
        if (b.push) f_06026dbc();
        const std::uint32_t t = 0x060623c8 + b.offset;
        f_06026e2e(G<uint>(t), G<uint>(t + 4), G<uint>(t + 8));
        if (b.x >= 0) f_06026e94(G<short>(obj + std::uint32_t(b.x)));
        f_06026f2a(G<short>(obj + std::uint32_t(b.z)));
        if (b.y >= 0) f_06026ede(G<short>(obj + std::uint32_t(b.y)));
        keep_matrix(obj, b.slot);
        for (int i = 0; i < b.pops; ++i) f_06026df8();
    }
}

// 0x06032e6c: a crew member's pose: the 17 words +0x10..+0x50 from the animation's frame +0x2c4 (0x44 bytes a frame;
// the frame's low halfword, signed) of the frames +0x2cc.
void f_06032e6c(uint obj) {
    const std::uint32_t src =
        G<uint>(obj + 0x2cc).get() + std::uint32_t(int(std::int16_t(G<uint>(obj + 0x2c4).get())) * 0x44);
    for (std::uint32_t i = 0; i < 17; ++i) G<uint>(obj + 0x10 + i * 4) = G<uint>(src + i * 4).get();
    // At 60 (D0007 step 11): sub-step 0 draws the tick's frame (read before its step, as the 20 Hz game); sub-steps 1
    // and 2 draw a third and two thirds of the way on to the frame the step reached (the next tick's): the place as
    // words, the angles (+0x1c..+0x53) as halfwords the short way round.
    const int sub = rate::sub();
    const int step = crew_frame_step(obj);
    if (sub == 0 || step == 0) return;
    const std::uint32_t was = G<uint>(obj + 0x2cc).get() +
                              std::uint32_t(int(std::int16_t(G<uint>(obj + 0x2c4).get() - std::uint32_t(step))) * 0x44);
    for (std::uint32_t i = 0; i < 3; ++i) {
        const std::int64_t a = G<int>(was + i * 4).get(), b = G<int>(src + i * 4).get();
        G<int>(obj + 0x10 + i * 4) = std::int32_t(a + (b - a) * sub / 3);
    }
    for (std::uint32_t h = 0x0c; h < 0x44; h += 2) {
        const int a = G<short>(was + h).get();
        const int d = std::int16_t(G<short>(src + h).get() - a);
        G<short>(obj + 0x10 + h) = short(a + d * sub / 3);
    }
}

// 0x06032ea4: a crew member's tools by the flags +0xe (none of 0x1c: nothing): at its place turned by +0xc, flag 4 a
// wheel at 0x060624c8 [0..2] turned by [3] (0x0600a4aa), flag 8 a wheel at [4..6] turned by [7], flag 0x10 part model 0
// at [8..10] (0x0600a474).
void f_06032ea4(uint obj) {
    const std::uint16_t flags = G<ushort>(obj + 0xe);
    if ((flags & 0x1c) == 0) return;
    f_06026dbc();
    f_06026e2e(G<uint>(obj), G<uint>(obj + 4), G<uint>(obj + 8));
    f_06026ede(G<short>(obj + 0xc));
    constexpr std::uint32_t t = 0x060624c8;
    if ((flags & 4) != 0) {
        f_06026dbc();
        f_06026e2e(G<uint>(t), G<uint>(t + 4), G<uint>(t + 8));
        f_06026f2a(G<int>(t + 12));
        f_0600a4aa();
        f_06026df8();
    }
    if ((flags & 8) != 0) {
        f_06026dbc();
        f_06026e2e(G<uint>(t + 16), G<uint>(t + 20), G<uint>(t + 24));
        f_06026f2a(G<int>(t + 28));
        f_0600a4aa();
        f_06026df8();
    }
    if ((flags & 0x10) != 0) {
        f_06026dbc();
        f_06026e2e(G<uint>(t + 32), G<uint>(t + 36), G<uint>(t + 40));
        f_0600a474(0);
        f_06026df8();
    }
    f_06026df8();
}

}  // namespace spe::game
