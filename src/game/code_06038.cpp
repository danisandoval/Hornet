// 0x06038000-0x06038FFF (VDP2 library: register shadows, scroll positions, the vblank-in copy to the chip).
#include "game/functions.h"

namespace spe::game {

// 0x06038044: copies eight halfwords from `src` into the shadow words 0x060a3d98.. (the 8 bank/priority words).
void f_06038044(uint src) {
    for (uint i = 0; i < 8; ++i) G<ushort>(0x060a3d98 + 2 * i) = G<ushort>(src + 2 * i).get();
}

// 0x0603806c: clears the line/coefficient table record at `rec` (bytes +0..+4, words +8 and +12, the word table at
// +0x1810) and fills its 0x200 entries of 12 bytes from +0x10: word 0 cleared, word 1 the entry number as 16.16
// fixed point (the SH-2 converts it through the software double routines: (double)i * 65536.0 truncated), word 2
// 0x10000.
void f_0603806c(Ptr<byte> rec) {
    rec[2] = 0;
    rec[1] = 0;
    rec[0] = 0;
    rec[3] = 0;
    G<uint>(rec.addr + 8) = 0;
    G<uint>(rec.addr + 12) = 0;
    rec[4] = 0;
    for (uint i = 0; i < 0x200; ++i) {
        if (i < 0x40) G<uint>(rec.addr + 0x1810 + 4 * i) = 0;
        const int off = int(short(i * 12));
        const uint entry = rec.addr + 0x10 + uint(off);
        G<uint>(entry) = 0;
        SatStack frame;
        Ptr<uint> value = frame.alloc<uint>(2);
        Ptr<uint> product = frame.alloc<uint>(2);
        f_06035bc8(i, value);
        f_060359e4(product, value[0], value[1], 0x40f00000, 0);  // times 65536.0
        G<int>(entry + 4) = f_060357b8(product[0], product[1]);
        G<uint>(entry + 8) = 0x10000;
    }
}

// 0x06038120: loads a line/coefficient table record into the shadows when the selected screen is 4 or 8 (the
// normal scroll screens' line scroll): the enable bits (bytes +0..+4) into 0x060a3e22 (shifted up for screen 8),
// the table addresses (words +8 and +12) as VRAM word offsets into 0x060a3e28 / 0x060a3e2c and 0x060a3e24, and the
// tables themselves into the transfer lists at 0x060a2470 (line scroll) and 0x060a3c70 (vertical scroll), copied
// at the next vblank-in (state 2 of 0x060635ac).
void f_06038120(Ptr<byte> rec) {
    const int mode = G<int>(0x060635a8);
    if (mode != 4 && mode != 8) return;
    auto b = [&](uint i) { return uint(rec[i].get()); };
    G<ushort>(0x060a3e22) = (b(3) & 1) | ((b(2) & 1) << 1) | ((b(1) & 1) << 2) | ((b(0) & 1) << 3) | ((b(4) & 3) << 4);
    uint dest = 0x060a3e28;
    if (mode == 8) {
        G<ushort>(0x060a3e22) = G<ushort>(0x060a3e22).get() << 8;
        dest = 0x060a3e2c;
    }
    const uint w8 = G<uint>(rec.addr + 8), w12 = G<uint>(rec.addr + 12);
    G<uint>(0x060a3d70) = w8;
    G<uint>(0x060a3d74) = 0x060a2470;
    G<uint>(0x060a3d78) = w12;
    G<uint>(0x060a3d7c) = 0x060a3c70;
    G<uint>(dest) = (w8 >> 1) & 0x0007ffff;
    G<uint>(0x060a3e24) = (w12 >> 1) & 0x0007ffff;
    uint step = b(4) == 0;
    if (b(4) == 1) step = 2;
    if (b(4) == 2) step = 4;
    if (b(4) == 3) step = 8;
    G<ushort>(0x060635a0) = 0;
    uint i = 0;
    do {
        const uint base = rec.addr + uint(int(short(i * 12)));
        if (b(2) != 0) {
            const uint n = G<ushort>(0x060635a0);
            G<ushort>(0x060635a0) = n + 1;
            G<uint>(0x060a2470 + 4 * n) = G<uint>(base + 0x10).get();
        }
        if (b(1) != 0) {
            const uint n = G<ushort>(0x060635a0);
            G<ushort>(0x060635a0) = n + 1;
            G<uint>(0x060a2470 + 4 * n) = G<uint>(base + 0x14).get();
        }
        if (b(0) != 0) {
            const uint n = G<ushort>(0x060635a0);
            G<ushort>(0x060635a0) = n + 1;
            G<uint>(0x060a2470 + 4 * n) = G<uint>(base + 0x18).get();
        }
        i = (i + step) & 0xffff;
    } while (i < 0x200);
    G<ushort>(0x060635a2) = 0;
    for (uint k = 0; k < 0x40; ++k) {
        if (b(3) != 0) {
            const uint n = G<ushort>(0x060635a2);
            G<ushort>(0x060635a2) = n + 1;
            G<uint>(0x060a3c70 + 4 * n) = G<uint>(rec.addr + 0x1810 + 4 * k).get();
        }
    }
    G<ushort>(0x060635ac) = 2;
}

// 0x06038300: initialises the VDP2 library state: the vblank bookkeeping (0x06038f34), the VRAM/CRAM transfer
// state at 0x060a4c40.., the colour fade state (0x0603c104), and the register shadows at 0x060a3d84.. (TVMD
// 0x8000: display on, RAMCTL 0x2000, bank words 0xffff, everything else 0, scroll zoom 0x10000).
void f_06038300() {
    f_06038f34();
    G<uint>(0x060a4c60) = 0;
    G<uint>(0x060a4c64) = 0;
    G<uint>(0x060a4c68) = 0;
    G<uint>(0x060a4c6c) = 0;
    G<uint>(0x060a4c78) = 0;
    G<uint>(0x060a4c7c) = 0;
    G<ushort>(0x060a4c40) = 0;
    G<ushort>(0x060a4c42) = 0;
    G<ushort>(0x060a4c54) = 0;
    G<ushort>(0x060a4c56) = 0;
    G<uint>(0x060a4c44) = 0;
    G<uint>(0x060a4c48) = 0;
    G<uint>(0x060a4c4c) = 0;
    G<uint>(0x060a4c50) = 0;
    f_0603c104();
    G<uint>(0x060a3d84) = 0x25f80000;
    G<ushort>(0x060a3d88) = 0x8000;
    G<ushort>(0x060a3d8a) = 0;
    G<ushort>(0x060a3d8e) = 0;
    G<ushort>(0x060a3d94) = 0;
    G<ushort>(0x060a3d96) = 0x2000;
    for (uint i = 0; i < 8; ++i) G<ushort>(0x060a3d98 + 2 * i) = 0xffff;
    for (uint a = 0x060a3da8; a <= 0x060a3dc6; a += 2) G<ushort>(a) = 0;
    for (uint i = 0; i < 8; ++i) G<ushort>(0x060a3dc8 + 2 * i) = 0;
    for (uint i = 0; i < 16; ++i) G<ushort>(0x060a3dd8 + 2 * i) = 0;
    G<uint>(0x060a3df8) = 0;
    G<uint>(0x060a3dfc) = 0;
    G<uint>(0x060a3e00) = 0x10000;
    G<uint>(0x060a3e04) = 0x10000;
    G<uint>(0x060a3e08) = 0;
    G<uint>(0x060a3e0c) = 0;
    G<uint>(0x060a3e10) = 0x10000;
    G<uint>(0x060a3e14) = 0x10000;
    for (uint a = 0x060a3e18; a <= 0x060a3e22; a += 2) G<ushort>(a) = 0;
    G<uint>(0x060a3e24) = 0;
    G<uint>(0x060a3e28) = 0;
    G<uint>(0x060a3e2c) = 0;
    G<uint>(0x060a3e30) = 0;
    G<uint>(0x060a3e34) = 0;
    for (uint a = 0x060a3e38; a <= 0x060a3e42; a += 2) G<ushort>(a) = 0;
    G<uint>(0x060a3e44) = 0;
    for (uint a = 0x060a3e48; a <= 0x060a3e5e; a += 2) G<ushort>(a) = 0;
    G<uint>(0x060a3e60) = 0;
    G<uint>(0x060a3e64) = 0;
    if (G<ushort>(0x060635ac) == 0) G<ushort>(0x060635ac) = 1;
}

// 0x0603850c: starts a register change for the scroll screen mask r4 (4, 8, 0x10, 0x20 normal; 1, 2 rotation):
// the copy-to-chip state 0x060635ac drops from 1 to 0 so the vblank-in copy waits until 0x06038520.
void f_0603850c(uint screen) {
    if (G<ushort>(0x060635ac) == 1) G<ushort>(0x060635ac) = 0;
    G<uint>(0x060635a8) = screen;
}

// 0x06038520: ends a register change: the shadows are copied at the next vblank-in.
void f_06038520() {
    if (G<ushort>(0x060635ac) == 0) G<ushort>(0x060635ac) = 1;
}

// 0x0603853c: sets the scroll position (r4 x, r5 y, 16.16 fixed point; r6 the rotation screens' zoom flag) of the
// screen selected by 0x0603850c. The normal screens keep the integer part in the position shadows 0x060a3df8..
// and (NBG2 / NBG3) the halfword shadows 0x060a3e18..; the rotation screens go to 0x0603ddfc (left unported).
void f_0603853c(uint x, uint y, int flag) {
    uint u1 = G<uint>(0x060a3df8), u2 = G<uint>(0x060a3dfc), u3 = G<uint>(0x060a3e08), u4 = G<uint>(0x060a3e0c);
    const int mode = G<int>(0x060635a8);
    if (mode == 1) {
        if (G<uint>(0x060a4c44) == 0) {
            G<uint>(0x060a4c78) = 0;
        } else {
            G<int>(0x060a4c78) = flag;
            if (G<uint>(0x060a4c4c) != 0 && G<uint>(0x060a4c70) != 0) G<uint>(0x060a4c78) = 0;
        }
        G<uint>(0x060a3eac) = x;
        G<uint>(0x060a3eb0) = y;
        if (G<uint>(0x060a4c78) != 0) {
            f_0603ddfc(0, 0, 0);
            return;
        }
    } else if (mode == 2) {
        if (G<uint>(0x060a4c48) == 0) {
            G<uint>(0x060a4c7c) = 0;
        } else {
            G<int>(0x060a4c7c) = flag;
            if (G<uint>(0x060a4c50) != 0 && G<uint>(0x060a4c74) != 0) G<uint>(0x060a4c7c) = 0;
        }
        G<uint>(0x060a3f2c) = x;
        G<uint>(0x060a3f30) = y;
        if (G<uint>(0x060a4c7c) != 0) {
            f_0603ddfc(0, 0, 0);
            return;
        }
    } else {
        u1 = x;
        u2 = y;
        if (mode != 4) {
            u1 = G<uint>(0x060a3df8);
            u2 = G<uint>(0x060a3dfc);
            u3 = x;
            u4 = y;
            if (mode != 8) {
                uint off;
                if (mode == 0x10) {
                    off = 0x22;
                    G<ushort>(0x060a3e18) = x >> 16;
                } else {
                    if (mode != 0x20) return;
                    off = 0x26;
                    G<ushort>(0x060a3e1c) = x >> 16;
                }
                G<ushort>(0x060a3df8 + off) = y >> 16;
                u1 = G<uint>(0x060a3df8);
                u2 = G<uint>(0x060a3dfc);
                u3 = G<uint>(0x060a3e08);
                u4 = G<uint>(0x060a3e0c);
            }
        }
    }
    G<uint>(0x060a3e0c) = u4;
    G<uint>(0x060a3e08) = u3;
    G<uint>(0x060a3dfc) = u2;
    G<uint>(0x060a3df8) = u1;
}

// 0x06038642: moves the selected screen (0x060635a8) by (dx, dy): the rotation screens 1 / 2 add them to their
// position (0x060a3eac / 0x060a3eb0, 0x060a3f2c / 0x060a3f30) and the angle step `da` to 0x060a4c78 / 0x060a4c7c
// (cleared instead without 0x060a4c44 / 0x060a4c48 or with both 0x060a4c4c / 0x060a4c50 and 0x060a4c70 /
// 0x060a4c74 set), recomputed by 0x0603ddfc when it is not 0; NBG0 (4) and NBG1 (8) add them (16.16) to 0x060a3df8 /
// 0x060a3dfc and 0x060a3e08 / 0x060a3e0c; NBG2 (0x10) and NBG3 (0x20) their integer halves to the halfwords
// 0x060a3e18 / 0x060a3e1a and 0x060a3e1c / 0x060a3e1e.
int f_06038642(int dx, int dy, int da) {
    const int mode = G<int>(0x060635a8);
    const auto rotation = [&](std::uint32_t pos, std::uint32_t on, std::uint32_t a, std::uint32_t b,
                              std::uint32_t step) {
        G<int>(pos) = G<int>(pos).get() + dx;
        G<int>(pos + 4) = G<int>(pos + 4).get() + dy;
        if (G<uint>(on).get() != 0 && (G<uint>(a).get() == 0 || G<uint>(b).get() == 0))
            G<int>(step) = G<int>(step).get() + da;
        else
            G<uint>(step) = 0;
        if (G<uint>(step).get() != 0) f_0603ddfc(0, 0, 0);
    };
    if (mode == 1) {
        rotation(0x060a3eac, 0x060a4c44, 0x060a4c4c, 0x060a4c70, 0x060a4c78);
    } else if (mode == 2) {
        rotation(0x060a3f2c, 0x060a4c48, 0x060a4c50, 0x060a4c74, 0x060a4c7c);
    } else if (mode == 4) {
        G<int>(0x060a3df8) = G<int>(0x060a3df8).get() + dx;
        G<int>(0x060a3dfc) = G<int>(0x060a3dfc).get() + dy;
    } else if (mode == 8) {
        G<int>(0x060a3e08) = G<int>(0x060a3e08).get() + dx;
        G<int>(0x060a3e0c) = G<int>(0x060a3e0c).get() + dy;
    } else if (mode == 0x10 || mode == 0x20) {
        const std::uint32_t at = mode == 0x10 ? 0x060a3e18 : 0x060a3e1c;
        G<short>(at) = short(G<short>(at).get() + short(std::uint32_t(dx) >> 16));
        G<short>(at + 2) = short(G<short>(at + 2).get() + short(std::uint32_t(dy) >> 16));
    }
    return 0;
}

// 0x06038794: sets the scroll zoom (r4 x, r5 y, 16.16) of the selected screen. The normal screens clamp it to
// 0x4000..0xff0000 and turn it into a reduction ratio with the divide unit (0x0603c0a0), kept in 0x060a3e00 (NBG0
// as 4), 0x060a3e04 and 0x060a3e10 / 0x060a3e14 (as 8); the rotation screens' values go to 0x0603ddfc.
void f_06038794(uint x, uint y) {
    const int mode = G<int>(0x060635a8);
    if (mode == 4 || mode == 8) {
        auto clamp = [](uint v) {
            if (int(v) > 0xff0000) return uint(0xff0000);
            if (int(v) < 0x4000) return uint(0x4000);
            return v == 0 ? uint(0x10000) : v;
        };
        x = clamp(x);
        y = clamp(y);
    }
    if (mode == 1 || mode == 2 || mode == 4 || mode == 8) {
        x = f_0603c0a0(0x10000, x);
        y = f_0603c0a0(0x10000, y);
    }
    uint u1 = G<uint>(0x060a3e00), u2 = G<uint>(0x060a3e04);
    if (mode == 1) {
        G<uint>(0x060a3eb4) = x;
        G<uint>(0x060a3eb8) = y;
        if ((G<ushort>(0x060a3e3c).get() & 0xff) != 0) {
            f_0603ddfc(0, 0, 0);
            return;
        }
    } else if (mode == 2) {
        G<uint>(0x060a3f34) = x;
        G<uint>(0x060a3f38) = y;
        if ((G<ushort>(0x060a3e3c).get() & 0xff00) != 0) {
            f_0603ddfc(0, 0, 0);
            return;
        }
    } else {
        u1 = x;
        u2 = y;
        if (mode != 4) {
            u1 = G<uint>(0x060a3e00);
            u2 = G<uint>(0x060a3e04);
            if (mode == 8) {
                G<uint>(0x060a3e10) = x;
                G<uint>(0x060a3e14) = y;
            }
        }
    }
    G<uint>(0x060a3e04) = u2;
    G<uint>(0x060a3e00) = u1;
}

// 0x060388c0: copies the shadows to the chip: the pending colour RAM / VRAM transfers (0x060a4c40 / 0x060a4c42
// flags, destinations 0x060a4c44 / 0x060a4c48), the line colour / back screen table (0x060a4c5c) and the register
// blocks at 0x060a3d88.. to the VDP2 registers (base pointer 0x060a3d84).
void f_060388c0() {
    if (G<ushort>(0x060a4c40) != 0 && G<uint>(0x060a4c44) != 0) {
        f_06038a48(G<uint>(0x060a4c44), 0x060a3f68, G<uint>(0x060a4c38).get() << 1);
        G<ushort>(0x060a4c40) = 0;
    }
    if (G<ushort>(0x060a4c42) != 0 && G<uint>(0x060a4c48) != 0) {
        f_06038a48(G<uint>(0x060a4c48), 0x060a45d0, G<uint>(0x060a4c3c).get() << 1);
        G<ushort>(0x060a4c42) = 0;
    }
    const int lines = int(G<short>(0x060635b2));
    if (lines == 1) f_06038a48(G<uint>(0x060a4c5c), 0x060a3e68, 0x80);
    else if (lines == 2) f_06038a48(G<uint>(0x060a4c5c), 0x060a3e68, 0x100);
    const uint regs = G<uint>(0x060a3d84);
    f_06038a48(regs, 0x060a3d88, 0x28);
    f_06038a48(regs + 0x28, 0x060a3db0, 0x48);
    f_06038a48(regs + 0x70, 0x060a3df8, 0x40);
    f_06038a48(regs + 0xb0, 0x060a3e38, 0x10);
    f_06038a48(regs + 0xc0, 0x060a3e48, 0x20);
}

// 0x060389a6: the vblank-in helper: state 1 of 0x060635ac copies the shadows (0x060388c0); state 2 first copies
// the line scroll and vertical scroll tables (0x060a3d70..) too; the state returns to 0. Then the fade engine and
// the colour register blocks (0x06038ac8).
void f_060389a6() {
    const uint state = G<ushort>(0x060635ac);
    if (state == 1) {
        f_060388c0();
    } else {
        if (state != 2) {
            f_06038ac8();
            return;
        }
        f_06038a48(G<uint>(0x060a3d70), G<uint>(0x060a3d74), uint(G<ushort>(0x060635a0)) * 0xc);
        f_06038a48(G<uint>(0x060a3d78), G<uint>(0x060a3d7c), uint(G<ushort>(0x060635a2)) << 2);
        f_060388c0();
    }
    G<ushort>(0x060635ac) = 0;
    f_06038ac8();
}

// 0x06038a48: copies r6 / 2 halfwords from src to dest.
void f_06038a48(uint dest, uint src, uint bytes) {
    for (uint i = 0; i < bytes / 2; ++i) G<ushort>(dest + 2 * i) = G<ushort>(src + 2 * i).get();
}

// 0x06038a64: sets the colour mode field (bits 12-13) of the RAMCTL shadow 0x060a3d96 (0, 1 or 2) and requests a
// copy.
uint f_06038a64(uint mode) {
    auto ramctl = G<ushort>(0x060a3d96);
    if (mode == 0) {
        ramctl = ramctl.get() & 0xfff;
    } else if (mode == 1) {
        ramctl = (ramctl.get() & 0xfff) | 0x1000;
    } else if (mode == 2) {
        ramctl = (ramctl.get() & 0xfff) | 0x2000;
    } else {
        if (G<ushort>(0x060635ac) == 0) G<ushort>(0x060635ac) = 1;
        return mode;
    }
    mode = ramctl.get();
    if (G<ushort>(0x060635ac) == 0) G<ushort>(0x060635ac) = 1;
    return mode;
}

// 0x06038ac8: at every vblank-in: one step of the colour fade engine (0x0603c728), then each colour register block
// whose dirty bit (the top bits of 0x060a4d58) is set is copied to its VDP2 address (the pointers at 0x0606360c..)
// and the bit cleared.
void f_06038ac8() {
    f_0603c728();
    const struct {
        uint dirty;     // mask in the first byte of 0x060a4d58
        uint pointer;   // the pointer holding the VDP2 destination
        uint src;
        uint bytes;
        uint field;     // the field spec of the dirty bit for 0x06034f78
    } blocks[6] = {
        {0x80, 0x0606360c, 0x060a4d18, 0x10, 0x0001}, {0x40, 0x06063610, 0x060a4d28, 8, 0x0101},
        {0x20, 0x06063614, 0x060a4d30, 6, 0x0201},    {0x10, 0x06063618, 0x060a4d36, 8, 0x0301},
        {0x08, 0x0606361c, 0x060a4d3e, 8, 0x0401},    {0x04, 0x06063620, 0x060a4d46, 0x10, 0x0501},
    };
    for (const auto& blk : blocks) {
        if ((G<byte>(0x060a4d58).get() & blk.dirty) != 0) {
            f_06038a48(G<uint>(blk.pointer), blk.src, blk.bytes);
            f_06034f78(0, blk.field, 0x060a4d58);
        }
    }
}

// 0x06038bd4: sets a colour register block field from r5 (a byte) for each screen bit of r4: 0x100..0x8000 the
// halfwords 0x060a4d28..0x060a4d2e (low and high nibble of each byte pair), 4/2/8/0x80 the bytes of 0x060a4d30,
// 0x10/0x20 of 0x060a4d32, 1 the halfword 0x060a4d34. Each change sets its dirty bit (0x06034f78: field 0x0101 for
// the first group, 0x0201 for the others).
void f_06038bd4(uint screens, uint value) {
    value &= 0xff;
    auto touch = [](uint field) { f_06034f78(1, field, 0x060a4d58); };
    auto h = [](uint a) { return G<ushort>(a); };
    // The four halfwords 0x060a4d28..0x060a4d2e: screens 0x100/0x200, 0x400/0x800, 0x1000/0x2000, 0x4000/0x8000.
    for (uint i = 0; i < 4; ++i) {
        const uint lowbit = 0x100u << (2 * i), highbit = 0x200u << (2 * i);
        const uint a = 0x060a4d28 + 2 * i;
        if ((screens & lowbit) != 0) {
            touch(0x0101);
            h(a) = (h(a).get() & 0xfff0) | value;
        }
        if ((screens & highbit) != 0) {
            touch(0x0101);
            h(a) = (h(a).get() & 0xf0ff) | (value << 8);
        }
    }
    if ((screens & 4) != 0) {
        touch(0x0201);
        h(0x060a4d30) = (h(0x060a4d30).get() & 0xff00) | value;
    }
    if ((screens & 2) != 0) {
        touch(0x0201);
        h(0x060a4d30) = (h(0x060a4d30).get() & 0xff00) | value;
    }
    if ((screens & 8) != 0) {
        touch(0x0201);
        h(0x060a4d30) = (h(0x060a4d30).get() & 0xff) | (value << 8);
    }
    if ((screens & 0x80) != 0) {
        touch(0x0201);
        h(0x060a4d30) = (h(0x060a4d30).get() & 0xff) | (value << 8);
    }
    if ((screens & 0x10) != 0) {
        touch(0x0201);
        h(0x060a4d32) = (h(0x060a4d32).get() & 0xff00) | value;
    }
    if ((screens & 0x20) != 0) {
        touch(0x0201);
        h(0x060a4d32) = (h(0x060a4d32).get() & 0xff) | (value << 8);
    }
    if ((screens & 1) != 0) {
        touch(0x0201);
        h(0x060a4d34) = value;
    }
}

// 0x06038e54: sets the VDP1 frame change mode from r4: 0xffff / 0xfffe one-cycle / manual (state 2 / 3, FBCR
// 0x25d00002 with the change bits), otherwise bit 14 clear selects auto erase (0x060635b8), the low 15 bits the
// frame skip count (0x060635bc) and the state 0 (every frame) or 1.
void f_06038e54(uint mode) {
    mode &= 0xffff;
    auto state = G<ushort>(0x060635b4);
    auto fbcr = G<ushort>(0x25d00002);
    if (mode == 0xffff) {
        state = 2;
        G<uint>(0x060635b8) = 0;
        fbcr = G<ushort>(0x060a4c92).get() | 3;
        G<uint>(0x060635bc) = 0xffff;
    } else if (mode == 0xfffe) {
        state = 3;
        G<uint>(0x060635b8) = 0;
        fbcr = G<ushort>(0x060a4c92).get() | 3;
        G<uint>(0x060635bc) = 0xfffe;
    } else {
        G<uint>(0x060635b8) = (mode & 0x4000) == 0;
        G<uint>(0x060635bc) = mode & 0x7fff;
        if (G<uint>(0x060635bc) == 0) state = 0;
        else state = G<uint>(0x060635bc) != 1;
        if (state.get() == 0) fbcr = G<ushort>(0x060a4c92).get();
        else fbcr = G<ushort>(0x060a4c92).get() | 3;
    }
}

// 0x06038f34: resets the frame change state (0x060635b4..0x060635c8: state 0, auto erase 1, the rest 0).
void f_06038f34() {
    G<ushort>(0x060635b4) = 0;
    G<uint>(0x060635b8) = 1;
    G<uint>(0x060635bc) = 0;
    G<uint>(0x060635c0) = 0;
    G<uint>(0x060635c4) = 0;
    G<uint>(0x060635c8) = 0;
}

}  // namespace spe::game
