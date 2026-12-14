// 0x06025000-0x06025FFF: the key assignment (options and the mode select's checks).
#include "game/functions.h"

namespace spe::game {

// The key-assignment tables (all in the program's data):
//   0x060610bc: 14 records of 12 bytes, one per game function: +0 and +4 pointers to the halfwords that hold the
//               function's pad bits (pad 1, pad 2), +8 the function's code;
//   0x06060d7c: 14 records of 8 bytes: pointers to the saved pad-1 and pad-2 bits of each function;
//   0x06060f2c: 10 records of 8 bytes for pad 1's buttons (masks 0x06059094): +0 the function's bits pointer,
//               +4 the button's mask, +6 the function's code (0xb4 = none);
//   0x0606107c: 8 such records for pad 2's buttons (masks 0x060590a8).

// 0x06025070: pad 1's button table rebuilt from the saved assignment: each of the ten buttons is cleared (code 0xb4)
// with the bits halfwords of 0x060610c0 + 12j; then each function i whose saved bits (0x06060d7c[i].a) hold button
// k's mask takes it (pointer, mask, code) and the mask is set in the function's halfword.
void f_06025070() {
    for (std::uint32_t j = 0; j < 10; ++j) {
        const std::uint32_t r = 0x06060f2c + j * 8;
        G<uint>(r) = 0;
        G<ushort>(r + 4) = 0;
        G<ushort>(r + 6) = 0xb4;
        G<ushort>(G<uint>(0x060610c0 + ((j * 12) & 0xff)).get()) = 0;
    }
    for (std::uint32_t i = 0; i < 14; ++i) {
        const std::uint32_t f = 0x060610bc + ((i * 12) & 0xff);
        for (std::uint32_t k = 0; k < 10; ++k) {
            const std::uint16_t mask = G<ushort>(0x06059094 + k * 2);
            if ((mask & G<ushort>(G<uint>(0x06060d7c + i * 8).get()).get()) == 0) continue;
            const std::uint32_t r = 0x06060f2c + k * 8;
            G<uint>(r) = G<uint>(f + 4).get();
            G<ushort>(r + 4) = mask;
            G<ushort>(r + 6) = G<ushort>(f + 8).get();
            const std::uint32_t bits = G<uint>(r);
            G<ushort>(bits) = ushort(G<ushort>(bits).get() | mask);
        }
    }
}

// 0x06025148: pad 2's button table, as 0x06025070 with eight buttons (masks 0x060590a8, records 0x0606107c) and the
// saved bits 0x06060d7c[i].b.
void f_06025148() {
    for (std::uint32_t j = 0; j < 8; ++j) {
        const std::uint32_t r = 0x0606107c + j * 8;
        G<uint>(r) = 0;
        G<ushort>(r + 4) = 0;
        G<ushort>(r + 6) = 0xb4;
        G<ushort>(G<uint>(0x060610c0 + ((j * 12) & 0xff)).get()) = 0;
    }
    for (std::uint32_t i = 0; i < 14; ++i) {
        const std::uint32_t f = 0x060610bc + ((i * 12) & 0xff);
        for (std::uint32_t k = 0; k < 8; ++k) {
            const std::uint16_t mask = G<ushort>(0x060590a8 + k * 2);
            if ((mask & G<ushort>(G<uint>(0x06060d80 + i * 8).get()).get()) == 0) continue;
            const std::uint32_t r = 0x0606107c + k * 8;
            G<uint>(r) = G<uint>(f + 4).get();
            G<ushort>(r + 4) = mask;
            G<ushort>(r + 6) = G<ushort>(f + 8).get();
            const std::uint32_t bits = G<uint>(r);
            G<ushort>(bits) = ushort(G<ushort>(bits).get() | mask);
        }
    }
}

namespace {

// The key assign screen's two pad kinds (0x06089ec4 = 0x0601a5f8's code): 0xa9 the standard pad (0x06025224,
// 0x060256cc, 0x060262c0), 0xa8 the other (pad word 0x06063d9e = 0x10: 0x06025478, 0x06025bf4, 0x060263ec). The SH-2
// has one copy of each function per kind; they differ only in these tables.
struct KeyPad {
    std::uint32_t kind;     // 0x0601a3f4's second argument
    std::uint32_t count;    // buttons
    std::uint32_t lists;    // the TYPE lists (0x06061170 / 0x06061184 [type]: 8-byte entries, the code at +6)
    std::uint32_t buttons;  // the edited button table (0x06060f2c / 0x0606107c)
    std::uint32_t masks;    // the buttons' masks (halfwords)
    std::uint32_t labels;   // the button labels: longword pairs (record number, table / 4)
    std::uint32_t label_cells, code_cells;  // byte pairs (column, line)
    std::uint16_t moves, right, left;       // the pad bits that change the function (not a button press)
    void (*draw)(int);
    uint (*scan)(uint);
};

const KeyPad kPad1{0xa9, 10, 0x06061170, 0x06060f2c, 0x06059094, 0x06058fbc, 0x0605904c, 0x06059060,
                   0xc000, 0x8000, 0x4000, f_06025224, f_060262c0};
const KeyPad kPad2{0xa8, 8, 0x06061184, 0x0606107c, 0x060590a8, 0x0605900c, 0x06059074, 0x06059084,
                   0xc088, 0x8080, 0x4008, f_06025478, f_060263ec};

int cell_at(std::uint32_t pair) {
    return (int(G<byte>(pair + 1).get()) * 0x40 + int(G<byte>(pair).get())) * 2;
}

// A button's line: its label (record 0x06063750 + 8 x the longword labels[2i], bank 8, on table 4 x labels[2i + 1])
// at its label cell, and the function `code`'s name (record 0x06063750 + 8 x code; bank 9 for 0xb4, none, else 8) at
// its code cell.
void button_line(const KeyPad& p, std::uint32_t i, std::uint32_t code) {
    const std::uint32_t lab = p.labels + i * 8;
    const int table = int(G<uint>(lab + 4).get() << 2);
    const std::uint32_t rec = 0x06063750 + G<uint>(lab).get() * 8;
    f_06028400(table, Ptr<short>(G<uint>(rec)), cell_at(p.label_cells + i * 2), int(G<uint>(rec + 4).get()) + 0x8000);
    const int bank = code == 0xb4 ? 9 : 8;
    const std::uint32_t name = 0x06063750 + code * 8;
    f_06028400(table, Ptr<short>(G<uint>(name)), cell_at(p.code_cells + i * 2), bank * 0x1000 + int(G<uint>(name + 4).get()));
}

// 0x06025224 / 0x06025478: the key assign screen for TYPE `type` (0..3 the fixed types A-D, 4 the edited one). The
// help line at 0xc08 (state 0x06061198: 4 "PRESS START TO EXIT" with the arrow record 0x06063ce0 at 0xc3e; 5 "PRESS
// A OR C TO DECIDE, B TO CANCEL", else "... TO SELECT ...", the arrows at 0xc34 and 0xc4e), the type's name (the
// 8-byte strings 0x06058f94 [type]) at 0x2a4, the heading (record 0x06063b78 at 0x10, +0x6000) and the two arrows
// (0x06063b80 at 0x2a0, 0x06063b88 at 0x2b4, +0x7000), all on table 8; then each button blanked (0x0601a3f4) and, if
// it has a function (or in states 4 and 5), its line.
void key_screen(const KeyPad& p, int type) {
    const std::uint8_t state = G<byte>(0x06061198);
    auto rec = [](std::uint32_t r, int offset, int bank) {
        f_06028400(8, Ptr<short>(G<uint>(r)), offset, int(G<uint>(r + 4).get()) + bank);
    };
    if (state == 4) {
        f_060284ae(8, 0xc08, 0x90, P<char>(0x060590b8));
        rec(0x06063ce0, 0xc3e, 0);
    } else {
        f_060284ae(8, 0xc08, 0x90, P<char>(state == 5 ? 0x060590e0 : 0x06059104));
        rec(0x06063ce0, 0xc34, 0);
        rec(0x06063ce0, 0xc4e, 0);
    }
    f_060284ae(8, 0x2a4, 0x90, P<char>(0x06058f94 + std::uint32_t(type) * 8));
    rec(0x06063b78, 0x10, 0x6000);
    rec(0x06063b80, 0x2a0, 0x7000);
    rec(0x06063b88, 0x2b4, 0x7000);
    const std::uint32_t list = G<uint>(p.lists + std::uint32_t(type) * 4);
    for (std::uint32_t i = 0; i < p.count; ++i) {
        f_0601a3f4(ushort(i), short(p.kind));
        const std::uint32_t code = G<ushort>(list + i * 8 + 6);
        const std::uint8_t now = G<byte>(0x06061198);
        if (code != 0xb4 || now == 4 || now == 5) button_line(p, i, code);
    }
}

// The record 0x060610bc [f] (12 bytes: +4 the function's bits pointer, +8 its code); the SH-2 keeps the offset in a
// byte (f x 12 & 0xff).
std::uint32_t function_record(std::uint32_t f) { return 0x060610bc + (((f & 0xff) * 12) & 0xff); }

// 0x060256cc / 0x06025bf4: key assign state 4, editing TYPE E. Until a button has been pressed (0x06061199 = 0) every
// button line is shown, or blanked while the frame counter 0x06089ec6 mod 16 is below 6; a press that is not a
// function move (0xc000 / 0xc088) arms the editor (0x06061199 = 1) and is taken at once. Armed, on a press: Start
// (0x800) goes to state 5 (decide or cancel, cursor 0x06089eda = 18) and redraws; a button (the first mask that
// matches) becomes the edited one 0x06089ecc, 0x060262c0 / 0x060263ec notes which pedal and gear functions other
// buttons hold, and 0x06089ed0 becomes the function the button has (first of the 14 records with its code); right /
// left step 0x06089ed0 round 0..14, skipping the functions the notes rule out. Then the button's record gets the
// function's bits pointer, its mask and code, and the screen is redrawn. Last, with a button chosen, its line blinks
// (blanked while the counter mod 16 is below 6).
void key_edit(const KeyPad& p) {
    const std::uint32_t ecc = 0x06089ecc, ed0 = 0x06089ed0;
    if (G<byte>(0x06061199).get() == 0) {
        if (f_06035c2c(16, G<ushort>(0x06089ec6).get()) < 6) {
            for (std::uint32_t i = 0; i < p.count; ++i) f_0601a3f4(ushort(i), short(p.kind));
        } else {
            for (std::uint32_t i = 0; i < p.count; ++i) {
                f_0601a3f4(ushort(i), short(p.kind));
                button_line(p, i, G<ushort>(p.buttons + i * 8 + 6));
            }
        }
        const std::uint16_t edge = G<ushort>(0x06063d9a);
        if (edge != 0 && (edge & p.moves) == 0) G<byte>(0x06061199) = 1;
    }
    if (G<byte>(0x06061199).get() == 0) return;
    const std::uint16_t edge = G<ushort>(0x06063d9a);
    if (edge != 0) {
        if ((edge & p.moves) == 0) {
            if ((edge & 0x800) != 0) {
                G<byte>(0x06061198) = 5;
                G<ushort>(0x06089eda) = 18;
                G<byte>(0x06061199) = 0;
                p.draw(4);
                return;
            }
            std::uint32_t k = 0;
            for (; k < p.count; ++k)
                if ((G<ushort>(p.masks + k * 2).get() & edge) != 0) break;
            G<uint>(ecc) = k;
            p.scan(k);
            const std::uint16_t code = G<ushort>(p.buttons + G<uint>(ecc).get() * 8 + 6);
            std::uint32_t f = 0;
            for (; f < 14; ++f)
                if (G<ushort>(function_record(f) + 8).get() == code) break;
            G<uint>(ed0) = f;
        } else {
            const std::uint16_t ed6 = G<ushort>(0x06089ed6), ed4 = G<ushort>(0x06089ed4);
            auto is = [&](int v) { return G<int>(ed0).get() == v; };
            if ((edge & p.right) != 0) {
                G<int>(ed0) = G<int>(ed0).get() + 1;
                if (G<int>(ed0).get() > 14) G<int>(ed0) = 0;
                if (ed6 == 1 && is(4)) G<int>(ed0) = 8;
                if (ed6 == 2 && is(2)) G<int>(ed0) = 4;
                if (ed4 == 1 && is(10)) G<int>(ed0) = 14;
                if (ed4 == 2 && is(8)) G<int>(ed0) = 10;
            } else if ((edge & p.left) != 0) {
                G<int>(ed0) = G<int>(ed0).get() - 1;
                if (G<int>(ed0).get() < 0) G<int>(ed0) = 14;
                if (ed4 == 1 && is(13)) G<int>(ed0) = 9;
                if (ed4 == 2 && is(9)) G<int>(ed0) = 7;
                if (ed6 == 1 && is(7)) G<int>(ed0) = 3;
                if (ed6 == 2 && is(3)) G<int>(ed0) = 1;
            }
        }
        const std::uint32_t b = p.buttons + G<uint>(ecc).get() * 8;
        const std::uint32_t fr = function_record(G<uint>(ed0));
        G<uint>(b) = G<uint>(fr + 4).get();
        G<ushort>(b + 4) = G<ushort>(p.masks + G<uint>(ecc).get() * 2).get();
        G<ushort>(b + 6) = G<ushort>(fr + 8).get();
        p.draw(4);
    }
    if (G<int>(ecc).get() < 0) return;
    if (f_06035c2c(16, G<ushort>(0x06089ec6).get()) < 6) {
        f_0601a3f4(ushort(G<uint>(ecc).get()), short(p.kind));
        return;
    }
    button_line(p, G<uint>(ecc), G<ushort>(function_record(G<uint>(ed0)) + 8));
}

}  // namespace

// 0x06025224: the key assign screen of the standard pad (key_screen with kPad1).
void f_06025224(int param_1) { key_screen(kPad1, param_1); }

// 0x06025478: the key assign screen of the other pad (key_screen with kPad2).
void f_06025478(int param_1) { key_screen(kPad2, param_1); }

// 0x060256cc: key assign state 4 for the standard pad (key_edit with kPad1).
void f_060256cc() { key_edit(kPad1); }

// 0x06025bf4: key assign state 4 for the other pad (key_edit with kPad2).
void f_06025bf4() { key_edit(kPad2); }

}  // namespace spe::game
