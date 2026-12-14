// 0x06036000-0x06036FFF (VDP2 library: screen mode and colour RAM writes).
#include "game/functions.h"

namespace spe::game {

// 0x06036e90: copies `count` halfwords from `src` to the VDP2 address `dest` (colour RAM or VRAM) and leaves the
// destination's word offset in 0x060a3e34 (bit 31 set when the count is not 1). Only a count of 1 or the screen
// height at 0x060635b0 is accepted.
void f_06036e90(uint dest, uint count, uint src) {
    count &= 0xffff;
    if (count == 1 || count == G<ushort>(0x060635b0).get()) {
        G<uint>(0x060a3e34) = dest & 0x0007ffff;
        f_06038a48(G<uint>(0x060a3e34).get() | 0x25e00000, src, count << 1);
        G<uint>(0x060a3e34) = G<uint>(0x060a3e34).get() >> 1;
        if (count != 1) G<uint>(0x060a3e34) = G<uint>(0x060a3e34).get() | 0x80000000;
        if (G<ushort>(0x060635ac) == 0) G<ushort>(0x060635ac) = 1;
    }
}

// 0x06036f0c: sets the video mode in the TVMD shadow 0x060a3d88: r4 the interlace mode (0 none, 2 single density,
// 3 double density), r5 the vertical resolution (0 = 224, 1 = 240, 2 = 256 lines; the line count goes to
// 0x060635b0), r6 the horizontal resolution (0 to 7: 320, 352, 640, 704 wide, and the same with 480 lines). The
// BIOS clock (0x06000320) is switched to 320 or 352 mode when the width asks for the other one; the width goes to
// 0x060635ae.
void f_06036f0c(uint interlace, uint vertical, uint horizontal) {
    interlace &= 0xff;
    vertical &= 0xff;
    horizontal &= 0xff;
    auto tvmd = G<ushort>(0x060a3d88);
    auto lines = G<ushort>(0x060635b0);
    tvmd = tvmd.get() & 0xffcf;
    if (vertical == 0) {
        lines = 0xe0;
    } else if (vertical == 1) {
        lines = 0xf0;
        tvmd = tvmd.get() | 0x10;
    } else if (vertical == 2) {
        lines = 0x100;
        tvmd = tvmd.get() | 0x20;
    }
    tvmd = tvmd.get() & 0xff3f;
    if (interlace != 0) {
        if (interlace == 2) {
            tvmd = tvmd.get() | 0x80;
        } else if (interlace == 3) {
            lines = lines.get() * 2;
            tvmd = tvmd.get() | 0xc0;
        }
    }
    tvmd = tvmd.get() & 0xfff0;
    // Clock mode per width: 0 -> 320 mode, 1 -> 352 mode; the BIOS call is made only when the mode changes.
    static const int kClock[8] = {0, 1, 0, 1, 0, 1, 0, 1};
    static const int kWidth[8] = {0x140, 0x160, 0x280, 0x2c0, 0x140, 0x160, 0x280, 0x2c0};
    if (horizontal < 8) {
        const int clock = kClock[horizontal];
        if (int(G<int>(0x06000324)) != clock) call(G<uint>(0x06000320), uint(clock));
        G<ushort>(0x060635ae) = kWidth[horizontal];
        if (horizontal >= 4) lines = 0x1e0;
        tvmd = tvmd.get() | horizontal;
    }
    if (G<ushort>(0x060635ac) == 0) G<ushort>(0x060635ac) = 1;
}

}  // namespace spe::game
