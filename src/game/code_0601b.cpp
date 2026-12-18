// 0x0601B000-0x0601BFFF.
#include "game/functions.h"
#include "game/rate.h"

namespace spe::game {

// 0x0601b074: 0x06039100(0, 0x30, 0x30, 0, 0x160, 0x100, 0x160, 0x100) for the title screen; returns its result.
undefined4 f_0601b074() { return f_06039100(0, 0x30, 0x30, 0, 0x160, 0x100, 0x160, 0x100); }

// 0x0601b09a: five rows of a best-times table from row `first` (0x0601bbcc, on screen from line 6): the table is
// the pointer at 0x0605dd6c [course * 6 + mode * 2 + the byte 0x0605d4f7].
void f_0601b09a(char param_1, char param_2, char param_3) {
    const std::uint32_t index = std::uint32_t(std::int32_t(param_1) * 6 + std::int32_t(param_2) * 2) +
                                G<byte>(0x0605d4f7).get();
    f_0601bbcc(int(G<uint>(0x0605dd6c + index * 4).get()), param_3, 6);
}

// 0x0601b0d8: blanks the five table rows (lines 6, 9, ... 18 of the text plane at the table offset 8 / 0xc of
// 0x060284ae): the place column (0x0604a490 at column 2), the time column of the next line (0x0604a4b8 at column 0x21)
// and the mark column (0x0604a4b8 at column 0x25, table offset 0xc).
void f_0601b0d8() {
    for (std::uint32_t k = 0, u = 0; k < 5; ++k, u += 3) {
        const int line = int((u + 6) * 0x40);
        f_060284ae(8, (line + 2) * 2, 0x60, P<char>(0x0604a490));
        f_060284ae(8, (int((u + 7) * 0x40) + 0x21) * 2, 0x60, P<char>(0x0604a4b8));
        f_060284ae(0xc, (line + 0x25) * 2, 0x60, P<char>(0x0604a4b8));
    }
}

// 0x0601b160: the ranking's screen (scene 0xa): the polygon list reset (0x06039250, 0x060393fc window 0x15f x 0xdf),
// 0x0605a008 = 0, the list's first word 0x8000, 0x06012e00, the course pictures' list copy (0x0602761e from 0x2a0000,
// 0x640 bytes, to the list + 8 x *0x06059ffc), the three course pictures' textures 0x101-0x103 (0x06007658 from
// 0x2a4b46, 0x2a5313, 0x2a5b86 at 0xb40 / 0x78, 0x7c, 0x80) and their copies 0x104-0x106 (0x06007540 at 0x84, 0x88,
// 0x8c), three times as the SH-2 does; then the display off (0x0605aaa0 = 0, flag 0x80000000), two frames, the
// colours (0x0602766c), the scroll set (0x0600511e), the background picture unpacked to 0x06094fa8 (0x06028654) and
// its map (0x06028400 table 4), screens 0x10 and 0x20 off (0x06014884), the priorities (0x06038bd4), table 0xc's
// clear, the display on (flag 0x40000000), the states 0x0608600c-e cleared and the CD play 0x06018ddc(4, 4, 0xf).
void f_0601b160() {
    G<uint>(0x0606a4f4) = 0;
    G<uint>(0x0606a4ec) = 0x20d8;
    f_06039250(Ptr<int>(0x06063f5c));
    f_060393fc(0, 0, 0, 0x15f, 0xdf);
    G<uint>(0x0605a008) = 0;
    G<ushort>(G<uint>(0x06063f5c).get()) = 0x8000;
    f_06012e00();
    f_0602761e(int(G<uint>(0x06063f5c).get() + G<uint>(0x06059ffc).get() * 8), 0x2a0000, 0x640);
    for (int k = 0; k < 3; ++k) {
        f_06007658(0x101, 0xb40, 0x78, 0x2a4b46);
        f_06007658(0x102, 0xb40, 0x7c, 0x2a5313);
        f_06007658(0x103, 0xb40, 0x80, 0x2a5b86);
        f_06007540(0x104, 0x101, 0x84);
        f_06007540(0x105, 0x102, 0x88);
        f_06007540(0x106, 0x103, 0x8c);
    }
    G<ushort>(0x0605aaa0) = 0;
    G<uint>(0x0605b6d8) |= 0x80000000;
    f_06026ce0();
    f_06026ce0();
    f_0602766c(0x25f00540, 0x0604842c, 0x40);
    f_0602766c(0x25f001a0, 0x060487ec, 0x20);
    f_0600511e(0x25e6f9c4, 0x17700, 0, 9);
    f_06028654(Ptr<byte>(0x25e75ddc), Ptr<byte>(0x06094fa8));
    f_06028400(4, Ptr<short>(0x06094fa8), 0, 0xb000);
    f_06014884(0x10, 0, 0);
    f_06014884(0x20, 0, 0);
    f_06038bd4(0x100, 7);
    f_06038bd4(4, 0);
    f_06038bd4(8, 1);
    f_06038bd4(0x10, 6);
    f_06038bd4(0x20, 5);
    f_06038bd4(1, 0);
    f_0602853e(0xc);
    f_06028560();
    G<uint>(0x0605b6d8) |= 0x40000000;
    G<byte>(0x0608600d) = 0;
    G<byte>(0x0608600c) = 0;
    G<byte>(0x0608600e) = 0;
    f_06018ddc(4, 4, 0xf);
}

// 0x0601b418: scene 0xb's frame: the state 0x0608600d's handler (table 0x0605deb4), the course pictures' sprite
// 0x06011af4(0x1000000, 0x1000000, 0x200000, 0x200000, 0x8000, 0x10000, 0x101), the drawing (0x060078dc) and the
// blink counter 0x0605d4f8 counted up; returns the end flag 0x0608600c (a signed byte).
int f_0601b418() {
    call(G<uint>(0x0605deb4 + std::uint32_t(G<byte>(0x0608600d).get()) * 4));
    f_06011af4(0x1000000, 0x1000000, 0x200000, 0x200000, short(-0x8000), 0x10000, 0x101);
    f_060078dc();
    G<ushort>(0x0605d4f8) = ushort(G<ushort>(0x0605d4f8).get() + 1);
    return G<sbyte>(0x0608600c).get();
}

// 0x0601b48c: ranking state 0, the course / mode page: its colours (0x0602761e), table 0xc cleared, the page's map
// (record 0x060638c8 on table 8 at offset 22, +0xc000); state 1 next.
void f_0601b48c() {
    f_0602761e(0x25f00020, 0x060485ec, 0x80);
    f_0602761e(0x25f00180, 0x060485cc, 0x20);
    f_06028560();
    f_0602853e(0xc);
    f_06028400(8, Ptr<short>(G<uint>(0x060638c8)), 22, int(G<uint>(0x060638cc).get()) + 0xc000);
    G<byte>(0x0608600d) = 1;
}

// 0x0601b4d6: ranking state 1, the course / mode choice. B (pad edge 0x100) ends the ranking (0x0608600c = 1, the CD
// seek 0x06018e70 as a tail call). Otherwise the rows are moved and drawn (0x0601b7f4, 0x0601b6dc); A, C or Start
// (0xe00) on the third row (EXIT, 0x0608600e = 2) ends it the same way, on the others goes to state 2.
int f_0601b4d6() {
    if ((G<ushort>(0x06063d9a).get() & 0x100) != 0) {
        G<byte>(0x0608600c) = 1;
        return int(f_06018e70());
    }
    f_0601b7f4();
    f_0601b6dc();
    if ((G<ushort>(0x06063d9a).get() & 0xe00) != 0) {
        if (G<sbyte>(0x0608600e).get() == 2) {
            G<byte>(0x0608600c) = 1;
            return int(f_06018e70());
        }
        G<byte>(0x0608600d) = 2;
    }
    return 0;  // r0: a leftover the caller does not read
}

// 0x0601b566 (no Ghidra function; table 0x0605deb4 [2]): ranking state 2, state 3 next.
void f_0601b566() { G<byte>(0x0608600d) = 3; }

// 0x0601b584: ranking state 3, the times page: its colours (0x0602761e, 0x0602766c), table 0xc cleared, the page's
// map (record 0x060638c8, as state 0), the table of the course 0x0605d4f4 and mode 0x0605d4f5 from row 0
// (0x0601ba50); the row 0x0605d4fa = 0 and state 4 next.
void f_0601b584() {
    f_0602761e(0x25f006c0, 0x0604866c, 0x60);
    f_0602761e(0x25f00720, 0x0604862c, 0x20);
    f_0602761e(0x25f00740, 0x060485ec, 0x20);
    f_0602766c(0x25f00000, 0x0604996c, 0x180);
    f_0602853e(0xc);
    f_06028560();
    f_06028400(8, Ptr<short>(G<uint>(0x060638c8)), 22, int(G<uint>(0x060638cc).get()) + 0xc000);
    f_0601ba50(G<sbyte>(0x0605d4f4).get(), G<sbyte>(0x0605d4f5).get(), 0);
    G<byte>(0x0605d4fa) = 0;
    G<byte>(0x0608600d) = 4;
}

// 0x0601b644: ranking state 4, the times page's input: any of B, A, C, Start (0xf00) goes back to state 0; else down
// (0x2000) or up (0x1000) moves the first row 0x0605d4fa by 5 (round 0, 5, 10, 15) and redraws (0x0601ba50, a tail
// call).
void f_0601b644() {
    const std::uint16_t edge = G<ushort>(0x06063d9a);
    if ((edge & 0xf00) != 0) {
        G<byte>(0x0608600d) = 0;
        return;
    }
    if ((edge & 0x2000) != 0) {
        G<sbyte>(0x0605d4fa) = sbyte(G<sbyte>(0x0605d4fa).get() + 5);
        if (G<sbyte>(0x0605d4fa).get() >= 20) G<sbyte>(0x0605d4fa) = 0;
    } else if ((edge & 0x1000) != 0) {
        G<sbyte>(0x0605d4fa) = sbyte(G<sbyte>(0x0605d4fa).get() - 5);
        if (G<sbyte>(0x0605d4fa).get() < 0) G<sbyte>(0x0605d4fa) = 15;
    } else {
        return;
    }
    f_0601ba50(G<sbyte>(0x0605d4f4).get(), G<sbyte>(0x0605d4f5).get(), G<sbyte>(0x0605d4fa).get());
}

// 0x0601b6dc: the course page's row cursor 0x0608600e (0 course, 1 mode, 2 EXIT): up (0x1000) and down (0x2000)
// move it round 0..2. Each row's label (records 0x06063750 + 8 x (0x36 + row), on table 8 at the cell column / line
// bytes 0x0605df20 / 0x0605df23 [row], which the SH-2 copies to its stack with 0x06035228) is drawn with bank 2, or
// on the cursor's row bank 1 while bit 2 of the counter 0x0605d4f8 is set.
void f_0601b6dc() {
    const std::uint16_t edge = G<ushort>(0x06063d9a);
    if ((edge & 0x1000) != 0) {
        G<sbyte>(0x0608600e) = sbyte(G<sbyte>(0x0608600e).get() - 1);
        if (G<sbyte>(0x0608600e).get() < 0) G<sbyte>(0x0608600e) = 2;
    } else if ((edge & 0x2000) != 0) {
        G<sbyte>(0x0608600e) = sbyte(G<sbyte>(0x0608600e).get() + 1);
        if (G<sbyte>(0x0608600e).get() >= 3) G<sbyte>(0x0608600e) = 0;
    }
    for (std::uint32_t i = 0; i < 3; ++i) {
        int bank = 2;
        if (std::uint32_t(G<sbyte>(0x0608600e).get()) == i && (G<ushort>(0x0605d4f8).get() & 4) != 0) bank = 1;
        const std::uint32_t rec = 0x06063750 + (i + 0x36) * 8;
        const int cell = (int(G<byte>(0x0605df23 + i).get()) * 0x40 + int(G<byte>(0x0605df20 + i).get())) * 2;
        f_06028400(8, Ptr<short>(G<uint>(rec)), cell, bank * 0x1000 + int(G<uint>(rec + 4).get()));
    }
}

// 0x0601b7f4: the course page's two choices. Left (0x4000) and right (0x8000) move the choice of the cursor's row
// (0x0605d4f4 + 0x0608600e: course, mode) round its count (bytes 0x0605df37 [row]; the SH-2 copies its constant
// tables to the stack: 0x0605df26 the two rows' lines, 0x0605df28 three picture x positions, 0x0605df34 three columns,
// 0x0605df37 the counts). Then the three course pictures (0x06011af4 at x[i], -0x2c0000, 0x2f0000 x 0x1c0000, sprite
// 0x100 + i + 1 when chosen, else + 4) and the course and mode labels (records 0x06063750 + 8 x (0x30 + i) and
// (0x33 + i), table 8, bank 4; the chosen one bank 3 unless it is the cursor's row with bit 3 of 0x0605d4f8 clear).
void f_0601b7f4() {
    const std::uint16_t edge = G<ushort>(0x06063d9a);
    const std::uint32_t row = std::uint32_t(G<sbyte>(0x0608600e).get());
    if ((edge & 0x4000) != 0) {
        G<sbyte>(0x0605d4f4 + row) = sbyte(G<sbyte>(0x0605d4f4 + row).get() - 1);
        if (G<sbyte>(0x0605d4f4 + row).get() < 0)
            G<sbyte>(0x0605d4f4 + row) = sbyte(G<sbyte>(0x0605df37 + row).get() - 1);
    } else if ((edge & 0x8000) != 0) {
        G<sbyte>(0x0605d4f4 + row) = sbyte(G<sbyte>(0x0605d4f4 + row).get() + 1);
        if (G<sbyte>(0x0605d4f4 + row).get() >= G<sbyte>(0x0605df37 + row).get()) G<sbyte>(0x0605d4f4 + row) = 0;
    }
    const bool blink_off = (G<ushort>(0x0605d4f8).get() & 8) != 0;
    for (std::uint32_t i = 0; i < 3; ++i) {
        const bool chosen = std::uint32_t(G<sbyte>(0x0605d4f4).get()) == i;
        f_06011af4(G<uint>(0x0605df28 + i * 4).get(), 0xffd40000, 0x2f0000, 0x1c0000, short(-0x8000), 0x10000,
                   ushort(i + (chosen ? 1 : 4) + 0x100));
        int bank = 4;
        if (chosen) bank = (!blink_off && G<sbyte>(0x0608600e).get() == 0) ? 4 : 3;
        const std::uint32_t rec = 0x06063750 + (i + 0x30) * 8;
        const int cell = (int(G<byte>(0x0605df34 + i).get()) + int(G<byte>(0x0605df26).get()) * 0x40) * 2;
        f_06028400(8, Ptr<short>(G<uint>(rec)), cell, bank * 0x1000 + int(G<uint>(rec + 4).get()));
    }
    for (std::uint32_t i = 0; i < 3; ++i) {
        int bank = 4;
        if (std::uint32_t(G<sbyte>(0x0605d4f5).get()) == i)
            bank = (!blink_off && G<sbyte>(0x0608600e).get() == 1) ? 4 : 3;
        const std::uint32_t rec = 0x06063750 + (i + 0x33) * 8;
        const int cell = (int(G<byte>(0x0605df34 + i).get()) + int(G<byte>(0x0605df27).get()) * 0x40) * 2;
        f_06028400(8, Ptr<short>(G<uint>(rec)), cell, bank * 0x1000 + int(G<uint>(rec + 4).get()));
    }
}

// 0x0601ba50: the times page of course `course`, mode `mode` from row `first`: the headings (records 0x06063900 and
// 0x06063908 at offsets 0x290 / 0x2ac, +0xa000; the course and mode labels 0x30 + course and 0x33 + mode at 0x390 /
// 0x3ac, +0x9000; table 0xc), five rows of the table 0x0605dd6c [course * 6 + mode * 2 + 0x0605d4f7] from line 10
// (0x0601bbcc), the fastest-lap heading (record 0x06063928 at 0xc86, +0x6000), a blank (the 4 bytes of 0x0605df3a,
// copied to the stack) then the lap record's name (0x0605de24 [course * 2 + 0x0605d4f7], when not empty) at 0xca4
// and its time (0x06005dd4 of its +4) at 0xcb2.
void f_0601ba50(char param_1, char param_2, char param_3) {
    SatStack frame;
    const auto blank = frame.alloc<undefined4>(1);
    f_06035228(4, blank.addr, 0x0605df3a);
    const std::int32_t course = param_1, mode = param_2;
    auto text = [](std::uint32_t rec, int offset, int bank) {
        f_06028400(0xc, Ptr<short>(G<uint>(rec)), offset, bank + int(G<uint>(rec + 4).get()));
    };
    text(0x06063750 + 0x1b0, 0x290, 0xa000);
    text(0x06063750 + 0x1b8, 0x2ac, 0xa000);
    text(0x06063750 + std::uint32_t(course + 0x30) * 8, 0x390, 0x9000);
    text(0x06063750 + std::uint32_t(mode + 0x33) * 8, 0x3ac, 0x9000);
    const std::uint32_t index = std::uint32_t(course * 6 + mode * 2) + G<byte>(0x0605d4f7).get();
    f_0601bbcc(int(G<uint>(0x0605dd6c + index * 4).get()), param_3, 10);
    text(0x06063750 + 0x1d8, 0xc86, 0x6000);
    const std::uint32_t lap = G<uint>(0x0605de24 + (std::uint32_t(course * 2) + G<byte>(0x0605d4f7).get()) * 4);
    f_060284ae(8, 0xca4, 0x60, P<char>(blank.addr));
    if (G<byte>(lap).get() != 0) f_060284ae(8, 0xca4, 0x60, P<char>(lap));
    f_060284ae(8, 0xcb2, 0x78, P<char>(f_06005dd4(G<uint>(lap + 4).get()).addr));
}

// 0x0601bbcc: rows `first` .. `first` + 4 of the best-times table at `table` (12-byte records: a name string at +0, the
// time at +4, the car byte at +8, flag bytes at +9 and +10), one every three lines from line `line`: the place
// (string pointer 0x0605de64[row]) at column 2, a blank (the 4 bytes of 0x0605df3e, copied to the stack by
// 0x06035228) then the name at column 9, the time (0x06005dd4, rec 0x78) at column 0x10; the car's picture at column
// 0x21 (0x06028400 by the record 0x06063750 + 8 * (60 + bank), its second word + car * 0x1000: a car byte of 12 or more
// takes 12 off and bank 1, a remaining value of 10 or more adds 2 to the bank); the mark column 0x25 blanked
// (0x0604a4b8, table offset 0xc), then the +10 mark (the record 0x06063918 when the long 0x06078644 is 1, else
// 0x06063d08, +0x7000) and the +9 mark (0x06063920, +0x8000) at column 0x28. The SH-2 leaves a leftover in r0.
int f_0601bbcc(int param_1, char param_2, uint param_3) {
    SatStack frame;
    const auto blank = frame.alloc<undefined4>(1);
    f_06035228(4, blank.addr, 0x0605df3e);
    const std::uint32_t table = std::uint32_t(param_1);
    const std::int32_t end = std::int32_t(param_2) + 5;
    std::uint32_t row = std::uint32_t(std::int32_t(param_2));
    std::uint32_t line = param_3;
    for (; std::int32_t(row & 0xffff) < end; ++row, line += 3) {
        const std::uint32_t i = row & 0xffff;
        const int base = int((line & 0xffff) << 6);
        const std::uint32_t rec = table + i * 12;
        f_060284ae(8, (base + 2) * 2, 0x60, P<char>(G<uint>(0x0605de64 + i * 4).get()));
        f_060284ae(8, (base + 9) * 2, 0x60, P<char>(blank.addr));
        if (G<byte>(rec).get() != 0) f_060284ae(8, (base + 9) * 2, 0x60, P<char>(rec));
        f_060284ae(8, (base + 0x10) * 2, 0x78, P<char>(f_06005dd4(G<uint>(rec + 4).get()).addr));
        std::uint8_t car = G<byte>(rec + 8).get();
        std::uint32_t bank = 0;
        if (car >= 12) {
            car = std::uint8_t(car - 12);
            bank = 1;
        }
        if (car >= 10) bank += 2;
        const std::uint32_t pic = 0x06063750 + (bank + 60) * 8;
        f_06028400(8, P<short>(G<uint>(pic).get()), (base + 0x21) * 2,
                   int((std::uint32_t(car) << 12) + G<uint>(pic + 4).get()));
        f_060284ae(0xc, (base + 0x25) * 2, 0x60, P<char>(0x0604a4b8));
        if (G<byte>(rec + 10).get() != 0) {
            const std::uint32_t mark = G<uint>(0x06078644).get() == 1 ? 0x06063918u : 0x06063d08u;
            f_06028400(0xc, P<short>(G<uint>(mark).get()), (base + 0x25) * 2, int(G<uint>(mark + 4).get() + 0x7000));
        }
        if (G<byte>(rec + 9).get() != 0)
            f_06028400(0xc, P<short>(G<uint>(0x06063920).get()), (base + 0x28) * 2,
                       int(G<uint>(0x06063924).get() + 0x8000));
    }
    return 0;
}

// 0x0601bdec: the background scroll counters of the master's draw pass. 0x06059f3c grows by the camera object's
// (*0x0607e944) +8 / 32 (0x06034fe0) + 1 and wraps by 80 when above 80 (unsigned); 0x06059f38 moves by 2 the way the
// object's heading +0x20 turned since the last call (kept at 0x06086018) and is reset to 0 when above 160 (unsigned).
void f_0601bdec() {
    const std::uint32_t obj = G<uint>(0x0607e944).get();
    // At 60 (D0007): the forward scroll by thirds; the sideways one compares the heading once a tick.
    G<uint>(0x06059f3c) = G<uint>(0x06059f3c).get() + uint(rate::advance(0x06059f3c, f_06034fe0(32, G<int>(obj + 8).get()) + 1));
    if (!rate::full()) {
        if (G<uint>(0x06059f3c).get() > 80) G<uint>(0x06059f3c) = G<uint>(0x06059f3c).get() - 80;
        return;
    }
    const std::int32_t turn = G<int>(0x06086018).get() - G<int>(obj + 0x20).get();
    if (turn > 0) G<uint>(0x06059f38) = G<uint>(0x06059f38).get() + 2;
    else if (turn < 0) G<uint>(0x06059f38) = G<uint>(0x06059f38).get() - 2;
    if (G<uint>(0x06059f3c).get() > 80) G<uint>(0x06059f3c) = G<uint>(0x06059f3c).get() - 80;
    if (G<uint>(0x06059f38).get() > 160) G<uint>(0x06059f38) = 0;
    G<int>(0x06086018) = G<int>(obj + 0x20).get();
}

}  // namespace spe::game
