// 0x06039000-0x06039FFF (SDK library range: the peripheral library). The SMPC side, INTBACK and its interrupt, is
// native (lib_per.cpp).
#include "game/functions.h"

namespace spe::game {

// 0x06039100 (VDP2 library): sets rectangle window `window` (0 or 1; any other value returns at once) in the register
// shadow: its line window table address (0x060a3e60 / 0x060a3e64) cleared, its start (x0 `x0`, y0 `y0`) and end (x1
// `x1`, y1 `y1`) at 0x060a3e48 / 0x060a3e4c (window 1: 0x060a3e50 / 0x060a3e54), the x words doubled while the word
// 0x060635ae (the screen width) is 0x160 or less. The window control bytes 0x060a3e58 are then set by 0x0603edc4 for
// the screen bits of r5 against r6 (or 0x80, and 0x7f) when r5 | r6 is not 0, of r7 against r6 (window 0: 1 / 0xfe,
// window 1: 4 / 0xfb) when r7 | r6 is not 0, and of r6 against all (window 0: 2 / 0xfd, window 1: 8 / 0xf7). The word
// 0x060a3e38 is 3 when `screens` has 0x10000, else the word 0x060a4c80; the shadow is marked changed (0x060635ac 0 ->
// 1). Returns the last 0x0603edc4's value (the callers ignore it).
uint f_06039100(uint param_1, int param_2, uint param_3, int param_4, short param_5, short param_6, short param_7,
                short param_8) {
    std::uint32_t start, end;
    std::uint8_t enable_or, all_and, out_or, out_and;
    switch (param_1 & 0xff) {
    case 0:
        G<uint>(0x060a3e60) = 0;
        start = 0x060a3e48;
        end = 0x060a3e4c;
        enable_or = 2;
        all_and = 0xfd;
        out_or = 1;
        out_and = 0xfe;
        break;
    case 1:
        G<uint>(0x060a3e64) = 0;
        start = 0x060a3e50;
        end = 0x060a3e54;
        enable_or = 8;
        all_and = 0xf7;
        out_or = 4;
        out_and = 0xfb;
        break;
    default:
        return param_1 & 0xff;
    }
    if (std::uint32_t(G<ushort>(0x060635ae).get()) > 0x160) {
        G<ushort>(start) = ushort(param_5);
        G<ushort>(end) = ushort(param_7);
    } else {
        G<ushort>(start) = ushort(ushort(param_5) << 1);
        G<ushort>(end) = ushort(ushort(param_7) << 1);
    }
    G<ushort>(start + 2) = ushort(param_6);
    G<ushort>(end + 2) = ushort(param_8);
    const auto ctl = P<byte>(0x060a3e58);
    if ((std::uint32_t(param_2) | param_3) != 0) f_0603edc4(uint(param_2), param_3, ctl, 0x80, 0x7f);
    if ((std::uint32_t(param_4) | param_3) != 0) f_0603edc4(uint(param_4), param_3, ctl, out_or, out_and);
    const uint result = f_0603edc4(param_3, 0xffffffffu, ctl, enable_or, all_and);
    G<ushort>(0x060a3e38) = (param_3 & 0x10000) != 0 ? ushort(3) : G<ushort>(0x060a4c80).get();
    if (G<ushort>(0x060635ac).get() == 0) G<ushort>(0x060635ac) = 1;
    return result;
}

// 0x06039250: VDP1 init (the VDP1 library): the interrupt mask is raised and restored around it (not modelled), the
// frame-buffer change state set up (0x060394f0, 0x0603931c with mode 0), the registers FBCR (from 0x060a4c92), PTMR 2,
// EWDR 0x8000, EWLR 0 and EWRR 0xffff written, the erase window set to the whole screen, and the command list
// started at VDP1 VRAM with an end command (0x80); its address goes to *`list`.
uint f_06039250(Ptr<int> list) {
    f_060394f0(0);
    f_0603931c(0, 0, 0);
    G<ushort>(0x25d00002) = G<ushort>(0x060a4c92).get();
    G<ushort>(0x25d00004) = 2;
    G<ushort>(0x25d00006) = 0x8000;
    G<ushort>(0x25d00008) = 0;
    G<ushort>(0x25d0000a) = 0xffff;
    f_060393fc(0x8000, 0, 0, short((G<int>(0x060a4c88) - 1) & 0xffff), ushort((G<int>(0x060a4c8c) - 1) & 0xffff));
    list[0] = 0x25c00000;
    G<byte>(0x25c00000) = 0x80;
    G<byte>(G<uint>(list.addr) + 1) = 0;
    G<uint>(0x060635cc) = 1;
    return 0;
}

// 0x0603931c: VDP1 TV mode (TVMR from `mode` & 7) and screen size `size` (a table of width and height pairs at
// 0x060635e0, 0 when 8 or more); `interlace` 1 doubles the height. Sets the 8-line/16-line row flag (modes 1 and 3)
// and the height shift 0x060a4c94 (8 when `interlace` is not 0).
ushort f_0603931c(ushort mode, ushort size, short interlace) {
    G<ushort>(0x060a4c90) = mode & 7;
    G<ushort>(0x25d00000) = mode & 7;
    if (size > 7) size = 0;
    G<int>(0x060a4c88) = G<short>(0x060635e0 + std::uint32_t(size) * 4).get();
    G<int>(0x060a4c8c) = G<short>(0x060635e2 + std::uint32_t(size) * 4).get();
    if (interlace == 1) G<int>(0x060a4c8c) = G<int>(0x060a4c8c).get() << 1;
    G<ushort>(0x060635de) = (mode == 1 || mode == 3) ? 1 : 0;
    G<ushort>(0x060a4c94) = interlace == 0 ? 0 : 8;
    G<ushort>(0x060a4c96) = 0;
    return mode;
}

// 0x060393fc: sets the VDP1 erase window (EWDR `value`, EWLR and EWRR from the area x1/y1 = `y1`, `x1`, x2/y2 =
// `x2`, `y2`), keeping the values at 0x060635d4..0x060635dc. Coordinates are scaled by the mode's flags (>> 3 or 4,
// height halved in interlace).
void f_060393fc(undefined2 value, ushort x1, ushort y1, short x2, ushort y2) {
    G<ushort>(0x060635d4) = value;
    G<ushort>(0x060635d6) = x1;
    G<ushort>(0x060635d8) = y1;
    G<short>(0x060635da) = x2;
    G<ushort>(0x060635dc) = y2;
    G<ushort>(0x25d00006) = value;
    const bool wide = G<ushort>(0x060635de) != 0;
    const bool half = G<ushort>(0x060a4c94) != 0;
    std::uint32_t a = x1 >> (wide ? 4 : 3);
    std::uint32_t b = y1;
    if (half) b >>= 1;
    G<ushort>(0x060635d0) = ushort(a * 0x200 + b);
    G<ushort>(0x25d00008) = G<ushort>(0x060635d0).get();
    std::uint32_t c = ushort(x2 + 1) >> (wide ? 4 : 3);
    std::uint32_t d = y2;
    if (half) d >>= 1;
    G<ushort>(0x060635d2) = ushort(c * 0x200 + d);
    G<ushort>(0x25d0000a) = G<ushort>(0x060635d2).get();
}

// 0x060394f0: the PTMR value kept for 0x06039250: 0 for `mode` 0, else 0x10.
// 0x060394c2: waits until the VDP1 has finished drawing (EDSR 0x25d00010 bit 1, CEF). VDP1 drawing finishes at once
// (decision 0001; the host draws from the snapshot taken when drawing started), so there is nothing to wait for; the
// register (which the port does not set) is not polled.
void f_060394c2() {}

void f_060394f0(int mode) { G<ushort>(0x060a4c92) = mode == 0 ? 0 : 0x10; }

// 0x0603950c: peripheral init (mode, ports, record format, data size, work, interval). Clears the SMPC port
// direction registers, installs the SMPC interrupt (vector 0x47, 0x0603990e; the port completes INTBACK at once, so
// it is never delivered) and unmasks it, then sets the INTBACK parameters for the mode: 0 status only, 1 pads, 2
// pads and the clock. Two record buffers of `ports` records in `work` (the record size from the format), a
// conversion scratch after them, and the clock buffers 0x060a4cd9 / 0x060a4ce0. Both buffers start as "no device",
// then the first INTBACK is issued.
void f_0603950c(char mode, ushort ports, char format, byte size, uint work, byte interval) {
    G<byte>(0x20100079) = 0;
    G<byte>(0x2010007b) = 0;
    G<byte>(0x2010007f) = 0;
    G<byte>(0x2010007d) = 0;
    call(G<uint>(0x06000300), 0x47, 0x0603990e);
    call(G<uint>(0x06000344), 0xffffff7f, 0);
    G<char>(0x060a4caa) = mode;
    if (mode == 0) {
        G<byte>(0x06063602) = 1;
        G<byte>(0x06063603) = 0;
        G<byte>(0x060a4ca8) = 0;
        f_0603a72c();
        return;
    }
    if (mode == 1) {
        G<byte>(0x06063602) = 0;
        G<byte>(0x06063603) = 8;
    } else if (mode == 2) {
        G<byte>(0x06063602) = 1;
        G<byte>(0x06063603) = 8;
        G<byte>(0x060a4cd8) = 0;
    }
    G<byte>(0x060a4cab) = interval;
    G<uint>(0x060a4cb0) = work;
    G<int>(0x060a4cb8) = 0;
    if (size > 0xf) G<byte>(0x06063603) = byte(G<byte>(0x06063603) | 0x50);
    G<uint>(0x060a4ce8) = 0x060a4cd9;
    G<uint>(0x060a4c98) = 0x060a4ce0;
    G<uint>(0x060a4cbc) = work;
    const uint n = ports;
    switch (byte(format)) {
    case 0x00:
    case 0xe2:
        G<uint>(0x060a4cc0) = n * 6 + work;
        G<uint>(0x060a4cc8) = n * 0xc + work;
        break;
    case 0x10:
    case 0x20:
        G<uint>(0x060a4cc0) = n * 0x12 + work;
        G<uint>(0x060a4cc8) = n * 0x24 + work;
        break;
    case 0x30:
        G<uint>(0x060a4cc0) = n * 10 + work;
        G<uint>(0x060a4cc8) = n * 0x14 + work;
        break;
    case 0xe1:
        G<uint>(0x060a4cc0) = n * 3 + work;
        G<uint>(0x060a4cc8) = n * 6 + work;
        break;
    case 0xff: {
        const uint record = (uint(size) + 1) * n;
        G<uint>(0x060a4cc0) = work + record;
        G<uint>(0x060a4cc8) = record * 2 + work;
        break;
    }
    default:
        break;
    }
    G<int>(0x060a4cb4) = 0;
    G<ushort>(0x060a4cac) = ports;
    G<byte>(0x060a4cae) = size;
    G<char>(0x060a4caf) = format;
    f_0603a766();
    const uint filled = G<uint>(0x060a4cc0);
    G<uint>(0x060a4cc4) = filled;
    G<uint>(0x060a4cc0) = G<uint>(0x060a4cbc).get();
    G<uint>(0x060a4cbc) = filled;
    G<int>(0x060a4cb4) = 0;
    f_0603a766();
    f_0603a6c0();
    f_0603a72c();
}

// 0x06039808: the per-field peripheral read. Counts fields with the SMPC still busy (SR bit 4) at 0x06063608, and
// every `interval`+1 calls swaps the record buffers (an INTBACK that did not reach every port first gets its missing
// records marked "no device" after three tries), and the clock buffers, hands the completed record buffer to *out and
// issues the next INTBACK (returning its result). Mode 0 hands back nothing and returns 1.
uint f_06039808(Ptr<uint> out) {
    const byte mode = G<byte>(0x060a4caa);
    if (mode != 1 && mode != 2) {
        *out = 0;
        return 1;
    }
    if ((G<byte>(0x20100061) & 0x10) == 0x10) {
        G<int>(0x06063608) = G<int>(0x06063608) + 1;
        if (G<int>(0x06063608) >= 3) {
            G<byte>(0x06063601) = 1;
            G<int>(0x06063608) = G<int>(0x06063608) - 1;
        }
    } else {
        G<byte>(0x06063601) = 0;
        G<int>(0x06063608) = 0;
    }
    if (G<int>(0x060a4cb8) < int(G<byte>(0x060a4cab).get())) {
        G<int>(0x060a4cb8) = G<int>(0x060a4cb8) + 1;
        return 0;
    }
    G<int>(0x060a4cb8) = 0;
    if (G<int>(0x060a4cb4) < int(G<ushort>(0x060a4cac).get())) {
        G<byte>(0x06063600) = byte(G<byte>(0x06063600) + 1);
        if (G<byte>(0x06063600) >= 3) {
            f_0603a766();
            G<byte>(0x06063600) = byte(G<byte>(0x06063600) - 1);
        }
    } else {
        G<byte>(0x06063600) = 0;
    }
    // 0x060a4cc4 is the scratch of both swaps and ends as the buffer just completed.
    G<uint>(0x060a4cc4) = G<uint>(0x060a4ce8).get();
    G<uint>(0x060a4ce8) = G<uint>(0x060a4c98).get();
    G<uint>(0x060a4c98) = G<uint>(0x060a4cc4).get();
    G<uint>(0x060a4cc4) = G<uint>(0x060a4cc0).get();
    G<uint>(0x060a4cc0) = G<uint>(0x060a4cbc).get();
    G<uint>(0x060a4cbc) = G<uint>(0x060a4cc4).get();
    *out = G<uint>(0x060a4cc4);
    f_0603a6c0();
    return f_0603a72c();
}

}  // namespace spe::game
