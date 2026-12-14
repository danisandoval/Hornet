// 0x0600f000-0x0600ffff: the selection screens (scene 13): circuit select, mission (car / transmission) select.
#include "game/functions.h"
#include "game/rate.h"

namespace spe::game {

namespace {

// 0x06028400 with the text record `i` of the table 0x06063750 (8 bytes: map, word) at `offset` on scroll table `table`,
// `bank` added to its word.
void text_record(int table, int i, int offset, int bank) {
    const std::uint32_t rec = 0x06063750 + std::uint32_t(i) * 8;
    f_06028400(table, Ptr<short>(G<uint>(rec)), offset, int(G<uint>(rec + 4).get()) + bank);
}

}  // namespace

// 0x0600f424: a frame of the selection screens: the select's countdown (0x0607ebcc / 60) drawn with 0x06028430 in
// states up to 4 (scroll table 8) and in state 9 (table 0xc); from state 10 on, when 0x0607865e is 0x8000 and the byte
// 0x0605ab18 is clear, the view 0x06078648 follows the held pad bits of the masks 0x06078656..0x0607865c (0..3); in
// states 9-11 the "ghost" line (cell 0x8a4): blank (0x060284ae / 0x060283e0 with the text 0x0605ace4) when 0x0607eae0
// is clear, else the record 0x06063848 (0x06078644 == 1) or 0x06063850, + 0x5000. Then, on a pushed matrix, the
// state's handler (table 0x0605ac2c by the state byte 0x0607887f), the course pictures (0x0600ffd0), the matrix popped
// and the frame drawn (0x060078dc, a tail call).
void f_0600f424() {
    const std::uint8_t state = G<byte>(0x0607887f);
    if (state <= 4 || state == 9) {
        const int seconds = f_06034fe0(60, G<int>(0x0607ebcc).get());
        f_06028430(state == 9 ? 0xc : 8, 0x148, 0x18, uint(seconds));
    }
    if (G<byte>(0x0607887f).get() >= 10 && G<ushort>(0x0607865e).get() == 0x8000 && G<byte>(0x0605ab18).get() == 0) {
        const std::int32_t held = G<short>(0x06063d98).get();
        if ((held & G<ushort>(0x06078656).get()) != 0) G<byte>(0x06078648) = 0;
        else if ((held & G<ushort>(0x06078658).get()) != 0) G<byte>(0x06078648) = 1;
        else if ((held & G<ushort>(0x0607865a).get()) != 0) G<byte>(0x06078648) = 2;
        else if ((held & G<ushort>(0x0607865c).get()) != 0) G<byte>(0x06078648) = 3;
    }
    const std::uint8_t now = G<byte>(0x0607887f);
    if (now < 12 && now > 8) {
        if (G<uint>(0x0607eae0).get() == 0) {
            f_060284ae(0xc, 0x8a4, 0x90, Ptr<char>(0x0605ace4));
            f_060284ae(0xc, 0x9a4, 0x90, Ptr<char>(0x0605ace4));
            f_060283e0(0xc, 0xaa4, 0, Ptr<char>(0x0605ace4));
        } else {
            const std::uint32_t rec = G<int>(0x06078644).get() == 1 ? 0x06063848 : 0x06063850;
            f_06028400(0xc, Ptr<short>(G<uint>(rec)), 0x8a4, int(G<uint>(rec + 4).get()) + 0x5000);
        }
    }
    f_06026dbc();
    call(G<uint>(0x0605ac2c + std::uint32_t(G<byte>(0x0607887f).get()) * 4).get());
    f_0600ffd0();
    G<uint>(0x06089edc) = G<uint>(0x06089edc).get() - 0x30;
    f_060078dc();
}

// 0x0600f650: state 0, the circuit select's set-up: the screens reset (0x0600a026), the sound command 0xae0003ff, the
// priorities (0x06012050), the course pictures' zooms 0x06078870..0x06078876 cleared, colours (0xc0 bytes to colour
// RAM 0x460 from 0x060484ec), the background map unpacked to 0x06094fa8 and drawn (table 0xc, +0xe000), the heading
// (0x0601143e), the sound command 0xab1103ff, the course panel (0x06011494(0), 0x060114ac(0), 0x06011094), the pad
// texts (records 0x24 / 0x22, or 0x29 / 0x26 with a pad type 0x06063d9e, at 0xb04 / 0xb38 on table 8, +0x9000) and
// the record 0x060638c0 at 0xc26 (+0xa000); the course 0x0607eadc = 0, the timer 0x0607ebcc = 1200, state 1.
void f_0600f650() {
    f_0600a026();
    f_0601d5f4(0, 0xae0003ff);
    f_06012050();
    G<ushort>(0x06078876) = 0;
    G<ushort>(0x06078874) = 0;
    G<ushort>(0x06078872) = 0;
    G<ushort>(0x06078870) = 0;
    f_0602761e(0x25f00460, 0x060484ec, 0xc0);
    f_06028654(Ptr<byte>(0x25e75ddc), Ptr<byte>(0x06094fa8));
    f_06028400(0xc, Ptr<short>(0x06094fa8), 0, 0xe000);
    f_0601143e();
    f_0601d5f4(0, 0xab1103ff);
    f_06011494(0);
    f_060114ac(0);
    f_06011094();
    const bool pad = G<short>(0x06063d9e).get() != 0;
    text_record(8, pad ? 0x29 : 0x24, 0xb04, 0x9000);
    text_record(8, pad ? 0x26 : 0x22, 0xb38, 0x9000);
    f_06028400(8, Ptr<short>(G<uint>(0x060638c0)), 0xc26, int(G<uint>(0x060638c4).get()) + 0xa000);
    G<uint>(0x0607eadc) = 0;
    G<uint>(0x0607ebcc) = 0x4b0;
    G<byte>(0x0607887f) = 1;
}

// 0x0600f794: state 1, the circuit select's input: the course panel (0x060114ac(0), 0x06011094), the course chosen by
// the steering wheel (0x06010238, pad type 0x10) or left / right (0x060102a8 with the pad edges 0x06063d9a), the
// countdown and confirm (0x060102ea); in Saturn mode (0x06085ff4) 0x06078663 = Start held.
void f_0600f794() {
    const ushort edge = G<ushort>(0x06063d9a);
    f_060114ac(0);
    f_06011094();
    if (G<short>(0x06063d9e).get() == 0x10) f_06010238();
    else f_060102a8(edge);
    f_060102ea(edge);
    if (G<byte>(0x06085ff4).get() != 0) G<byte>(0x06078663) = (G<ushort>(0x06063d98).get() & 0x800) != 0 ? 1 : 0;
}

// 0x0600f822: state 2, the course confirmed: the sound command 0xab1101ff, the course panel, the blink timer
// 0x0607887c = 120, state 3.
void f_0600f822() {
    f_0601d5f4(0, 0xab1101ff);
    f_060114ac(0);
    f_06011094();
    G<short>(0x0607887c) = 0x78;
    G<byte>(0x0607887f) = 3;
}

// 0x0600f870: state 3, the confirmed course blinks (0x060114ac(0), 0x06011094) until the timer 0x0607887c runs out:
// state 4.
void f_0600f870() {
    f_060114ac(0);
    f_06011094();
    G<short>(0x0607887c) = short(G<short>(0x0607887c).get() - 1);
    if (G<short>(0x0607887c).get() < 1) G<byte>(0x0607887f) = 4;
}

// 0x0600f898: state 4: 0x06028560, the timer 0x0607ebcc = 1800, the wipe timer 0x0607887c = 20, 0x0607886e = 0, next
// state.
void f_0600f898() {
    f_06028560();
    G<uint>(0x0607ebcc) = 0x708;
    G<short>(0x0607887c) = 0x14;
    G<ushort>(0x0607886e) = 0;
    G<byte>(0x0607887f) = byte(G<byte>(0x0607887f).get() + 1);
}

// 0x0600f8be: state 5, the circuit select's line-scroll wipe (0x060115f0) for 20 frames, then screen 4 on (0x0602853e)
// and the next state.
void f_0600f8be() {
    G<short>(0x0607887c) = short(G<short>(0x0607887c).get() - 1);
    if (G<short>(0x0607887c).get() > 0) {
        f_060115f0();
        return;
    }
    f_0602853e(4);
    G<byte>(0x0607887f) = byte(G<byte>(0x0607887f).get() + 1);
}

// 0x0600f90a: states 12 and 13: the next state.
void f_0600f90a() { G<byte>(0x0607887f) = byte(G<byte>(0x0607887f).get() + 1); }

// 0x0600f914: state 6, the mission select's entry: the line scroll cleared (0x06011678), the priorities (0x06012080),
// 0x0607886e = 0, the halfword 0x0605aaa2 = 2, the slide 0x0607885c = -0x160 << 16 on screen 0x10 (0x06014884), the
// heading (0x06011450), state 7 and the first strip of the mission picture (0x0601155e(0)).
void f_0600f914() {
    f_06011678();
    f_06012080();
    G<ushort>(0x0607886e) = 0;
    G<ushort>(0x0605aaa2) = 2;
    G<uint>(0x0607885c) = 0xfea00000;
    f_06014884(0x10, 0xfea00000, 0);
    f_06011450();
    G<byte>(0x0607887f) = 7;
    G<ushort>(0x0607886e) = 0;
    f_0601155e(0);
}

// 0x0600f98c: state 7, the mission select slides in: 0x0607885c += 0x100000 on screen 0x10, 0x0607886e += 2 and the
// picture's strip at it (0x0601155e); at 0, state 8.
void f_0600f98c() {
    G<uint>(0x0607885c) = G<uint>(0x0607885c).get() + 0x100000;
    f_06014884(0x10, G<uint>(0x0607885c).get(), 0);
    const ushort strip = ushort(G<ushort>(0x0607886e).get() + 2);
    G<ushort>(0x0607886e) = strip;
    f_0601155e(strip);
    if (G<uint>(0x0607885c).get() == 0) G<byte>(0x0607887f) = 8;
}

// 0x0600f9c6: state 8, the mission select's set-up: the sound command 0xae0003ff, screen 0xc on, colours (0x80 bytes
// to colour RAM 0x460 from 0x0605ca9c), priorities (0x0601209e), the pad texts (records 0x25 / 0x23, or 0x28 / 0x27
// with a pad type, table 0xc, +0x9000) and the record 0x060638c0 at 0xc26 (+0x4000), the sound command 0xab1104ff,
// state 9, the car / transmission choices cleared (0x0607eadc, 0x0607eab8, 0x06078868, 0x060788a0 = 0, 0x060788a4 = 1);
// in Saturn mode the car's slide state and a blank line at 0x7a2, else the panel (0x06011494(1), 0x060114ac(1)); the
// cars drawn (0x06010bc4) and the transmission text (0x06011eb4).
void f_0600f9c6() {
    f_0601d5f4(0, 0xae0003ff);
    f_0602853e(0xc);
    f_0602761e(0x25f00460, 0x0605ca9c, 0x80);
    f_0601209e();
    const bool pad = G<short>(0x06063d9e).get() != 0;
    text_record(0xc, pad ? 0x28 : 0x25, 0xb04, 0x9000);
    text_record(0xc, pad ? 0x27 : 0x23, 0xb38, 0x9000);
    f_06028400(0xc, Ptr<short>(G<uint>(0x060638c0)), 0xc26, int(G<uint>(0x060638c4).get()) + 0x4000);
    f_0601d5f4(0, 0xab1104ff);
    G<byte>(0x0607887f) = 9;
    G<uint>(0x0607eadc) = 0;
    G<uint>(0x0607eab8) = 0;
    G<uint>(0x06078868) = 0;
    G<uint>(0x060788a0) = 0;
    G<uint>(0x060788a4) = 1;
    if (G<byte>(0x06085ff4).get() != 0) {
        G<uint>(0x06078894) = 0;
        G<uint>(0x06078898) = 0xc0000;
        G<uint>(0x0607889c) = 0;
        G<byte>(0x060788a8) = 0;
        f_060284ae(0xc, 0x7a2, 0x90, Ptr<char>(0x0605ace4));
    }
    if (G<byte>(0x06085ff4).get() == 0) {
        f_06011494(1);
        f_060114ac(1);
    }
    f_06010bc4();
    f_06011eb4();
}

// 0x0600fb78: state 9, the mission select's input: the cars (0x06010bc4) and the transmission text (0x06011eb4); in
// Arcade mode the panel (0x060114ac(1)) and the transmission by the wheel (0x06010470) or left / right (0x060103b8);
// in Saturn mode the car's name and specs (0x060283e0 rows, the horse names for cars 10 and up) and its choice
// (0x06010760 with the wheel after the delay 0x0605aa9c, else 0x060104e0), blanked while the car slides
// (0x0607889c). Then 0x0607eae0 = Start held and the countdown / confirm (0x06010aa4).
void f_0600fb78() {
    f_06010bc4();
    f_06011eb4();
    if (G<byte>(0x06085ff4).get() == 0) {
        f_060114ac(1);
        if (G<short>(0x06063d9e).get() == 0x10) f_06010470();
        else f_060103b8(G<ushort>(0x06063d9a));
    } else if (G<int>(0x0607889c).get() == 0) {
        const std::uint32_t car = G<uint>(0x06078868);
        f_060283e0(0xc, 0x686, 0x2000, Ptr<char>(0x06044750));  // "ACCELERATION"
        f_060283e0(0xc, 0x6a0, 0x2000, Ptr<char>(G<uint>(0x0605ab28 + car * 4)));
        f_060283e0(0xc, 0x706, 0x2000, Ptr<char>(0x0604475d));
        f_060283e0(0xc, 0x720, 0x2000, Ptr<char>(G<uint>(0x0605ab60 + car * 4)));
        if (car > 9) {
            const bool uma = G<int>(0x06078644).get() == 1;
            const std::uint32_t name = car < 0xc ? (uma ? 0x06044898 : 0x060448a8) : (uma ? 0x06044878 : 0x06044888);
            f_060284ae(0xc, 0x7a2, 0x90, Ptr<char>(name));
        }
        if (G<short>(0x06063d9e).get() == 0x10) {
            if (G<int>(0x0605aa9c).get() == 0) f_06010760();
            else G<int>(0x0605aa9c) = G<int>(0x0605aa9c).get() - 1;
        } else {
            f_060104e0(G<ushort>(0x06063d9a));
        }
    } else {
        f_060283e0(0xc, 0x686, 0, Ptr<char>(0x0605ace1));
        f_060283e0(0xc, 0x706, 0, Ptr<char>(0x0605ace1));
        f_060284ae(0xc, 0x7a2, 0x90, Ptr<char>(0x0605ace3));
    }
    G<uint>(0x0607eae0) = (G<ushort>(0x06063d98).get() & 0x800) != 0 ? 1 : 0;
    f_06010aa4(G<ushort>(0x06063d9a));
}

// 0x0600fd54: state 10, the mission confirmed: the sound command 0xab1101ff, the blink timer 0x0607887a = 120, state
// 11, the cars and text, the panel in Arcade mode.
void f_0600fd54() {
    f_0601d5f4(0, 0xab1101ff);
    G<short>(0x0607887a) = 0x78;
    G<byte>(0x0607887f) = 0xb;
    f_06010bc4();
    f_06011eb4();
    if (G<byte>(0x06085ff4).get() == 0) f_060114ac(1);
}

// 0x0600fd8a: state 11, the confirmed mission blinks until the timer 0x0607887a goes below 0: state 12, screens 0xc and
// 4 on, the timer 0x0607ebcc = 20; meanwhile the cars, the text and (Arcade mode) the panel.
void f_0600fd8a() {
    G<short>(0x0607887a) = short(G<short>(0x0607887a).get() - 1);
    if (G<short>(0x0607887a).get() < 0) {
        G<byte>(0x0607887f) = 0xc;
        f_0602853e(0xc);
        f_0602853e(4);
        G<uint>(0x0607ebcc) = 0x14;
        return;
    }
    f_06010bc4();
    f_06011eb4();
    if (G<byte>(0x06085ff4).get() == 0) f_060114ac(1);
}

// 0x0600fdfe: state 14: the timer 0x0607ebcc counts down; below 0 the sound command 0xab110dff, the timer = 180 and
// state 15.
void f_0600fdfe() {
    if (rate::full()) G<int>(0x0607ebcc) = G<int>(0x0607ebcc).get() - 1;  // (ticks at 60, D0007)
    if (G<int>(0x0607ebcc).get() < 0) {
        f_0601d5f4(0, 0xab110dff);
        G<uint>(0x0607ebcc) = 0xb4;
        G<byte>(0x0607887f) = 0xf;
    }
}

// 0x0600fe38: state 15, the screens fade: at timer 0xab the "Gentlemen" picture is unpacked to 0x06094fa8 and drawn
// (table 4, +0x9000 + 0x0606383c), 0x06078864 = 0 and state 16; every frame the line 0x7a2 blanked and the colour
// banks at 0x1e0 and 0x520 darkened (0x06011f1c).
void f_0600fe38() {
    if (rate::full()) G<int>(0x0607ebcc) = G<int>(0x0607ebcc).get() - 1;  // (ticks at 60, D0007)
    if (G<int>(0x0607ebcc).get() == 0xab) {
        f_06028654(Ptr<byte>(0x060efb24), Ptr<byte>(0x06094fa8));
        f_06028400(4, Ptr<short>(0x06094fa8), 0, int(G<uint>(0x0606383c).get()) + 0x9000);
        G<uint>(0x06078864) = 0;
        G<byte>(0x0607887f) = 0x10;
    }
    f_060284ae(0xc, 0x7a2, 0x90, Ptr<char>(0x0605ace4));
    f_06011f1c(0x25f001e0);
    f_06011f1c(0x25f00520);
}

// 0x0600fed0: state 16: the timer 0x0607ebcc counts down; above 0x99 the colours at 0x520 fade towards those at 0x540
// (0x06011f92); at 0x99 the chosen course's picture (0x0607ead8: colours from 0x0604872c / 0x0604874c / 0x0604876c to
// colour RAM 0x4a0, cells unpacked from VDP2 RAM 0x61cec / 0x665d4 / 0x6a9cc to 0x34000, its map 0x60000 / 0x609a4 /
// 0x61348 drawn on table 4 with 0x5a00); at 0x78 the timer goes to 0 (the scene ends when it drops below 0).
void f_0600fed0() {
    if (rate::full()) G<int>(0x0607ebcc) = G<int>(0x0607ebcc).get() - 1;  // (ticks at 60, D0007)
    if (G<int>(0x0607ebcc).get() > 0x99) f_06011f92(0x25f00520, 0x25f00540);
    if (G<int>(0x0607ebcc).get() == 0x99) {
        const std::uint32_t course = G<uint>(0x0607ead8);
        std::uint32_t map = 0;
        if (course == 0) {
            f_0602761e(0x25f004a0, 0x0604872c, 0x20);
            f_06028654(Ptr<byte>(0x25e61cec), Ptr<byte>(0x25e34000));
            map = 0x25e60000;
        } else if (course == 1) {
            f_0602761e(0x25f004a0, 0x0604874c, 0x20);
            f_06028654(Ptr<byte>(0x25e665d4), Ptr<byte>(0x25e34000));
            map = 0x25e609a4;
        } else if (course == 2) {
            f_0602761e(0x25f004a0, 0x0604876c, 0x20);
            f_06028654(Ptr<byte>(0x25e6a9cc), Ptr<byte>(0x25e34000));
            map = 0x25e61348;
        }
        if (map != 0) f_06028400(4, Ptr<short>(map), 0, 0x5a00);
    }
    if (G<int>(0x0607ebcc).get() == 0x78) G<uint>(0x0607ebcc) = 0;
}

// 0x0600ffd0: the three course pictures (0x060100a4 for 0..2); then the "ghost" toggle's slide 0x0605aa98 moves
// towards 0 (0x06078663 clear) or 12, and in states up to 4 and 9 the ghost mark is drawn (0x060284ae on table 8 at
// 0xb22, or table 0xc at 0x6a2 in state 9) blank (0x0605ace4) or set (0x0605ab19).
void f_0600ffd0() {
    for (std::uint32_t i = 0; i < 3; ++i) f_060100a4(i);
    const bool ghost = G<byte>(0x06078663).get() != 0;
    if (!ghost) {
        if (G<int>(0x0605aa98).get() != 0) G<int>(0x0605aa98) = G<int>(0x0605aa98).get() - 1;
    } else if (G<int>(0x0605aa98).get() != 0xc) {
        G<int>(0x0605aa98) = G<int>(0x0605aa98).get() + 1;
    }
    const std::uint8_t state = G<byte>(0x0607887f);
    if (state < 5 || state == 9) {
        const bool nine = state == 9;
        f_060284ae(nine ? 0xc : 8, nine ? 0x6a2 : 0xb22, 0x90, Ptr<char>(ghost ? 0x0605ab19 : 0x0605ace4));
    }
}

}  // namespace spe::game
