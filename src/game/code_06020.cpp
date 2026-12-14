// 0x06020000-0x06020FFF.
#include "game/functions.h"
#include "game/rate.h"

namespace spe::game {

namespace {

// The ending's text slots: 16 records of 0x44 bytes at 0x0608782c (the SH-2's signed 16-bit offset): +0 type (the
// handler table 0x0605f5a8, 1-based), +0x40 parameter.
std::uint32_t slot(std::uint32_t i) { return 0x0608782c + std::uint32_t(std::int16_t((i & 0xff) * 0x44)); }

}  // namespace

// 0x060200a4: the ending's text set-up: colours 0x0604896c to colour RAM 0x6c0 and 0x0604bc14 to 0x60 (0x20 bytes
// each); four pictures unpacked (0x0600511e: 0x17700 to VRAM 0x25e33ad8, 0x18b40 to 0x25e33764, 0x1d2a0 to
// 0x0605e164, 0x18f20 to 0x25e3398c); the record 0x06063ca0 at 0xa02 of map 12 (bank +0x6000); screens 0x20 and 8 at
// (0, 0); the text slots cleared (0x06020dd0); 0x0608780a, 0x06087808, 0x06087806 = 0 (halfwords), 0x06087814 = 0;
// the music 0xab1128ff; the code entry 0x06087826 = 0, 0x06087824 = 0 and the letter 0x06087825 = 15.
void f_060200a4() {
    f_0602761e(0x25f006c0, 0x0604896c, 0x20);
    f_0602761e(0x25f00060, 0x0604bc14, 0x20);
    f_0600511e(0x25e33ad8, 0x17700, 0, 8);
    f_0600511e(0x25e33764, 0x18b40, 0, 8);
    f_0600511e(0x0605e164, 0x1d2a0, 0, 8);
    f_0600511e(0x25e3398c, 0x18f20, 0, 8);
    f_06028400(12, Ptr<short>(G<uint>(0x06063ca0)), 0xa02, int(G<uint>(0x06063ca4).get() + 0x6000));
    f_06014884(0x20, 0, 0);
    f_06014884(8, 0, 0);
    f_06020dd0();
    G<ushort>(0x0608780a) = 0;
    G<ushort>(0x06087808) = 0;
    G<uint>(0x06087814) = 0;
    G<ushort>(0x06087806) = 0;
    f_0601d5f4(0, 0xab1128ff);
    G<byte>(0x06087826) = 0;
    G<byte>(0x06087824) = 0;
    G<byte>(0x06087825) = 15;
}

// 0x060201b8: the ending's text script and code entry (scene 0x17). Start (0x800 of the pad edges 0x06063d9a) sets
// 0x0608780a. While the script position 0x06087806 is at most 20 and its wait 0x06087808 is 0, entries (6 bytes at
// 0x0605f4a8: type, wait, parameter halfwords) start in free slots (0x06020e3c(0); slot 15 stops) until one has a
// wait. The wait counts down; the slots run (0x06020d46). Then (0x06020284, no Ghidra function, reached by a branch)
// the code entry: right / left (0x8000 / 0x4000) move the letter 0x06087825 within 0..25, C (0x200) on the letter of
// the code 0x0605f526 (4 bytes, copied to the stack) at 0x06087826 steps it; at 4 0x06087824 = 1. Returns the step.
int f_060201b8() {
    if ((G<ushort>(0x06063d9a).get() & 0x800) != 0) G<ushort>(0x0608780a) = 1;
    if (G<ushort>(0x06087806).get() <= 20 && G<ushort>(0x06087808).get() == 0) {
        for (;;) {
            const std::uint32_t s = f_06020e3c(0);
            if (s == 15) break;
            const std::uint32_t e = 0x0605f4a8 + std::uint32_t(G<ushort>(0x06087806).get()) * 6;
            G<byte>(slot(s)) = byte(G<ushort>(e).get());
            G<byte>(slot(s) + 0x40) = byte(G<ushort>(e + 4).get());
            G<ushort>(0x06087808) = G<ushort>(e + 2).get();
            G<ushort>(0x06087806) = ushort(G<ushort>(0x06087806).get() + 1);
            if (G<ushort>(0x06087808).get() != 0) break;
        }
    }
    G<ushort>(0x06087808) = ushort(G<ushort>(0x06087808).get() - 1);
    f_06020d46();
    // 0x06020284.
    const ushort edge = G<ushort>(0x06063d9a);
    if ((edge & 0x8000) != 0) {
        G<byte>(0x06087825) = byte(G<byte>(0x06087825).get() + 1);
        if (std::int8_t(G<byte>(0x06087825).get()) >= 25) G<byte>(0x06087825) = 25;
    }
    if ((edge & 0x4000) != 0) {
        G<byte>(0x06087825) = byte(G<byte>(0x06087825).get() - 1);
        if (std::int8_t(G<byte>(0x06087825).get()) <= 0) G<byte>(0x06087825) = 0;
    }
    if ((edge & 0x200) != 0) {
        const int at = std::int8_t(G<byte>(0x06087826).get());
        if (int(std::int8_t(G<byte>(0x06087825).get())) == int(G<byte>(0x0605f526 + std::uint32_t(at)).get()))
            G<byte>(0x06087826) = byte(G<byte>(0x06087826).get() + 1);
    }
    if (std::int8_t(G<byte>(0x06087826).get()) == 4) G<byte>(0x06087824) = 1;
    return std::int8_t(G<byte>(0x06087826).get());
}

// 0x06020330: text slot type 1: with 0x0608780a set the text group of the slot's parameter (0x06020366); the slot is
// freed.
void f_06020330(byte index) {
    if (G<ushort>(0x0608780a).get() != 0) f_06020366(G<byte>(slot(index) + 0x40));
    f_06020dee(index);
}

// 0x06020366: text group `n`: its entry list (pointer n of 0x0605f458, 3 bytes an entry: column, row, text, 0xff
// ends) writes the first text from the pointer table 0x0605f478 (a count halfword, then the characters from +4), the
// others from the 42-byte records at 0x0604bd72 (0x06020414).
undefined4 f_06020366(uint n) {
    std::uint32_t e = G<uint>(0x0605f458 + (n & 0xff) * 4);
    const std::uint32_t text = G<uint>(0x0605f478 + std::uint32_t(G<byte>(e + 2).get()) * 4);
    f_06020414(char(G<ushort>(text).get()), G<byte>(e).get(), G<byte>(e + 1).get(), int(text + 4));
    for (e += 3; G<byte>(e).get() != 0xff; e += 3) {
        const std::uint32_t rec = 0x0604bd72 + std::uint32_t(std::uint16_t(G<byte>(e + 2).get() * 21)) * 2;
        f_06020414(char(G<ushort>(rec).get()), G<byte>(e).get(), G<byte>(e + 1).get(), int(rec + 4));
    }
    return 0;
}

// 0x06020414: writes `count` characters (the low bytes of the halfwords at `text`) to map 8 from column `x`, row `y`:
// each as the two-cell record 0x0605f44e with the cells (c - 0x40) * 2 and + 1 (0 and 0 for a space), style 0x3c79.
void f_06020414(char count, uint x, uint y, int text) {
    const std::uint32_t row = (y & 0xffff) << 6;
    for (std::uint32_t i = 0; std::int8_t(i) < std::int8_t(count); ++i, ++x) {
        const std::uint32_t c = G<ushort>(std::uint32_t(text) + i * 2).get() & 0xff;
        if (c == 0x20) {
            G<ushort>(0x0605f452) = 0;
            G<ushort>(0x0605f454) = 0;
        } else {
            const std::uint32_t cell = (c - 0x40) * 2;
            G<ushort>(0x0605f452) = ushort(cell);
            G<ushort>(0x0605f454) = ushort(cell + 1);
        }
        f_06028400(8, Ptr<short>(0x0605f44e), int(((x & 0xffff) + row) * 2), 0x3c79);
    }
}

// 0x060204b4: text slot type 3: 0x06028560, 0x060032d4; the slot is freed.
void f_060204b4(undefined1 index) {
    f_06028560();
    f_060032d4();
    f_06020dee(byte(index));
}

// 0x060204ce: text slot type 4 (no Ghidra function): screen 0x20 scrolls down, y 0x06087814 += 0x180000
// (0x06014884); past 0x980000 the slot is freed and the screen stays at 0x980000.
void f_060204ce(uint index) {
    G<int>(0x06087814) = G<int>(0x06087814).get() + 0x180000;
    f_06014884(0x20, 0, G<uint>(0x06087814));
    if (G<int>(0x06087814).get() > 0x980000) {
        f_06020dee(ushort(index & 0xff));
        f_06014884(0x20, 0, 0x980000);
    }
}

// 0x06020510: text slot type 9 (no Ghidra function): nothing (an rts).
void f_06020510(uint) {}

// 0x0602052c: text slot type 2, the staff picture: the ending state 0x06087804 = 3 (halfword), 0x06028560,
// 0x060032d4, maps 12 and 4 on; colours (0x20 bytes) 0x0604898c to colour RAM 0x6e0, 0x060489ac to 0x300, 0x060489cc
// to 0x400 and 0x60; the records 0x06063ca8 (map 0, bank +0x8000), 0x06063cb0 (map 4 at 0x294) and 0x06063ca0 (map 12
// at 0x82, bank +0x6000); screens 0x20, 8 and 4 at (0, 0); priorities 0x100 -> 0, 4 -> 4, 8 -> 5, 0x10 -> 6, 0x20 ->
// 7; 0x06059f6f = 1; the slot freed; the zoom 0x06087818 / 0x0608781c / 0x06087820 = 4.0 and the picture's offset
// 0x06087810 / 0x06087814 from 0x06027552(0xb00000, 3.0) and (0x700000, 3.0) over 4.0 (0x0602755c); screen 8 zoomed
// (0x06038794) and moved by them (0x06038642).
void f_0602052c(undefined1 index) {
    G<ushort>(0x06087804) = 3;
    f_06028560();
    f_060032d4();
    f_0602853e(12);
    f_0602853e(4);
    f_0602761e(0x25f006e0, 0x0604898c, 0x20);
    f_0602761e(0x25f00300, 0x060489ac, 0x20);
    f_0602761e(0x25f00400, 0x060489cc, 0x20);
    f_0602761e(0x25f00060, 0x060489cc, 0x20);
    f_06028400(0, Ptr<short>(G<uint>(0x06063ca8)), 0, int(G<uint>(0x06063cac).get() + 0x8000));
    f_06028400(4, Ptr<short>(G<uint>(0x06063cb0)), 0x294, int(G<uint>(0x06063cb4).get()));
    f_06028400(12, Ptr<short>(G<uint>(0x06063ca0)), 0x82, int(G<uint>(0x06063ca4).get() + 0x6000));
    f_06014884(0x20, 0, 0);
    f_06014884(8, 0, 0);
    f_06014884(4, 0, 0);
    f_06038bd4(0x100, 0);
    f_06038bd4(4, 4);
    f_06038bd4(8, 5);
    f_06038bd4(0x10, 6);
    f_06038bd4(0x20, 7);
    G<byte>(0x06059f6f) = 1;
    f_06020dee(byte(index));
    G<uint>(0x06087820) = 0x40000;
    G<uint>(0x06087818) = 0x40000;
    G<uint>(0x0608781c) = 0x40000;
    G<int>(0x06087810) = f_0602755c(int(f_06027552(0xb00000, 0x30000)), G<int>(0x06087820));
    G<int>(0x06087814) = f_0602755c(int(f_06027552(0x700000, G<int>(0x06087820).get() - 0x10000)), G<int>(0x06087820));
    f_0603850c(8);
    f_06038794(G<uint>(0x06087818), G<uint>(0x0608781c));
    f_06038642(G<int>(0x06087810), G<int>(0x06087814), 0);
    f_06038520();
}

// 0x0602070c: text slot type 7, the staff picture zooming out: screen 8's zoom 0x06087818 / 0x0608781c and the scale
// 0x06087820 drop by 0.5 a frame; above 1.0 the picture's offset follows (as 0x0602052c, moved by the difference,
// 0x06038642), at 1.0 or below screen 8 goes to (0, 0) and the offset 0x06087810 = 0. At zoom 1.0 or below the slot
// is freed.
void f_0602070c(undefined1 index) {
    f_0603850c(8);
    G<int>(0x06087818) = G<int>(0x06087818).get() - 0x8000;
    G<int>(0x0608781c) = G<int>(0x0608781c).get() - 0x8000;
    f_06038794(G<uint>(0x06087818), G<uint>(0x0608781c));
    G<int>(0x06087820) = G<int>(0x06087820).get() - 0x8000;
    if (G<int>(0x06087820).get() > 0x10000) {
        const int s = G<int>(0x06087820);
        const int x = f_0602755c(int(f_06027552(0xb00000, s - 0x10000)), s);
        const int y = f_0602755c(int(f_06027552(0x700000, s - 0x10000)), s);
        const int dx = x - G<int>(0x06087810).get();
        const int dy = y - G<int>(0x06087814).get();
        G<int>(0x06087810) = x;
        G<int>(0x06087814) = y;
        f_06038642(dx, dy, 0);
    } else {
        f_06014884(8, 0, 0);
        G<uint>(0x06087810) = 0;
    }
    f_06038520();
    if (G<int>(0x06087818).get() <= 0x10000) f_06020dee(byte(index));
}

// 0x06020814: text slot type 6: 0x06028560, 0x060032d4; colours 0x060489cc to colour RAM 0x200; the record 0x06063cb0
// on map 0 at 0x294; two frames with the screen-effect requests 1 and 3 (0x0608780c, flag 0x4000000 of 0x0605b6d8);
// the records 0x06063ca0 (0x82, bank +0x6000), 0x0604bbcc (0x61a, 0x7c5a), 0x06063ab8 (0x898, +0x3000) and 0x06063ac8
// (0x8b0, +0x4000) on map 4; map 12 on; 0x06087828 = 0 (halfword); the slot freed.
void f_06020814(undefined1 index) {
    f_06028560();
    f_060032d4();
    f_0602761e(0x25f00200, 0x060489cc, 0x20);
    f_06028400(0, Ptr<short>(G<uint>(0x06063cb0)), 0x294, int(G<uint>(0x06063cb4).get()));
    G<uint>(0x0605b6d8) = G<uint>(0x0605b6d8).get() | 0x4000000;
    G<ushort>(0x0608780c) = 1;
    G<uint>(0x0605a00c) = 0;
    f_06026ce0();
    G<uint>(0x0605b6d8) = G<uint>(0x0605b6d8).get() | 0x4000000;
    G<ushort>(0x0608780c) = 3;
    G<uint>(0x0605a00c) = 0;
    f_06026ce0();
    f_06028400(4, Ptr<short>(G<uint>(0x06063ca0)), 0x82, int(G<uint>(0x06063ca4).get() + 0x6000));
    f_06028400(4, Ptr<short>(0x0604bbcc), 0x61a, 0x7c5a);
    f_06028400(4, Ptr<short>(G<uint>(0x06063ab8)), 0x898, int(G<uint>(0x06063abc).get() + 0x3000));
    f_06028400(4, Ptr<short>(G<uint>(0x06063ac8)), 0x8b0, int(G<uint>(0x06063acc).get() + 0x4000));
    f_0602853e(12);
    G<ushort>(0x06087828) = 0;
    f_06020dee(byte(index));
}

// 0x06020946: copies the 0x5c-byte table at 0x0605f52a to a local buffer, which 0x06028400 (mode 4) then writes for
// 0x1c entries, each to offset n * 0x80 and to (n * 0x40 + 0x2c) * 2.
void f_06020946() {
    SatStack frame;
    Ptr<byte> buf = frame.alloc<byte>(0x5c);
    f_06035228(0x5c, buf.addr, 0x0605f52a);
    for (std::uint32_t n = 0; n < 0x1c; ++n) {
        f_06028400(4, Ptr<short>(buf.addr), int(n << 7), 0);
        f_06028400(4, Ptr<short>(buf.addr), int((n * 0x40 + 0x2c) * 2), 0);
    }
}

// 0x060209ac: text slot type 8, the wave: once (0x0605f586) the music 0xab1129ff; the VDP2's line-scroll table
// address (0x25f800a4 = 0x12f2fc00) and 0x25f8009a = 0x200; the step 0x06087828 counts up and the 256 longwords at
// VRAM 0x25e5f800 take +-0x200000 (odd / even lines) times it; from step 10: with first place (0x06078637 clear),
// 0x0605ad04 = 4, the code entered (0x06087824) and the Saturn-mode game (0x06085ff4) (bit 0 of each) the records
// 0x06063cb8, 0x06063cc0, 0x06063cc8 on map 8 at 0x498, 0x69c and 0xb1e (bank +0x3000); 0x06020946; 0x0605f586 = 0;
// the slot freed.
void f_060209ac(undefined1 index) {
    if (G<byte>(0x0605f586).get() == 0) {
        f_0601d5f4(0, 0xab1129ff);
        G<byte>(0x0605f586) = 1;
    }
    G<uint>(0x25f800a4) = 0x12f2fc00;
    G<ushort>(0x25f8009a) = 0x200;
    G<ushort>(0x06087828) = ushort(G<ushort>(0x06087828).get() + 1);
    for (std::uint32_t i = 0; i < 0x100; ++i) {
        const std::uint32_t v = f_06035c2c(2, int(i)) == 0 ? 0xffe00000u : 0x200000u;
        G<uint>(0x25e5f800 + i * 4) = v * G<ushort>(0x06087828).get();
    }
    if (G<ushort>(0x06087828).get() < 10) return;
    const std::uint32_t cond = (G<int>(0x0605ad04).get() == 4 ? 1u : 0u) & (G<byte>(0x06078637).get() == 0 ? 1u : 0u) &
                               G<byte>(0x06087824).get() & G<byte>(0x06085ff4).get();
    if (cond != 0) {
        f_06028400(8, Ptr<short>(G<uint>(0x06063cb8)), 0x498, int(G<uint>(0x06063cbc).get() + 0x3000));
        f_06028400(8, Ptr<short>(G<uint>(0x06063cc0)), 0x69c, int(G<uint>(0x06063cc4).get() + 0x3000));
        f_06028400(8, Ptr<short>(G<uint>(0x06063cc8)), 0xb1e, int(G<uint>(0x06063ccc).get() + 0x3000));
    }
    f_06020946();
    G<byte>(0x0605f586) = 0;
    f_06020dee(byte(index));
}

// 0x06020b20: the line-scroll table off: 0x25f800a4 = 0x12f2fc00, 0x25f8009a = 0x200 and the 256 longwords at VRAM
// 0x25e5f800 cleared. Returns 0x3fc (r0 left by the loop).
int f_06020b20() {
    G<uint>(0x25f800a4) = 0x12f2fc00;
    G<ushort>(0x25f8009a) = 0x200;
    for (std::uint32_t i = 0; i < 0x100; ++i) G<uint>(0x25e5f800 + i * 4) = 0;
    return 0x3fc;
}

// 0x06020b58: text slot type 5, the ending's end: the goal bit of 0x0607ebf4, 0x06020b20, map 12 on, two frames with
// the screen-effect requests 2 and 4 (0x0608780c, flag 0x4000000 of 0x0605b6d8); 0x06059f6f = 3, 0x06085f8a = 1,
// 0x0607ebcc = 0; the slots cleared (0x06020dd0); the byte +0x10 of the VDP1 command table (*0x06063f5c) = 0 and two
// more frames.
void f_06020b58() {
    G<uint>(0x0607ebf4) = G<uint>(0x0607ebf4).get() | 1;
    f_06020b20();
    f_0602853e(12);
    G<uint>(0x0605b6d8) = G<uint>(0x0605b6d8).get() | 0x4000000;
    G<ushort>(0x0608780c) = 2;
    G<uint>(0x0605a00c) = 0;
    f_06026ce0();
    G<uint>(0x0605b6d8) = G<uint>(0x0605b6d8).get() | 0x4000000;
    G<ushort>(0x0608780c) = 4;
    G<uint>(0x0605a00c) = 0;
    f_06026ce0();
    G<byte>(0x06059f6f) = 3;
    G<byte>(0x06085f8a) = 1;
    G<uint>(0x0607ebcc) = 0;
    f_06020dd0();
    G<byte>(G<uint>(0x06063f5c).get() + 0x10) = 0;
    G<uint>(0x0605a00c) = 0;
    f_06026ce0();
    G<uint>(0x0605a00c) = 0;
    f_06026ce0();
}

// 0x06020bce: the ending's camera end: screen 8 at zoom 1.0 (0x06038794), the screen-effect request 2 (0x0608780c,
// flag 0x4000000 of 0x0605b6d8) and a frame waited.
void f_06020bce() {
    f_0603850c(8);
    f_06038794(0x10000, 0x10000);
    f_06038520();
    G<uint>(0x0605b6d8) = G<uint>(0x0605b6d8).get() | 0x4000000;
    G<ushort>(0x0608780c) = 2;
    G<uint>(0x0605a00c) = 0;
    f_06026ce0();
}

// 0x06020c3c: the pending screen-effect request at 0x0608780c: 1 and 2 load a 16-byte table (0x0605f588 / 0x0605f598)
// as the colour/priority words (0x06038044) with the NBG1 scroll control (0x060a3dba) 0xc060 / 0xc044, 3 fills the
// colour RAM (0x06020946), 4 starts palette fade slot 4 (0x0602853e). The request is cleared afterwards.
void f_06020c3c() {
    SatStack frame;
    Ptr<byte> buf = frame.alloc<byte>(0x20);
    f_06035228(0x10, buf.addr + 0x10, 0x0605f588);
    f_06035228(0x10, buf.addr, 0x0605f598);
    switch (G<ushort>(0x0608780c).get()) {
    case 1:
        G<ushort>(0x060a3dba) = 0xc060;
        G<ushort>(0x060a3da8) = 0xf;
        G<ushort>(0x060635ac) = 1;
        f_06038044(buf.addr + 0x10);
        break;
    case 2:
        G<ushort>(0x060a3dba) = 0xc044;
        G<ushort>(0x060a3da8) = 0xf;
        G<ushort>(0x060635ac) = 1;
        f_06038044(buf.addr);
        break;
    case 3:
        f_06020946();
        break;
    case 4:
        f_0602853e(4);
        break;
    default:
        break;
    }
    G<ushort>(0x0608780c) = 0;
}

// 0x06020cf4: an empty VDP1 frame: the command record 0x06087c6c (corner words +8..+0x16 = 300, +6 = 0x17, +4 = 0,
// +5 = 0x3a) written at the command pointer 0x060785fc (0x060280f8), the command count 0x0605a008 and the pointer
// (+0x20) advanced.
void f_06020cf4() {
    for (std::uint32_t o = 8; o <= 0x16; o += 2) G<ushort>(0x06087c6c + o) = 300;
    G<ushort>(0x06087c72) = 0x17;
    G<byte>(0x06087c70) = 0;
    G<byte>(0x06087c71) = 0x3a;
    f_060280f8(0x06087c6c, Ptr<undefined2>(G<uint>(0x060785fc).get()));
    G<uint>(0x0605a008) = G<uint>(0x0605a008).get() + 1;
    G<uint>(0x060785fc) = G<uint>(0x060785fc).get() + 0x20;
}

// 0x06020d46: runs the ending's text slots: each with a type calls that type's handler from the table 0x0605f5a8
// (copied to the stack by the SH-2) with its index.
void f_06020d46() {
    for (std::uint32_t i = 0; i < 16; ++i) {
        const std::uint32_t type = G<byte>(slot(i));
        if (type != 0) call(G<uint>(0x0605f5a8 + (type - 1) * 4), i);
    }
}

// 0x06020dd0: clears the 16 text slots (0x06020dee).
void f_06020dd0() {
    for (std::uint32_t i = 0; i < 16; ++i) f_06020dee(ushort(i));
}

// 0x06020dee: clears text slot `index`: bytes +0..+2, longwords +4..+0x38 and bytes +0x40 / +0x41.
void f_06020dee(ushort index) {
    const std::uint32_t r = slot(index);
    G<byte>(r + 2) = 0;
    G<byte>(r + 1) = 0;
    G<byte>(r) = 0;
    for (std::uint32_t o = 4; o <= 0x38; o += 4) G<uint>(r + o) = 0;
    G<byte>(r + 0x41) = 0;
    G<byte>(r + 0x40) = 0;
}

// 0x06020e3c: the first text slot whose type is `type` (16 when none).
byte f_06020e3c(char type) {
    std::uint32_t i = 0;
    for (; i < 16; ++i)
        if (G<byte>(slot(i)).get() == std::uint8_t(type)) break;
    return byte(i);
}

// 0x06020e74: the road screen's horizon (screen 4/8, the player 0x0607e944): a new 0x06089595 starts the 10-frame
// wobble 0x06089594, which counts down. When the player's surface flags +0x214 change (kept in 0x06089598; not in
// Saturn mode) the horizon map of screen 4 at 0x900 by flags & 0xcc: 0 the record 0x48, 0x44 the record 10 (11
// mirrored, 0x06078663), 0x88 11 (10 mirrored), 0xcc the record 0x60. In the bumper view (0x06063e20 = 1) the line
// scroll table of screen 8 (0x06087c84 +0x1810, 22 words each way) bends by the lateral speed +0x60 >> 14 (mirrored,
// zero inside +-0x1000) around the wobble offset 0x0604d3e0[wobble], loaded with 0x06038120.
void f_06020e74() {
    if (G<byte>(0x06089595).get() != 0) {
        G<byte>(0x06089594) = 10;
        G<byte>(0x06089595) = 0;
    }
    if (G<byte>(0x06089594).get() != 0 && rate::full())  // (ticks at 60, D0007)
        G<byte>(0x06089594) = byte(G<byte>(0x06089594).get() - 1);
    const std::uint32_t obj = G<uint>(0x0607e944);
    const bool mirrored = G<byte>(0x06078663).get() != 0;
    if (G<uint>(obj + 0x214).get() != G<uint>(0x06089598).get() && G<byte>(0x06083255).get() == 0) {
        std::uint32_t rec = 0;
        switch (G<uint>(obj + 0x214).get() & 0xcc) {
        case 0: rec = 0x48; break;
        case 0x44: rec = (mirrored ? 11 : 10) * 8; break;
        case 0x88: rec = (mirrored ? 10 : 11) * 8; break;
        case 0xcc: rec = 0x60; break;
        default: rec = 1; break;
        }
        if (rec != 1)
            f_06028400(4, Ptr<short>(G<uint>(0x06063750 + rec)), 0x900, int(G<uint>(0x06063754 + rec).get()));
    }
    G<uint>(0x06089598) = G<uint>(obj + 0x214).get();
    if (G<uint>(0x06063e20).get() != 1) return;
    int bend = G<int>(obj + 0x60).get() >> 14;
    const int base = G<int>(0x0604d3e0 + std::uint32_t(G<byte>(0x06089594).get()) * 4);
    if (mirrored) bend = -bend;
    if (bend < 0x1000 && bend > -0x1000) bend = 0;
    G<uint>(0x060894ec) = 0;
    int right = 0, left = 0;
    for (std::uint32_t i = 0; i < 22; ++i) {
        right += bend;
        left -= bend;
        G<int>(0x06089494 + (21 - i) * 4) = right + base;
        G<int>(0x060894ec + i * 4) = left + base;
    }
    f_0603850c(8);
    f_06038120(Ptr<byte>(0x06087c84));
    f_06038520();
}

}  // namespace spe::game
