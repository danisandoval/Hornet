// 0x06004000-0x06004FFF.
#include "game/functions.h"

namespace spe::game {

// 0x06004670: fills the 12-byte descriptor table at 0x06063690 (14 entries: a data address, flags and four small
// fields; the table's users are the sprite/scroll loaders).
void f_06004670() {
    G<uint>(0x06063690) = 0x06042cee;
    G<ushort>(0x06063694) = 0x2080;
    G<byte>(0x06063696) = 1;
    G<byte>(0x06063697) = 2;
    G<byte>(0x06063699) = 1;
    G<ushort>(0x0606369a) = 0x7e;
    G<byte>(0x06063698) = 4;
    G<uint>(0x0606369c) = 0x06042cee;
    G<ushort>(0x060636a0) = 0x2080;
    G<byte>(0x060636a2) = 1;
    G<byte>(0x060636a3) = 2;
    G<byte>(0x060636a5) = 2;
    G<ushort>(0x060636a6) = 0x7c;
    G<byte>(0x060636a4) = 4;
    G<uint>(0x060636a8) = 0x06042d72;
    G<ushort>(0x060636ac) = 0x1080;
    G<byte>(0x060636ae) = 2;
    G<byte>(0x060636af) = 2;
    G<byte>(0x060636b1) = 3;
    G<ushort>(0x060636b2) = 0x74;
    G<byte>(0x060636b0) = 8;
    G<uint>(0x060636b4) = 0x06042d1a;
    G<ushort>(0x060636b8) = 0x1080;
    G<byte>(0x060636ba) = 2;
    G<byte>(0x060636bb) = 2;
    G<byte>(0x060636bd) = 3;
    G<ushort>(0x060636be) = 0x74;
    G<byte>(0x060636bc) = 8;
    G<uint>(0x060636c0) = 0x06042dca;
    G<ushort>(0x060636c4) = 0x1080;
    G<byte>(0x060636c6) = 2;
    G<byte>(0x060636c7) = 3;
    G<byte>(0x060636c9) = 2;
    G<ushort>(0x060636ca) = 0x78;
    G<byte>(0x060636c8) = 0xc;
    G<uint>(0x060636cc) = 0x06042cbc;
    G<ushort>(0x060636d0) = 0x1080;
    G<byte>(0x060636d2) = 1;
    G<byte>(0x060636d3) = 1;
    G<byte>(0x060636d5) = 2;
    G<ushort>(0x060636d6) = 0x7c;
    G<byte>(0x060636d4) = 2;
    G<uint>(0x060636d8) = 0x06042cd2;
    G<ushort>(0x060636dc) = 0x1080;
    G<byte>(0x060636de) = 1;
    G<byte>(0x060636df) = 1;
    G<byte>(0x060636e1) = 0;
    G<ushort>(0x060636e2) = 0;
    G<byte>(0x060636e0) = 2;
    G<uint>(0x060636e4) = 0x06042cd2;
    G<ushort>(0x060636e8) = 0x80;
    G<byte>(0x060636ea) = 1;
    G<byte>(0x060636eb) = 1;
    G<byte>(0x060636ed) = 0;
    G<ushort>(0x060636ee) = 0;
    G<byte>(0x060636ec) = 2;
    G<uint>(0x060636f0) = 0x06042e4e;
    G<ushort>(0x060636f4) = 0xd116;
    G<byte>(0x060636f6) = 2;
    G<byte>(0x060636f7) = 2;
    G<byte>(0x060636f9) = 0x20;
    G<ushort>(0x060636fa) = 0;
    G<byte>(0x060636f8) = 8;
    G<uint>(0x060636fc) = 0x06042cbc;
    G<ushort>(0x06063700) = 0x7080;
    G<byte>(0x06063702) = 1;
    G<byte>(0x06063703) = 1;
    G<byte>(0x06063705) = 1;
    G<ushort>(0x06063706) = 0x7e;
    G<byte>(0x06063704) = 2;
    G<uint>(0x06063708) = 0x0604304e;
    G<ushort>(0x0606370c) = 0xd116;
    G<byte>(0x0606370e) = 2;
    G<byte>(0x0606370f) = 2;
    G<byte>(0x06063711) = 0;
    G<ushort>(0x06063712) = 0;
    G<byte>(0x06063710) = 8;
    G<uint>(0x06063714) = 0x06042cbc;
    G<ushort>(0x06063718) = 0x80;
    G<byte>(0x0606371a) = 1;
    G<byte>(0x0606371b) = 1;
    G<byte>(0x0606371d) = 1;
    G<ushort>(0x0606371e) = 0x7e;
    G<byte>(0x0606371c) = 2;
    G<uint>(0x06063720) = 0x06059cc0;
    G<ushort>(0x06063724) = 0x1f7;
    G<byte>(0x06063726) = 1;
    G<byte>(0x06063727) = 2;
    G<byte>(0x06063729) = 0x20;
    G<ushort>(0x0606372a) = 0;
    G<byte>(0x06063728) = 4;
    G<uint>(0x0606372c) = 0x06059dc0;
    G<ushort>(0x06063730) = 0x91f7;
    G<byte>(0x06063732) = 1;
    G<byte>(0x06063733) = 2;
    G<byte>(0x06063735) = 0;
    G<ushort>(0x06063736) = 0;
    G<byte>(0x06063734) = 4;
}

// 0x06004a98: the video initialisation at boot. Clears VDP2 VRAM, sets the VDP2 library state (screen mode, vblank
// handlers 0x40 and 0x41, VDP1 mode), then configures the four scroll screens (NBG0 4, NBG1 8, NBG2 0x10, NBG3 0x20),
// the colour offset/shadow tables, loads the boot graphics (0x06003578, 0x06003a3c, 0x06004670, 0x0600a026) and
// unmasks the vblank interrupts.
void f_06004a98() {
    call(G<uint>(0x06000344), 0xffffffff, 0x83);  // BIOS SCU mask: mask vblank-in, vblank-out and SMPC
    for (std::uint32_t a = 0x25e00000; a < 0x25e00000 + 0x80000; a += 4) G<uint>(a) = 0;  // VDP2 VRAM
    f_06038300();
    f_06036f0c(0, 0, 1);
    f_06038a64(1);
    G<ushort>(0x06086028) = 0x8000;
    f_06036e90(0x25f00ffe, 1, 0x06086028);
    // Write 2 to SCU IST and poll bit 1: waits for the vblank-out interrupt status (interrupts are masked here; the
    // kit's SCU device just echoes the write), so the port waits for the vblank-out handler instead.
    G<uint>(0x25fe00a4) = 2;
    wait_vblank_out();
    call(G<uint>(0x06000300), 0x40, 0x06006f3c);
    call(G<uint>(0x06000300), 0x41, 0x06007268);
    f_0603950c(2, 2, 0x10, 5, 0x06063da8, 0);
    f_06038e54(1);

    // Scroll screen configuration records (0x4c bytes, cleared by 0x06037618): bytes 0..8 the flags, +12.. the
    // four map addresses.
    SatStack frame;
    Ptr<byte> cfg = frame.alloc<byte>(0x4c);
    Ptr<byte> cfg2 = frame.alloc<byte>(0x10);
    auto set_flags = [&]() {
        cfg[0] = 1;
        cfg[1] = 0;
        cfg[2] = 1;
        cfg[3] = 0;
        cfg[5] = 0;
        cfg[6] = 0;
        cfg[8] = 1;
    };
    auto set_maps = [&](std::uint32_t m0, std::uint32_t m1, std::uint32_t m2, std::uint32_t m3) {
        G<uint>(cfg.addr + 12) = m0;
        G<uint>(cfg.addr + 16) = m1;
        G<uint>(cfg.addr + 20) = m2;
        G<uint>(cfg.addr + 24) = m3;
    };

    // NBG0
    G<uint>(0x06061294) = 0x25e58000;
    G<uint>(0x060612ac) = 0x25e58000;
    f_06037618(cfg);
    set_flags();
    {
        const std::uint32_t base = G<uint>(0x060612ac);
        const std::uint32_t second = base + std::uint32_t(std::int32_t(G<short>(0x06004bc0)));
        set_maps(base, second, base, second);
    }
    f_06037660(4, cfg);
    G<ushort>(0x060a3db8) = 0xc024;
    f_0603850c(4);
    f_06038794(0x10000, 0x10000);
    f_06038520();

    // NBG1
    G<uint>(0x06061298) = 0x25e5c000;
    G<uint>(0x060612b0) = 0x25e5c000;
    f_06037618(cfg);
    set_flags();
    set_maps(G<uint>(0x060612b0), G<uint>(0x060612b0), G<uint>(0x060612b0), G<uint>(0x060612b0));
    f_06037660(8, cfg);
    G<ushort>(0x060a3dba) = 0xc044;
    f_0603850c(8);
    f_0603806c(Ptr<byte>(0x06087c84));
    f_06038520();
    f_0603850c(8);
    G<byte>(0x06087c84) = 0;
    G<byte>(0x06087c85) = 0;
    G<byte>(0x06087c86) = 0;
    G<byte>(0x06087c87) = 1;
    G<byte>(0x06087c88) = 0;
    G<uint>(0x06087c8c) = 0x25e5fe80;
    G<uint>(0x06087c90) = 0x25e5ff00;
    for (std::uint32_t i = 0; i < 0x100; i += 8) {
        G<uint>(0x06089494 + i) = 0;
        G<uint>(0x06089498 + i) = 0;
    }
    f_06038120(Ptr<byte>(0x06087c84));
    f_06038794(0x10000, 0x10000);
    f_06038520();

    // NBG2
    G<uint>(0x0606129c) = 0x060612c4;
    G<uint>(0x060612b4) = 0x25e5e000;
    f_06037618(cfg);
    set_flags();
    set_maps(G<uint>(0x060612b4), G<uint>(0x060612b4), G<uint>(0x060612b4), G<uint>(0x060612b4));
    f_06037660(0x10, cfg);
    G<ushort>(0x060a3dbc) = 0xc000;

    // NBG3
    G<uint>(0x060612a0) = 0x25e7e000;
    G<uint>(0x060612b8) = 0x25e7e000;
    f_06037618(cfg);
    set_flags();
    set_maps(G<uint>(0x060612b8), G<uint>(0x060612b8), G<uint>(0x060612b8), G<uint>(0x060612b8));
    f_06037660(0x20, cfg);
    G<ushort>(0x060a3dbe) = 0xc060;

    // The VRAM cycle/colour record (0x10 bytes).
    f_060370c0(cfg2);
    cfg2[8] = 1;
    cfg2[9] = 1;
    cfg2[10] = 0;
    cfg2[11] = 0;
    cfg2[12] = 0;
    cfg2[13] = 0;
    f_060370e4(cfg2);
    f_06038044(0x06059f20);
    f_060148fc();
    f_060149e0();
    call(G<uint>(0x06000344), 0xffffff7c, 0);  // BIOS SCU mask: unmask vblank-in, vblank-out and SMPC
    f_06026ce0();
    call(G<uint>(0x06000344), 0xffffffff, 0x83);
    f_06012e62();
    f_06003578();
    f_06003a3c();
    f_06004670();
    f_0600a026();
    G<ushort>(0x060a3da8) = 0xf;
    G<ushort>(0x060635ac) = 1;
    call(G<uint>(0x06000344), 0xffffff7c, 0);
    f_06026ce0();
}

// 0x06004f14: registers one graphics table entry. Bit 4 of `flags` first copies the table at `table` (width, height,
// data: (w*h+2)*2 bytes) to the work area 0x060f0000 (pointer 0x06063d90); then the entry's VRAM character number
// (bank A0 at 0x25e00000 from number 0x80 when flags & 3 is 0, else the 0x25e20000 bank from 1) is recorded in the
// list at 0x06063750 (8 bytes an entry: table pointer, character number). `src` 0 repeats the previous character
// number; otherwise `count` * 32 bytes of character data are copied from `src` (0x06028654 when flags & 8: a
// compressed source).
void f_06004f14(Ptr<short> table, uint flags, int src, int count) {
    const std::uint32_t entry = G<uint>(0x06059f10);
    const std::uint32_t list = 0x06063750 + entry * 8;
    const std::uint32_t saved = G<uint>(0x06063d90);
    if ((flags & 4) != 0) {
        const std::uint32_t size = (std::uint32_t(G<ushort>(table.addr + 2)) * std::uint32_t(G<ushort>(table.addr)) + 2) * 2 & 0xffff;
        f_0602761e(int(saved), int(table.addr), int(size));
        G<uint>(0x06063d90) = saved + size;
        G<uint>(0x06063d94) += size;
        table = Ptr<short>(saved);
    }
    if (src == 0) {
        G<uint>(list + 4) = G<uint>(0x06063750 + (entry - 1) * 8 + 4);
    } else if ((flags & 3) == 0) {
        const std::uint32_t chr = G<uint>(0x06059f18);
        G<uint>(list + 4) = chr;
        // 32 bytes a character (0x06004fa4: shll2, shll2, shll before adding the bank base).
        if ((flags & 8) == 0) f_0602761e(int(0x25e00000 + chr * 32), src, count << 5);
        else f_06028654(Ptr<byte>(std::uint32_t(src)), Ptr<byte>(0x25e00000 + chr * 32));
        G<uint>(0x06059f18) = chr + std::uint32_t(count);
    } else {
        const std::uint32_t chr = G<uint>(0x06059f1c);
        G<uint>(list + 4) = chr;
        if ((flags & 8) == 0) f_0602761e(int(0x25e20000 + chr * 32), src, count << 5);
        else f_06028654(Ptr<byte>(std::uint32_t(src)), Ptr<byte>(0x25e20000 + chr * 32));
        G<uint>(0x06059f1c) = chr + std::uint32_t(count);
    }
    G<uint>(list) = table.addr;
    G<uint>(0x06059f10) = entry + 1;
}

// 0x0600508a: registers a table entry without character data: bit 4 of `flags` copies the table to the work area as
// 0x06004f14 does; the entry (table pointer, `value`) is added to the list at 0x06063750.
void f_0600508a(Ptr<ushort> table, undefined4 value, uint flags) {
    const std::uint32_t saved = G<uint>(0x06063d90);
    if ((flags & 4) != 0) {
        const std::uint32_t size = (std::uint32_t(G<ushort>(table.addr + 2)) * std::uint32_t(G<ushort>(table.addr)) + 2) * 2 & 0xffff;
        f_0602761e(int(saved), int(table.addr), int(size));
        G<uint>(0x06063d90) = saved + size;
        G<uint>(0x06063d94) += size;
        table = Ptr<ushort>(saved);
    }
    const std::uint32_t entry = G<uint>(0x06059f10);
    G<uint>(0x06063754 + entry * 8) = value;
    G<uint>(0x06063750 + entry * 8) = table.addr;
    G<uint>(0x06059f10) = entry + 1;
}

}  // namespace spe::game
