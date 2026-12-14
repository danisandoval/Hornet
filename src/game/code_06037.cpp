// 0x06037000-0x06037FFF (VDP2 library: scroll screen set-up).
#include "game/functions.h"

namespace spe::game {

// 0x060370c0: clears a RAM-set-up record (two words and seven bytes at +8..+14; 0x060370e4 reads it).
void f_060370c0(Ptr<byte> cfg) {
    G<uint>(cfg.addr) = 0;
    G<uint>(cfg.addr + 4) = 0;
    for (uint i = 8; i <= 14; ++i) cfg[i] = 0;
}

// 0x060370e4: VDP2 RAM set-up from a record: bytes +8 and +9 the colour RAM mode flags (bits 8 and 9 of the RAMCTL
// shadow 0x060a3d96), +10..+13 how the four VRAM banks are used (0 unused, 1 coefficient table, 4 second table...),
// +14 the CRAM coefficient use; words +0 and +4 the two table offsets (kept at 0x060a4c4c / 0x060a4c50). Sets the
// bank fields of RAMCTL, the coefficient table bank selectors 0x060a3e3e and the table addresses 0x060a4c44 and
// 0x060a4c48. The paths that depend on the bytes 0x060a4c58 / 0x060a4c59 (the SCL rotation-table sizing, 0x06034ffc)
// are ported as written; both bytes stay 0 in this game.
void f_060370e4(Ptr<byte> cfg) {
    auto ramctl = G<ushort>(0x060a3d96);
    auto sel = G<ushort>(0x060a3e3e);
    auto table0 = G<uint>(0x060a4c44);
    auto table1 = G<uint>(0x060a4c48);
    auto off0 = G<uint>(0x060a4c4c);
    auto off1 = G<uint>(0x060a4c50);
    table0 = 0;
    table1 = 0;
    off0 = G<uint>(cfg.addr).get();
    off1 = G<uint>(cfg.addr + 4).get();
    uint u4;
    if (cfg[8] == 1) u4 = (ramctl.get() & 0x7fff) | 0x100;
    else u4 = ramctl.get() & 0x7eff;
    if (cfg[9] == 1) ramctl = u4 | 0x200;
    else ramctl = u4 & 0xfdff;
    int used = 0;
    uint bank = 0;  // the bank the table lands in when it cannot be placed (bVar6 on the SH-2)
    const uint p10 = cfg[10], p11 = cfg[11], p12 = cfg[12], p13 = cfg[13], p14 = cfg[14];
    if (p10 < 4) {
        u4 = ramctl.get() & 0xfffc;
        ramctl = u4 | p10;
        if (p10 == 1) {
            bank = off0.get() == 0;
            if (!bank) ramctl = u4 | (p10 & 0xfffc);
            sel = sel.get() & 0xff00;
            table0 = 0x25e00000 + off0.get();
            used = 1;
        }
    } else if (p10 == 4) {
        sel = sel.get() & 0xff;
        table1 = 0x25e00000 + off1.get();
    }
    if (p11 < 4) {
        u4 = ramctl.get() & 0xfff3;
        const uint u1 = p11 << 2;
        ramctl = u4 | u1;
        if (p11 == 1) {
            if (used == 0) {
                if (off0.get() == 0) bank = 2;
                else ramctl = u4 | (u1 & 0xfff3);
                sel = (sel.get() & 0xff00) | 1;
                table0 = 0x25e20000 + off0.get();
                used = 1;
            } else {
                if (off1.get() != 0) ramctl = u4 | (u1 & 0xfff3);
                sel = (sel.get() & 0xff) | 0x100;
                table1 = 0x25e20000 + off1.get();
                used++;
            }
        }
    } else if (p11 == 4) {
        sel = (sel.get() & 0xff) | 0x100;
        table1 = 0x25e20000 + off1.get();
    }
    if (p12 < 4) {
        u4 = ramctl.get() & 0xffcf;
        const uint u1 = p12 << 4;
        ramctl = u4 | u1;
        if (p12 == 1) {
            if (used == 0) {
                if (off0.get() == 0) bank = 3;
                else ramctl = u4 | (u1 & 0xffcf);
                sel = (sel.get() & 0xff00) | 2;
                table0 = 0x25e40000 + off0.get();
                used = 1;
            } else {
                if (off1.get() != 0) ramctl = u4 | (u1 & 0xffcf);
                sel = (sel.get() & 0xff) | 0x200;
                used++;
                table1 = 0x25e40000 + off1.get();
            }
        }
    } else if (p12 == 4 && off1.get() != 0) {
        sel = (sel.get() & 0xff) | 0x200;
        table1 = 0x25e40000 + off1.get();
    }
    if (p13 < 4) {
        u4 = ramctl.get() & 0xff3f;
        const uint u1 = p13 << 6;
        ramctl = u4 | u1;
        if (p13 == 1) {
            if (used == 0) {
                if (off0.get() == 0) bank = 4;
                else ramctl = u4 | (u1 & 0xff3f);
                sel = (sel.get() & 0xff00) | 3;
                table0 = 0x25e60000 + off0.get();
            } else {
                if (off1.get() != 0) ramctl = u4 | (u1 & 0xff3f);
                sel = (sel.get() & 0xff) | 0x300;
                table1 = 0x25e60000 + off1.get();
            }
        }
    } else if (p13 == 4 && off1.get() != 0) {
        sel = (sel.get() & 0xff) | 0x300;
        table1 = 0x25e60000 + off1.get();
    }
    if (table1.get() != 0) return;
    if (p14 == 1 && table0.get() == 0 && f_0603c156() == 1) {
        ramctl = ramctl.get() | 0x8000;
        table0 = 0x25f00800;
    } else if (table0.get() == 0 || G<byte>(0x060a4c59) == 0) {
        if (table0.get() == 0) {
            if (off0.get() != 0 && G<byte>(0x060a4c58) != 0) {
                sel = sel.get() & 0xff00;
                sel = sel.get() | (f_06034ffc(0x20000, int(off0.get())) & 0xffff);
                table0 = 0x25e00000 + off0.get();
            }
            if (off1.get() != 0 && G<byte>(0x060a4c59) != 0) {
                sel = sel.get() & 0xff;
                const uint q = uint(f_06034ffc(0x20000, int(off1.get())));
                sel = sel.get() | ((q & 0xffff) << 8);
                table1 = 0x25e00000 + off1.get();
            }
        }
    } else {
        if (off1.get() == 0) off1 = off0.get() + 0x400;
        if (off0.get() == 0) off0 = 0xffffffff;
        table1 = off1.get() + table0.get();
        sel = (sel.get() & 0xff) | (sel.get() << 8);
        if (bank == 1) ramctl = ramctl.get() & 0xfffc;
        else if (bank == 2) ramctl = ramctl.get() & 0xfff3;
        else if (bank == 3) ramctl = ramctl.get() & 0xffcf;
        else if (bank == 4) ramctl = ramctl.get() & 0xff3f;
    }
}

// 0x06037618: clears a scroll screen record for 0x06037660 (bytes +0..+8, the halfword +10 and the sixteen map
// address words from +12).
void f_06037618(Ptr<byte> cfg) {
    for (uint i = 0; i <= 8; ++i) cfg[i] = 0;
    G<ushort>(cfg.addr + 10) = 0;
    for (uint i = 0; i < 16; ++i) G<uint>(cfg.addr + 12 + 4 * i) = 0;
}

// 0x06037660: configures the scroll screen `screen` (1 and 2 the rotation screens, 4, 8, 0x10, 0x20 the normal
// ones) from the record at `cfg`: bytes +0..+8 the display flags, character/pattern settings (+8 bit 0 the
// pattern name data size), the halfword +10 the pattern name control, and the map plane addresses from +12, which
// become plane offsets (address - 0x25e00000 divided by the plane size) in the map offset registers. Everything
// goes into the register shadows at 0x060a3d88.. (copied to VDP2 at vblank-in by 0x060389a6).
// The rotation screens need the bytes 0x060a4c58 / 0x060a4c59 to be 1 (never set in this game); when they are
// not, the SH-2 code runs on with a stale pointer in r4 and writes through it. That is not reproduced: the call then
// only sets the shadow fields above and stops.
void f_06037660(uint screen, Ptr<byte> cfg) {
    screen &= 0xffff;
    auto b = [&](uint i) { return uint(cfg[i].get()); };
    const uint h10 = G<ushort>(cfg.addr + 10);
    auto r = [](uint a) { return G<ushort>(a); };
    const uint pat = (b(8) & 1) << 14;
    uint reg = 0;      // the register the scroll mode bits are or-ed into (r4)
    uint table = 0;    // first map offset register table (r11)
    uint table2 = 0;   // second one (NBG0 with two RAM banks)
    uint count = 0;    // number of map offset words (r13)
    bool run = true;
    if (screen == 1) {
        r(0x060a3da8) = (r(0x060a3da8).get() & 0xffef) | ((b(0) & 1) << 4);
        r(0x060a3dc0) = (h10 & 0x3fff) | (b(2) << 15) | pat;
        r(0x060a3dc2) = (r(0x060a3dc2).get() & 0xf0ff) | ((b(3) & 3) << 8) | ((b(7) & 3) << 10);
        r(0x060a3db2) = (r(0x060a3db2).get() & 0x88ff) | ((b(1) & 1) << 8) | ((b(4) & 1) << 10) |
                        ((b(5) & 7) << 12) | ((b(6) & 1) << 9);
        count = 8;
        const bool a = G<byte>(0x060a4c58) == 1, c = G<byte>(0x060a4c59) == 1;
        if (a && c) {
            r(0x060a3dc6) = r(0x060a3dc6).get() & 0xfff0;
            reg = 0x060a3dc6;
            table = 0x060a3dd8;
            table2 = 0x060a3de8;
        } else if (a) {
            r(0x060a3dc6) = r(0x060a3dc6).get() & 0xfff0;
            reg = 0x060a3dc6;
            table = 0x060a3dd8;
        } else if (c) {
            r(0x060a3dc6) = r(0x060a3dc6).get() & 0xff0f;
            reg = 0x060a3dc6;
            table = 0x060a3de8;
        } else {
            run = false;
        }
    } else if (screen == 2) {
        if (G<byte>(0x060a4c58) == 1 && G<byte>(0x060a4c59) == 2) {
            r(0x060a3da8) = r(0x060a3da8).get() & 0xffdf;
            if (b(0) != 0) r(0x060a3da8) = r(0x060a3da8).get() | 0x20;
            r(0x060a3db8) = (h10 & 0x3fff) | (b(2) << 15) | pat;
            r(0x060a3dc2) = (r(0x060a3dc2).get() & 0xfffc) | (b(3) & 3);
            r(0x060a3db0) = (r(0x060a3db0).get() & 0xff8c) | (b(1) & 1) | ((b(5) & 7) << 4);
            count = 8;
            r(0x060a3dc6) = r(0x060a3dc6).get() & 0xff0f;
            reg = 0x060a3dc6;
            table = 0x060a3de8;
        } else {
            run = false;
        }
    } else {
        if (screen == 4) {
            r(0x060a3da8) = (r(0x060a3da8).get() & 0xfffe) | (b(0) & 1);
            r(0x060a3db8) = (h10 & 0x3fff) | (b(2) << 15) | pat;
            r(0x060a3dc2) = (r(0x060a3dc2).get() & 0xfffc) | (b(3) & 3);
            r(0x060a3db0) = (r(0x060a3db0).get() & 0xff80) | (b(1) & 1) | ((b(4) & 3) << 2) | ((b(5) & 7) << 4) |
                            ((b(6) & 1) << 1);
            r(0x060a3dc4) = r(0x060a3dc4).get() & 0xfff0;
            table = 0x060a3dc8;
        } else if (screen == 8) {
            r(0x060a3da8) = (r(0x060a3da8).get() & 0xfdfd) | 0x202;
            r(0x060a3dba) = (h10 & 0x3fff) | (b(2) << 15) | pat;
            r(0x060a3dc2) = (r(0x060a3dc2).get() & 0xfff3) | ((b(3) & 3) << 2);
            r(0x060a3db0) = (r(0x060a3db0).get() & 0xc0ff) | ((b(1) & 1) << 8) | ((b(4) & 3) << 10) |
                            ((b(5) & 3) << 12) | ((b(6) & 1) << 9);
            r(0x060a3dc4) = r(0x060a3dc4).get() & 0xff0f;
            table = 0x060a3dcc;
        } else if (screen == 0x10) {
            r(0x060a3da8) = (r(0x060a3da8).get() & 0xfffb) | ((b(0) & 1) << 2);
            r(0x060a3dbc) = (h10 & 0x3fff) | (b(2) << 15) | pat;
            r(0x060a3dc2) = (r(0x060a3dc2).get() & 0xffcf) | ((b(3) & 3) << 4);
            r(0x060a3db2) = (r(0x060a3db2).get() & 0xfffc) | (b(1) & 1) | ((b(5) & 1) << 1);
            r(0x060a3dc4) = r(0x060a3dc4).get() & 0xf0ff;
            table = 0x060a3dd0;
        } else if (screen == 0x20) {
            r(0x060a3da8) = (r(0x060a3da8).get() & 0xfff7) | ((b(0) & 1) << 3);
            r(0x060a3dbe) = (h10 & 0x3fff) | (b(2) << 15) | pat;
            r(0x060a3dc2) = (r(0x060a3dc2).get() & 0xff3f) | ((b(3) & 3) << 6);
            r(0x060a3db2) = (r(0x060a3db2).get() & 0xffcf) | ((b(1) & 1) << 4) | ((b(5) & 1) << 5);
            r(0x060a3dc4) = r(0x060a3dc4).get() & 0xfff;
            table = 0x060a3dd4;
        } else {
            run = false;
        }
        if (run) {
            reg = 0x060a3dc4;
            count = 2;
        }
    }
    if (run) {
        // The plane size the map addresses are divided by (the SH-2 keeps it in a local halfword); the bank
        // number of the first map when the character size byte is 1.
        uint divisor;
        uint value;
        const uint rebase = 0xda200000;  // -0x25e00000: offsets within VDP2 VRAM
        if (b(6) == 1) {
            divisor = ((G<uint>(cfg.addr + 12).get() + rebase) >> 17) & 7;
            value = divisor;
        } else {
            if (b(2) == 1) divisor = b(1) == 0 ? 0x2000 : 0x0800;
            else divisor = b(1) == 0 ? 0x4000 : 0x1000;
            value = (f_06035f44(divisor, G<uint>(cfg.addr + 12).get() + rebase) & 0x1c0) >> 6;
        }
        G<ushort>(reg) = G<ushort>(reg).get() | (f_06035280(value, b(8)) & 0xffff);
        for (uint i = 0; i < count; ++i) {
            const uint dst = table + 2 * i;
            const uint q0 = f_06035f44(divisor, G<uint>(cfg.addr + 12 + 8 * i).get() + rebase);
            G<ushort>(dst) = q0 & 0x3f;
            const uint q1 = f_06035f44(divisor, G<uint>(cfg.addr + 16 + 8 * i).get() + rebase);
            G<ushort>(dst) = G<ushort>(dst).get() | (((q1 & 0x3f) << 8) & 0x3f00);
        }
        if (table2 != 0) {
            G<ushort>(reg) = G<ushort>(reg).get() & 0xf;
            G<ushort>(reg) = G<ushort>(reg).get() | (G<ushort>(reg).get() << 4);
            for (uint i = 0; i < count; ++i) {
                const uint dst = table2 + 2 * i;
                const uint q0 = f_06035f44(divisor, G<uint>(cfg.addr + 12 + 8 * i).get() + rebase);
                G<ushort>(dst) = q0 & 0x3f;
                const uint q1 = f_06035f44(divisor, G<uint>(cfg.addr + 16 + 8 * i).get() + rebase);
                G<ushort>(dst) = G<ushort>(dst).get() | (((q1 & 0x3f) << 8) & 0x3f00);
            }
        }
    }
    if (G<ushort>(0x060635ac) == 0) G<ushort>(0x060635ac) = 1;
}

}  // namespace spe::game
