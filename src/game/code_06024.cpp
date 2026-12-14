// 0x06024000-0x06024FFF: the key assignment screen (options row 6).
#include "game/functions.h"

namespace spe::game {

namespace {

// The screen for the pad kind 0x06089ec4 (0xa9 the standard pad, else the other) at TYPE 0x06089ec8.
void key_redraw() {
    if (G<ushort>(0x06089ec4).get() == 0xa9) f_06025224(G<int>(0x06089ec8));
    else f_06025478(G<int>(0x06089ec8));
}

}  // namespace

// 0x06024d14: the key assign screen, one frame (state byte 0x06061198). 0: set up (the command 0xae0003ff, flags
// 0x40000000 and 4, the screen's colours 0x0605cf9c / 0x0605cd9c to colour RAM 0xc0, 0x00, 0x6c0, 0x600, VDP1 RAM
// 0x76efc cleared, the pad kind 0x06089ec4 (0x0601a5f8), the frame counter 0x06089ec6 = 0, TYPE 0x06089ec8 = the
// saved 0x0605d240, the button tables rebuilt from the saved assignment, the screen drawn) and on to 1. 1: the TYPE
// arrows (0x06026518); on TYPE E (4) Start edits it (state 4: no button chosen (0x06089ecc = -1), the notes
// 0x06089ed6 / 0x06089ed4 cleared); A or C keeps the TYPE (0x0605d240) and leaves (state 2); B leaves; right / left
// step TYPE round 0..4. 4: editing (0x060256cc / 0x06025bf4); 5: decide or cancel (0x060266cc). 6: cancel (0x06089ed8
// = 0) rebuilds the kind's button table from the saved assignment; decide sets the pad mapping (0x06026590) and saves
// each of the 14 functions' bits (0x06060d7c [i]: the pad-1 halfword for the standard pad, else the pad-2 one); the
// screen redrawn, back to 1. 2: leaves the screen (state 0, tables 8 and 0xc cleared, the options' redraw counter
// 0x06085ff2 stepped). Every frame: the counter stepped, flag 4, then the frame wait.
void f_06024d14() {
    const std::uint32_t state = 0x06061198;
    const std::uint32_t kind = 0x06089ec4, type = 0x06089ec8;
    if (G<byte>(state).get() == 0) {
        G<byte>(state) = 1;
        f_0601d5f4(0, 0xae0003ff);
        G<uint>(0x0605b6d8) |= 0x40000000;
        G<uint>(0x0605b6d8) |= 4;
        f_0602761e(int(0x25f000c0), 0x0605cf9c, 0x80);
        f_0602761e(int(0x25f00000), 0x0605cd9c, 0x20);
        f_0602761e(int(0x25f006c0), 0x0605cf9c, 0x80);
        f_0602761e(int(0x25f00600), 0x0605cd9c, 0x20);
        f_0600511e(0x25e76efc, 0x17700, 0, 8);
        G<ushort>(kind) = ushort(f_0601a5f8());
        G<ushort>(0x06089ec6) = 0;
        G<int>(type) = G<sbyte>(0x0605d240).get();
        f_06025070();
        f_06025148();
        key_redraw();
    }
    if (G<byte>(state).get() == 1) {
        f_06026518(G<ushort>(0x06089ec6));
        const std::uint16_t edge = G<ushort>(0x06063d9a);
        if (edge != 0) {
            if (G<int>(type).get() == 4 && (edge & 0x800) != 0) {
                G<byte>(state) = 4;
                G<int>(0x06089ecc) = -1;
                G<ushort>(0x06089ed6) = 0;
                G<ushort>(0x06089ed4) = 0;
                f_06026518(0);
                key_redraw();
            } else if ((edge & 0x600) != 0) {
                G<byte>(0x0605d240) = byte(G<int>(type).get());
                G<byte>(state) = 2;
            } else if ((edge & 0x100) != 0) {
                G<byte>(state) = 2;
            } else {
                if ((edge & 0x8000) != 0) {
                    G<int>(type) = G<int>(type).get() + 1;
                    if (G<int>(type).get() >= 5) G<int>(type) = 0;
                }
                if ((edge & 0x4000) != 0) {
                    G<int>(type) = G<int>(type).get() - 1;
                    if (G<int>(type).get() < 0) G<int>(type) = 4;
                }
                key_redraw();
            }
        }
    } else if (G<byte>(state).get() == 4) {
        if (G<ushort>(kind).get() == 0xa9) f_060256cc();
        else f_06025bf4();
    } else if (G<byte>(state).get() == 5) {
        f_060266cc();
    }
    if (G<byte>(state).get() == 6) {
        if (G<ushort>(0x06089ed8).get() == 0) {
            if (G<ushort>(kind).get() == 0xa9) f_06025070();
            else f_06025148();
        } else {
            f_06026590(char(G<int>(type).get()), short(G<ushort>(kind).get()));
            for (std::uint32_t i = 0; i < 14; ++i) {
                const std::uint32_t f = 0x060610bc + i * 12, saved = 0x06060d7c + i * 8;
                if (G<ushort>(kind).get() == 0xa9)
                    G<ushort>(G<uint>(saved).get()) = G<ushort>(G<uint>(f + 4).get()).get();
                else
                    G<ushort>(G<uint>(saved + 4).get()) = G<ushort>(G<uint>(f + 4).get()).get();
            }
        }
        key_redraw();
        G<byte>(state) = 1;
    }
    if (G<byte>(state).get() == 2) {
        G<byte>(state) = 0;
        G<byte>(0x06061199) = 0;
        G<uint>(0x0605b6d8) |= 4;
        f_0602853e(8);
        f_0602853e(0xc);
        f_06028560();
        G<byte>(0x06085ff2) = byte(G<byte>(0x06085ff2).get() + 1);
    }
    G<ushort>(0x06089ec6) = ushort(G<ushort>(0x06089ec6).get() + 1);
    G<uint>(0x0605b6d8) |= 4;
    G<uint>(0x06059f44) = 0;
    f_06026ce0();
}

}  // namespace spe::game
