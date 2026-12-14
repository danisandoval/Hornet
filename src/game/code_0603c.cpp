// 0x0603C000-0x0603CFFF (VDP2 library: colour fade state and init).
#include "game/functions.h"

namespace spe::game {

// 0x0603c000: clears the SH-2 cache (the cache-control byte written twice, then the 0x60000000 purge area zeroed).
// The cache is not modelled (the port has no SH-2 cache), so nothing is done here.
void f_0603c000() {}

// 0x0603c0a0: fixed-point divide through the SH-2's divide unit (DVSR 0xffffff00, DVDNTH/L 0xffffff10/14): the
// 64-bit dividend is r4 << 16 (r4's top halfword sign-extended into the high word), the divisor r5. Returns the
// quotient. The kit has no divide unit, so it is computed here; a divisor of 0 or a quotient outside 32 bits
// saturates as the unit does with its overflow flag.
undefined4 f_0603c0a0(int dividend, undefined4 divisor) {
    const std::int64_t n = std::int64_t(dividend) << 16;
    const std::int32_t d = std::int32_t(divisor);
    if (d == 0) return n < 0 ? 0x80000000u : 0x7fffffffu;
    const std::int64_t q = (d == -1) ? -n : n / d;
    if (q > 0x7fffffffLL) return 0x7fffffffu;
    if (q < -0x80000000LL) return 0x80000000u;
    return undefined4(std::int32_t(q));
}

// 0x0603c104: resets the colour fade state: the six register shadow blocks at 0x060a4d18.. (0x0603cd5c..0x0603d5d0),
// eight words at 0x060a4d60, the counter 0x060a4d80 and the fade state byte 0x060a4da6.
void f_0603c104() {
    f_0603cd5c();
    f_0603d2cc();
    f_0603d3a8();
    f_0603d438();
    f_0603d514();
    f_0603d5d0();
    for (uint i = 0; i < 8; ++i) G<uint>(0x060a4d60 + 4 * i) = 0;
    G<uint>(0x060a4d80) = 0;
    G<byte>(0x060a4da6) = 0;
}

// 0x0603c156: the colour mode field (bits 12-13) of the VDP2 RAMCTL shadow word 0x060a3d96.
int f_0603c156() {
    return int(G<ushort>(0x060a3d96).get() & 0x3000) >> 12;
}

// 0x0603c728: one step of the colour fade engine, run at every vblank-in. The state byte 0x060a4da6 selects it:
// 1 steps the three 5-bit colour channel tables (0x060a50a8/51a8/52a8) toward their targets
// (0x060a4da8/4ea8/4fa8) and writes the changed colours to colour RAM (0x060429ec); 2 steps the brightness
// 0x060a4da4 toward 0x060a4da5 and applies it to the screens in the mask 0x060a4d84 (0x0603c1a8); 3 steps three
// signed offsets (0x0603cc88). 0 (the state at boot) does nothing. The step runs once every 0x060a4d88 fields
// (0x060a4d8c counts them).
uint f_0603c728() {
    uint result = G<byte>(0x060a4da6);
    if (result == 1) {
        if (G<uint>(0x060a4d8c).get() < G<uint>(0x060a4d88).get()) {
            G<uint>(0x060a4d8c) = G<uint>(0x060a4d8c).get() + 1;
        } else {
            G<byte>(0x060a4da6) = 0;
            const uint count = G<uint>(0x060a4d94);
            for (uint i = 0; i < count; ++i) {
                // The three channels: current (0x060a50a8 + i...) steps one toward its target.
                const uint cur[3] = {0x060a50a8, 0x060a51a8, 0x060a52a8};
                const uint tgt[3] = {0x060a4da8, 0x060a4ea8, 0x060a4fa8};
                for (int c = 0; c < 3; ++c) {
                    const byte now = G<byte>(cur[c] + i);
                    const byte want = G<byte>(tgt[c] + i);
                    if (now < want) {
                        G<byte>(cur[c] + i) = byte(now + 1);
                        G<byte>(0x060a4da6) = 1;
                    } else if (want < now) {
                        G<byte>(cur[c] + i) = byte(now - 1);
                        G<byte>(0x060a4da6) = 1;
                    }
                }
            }
            G<uint>(0x060a4d8c) = 0;
            result = uint(int(G<ushort>(0x060a3d96).get() & 0x3000) >> 12);
            SatStack frame;
            Ptr<uint> colour = frame.alloc<uint>(1);
            if (result == 2) {
                // 24-bit colour: red, green, blue bytes (the 32-bit word is 0x00RRGGBB).
                for (uint i = 0; i < count; ++i) {
                    colour[0] = (uint(G<byte>(0x060a50a8 + i)) << 16) | (uint(G<byte>(0x060a51a8 + i)) << 8) |
                                uint(G<byte>(0x060a52a8 + i));
                    f_060429ec(G<uint>(0x060a4d84), G<int>(0x060a4d90) + int(i), 1, colour);
                }
            } else {
                // 15-bit colour: three 5-bit channels.
                for (uint i = 0; i < count; ++i) {
                    colour[0] = uint(G<byte>(0x060a52a8 + i)) |
                                ((uint(G<byte>(0x060a51a8 + i)) | (uint(G<byte>(0x060a50a8 + i)) << 5)) << 5);
                    f_060429ec(G<uint>(0x060a4d84), G<int>(0x060a4d90) + int(i), 1, colour);
                }
            }
        }
    } else if (result == 2) {
        if (G<uint>(0x060a4d8c).get() < G<uint>(0x060a4d88).get()) {
            G<uint>(0x060a4d8c) = G<uint>(0x060a4d8c).get() + 1;
        } else {
            if (G<byte>(0x060a4da7) == 0) {
                G<byte>(0x060a4da4) = byte(G<byte>(0x060a4da4) - 1);
                if (G<byte>(0x060a4da4) <= G<byte>(0x060a4da5)) {
                    G<byte>(0x060a4da4) = G<byte>(0x060a4da5).get();
                    G<byte>(0x060a4da6) = 0;
                }
            } else {
                G<byte>(0x060a4da4) = byte(G<byte>(0x060a4da4) + 1);
                if (G<byte>(0x060a4da5) <= G<byte>(0x060a4da4)) {
                    G<byte>(0x060a4da4) = G<byte>(0x060a4da5).get();
                    G<byte>(0x060a4da6) = 0;
                }
            }
            const uint mask = G<uint>(0x060a4d84);
            // The screens, in the order the SH-2 tests them.
            static constexpr uint kOrder[] = {0x100, 0x200, 0x400, 0x800, 0x1000, 0x2000, 0x4000, 0x8000,
                                              4,     8,     0x10,  0x20,  1,      2,      0x80};
            for (const uint bit : kOrder) {
                if ((mask & bit) != 0) f_0603c1a8(bit, uint(int(G<char>(0x060a4da4).get())));
            }
            G<uint>(0x060a4d8c) = 0;
        }
    } else if (result == 3) {
        if (G<uint>(0x060a4d8c).get() < G<uint>(0x060a4d88).get()) {
            G<uint>(0x060a4d8c) = G<uint>(0x060a4d8c).get() + 1;
        } else {
            f_0603cc88(G<int>(0x060a4d84), G<short>(0x060a4d98), G<short>(0x060a4d9a), G<short>(0x060a4d9c));
            G<short>(0x060a4d9e) = short(G<short>(0x060a4d9e) - G<short>(0x060a4d98));
            G<short>(0x060a4da0) = short(G<short>(0x060a4da0) - G<short>(0x060a4d9a));
            G<short>(0x060a4da2) = short(G<short>(0x060a4da2) - G<short>(0x060a4d9c));
            // Each offset stops (0) once its remainder has reached or passed zero.
            for (uint k = 0; k < 3; ++k) {
                const uint step = 0x060a4d98 + 2 * k;
                const uint left = 0x060a4d9e + 2 * k;
                if (G<short>(step).get() < 1) {
                    if (-1 < G<short>(left).get()) G<short>(step) = 0;
                } else if (G<short>(left).get() < 1) {
                    G<short>(step) = 0;
                }
            }
            if (G<short>(0x060a4d98) == 0 && G<short>(0x060a4d9a) == 0 && G<short>(0x060a4d9c) == 0) {
                G<byte>(0x060a4da6) = 0;
            }
            G<uint>(0x060a4d8c) = 0;
        }
    }
    return result;
}

// 0x0603cd5c: resets the first colour shadow block (0x060a4d18..): fields cleared bit by bit, each step marking the
// block as changed (bit 31 of 0x060a4d58 through 0x06034f78).
void f_0603cd5c() {
    const uint base = 0x060a4d18;
    auto mark = [] { f_06034f78(1, 0x0001, 0x060a4d58); };
    auto rmw = [&](uint i, uint keep, uint set) {
        G<ushort>(base + 2 * i) = ushort((G<ushort>(base + 2 * i).get() & keep) | set);
        mark();
    };
    mark();
    rmw(0, 0xfff, 0x3000);
    rmw(6, 0xffbf, 0);
    rmw(0, 0xffdf, 0x20);
    rmw(0, 0xffef, 0);
    rmw(0, 0xfff0, 7);
    rmw(2, 0xfff0, 0);
    rmw(2, 0xff0f, 0);
    rmw(2, 0xf0ff, 0);
    rmw(2, 0x0fff, 0);
    rmw(3, 0xfff0, 0);
    rmw(3, 0xff0f, 0);
    rmw(2, 0xfff0, 0);
    rmw(2, 0xff0f, 0);
    rmw(2, 0xf0ff, 0);
    rmw(2, 0x0fff, 0);
    rmw(3, 0xfff0, 0);
    rmw(3, 0xff0f, 0);
    rmw(4, 0xfffe, 0);
    rmw(4, 0xfffd, 0);
    rmw(4, 0xfffb, 0);
    rmw(4, 0xfff7, 0);
    rmw(4, 0xffef, 0);
    rmw(4, 0xffdf, 0);
    rmw(5, 0xfffc, 0);
    rmw(5, 0xfff3, 0);
    rmw(5, 0xffcf, 0);
    rmw(5, 0xff3f, 0);
    rmw(5, 0xfcff, 0);
    rmw(6, 0x7fff, 0);
    rmw(6, 0x8fff, 0);
    rmw(6, 0xfbff, 0);
    rmw(6, 0xfdff, 0);
    rmw(6, 0xfeff, 0x100);
    rmw(6, 0xffbf, 0);
    rmw(6, 0xffdf, 0);
    rmw(6, 0xffef, 0);
    rmw(6, 0xfff7, 0);
    rmw(6, 0xfffb, 0);
    rmw(6, 0xfffd, 0);
    rmw(6, 0xfffe, 0);
    rmw(7, 0xfffc, 0);
    rmw(7, 0xfff3, 0);
    rmw(7, 0xffcf, 0);
    rmw(7, 0xff3f, 0);
    rmw(7, 0xfcff, 0);
    rmw(1, 0xfffe, 0);
    rmw(1, 0xfffd, 0);
    rmw(1, 0xfffb, 0);
    rmw(1, 0xfff7, 0);
    rmw(1, 0xffef, 0);
    rmw(1, 0xffdf, 0);
    rmw(1, 0xfeff, 0);
}

}  // namespace spe::game
