// 0x06003000-0x06003FFF: the entry point, the main loop and the boot initialisation (D0002).
#include "game/functions.h"
#include "game/game.h"
#include "game/rate.h"

namespace spe::game {

namespace {

// The SMPC command sequence the game repeats inline: wait for SF clear, set SF, write COMREG, wait for SF clear.
void smpc_command(std::uint8_t command) {
    while ((G<byte>(0x20100063).get() & 1) == 1) {
    }
    G<byte>(0x20100063) = 1;
    G<byte>(0x2010001f) = command;
    while ((G<byte>(0x20100063).get() & 1) != 0) {
    }
}

void set_cpu_vector(std::uint32_t vector, std::uint32_t handler) { call(G<uint>(0x06000310), vector, handler); }

}  // namespace

// 0x06003000: the entry point. Boot initialisation, then the main loop: the reset and CD check, the scene number
// and its bit mask, and the scene's handler from the table at 0x0600307c.
void f_06003000() {
    f_060030fc();
    main_loop();
}

// 0x06003000's loop (also where a snapshot's resume goes on, game.cpp).
void main_loop() {
    for (;;) {
        f_0600a392();
        const int scene = G<int>(0x0605ad10);
        if (G<int>(0x0607ebc0).get() != scene) {  // (the host's rate, game/rate.h)
            finish_thirds();
            rate::enter_scene(scene);
        }
        G<int>(0x0607ebc0) = scene;
        // 1 << scene, built as the SH-2 code does (shifts by 16, 8, 6 and 1).
        std::uint32_t mask = 1;
        int n = scene;
        if (n > 15) {
            mask = 0x10000;
            n -= 16;
        }
        if (n > 7) {
            mask <<= 8;
            n -= 8;
        }
        if (n > 5) {
            mask <<= 6;
            n -= 6;
        }
        for (; n != 0; --n) mask <<= 1;
        G<uint>(0x0607ebc4) = mask;
        // (A count of ticks, sub-step 0 at 60 (D0007): its readers blink, alternate and wobble at the tick's pace.)
        if (rate::full()) G<int>(0x0607ebc8) += 1;
        ++rate::state().passes;
        call(G<uint>(0x0600307c + 4 * std::uint32_t(scene)));
    }
}

// 0x060030fc: boot initialisation: clock change, SMPC RESENAB, BSS clears, library and hardware set-up, sound
// start, interrupt unmask, then scene 2 (the attract race).
void f_060030fc() {
    call(G<uint>(0x06000320), 1);  // BIOS: change the system clock (352 mode)
    smpc_command(0x19);            // RESENAB: the reset button raises an NMI
    // Two BSS ranges, bounds from the literal pool.
    for (Ptr<undefined4> p(G<uint>(0x06059c4c).get()); p < Ptr<undefined4>(G<uint>(0x06059c50).get()); ++p) *p = 0;
    for (Ptr<undefined4> p(G<uint>(0x06059c54).get()); p < Ptr<undefined4>(G<uint>(0x06059c58).get()); ++p) *p = 0;
    f_0603bf7c(0);
    f_06034e58();
    call(G<uint>(0x06000344), 0xffffffff, 0x83);  // BIOS SCU mask: mask vblank-in, vblank-out and SMPC
    f_06012cf4();
    f_06003274();
    f_06004a98();
    f_06012e6a();
    f_06003218();
    f_06018ee4();
    call(G<uint>(0x06000344), 0xffffff7c, 0);  // BIOS SCU mask: unmask vblank-in, vblank-out and SMPC
    f_06005174();
    f_0601f936();
    f_0601492c();
    f_060149e0();
    G<int>(0x0605ad10) = 2;
}

// 0x06003218: the master's FRT input-capture interrupt (vector 0x65, the slave's "job done" signal) to 0x060072e4,
// and the FRT set up for it: input capture interrupt on (TIER), rising edge (TCR/TOCR), compare value 0x0166.
void f_06003218() {
    set_cpu_vector(0x65, 0x060072e4);
    G<byte>(0xfffffe10) = byte((G<byte>(0xfffffe10).get() & 0x0f) | 8);
    G<byte>(0xfffffe11) = byte(G<byte>(0xfffffe11).get() | 1);
    G<byte>(0xfffffe16) = byte(G<byte>(0xfffffe16).get() & 0xfc);
    G<byte>(0xfffffe17) = byte(G<byte>(0xfffffe17).get() & 0xef);
    G<byte>(0xfffffe14) = 1;
    G<byte>(0xfffffe15) = 0x66;
    G<byte>(0xfffffe12) = 0;
    G<byte>(0xfffffe13) = 0;
}

// 0x06003274: the CPU exception handlers for both SH-2s (illegal instruction 4, illegal slot 6, address error 9;
// 0x100 + n is the slave's): 0x06028218, 0x06028230, 0x06028248. They show an error screen; the port never raises
// these exceptions, so the handlers are only installed.
void f_06003274() {
    set_cpu_vector(4, 0x06028218);
    set_cpu_vector(6, 0x06028230);
    set_cpu_vector(9, 0x06028248);
    set_cpu_vector(0x104, 0x06028218);
    set_cpu_vector(0x106, 0x06028230);
    set_cpu_vector(0x109, 0x06028248);
}

// 0x060032d4: writes the string at 0x06059ece (as map characters + 0xf000) at three places of the map of table entry 8.
void f_060032d4() {
    f_060283e0(8, 0, short(-0x1000), Ptr<char>(0x06059ece));
    f_060283e0(8, 0xd00, short(-0x1000), Ptr<char>(0x06059ece));
    f_060283e0(8, 0xd80, short(-0x1000), Ptr<char>(0x06059ece));
}

// 0x0600330a: three map blocks (0x06028400, map table entry 12) from the (source, add) word pairs at 0x06063ab8,
// 0x06063ac8 and 0x06063ac0 at offsets 0xbc8, 0xc6 and 0xc02, the add being the pair's second word plus 0x3000,
// 0x4000 and 0x5000.
void f_0600330a() {
    f_06028400(0xc, Ptr<short>(G<uint>(0x06063ab8)), 0xbc8, int(G<uint>(0x06063abc)) + 0x3000);
    f_06028400(0xc, Ptr<short>(G<uint>(0x06063ac8)), 0xc6, int(G<uint>(0x06063acc)) + 0x4000);
    f_06028400(0xc, Ptr<short>(G<uint>(0x06063ac0)), 0xc02, int(G<uint>(0x06063ac4)) + 0x5000);
}

// 0x0600338c: the frame counter's text strip on map entry 12 at row `row` (offset (row * 64 + 11) * 2): with bit 4 of
// `flags` clear a string drawn with the font record 0x60 (0x060284ae, string 0x0605acdd); otherwise, unless bit 0x200 of
// the pad word 0x06063da0 is set, the map block at 0x06063ad0 (0x06028400) added 0x5000 + the word 0x06063ad4.
void f_0600338c(uint flags, int row) {
    if ((flags & 4) == 0) {
        f_060284ae(0xc, (row * 0x40 + 0xb) * 2, 0x60, Ptr<char>(0x0605acdd));
        return;
    }
    if ((G<ushort>(0x06063da0).get() & 0x200) != 0) return;
    f_06028400(0xc, Ptr<short>(G<uint>(0x06063ad0)), (row * 0x40 + 0xb) * 2, int(G<uint>(0x06063ad4).get()) + 0x5000);
}

// 0x060033e6: the ghost caption at 0x0c04 of screen 8: "REPLAY" (0x06044638) with bit 2 of 0x0607ebc8, else the
// blank 0x0605acf0.
void f_060033e6() {
    const std::uint32_t text = (G<uint>(0x0607ebc8).get() & 4) != 0 ? 0x06044638u : 0x0605acf0u;
    f_060284ae(8, 0xc04, 0x90, Ptr<char>(text));
}

// 0x06003430: writes a map block (0x06028400, map table entry 4): from the pair of words at 0x06063798 (source, add)
// at offset 0x900, or, when the flag 0x06083255 is set, from 0x06063790 at offset 0x490. A tail call.
void f_06003430() {
    if (G<byte>(0x06083255) == 0) f_06028400(4, Ptr<short>(G<uint>(0x06063798)), 0x900, int(G<uint>(0x0606379c)));
    else f_06028400(4, Ptr<short>(G<uint>(0x06063790)), 0x490, int(G<uint>(0x06063794)));
}

// 0x06003466: loads a scroll-screen graphic set (compressed data to VDP2 VRAM): 0x60 bytes of colour RAM 0x25f00800
// copied to 0x25f00200, then three unpacks (0x06028654), the last two to the map pointer at 0x060612ac and +0x2000.
void f_06003466() {
    f_0602761e(0x25f00200, 0x25f00800, 0x60);
    f_06028654(Ptr<byte>(0x25e4363c), Ptr<byte>(0x25e34000));
    f_06028654(Ptr<byte>(0x25e40000), Ptr<byte>(G<uint>(0x060612ac)));
    f_06028654(Ptr<byte>(0x25e407f0), Ptr<byte>(G<uint>(0x060612ac) + 0x2000));
}

// 0x060034d4: course 1's scroll-screen graphic set, as 0x06003466: 0xe0 bytes of colour RAM 0x25f00860 copied to
// 0x25f00200, then three unpacks (0x06028654), the last two to the map pointer at 0x060612ac and +0x2000.
void f_060034d4() {
    f_0602761e(0x25f00200, 0x25f00860, 0xe0);
    f_06028654(Ptr<byte>(0x25e497e4), Ptr<byte>(0x25e34000));
    f_06028654(Ptr<byte>(0x25e4108c), Ptr<byte>(G<uint>(0x060612ac)));
    f_06028654(Ptr<byte>(0x25e41a24), Ptr<byte>(G<uint>(0x060612ac) + 0x2000));
}

// 0x06003508: course 2's scroll-screen graphic set, as 0x060034d4: 0x100 bytes of colour RAM 0x25f00940 copied to
// 0x25f00200, then three unpacks (0x06028654), the last two to the map pointer at 0x060612ac and +0x2000.
void f_06003508() {
    f_0602761e(0x25f00200, 0x25f00940, 0x100);
    f_06028654(Ptr<byte>(0x25e4efec), Ptr<byte>(0x25e34000));
    f_06028654(Ptr<byte>(0x25e42300), Ptr<byte>(G<uint>(0x060612ac)));
    f_06028654(Ptr<byte>(0x25e42c78), Ptr<byte>(G<uint>(0x060612ac) + 0x2000));
}

// 0x06003578: copies the boot graphics to video memory: colour RAM, then VDP2 VRAM blocks (bank A0 at 0x25e00000 and
// the character banks 0x25e3.... to 0x25e7....) and the work-RAM tables at 0x060ee300.., each from its place in low
// work RAM, through 0x0602761e / 0x06027630 (copy routines, 0x06027630 for VRAM).
void f_06003578() {
    f_0602761e(0x25f00800, 0x060481ac, 0x240);
    f_06027630(0x25e00000, 0x002cf108, 0x1000);
    G<uint>(0x25e20000) = 0;  // the SH-2 loop stores 0 four times to this VRAM word
    f_06027630(0x25e4363c, 0x002d1498, 0x000061a8);
    f_06027630(0x25e497e4, 0x002d7640, 0x00005808);
    f_06027630(0x25e4efec, 0x002dce44, 0x00008094);
    f_06027630(0x25e40000, 0x002e4ed8, 0x7f0);
    f_06027630(0x25e407f0, 0x002e56c8, 0x89c);
    f_06027630(0x25e4108c, 0x002e5f64, 0x998);
    f_06027630(0x25e41a24, 0x002e68fc, 0x8dc);
    f_06027630(0x25e42300, 0x002e71d8, 0x978);
    f_06027630(0x25e42c78, 0x002e7b50, 0x9c4);
    f_06027630(0x25e61cec, 0x002bf370, 0x000048e8);
    f_06027630(0x25e665d4, 0x002c3c58, 0x000043f8);
    f_06027630(0x25e6a9cc, 0x002c8050, 0x00004ff8);
    f_06027630(0x25e60000, 0x002cd41c, 0x9a4);
    f_06027630(0x25e609a4, 0x002cddc0, 0x9a4);
    f_06027630(0x25e61348, 0x002ce764, 0x9a4);
    f_06027630(0x25e6f9c4, 0x002a0400, 0x0000147c);
    f_06027630(0x25e70e40, 0x002a187c, 0x00001354);
    f_06027630(0x25e72194, 0x002aeab0, 0x00001a04);
    f_06027630(0x25e73b98, 0x002b7114, 0x5c0);
    f_06027630(0x25e74158, 0x002b76d0, 0x9a4);
    f_06027630(0x25e74afc, 0x002b8074, 0xc34);
    f_06027630(0x25e75730, 0x002b8b10, 0x2bc);
    f_0602761e(0x25e759ec, 0x002a8f84, 0x3f0);
    f_0602761e(0x25e75ddc, 0x002a9374, 0x3f0);
    f_06027630(0x25e76174, 0x002e8514, 0x88);
    f_06027630(0x25e761fc, 0x002e859c, 0xd00);
    f_06027630(0x25e76efc, 0x002e929c, 0xc1c);
    f_06027630(0x25e77b18, 0x002e9eb8, 0x00003650);
    f_0602761e(0x060ee300, 0x002aaa54, 0x4d4);
    f_0602761e(0x060ee7d4, 0x002aaf28, 0x4d4);
    f_0602761e(0x060eeca8, 0x002ab3fc, 0x4d4);
    f_0602761e(0x060ef17c, 0x002ab8d0, 0x4d4);
    f_0602761e(0x060ef650, 0x002abda4, 0x4d4);
    f_0602761e(0x060efb24, 0x002cd048, 0x3d4);
    f_06027630(0x25e33ad8, 0x002b9bc4, 0x528);
    f_06027630(0x25e33764, 0x002ba0ec, 0x228);
    f_06027630(0x25e3398c, 0x002efeec, 0x14c);
    f_06027630(0x25e7b168, 0x002a7ec4, 0x834);
}

// 0x060038d4: copies the game's palettes to VDP2 colour RAM (0x25f00000 and following, by 0x0602766c).
void f_060038d4() {
    f_0602766c(0x25f00000, 0x0604814c, 0x60);
    f_0602766c(0x25f00060, 0x0604848c, 0x40);
    f_0602766c(0x25f000a0, 0x060484cc, 0x20);
    f_0602766c(0x25f000e0, 0x060485ac, 0x20);
    f_0602766c(0x25f00100, 0x0604892c, 0x20);
    f_0602766c(0x25f00120, 0x060488ec, 0x20);
    f_0602766c(0x25f00140, 0x0604890c, 0x20);
    f_0602766c(0x25f00160, 0x0605cdbc, 0x20);
    f_0602766c(0x25f001a0, 0x060487ec, 0x20);
    f_0602766c(0x25f001c0, 0x060483ec, 0x40);
    f_0602766c(0x25f00600, 0x0604848c, 0x40);
    f_0602766c(0x25f00660, 0x0604888c, 0x60);
    f_0602766c(0x25f007a0, 0x060487ec, 0x20);
    f_0602766c(0x25f007c0, 0x060483ec, 0x40);
}

// 0x060039c8: the palette for colour RAM 0x25f00400: 0x60 bytes of the table 0x0605c97c entry for 0x06078868, or, when
// the flag 0x06083255 is set, 0x20 bytes of the table 0x0605ca4c entry for 0x0607eab8.
void f_060039c8() {
    if (G<byte>(0x06083255) == 0) f_0602766c(0x25f00400, G<uint>(0x0605c97c + G<uint>(0x06078868) * 4), 0x60);
    else f_0602766c(0x25f00400, G<uint>(0x0605ca4c + G<uint>(0x0607eab8) * 4), 0x20);
}

// 0x060039f2: the other palette for colour RAM 0x25f00400 (course 1's second scenery set): 0x60 bytes of the table
// 0x0605c97c entry 10 + 0x06078868, or, when the flag 0x06083255 is set, 0x20 bytes of the table 0x0605ca4c entry
// 2 + 0x0607eab8.
void f_060039f2() {
    if (G<byte>(0x06083255) == 0) f_0602766c(0x25f00400, G<uint>(0x0605c97c + (G<uint>(0x06078868) + 10) * 4), 0x60);
    else f_0602766c(0x25f00400, G<uint>(0x0605ca4c + (G<uint>(0x0607eab8) + 2) * 4), 0x20);
}

// 0x06003a3c: loads the game's graphics tables at boot: the work-area counters, then each table through
// 0x06004f14 (VDP2 character data to 0x25e00000 or 0x25e20000, with the lookup tables copied to the work area at
// 0x060f0000 when bit 4 is set) and 0x0600508a (table entries without character data).
void f_06003a3c() {
    G<uint>(0x06063d94) = 0;
    G<uint>(0x06063d90) = 0x060f0000;
    G<uint>(0x06059f10) = 0;
    G<uint>(0x06059f18) = 0x80;
    G<uint>(0x06059f1c) = 1;
    f_06004f14(Ptr<short>(0x06059ec8), 8, 0x002d0868, 0x96);
    f_06004f14(Ptr<short>(0x06059ec8), 8, 0x002d0108, 0xa2);
    f_06004f14(Ptr<short>(0x002be5f0), 4, 0x060430ce, 0x3f);
    f_06004f14(Ptr<short>(0x06059ec8), 8, 0x002d11a4, 0x61);
    f_06004f14(Ptr<short>(0x002a86f8), 0xc, 0x002a0000, 0x45);
    f_06004f14(Ptr<short>(0x002ac382), 4, 0x002a7d64, 0xb);
    f_06004f14(Ptr<short>(0x002ac390), 4, 0, 0);
    f_06004f14(Ptr<short>(0x002aa0b0), 0xc, 0x002a3784, 0x34);
    f_06004f14(Ptr<short>(0x060ef650), 9, 0x002a6bcc, 0xc9);
    f_06004f14(Ptr<short>(0x060ee300), 9, 0x002a3910, 0x2ea);
    f_06004f14(Ptr<short>(0x060ee7d4), 8, 0, 0);
    f_06004f14(Ptr<short>(0x060eeca8), 8, 0, 0);
    f_06004f14(Ptr<short>(0x060ef17c), 8, 0, 0);
    f_06004f14(Ptr<short>(0x002b4d1c), 0xc, 0x002ada4c, 0x1bb);
    f_06004f14(Ptr<short>(0x002b4d50), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b4d84), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b4de4), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b510a), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b517a), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b4db8), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b4eac), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b4ff8), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b5054), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b50b2), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b7082), 4, 0x002b43ec, 0x14);
    f_06004f14(Ptr<short>(0x002b709a), 4, 0, 0);
    f_06004f14(Ptr<short>(0x06059ec8), 9, 0x002b0910, 0xdb);
    f_06004f14(Ptr<short>(0x06059ec8), 9, 0x002b121c, 0x13c);
    f_06004f14(Ptr<short>(0x06059ec8), 8, 0x002b3550, 0x19);
    f_06004f14(Ptr<short>(0x06059ec8), 9, 0x002becfc, 0x106);
    f_06004f14(Ptr<short>(0x002b625e), 0xc, 0x002b2300, 0x16a);
    f_06004f14(Ptr<short>(0x002b616e), 0xc, 0x002b04b4, 0x57);
    f_06004f14(Ptr<short>(0x002b61c2), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b6216), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b6c02), 0xc, 0x002b36b4, 0x116);
    f_06004f14(Ptr<short>(0x002b6c92), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b6d22), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b6db2), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b6e42), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b6ed2), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b6f62), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b6ff2), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002be684), 0xc, 0x002b8ea8, 0x52);
    f_06004f14(Ptr<short>(0x002be6e8), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002be71c), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002be780), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002be7b4), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b49cc), 0xc, 0x002acb58, 0x220);
    f_06004f14(Ptr<short>(0x002b4a80), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b4ab4), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b4ae8), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b4b1c), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b4b50), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b4b84), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b4bb8), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b4bec), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b4c20), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b4c54), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b4c64), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b4c70), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b4cac), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b4cc8), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b4ce4), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002b4d00), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x06059ec8), 8, 0, 0);
    f_0600508a(Ptr<ushort>(0x002a8964), 0xa00, 4);
    f_0600508a(Ptr<ushort>(0x002a8ab8), 0xa00, 4);
    f_0600508a(Ptr<ushort>(0x002a8c74), 0xa00, 4);
    f_0600508a(Ptr<ushort>(0x002a8dc8), 0xa00, 4);
    f_06004f14(Ptr<short>(0x002b4918), 0xd, 0x002ac63c, 0x49);
    f_06004f14(Ptr<short>(0x002b7082), 5, 0x002b43ec, 0x14);
    f_06004f14(Ptr<short>(0x002b709a), 4, 0, 0);
    f_06004f14(Ptr<short>(0x002be7dc), 0xc, 0x002b9194, 0x10);
    f_06004f14(Ptr<short>(0x002be7ec), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002be7fc), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002be80c), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002be80c), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x06059ec8), 0, 0, 0);
    f_06004f14(Ptr<short>(0x002be672), 4, 0x002b8dc8, 7);
    f_06004f14(Ptr<short>(0x002be81c), 0xc, 0x002b9244, 0x26);
    f_06004f14(Ptr<short>(0x002be834), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002be84c), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002be864), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002be87c), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002be888), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002be894), 4, 0x002b943c, 0x1b);
    f_06004f14(Ptr<short>(0x002be8b4), 4, 0, 0);
    f_06004f14(Ptr<short>(0x002be8d2), 0xc, 0x002b979c, 0x17);
    f_0600508a(Ptr<ushort>(0x002b51ea), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002b5b8e), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002b5f02), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002bdb00), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002bdbc4), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002bdc04), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002bdc50), 0xc4f, 4);
    f_0600508a(Ptr<ushort>(0x002be098), 0xd7d, 4);
    f_0600508a(Ptr<ushort>(0x002be10c), 0xd7d, 4);
    f_0600508a(Ptr<ushort>(0x002be180), 0xd7d, 4);
    f_0600508a(Ptr<ushort>(0x002be1f4), 0xd7d, 4);
    f_0600508a(Ptr<ushort>(0x002be268), 0xd7d, 4);
    f_0600508a(Ptr<ushort>(0x002be2dc), 0xd7d, 4);
    f_0600508a(Ptr<ushort>(0x002be350), 0xd7d, 4);
    f_0600508a(Ptr<ushort>(0x002be3c4), 0xd7d, 4);
    f_0600508a(Ptr<ushort>(0x002be438), 0xd7d, 4);
    f_0600508a(Ptr<ushort>(0x002be4ac), 0xd7d, 4);
    f_0600508a(Ptr<ushort>(0x002be520), 0xe4c, 4);
    f_0600508a(Ptr<ushort>(0x002be54c), 0xe4c, 4);
    f_0600508a(Ptr<ushort>(0x002be588), 0xe4c, 4);
    f_0600508a(Ptr<ushort>(0x002be5c4), 0xe4c, 4);
    f_06004f14(Ptr<short>(0x002ac278), 0xc, 0x002a7643, 0x77);
    f_06004f14(Ptr<short>(0x002ac2ea), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002ac2a6), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002ac326), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002be90e), 0xc, 0x002b98f0, 0x3c);
    f_06004f14(Ptr<short>(0x002be944), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002be97a), 0xc, 0, 0);
    f_06004f14(Ptr<short>(0x002be9b0), 0xc, 0, 0);
    f_0600508a(Ptr<ushort>(0x002ed748), 0xa00, 4);
    f_0600508a(Ptr<ushort>(0x002ee0ec), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee1b0), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee2b4), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee3b8), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee454), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee4f0), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee510), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee53c), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee56c), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee594), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee5a8), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee5c4), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee5d8), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee600), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee620), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee648), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee72c), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee738), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee744), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee770), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee79c), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee7c8), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee7f4), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee820), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee84c), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee878), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee8a4), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee8d0), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee8fc), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee928), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee954), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee980), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee9ac), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee9c8), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee9de), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ee9f4), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002eea10), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002eea2c), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002eea3c), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002eea48), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002eea6a), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002eea86), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002eeab2), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002eeac2), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002eead6), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002eeafe), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002eeb0e), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002eeb22), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002eeb4a), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002eeb60), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002eeb76), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002ef51a), 0xbb8, 4);
    f_0600508a(Ptr<ushort>(0x002be9e6), 0xbb8, 4);
    f_06004f14(Ptr<short>(0x060438ce), 9, 0x002bcf4c, 0xa2);
    f_06004f14(Ptr<short>(0x06044272), 9, 0x002ba314, 0x1c8);
    f_0600508a(Ptr<ushort>(0x002beb8e), 0xe95, 4);
    f_0600508a(Ptr<ushort>(0x002bec32), 0xe95, 4);
    f_0600508a(Ptr<ushort>(0x002becea), 0xe95, 4);
    f_06004f14(Ptr<short>(0x002b70ca), 0xc, 0x002b47ac, 0x1f);
    f_06004f14(Ptr<short>(0x002b70b2), 5, 0x002b466c, 0xa);
    f_06004f14(Ptr<short>(0x0605e148), 0, 0x0605e0e8, 3);
    f_06004f14(Ptr<short>(0x0605e150), 0, 0, 0);
    f_06004f14(Ptr<short>(0x002efebe), 4, 0x002ed508, 0x12);
    f_0600508a(Ptr<ushort>(0x002ac3a0), 0xb5e, 4);
    f_0600508a(Ptr<ushort>(0x002ac4bc), 0xb5e, 4);
    f_06004f14(Ptr<short>(0x06059df8), 0, 0x06059e08, 6);
}

}  // namespace spe::game
