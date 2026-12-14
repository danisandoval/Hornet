// 0x06014000-0x06014FFF (scroll screen helpers around the VDP2 library).
#include "game/functions.h"

namespace spe::game {

namespace {

// A name entry letter model i (the lists of 0x06062338 / 0x060622c0, as 0x06013948 draws them) and the matrix pop.
void draw_name_letter(std::uint32_t i) {
    f_06031d8c(Ptr<uint>(G<uint>(0x06062338 + i * 4).get()), 4);
    f_06031a28(int(G<uint>(0x060622c0 + i * 4).get()), ushort(G<short>(0x06089e4a).get()), 1);
    G<uint>(0x06089edc) = G<uint>(0x06089edc).get() - 0x30;
}

// The name entry's letter of index i, from "ABCDEFGHIJKLMNOPQRSTUVWXYZ" and the two end marks at 0x0605ad2c.
void pick_letter() { G<uint>(0x06084b20) = G<byte>(0x0605ad2c + G<uint>(0x06084b08).get()).get(); }

}  // namespace

// 0x060140c4: the name entry's next letter: below four letters entered (0x06084b18 <= 3), the cursor letter 0x06084b08
// drawn at the name slot 0x0605ad4c[count] (0, -0x3333, 0x10000 moves), with the wobble 0x06013e12.
void f_060140c4() {
    const std::uint32_t count = G<uint>(0x06084b18);
    if (count > 3) return;
    const std::uint32_t x = G<uint>(0x0605ad4c + count * 4);
    f_06026dbc();
    f_06026e2e(x, 0xffffcccdu, 0x10000);
    f_06026e60(0x10000, 0x10000, 0x10000);
    f_06013e12();
    draw_name_letter(G<uint>(0x06084b08));
}

// 0x0601416c: the name entered so far: each of the three slots below the count 0x06084b18 draws its letter (the bytes
// 0x06084b14..; '.' is model 26, else the letter - 'A') at 0x0605ad4c[slot].
void f_0601416c() {
    f_06026e0c();
    for (std::uint32_t i = 0; i < 3; ++i) {
        if (i >= G<uint>(0x06084b18).get()) continue;
        f_06026dbc();
        f_06026e2e(G<uint>(0x0605ad4c + i * 4).get(), 0xffffcccdu, 0x10000);
        f_06026e60(0x10000, 0x10000, 0x10000);
        const std::uint8_t c = G<byte>(0x06084b14 + i).get();
        const std::uint8_t model = c == '.' ? 26 : std::uint8_t(c - 0x41);
        draw_name_letter(model);
    }
}

// 0x0601424c: the cursor: matrix pushed and moved (0, -0x8000, 0x108f5); its angle word 0x06084af8 eases halfway to the
// cursor letter's (+24 of 0x0605ad5c + 32 * 0x06084b08; the halving rounds toward 0) and its height 0x06084afc by
// half (0x06027552 x 0x8000) toward the letter's height + 0x20c; turned, moved up, turned back, rolled by the frame
// word 0x0607ebc8 & 0x1f << 11, and the cursor model (0x060623ac / 0x06062334) drawn.
void f_0601424c() {
    f_06026e0c();
    f_06026dbc();
    f_06026e2e(0, 0xffff8000u, 0x108f5);
    const std::uint32_t rec = 0x0605ad5c + G<uint>(0x06084b08).get() * 32;
    const int target = G<short>(rec + 24).get();
    const int angle = G<short>(0x06084af8).get();
    int d = target - angle;
    d = (d + (d < 0 ? 1 : 0)) >> 1;
    G<ushort>(0x06084af8) = ushort(angle + d);
    f_06026f2a(G<short>(0x06084af8).get());
    const int step = int(f_06027552(int(G<uint>(rec).get() - G<uint>(0x06084afc).get() + 0x20c), 0x8000));
    G<uint>(0x06084afc) = G<uint>(0x06084afc).get() + std::uint32_t(step);
    f_06026e2e(0, G<uint>(0x06084afc).get(), 0);
    f_06026f2a(-G<short>(0x06084af8).get());
    f_06026ede(int((G<uint>(0x0607ebc8).get() & 0x1f) << 11));
    f_06026e60(0x10000, 0x10000, 0x10000);
    f_06031d8c(Ptr<uint>(G<uint>(0x060623ac).get()), 4);
    f_06031a28(int(G<uint>(0x06062334).get()), ushort(G<short>(0x06089e4a).get()), 1);
    G<uint>(0x06089edc) = G<uint>(0x06089edc).get() - 0x30;
}

// 0x06014360: the letter wheel: the 29 letters, each pushed, moved (0, -0x8000, 0x10000), turned by its angle +24, up
// by its height +0, turned back, the cursor letter (0x06084b08) with the wobble 0x06013e12, scaled 0x4ccc, drawn.
void f_06014360() {
    f_06026e0c();
    for (std::uint32_t i = 0; i < 0x1d; ++i) {
        const std::uint32_t rec = 0x0605ad5c + i * 32;
        f_06026dbc();
        f_06026e2e(0, 0xffff8000u, 0x10000);
        f_06026f2a(G<short>(rec + 24).get());
        f_06026e2e(0, G<uint>(rec).get(), 0);
        f_06026f2a(-G<short>(rec + 24).get());
        if (G<uint>(0x06084b08).get() == i) f_06013e12();
        f_06026e60(0x4ccc, 0x4ccc, 0x4ccc);
        draw_name_letter(i);
    }
}

// 0x0601444c: the seconds left (the timer word 0x06084af0 / 60, 0x06034fe0) as digits on screen 12 (0x06028430).
void f_0601444c() {
    const int seconds = f_06034fe0(60, G<short>(0x06084af0).get());
    f_06028430(0xc, 0x1c8, 0x18, undefined4(seconds));
}

// 0x06014466: the wheel by the analog pad: the cursor 0x06084b08 = (~pad word 0x06063d9c & 0xff) >> 3, at most 28 (the
// old one kept in 0x06084b0c); with three letters entered only the end marks (27 below 15, else 28); a move sounds
// 0xab111dff; the letter 0x06084b20 follows.
void f_06014466() {
    std::uint32_t pos = ((std::uint32_t(G<ushort>(0x06063d9c).get()) ^ 0xffffu) & 0xff) >> 3;
    if (pos > 28) pos = 28;
    G<uint>(0x06084b0c) = G<uint>(0x06084b08).get();
    G<uint>(0x06084b08) = pos;
    if (G<uint>(0x06084b18).get() >= 3) G<uint>(0x06084b08) = int(pos) >= 15 ? 28 : 27;
    if (G<uint>(0x06084b08).get() != G<uint>(0x06084b0c).get()) f_0601d5f4(0, 0xab111dff);
    pick_letter();
}

// 0x0601450c: the wheel by the d-pad: every fourth frame (0x0607ebc8 & 3 = 0) left (0x4000 of the held word
// 0x06063d98) steps the cursor 0x06084b08 down to 0, else right (0x8000) up to 28; with three letters entered it is
// kept on the end marks 27-28; the letter 0x06084b20 follows and a move sounds 0xab111dff.
void f_0601450c() {
    const std::uint32_t old = G<uint>(0x06084b08);
    const std::uint32_t held = G<ushort>(0x06063d98);
    if ((G<uint>(0x0607ebc8).get() & 3) == 0) {
        if ((held & 0x4000) != 0) {
            if (G<uint>(0x06084b08).get() > 0) G<uint>(0x06084b08) = G<uint>(0x06084b08).get() - 1;
        } else if ((held & 0x8000) != 0 && G<uint>(0x06084b08).get() < 28) {
            G<uint>(0x06084b08) = G<uint>(0x06084b08).get() + 1;
        }
    }
    if (G<uint>(0x06084b18).get() >= 3) {
        if (G<uint>(0x06084b08).get() < 27) G<uint>(0x06084b08) = 27;
        else if (G<uint>(0x06084b08).get() > 28) G<uint>(0x06084b08) = 28;
    }
    pick_letter();
    if (old != G<uint>(0x06084b08).get()) f_0601d5f4(0, 0xab111dff);
}

// 0x060145bc: the buttons (edges 0x06063d9a & 0x700): B (0x100) or the back mark (letter 0x7d) deletes the last letter
// (0xab1101ff; with none entered the name bytes are cleared); the end mark (0x7b) ends the entry (0x060146d2); any
// other letter is added, its voice played (0x0605b0fc[letter - 'A'], 0xab1102ff below 'A'), and at three letters the
// cursor goes to the end mark (28) with 0xab111eff.
void f_060145bc() {
    const std::uint32_t edges = G<ushort>(0x06063d9a);
    if ((edges & 0x700) == 0) return;
    const std::uint32_t letter = G<uint>(0x06084b20);
    if ((edges & 0x100) != 0 || letter == 0x7d) {
        if (G<uint>(0x06084b18).get() == 0) {
            for (std::uint32_t a = 0x06084b14; a < 0x06084b18; ++a) G<byte>(a) = 0;
        } else {
            f_0601d5f4(0, 0xab1101ff);
            G<uint>(0x06084b18) = G<uint>(0x06084b18).get() - 1;
            G<byte>(0x06084b14 + G<uint>(0x06084b18).get()) = 0;
        }
        return;
    }
    if (letter == 0x7b) {
        f_060146d2();
        return;
    }
    const std::uint32_t slot = G<uint>(0x06084b18);
    G<uint>(0x06084b18) = slot + 1;
    G<byte>(0x06084b14 + slot) = byte(letter);
    const int voice = int(G<uint>(0x06084b20).get()) - 0x41;
    f_0601d5f4(0, voice < 0 ? 0xab1102ffu : G<uint>(0x0605b0fc + std::uint32_t(voice) * 4).get());
    if (G<uint>(0x06084b18).get() == 3) {
        G<uint>(0x06084b08) = 28;
        f_0601d5f4(0, 0xab111eff);
    }
}

// 0x060146d2: the end of the entry: 0x0607ebcc = 0; the name checked against the names the game knows (0x0601476c,
// its index to 0x06084fb4): state 6 when the name was replaced, else 4; unless bit 0 of 0x06084b10, the four name bytes
// 0x06084b14.. go to the race-time record 0x06085ffc and the best-lap record 0x06086000 (those not null).
void f_060146d2() {
    G<uint>(0x0607ebcc) = 0;
    const std::int8_t r = std::int8_t(f_0601476c(Ptr<uint>(0x06084fb4)));
    G<byte>(0x06084af2) = r != 0 ? 6 : 4;
    if ((G<uint>(0x06084b10).get() & 1) != 0) return;
    for (const std::uint32_t rec : {G<uint>(0x06085ffc).get(), G<uint>(0x06086000).get()}) {
        if (rec == 0) continue;
        for (std::uint32_t k = 0; k < 4; ++k) G<byte>(rec + k) = G<byte>(0x06084b14 + k).get();
    }
}

// 0x0601476c: the name against the 3-letter table at 0x0605b3c4 (ended by 0xff): 0x06084fb8 = 0, 0x0607ebcc = 180;
// at a match of entry n, 0x0607ebcc = 0x0605b164[n]; entries 0 and 1 replace the name by one of four (the frame word
// 0x0607ebc8 & 3) from 0x0605b4a8 + (4n + that) * 3 and give 0xff (the scan stops unless the byte after the
// replacement is 0xff, which gives 0), later entries set 0x06084fb8 = 1 and give 0. *out = the entries scanned; the
// result is 0 when the table ends.
int f_0601476c(Ptr<uint> out) {
    std::uint32_t p = 0x0605b3c4;
    std::uint32_t n = 0;
    std::uint8_t result = 1;
    G<ushort>(0x06084fb8) = 0;
    G<uint>(0x0607ebcc) = 0xb4;
    do {
        int same = 0;
        if (G<byte>(0x06084b14).get() == G<byte>(p).get()) ++same;
        if (G<byte>(0x06084b15).get() == G<byte>(p + 1).get()) ++same;
        if (G<byte>(0x06084b16).get() == G<byte>(p + 2).get()) ++same;
        p += 3;
        if (same == 3) {
            G<uint>(0x0607ebcc) = G<uint>(0x0605b164 + n * 4).get();
            if (n < 2) {
                std::uint32_t m = n >= 43 ? 43 : n;
                const std::int16_t off = std::int16_t(std::int16_t(std::int16_t(m * 4 + (G<uint>(0x0607ebc8).get() & 3)) * 3));
                p = 0x0605b4a8 + std::uint32_t(std::int32_t(off));
                for (std::uint32_t k = 0; k < 3; ++k, ++p) G<byte>(0x06084b14 + k) = G<byte>(p).get();
                result = 0xff;
            } else {
                result = 0;
                G<ushort>(0x06084fb8) = 1;
            }
        }
        ++n;
        if (G<byte>(p).get() == 0xff) result = 0;
    } while (result == 1);
    out[0] = n;
    return int(result);
}

// 0x06014868: selects scroll screen(s) r4 (0x0603850c), sets their scroll position from r5 and r6 (0x06038794) and
// ends the selection (0x06038520).
void f_06014868(undefined4 screen, undefined4 x, undefined4 y) {
    f_0603850c(screen);
    f_06038794(x, y);
    f_06038520();
}

// 0x06014884: selects scroll screen(s) r4, sets their scroll position from r5 and r6 (0x0603853c, not the zoomed
// variant) and ends the selection.
void f_06014884(undefined4 screen, undefined4 x, undefined4 y) {
    f_0603850c(screen);
    f_0603853c(x, y, 0);
    f_06038520();
}

// 0x060148a2: sets the colour offsets of six screens (0x06038bd4 with the masks 0x100, 4, 8, 0x10, 0x20, 1) from
// the signed bytes at 0x0605b71c..0x0605b721.
void f_060148a2() {
    f_06038bd4(0x100, uint(int(G<char>(0x0605b71c).get())));
    f_06038bd4(4, uint(int(G<char>(0x0605b71d).get())));
    f_06038bd4(8, uint(int(G<char>(0x0605b71e).get())));
    f_06038bd4(0x10, uint(int(G<char>(0x0605b71f).get())));
    f_06038bd4(0x20, uint(int(G<char>(0x0605b720).get())));
    f_06038bd4(1, uint(int(G<char>(0x0605b721).get())));
}

// 0x060148fc: the six screens' colour offsets (as 0x060148a2) all set to 0.
void f_060148fc() {
    f_06038bd4(0x100, 0);
    f_06038bd4(4, 0);
    f_06038bd4(8, 0);
    f_06038bd4(0x10, 0);
    f_06038bd4(0x20, 0);
    f_06038bd4(1, 0);
}

// 0x0601492c: sets the colour offsets of the six screens (as 0x060148a2) to fixed values: 4, 1, 5, 6, 7 and 0 for
// the masks 0x100, 4, 8, 0x10, 0x20 and 1.
void f_0601492c() {
    f_06038bd4(0x100, 4);
    f_06038bd4(4, 1);
    f_06038bd4(8, 5);
    f_06038bd4(0x10, 6);
    f_06038bd4(0x20, 7);
    f_06038bd4(1, 0);
}

// 0x06014994: the six screens' colour offsets (as 0x0601492c) set to 4, 1, 0, 6, 7 and 0 for the masks 0x100, 4, 8,
// 0x10, 0x20 and 1.
void f_06014994() {
    f_06038bd4(0x100, 4);
    f_06038bd4(4, 1);
    f_06038bd4(8, 0);
    f_06038bd4(0x10, 6);
    f_06038bd4(0x20, 7);
    f_06038bd4(1, 0);
}

// 0x060149cc: display on: the display-enable bit (0x8000) set in the VDP2 TVMD shadow 0x060a3d88, and the
// shadow marked for copying at vblank.
void f_060149cc() {
    G<ushort>(0x060a3d88) = G<ushort>(0x060a3d88).get() | 0x8000;
    G<ushort>(0x060635ac) = 1;
}

// 0x060149e0: display off: the display-enable bit cleared in the TVMD shadow, marked for copying.
void f_060149e0() {
    G<ushort>(0x060a3d88) = G<ushort>(0x060a3d88).get() & 0x7fff;
    G<ushort>(0x060635ac) = 1;
}

// 0x06014a04: the goal's set-up (scene 0x14): 0x20 bytes of colours (0x06044b64) to VDP1 VRAM 0x260 past the slot
// 0x06059ffc * 8 (0x0602761e); the effects reset (0x060172bc); the goal flag (bit 0 of 0x0607ebf4); the script
// position 0x06085f90 = 0 and 0x06085f94 = 1 (halfwords).
void f_06014a04() {
    f_0602761e(int(G<uint>(0x06059ffc).get() * 8 + 0x25c00260), 0x06044b64, 0x20);
    f_060172bc();
    G<uint>(0x0607ebf4) = G<uint>(0x0607ebf4).get() | 1;
    G<ushort>(0x06085f90) = 0;
    G<ushort>(0x06085f94) = 1;
}

// 0x06014a42: the goal's effects step (scene 0x15): the effect script (0x06014f34) and the effects (0x0601712c).
void f_06014a42() {
    f_06014f34();
    f_0601712c();
}

// 0x06014a74: the race end's screen (scene 0x18): screen priorities (0x100 -> 0, 4 -> 1, 8 -> 1, 0x10 -> 2, 0x20 -> 7,
// 1 -> 0); without 0x06085f8a map 4 on, screen 8 at (0, 0), 0x10 -> 6, 0x06028560 and 0x060032d4, with it the
// replay's frame (0x06020cf4, 0x060078dc); 0x100 -> 4, map 12 on, screens 0x10 and 0x20 at (0, 0); colours: 0x20
// bytes each to colour RAM 0x660, 0x680, 0x6a0, 0x6c0 (0x06044a64..) and to VDP1 VRAM 0x260, 0x280, 0x220, 0x240 past
// eight times 0x06059ffc (0x06044ae4, 0x06044b24, 0x06044b04, 0x06044b44); four pictures unpacked into VDP2 VRAM
// (0x0600511e); the 44 text columns 0x06085640 (0x36 bytes: 1, 25, then 25 blanks 0x20); the effect records cleared
// (0x060172bc) and the result texts (0x060173ac); the skip flag 0x06085f89, script index 0x06085f90 = 0, its wait
// 0x06085f94 = 1; display on (0x060149cc). After a replay's skip (0x0607ed8c == 2 with the goal bit of 0x0607ebf4) the
// script starts at 39 and the player's place (+0x224), best lap (+0x240) and 0x060786a4 come back from 0x06078637,
// 0x06078638 and 0x0607863c.
void f_06014a74() {
    f_06038bd4(0x100, 0);
    f_06038bd4(4, 1);
    f_06038bd4(8, 1);
    f_06038bd4(0x10, 2);
    f_06038bd4(0x20, 7);
    f_06038bd4(1, 0);
    if (G<byte>(0x06085f8a).get() == 0) {
        f_0602853e(4);
        f_06014884(8, 0, 0);
        f_06038bd4(0x10, 6);
        f_06028560();
        f_060032d4();
    } else {
        f_06020cf4();
        f_060078dc();
    }
    f_06038bd4(0x100, 4);
    f_0602853e(12);
    f_06014884(0x10, 0, 0);
    f_06014884(0x20, 0, 0);
    f_0602761e(0x25f00660, 0x06044a64, 0x20);
    f_0602761e(0x25f00680, 0x06044a84, 0x20);
    f_0602761e(0x25f006a0, 0x06044aa4, 0x20);
    f_0602761e(0x25f006c0, 0x06044ac4, 0x20);
    const std::uint32_t vram = 0x25c00000 + G<uint>(0x06059ffc).get() * 8;
    f_0602761e(int(vram + 0x260), 0x06044ae4, 0x20);
    f_0602761e(int(vram + 0x280), 0x06044b24, 0x20);
    f_0602761e(int(G<uint>(0x06059ffc).get() * 8 + 0x25c00220), 0x06044b04, 0x20);
    f_0602761e(int(G<uint>(0x06059ffc).get() * 8 + 0x25c00240), 0x06044b44, 0x20);
    f_0600511e(0x25e73b98, 0x17700, 0, 8);
    f_0600511e(0x25e74158, 0x189e0, 0, 8);
    f_0600511e(0x25e74afc, 0x1afa0, 0, 8);
    f_0600511e(0x25e75730, 0x1c980, 0, 8);
    for (std::uint32_t col = 0; col < 0x2c; ++col) {
        const std::uint32_t rec = 0x06085640 + col * 0x36;
        G<ushort>(rec) = 1;
        G<ushort>(rec + 2) = 0x19;
        for (std::uint32_t row = 0; row < 0x19; ++row) G<ushort>(rec + 4 + row * 2) = 0x20;
    }
    f_060172bc();
    f_060173ac();
    G<byte>(0x06085f89) = 0;
    G<ushort>(0x06085f90) = 0;
    G<ushort>(0x06085f94) = 1;
    f_060149cc();
    if (((G<ushort>(0x0607ed8c).get() == 2 ? 1u : 0u) & G<uint>(0x0607ebf4).get() & 1u) != 0) {
        G<ushort>(0x06085f90) = 0x27;
        const std::uint32_t player = G<uint>(0x0607e944);
        G<int>(player + 0x224) = std::int8_t(G<byte>(0x06078637).get());
        G<uint>(player + 0x240) = G<uint>(0x06078638).get();
        G<uint>(0x060786a4) = G<uint>(0x0607863c).get();
    }
}

// 0x06014d2c: the race end's step (scene 0x19). Start (once, 0x06085f89) skips ahead in the script 0x06085f90: without
// the goal (0x0607ebf4 bit 0) from 12-21 to 32 (34 past 20) with the effect records 8-15 cleared, from 4-21 by 18;
// with the goal from 12-22 to 35 (38 past 20) with records 8-15 cleared, from 4-22 by 19; the wait 0x06085f94 = 1.
// Then the replay's frame (0x06020cf4) while 0x06085f8a is set, the script (0x06014f34), the effects (0x0601712c),
// and the sprite colour words of the eight letters at 0x06063f6a + (0x06085f98 + n) * 8: 0x44 for a letter turned
// (+0x2c not 0, 0x8000 or 0x10000), else 0x4c; the word at (0x06085f98 + 6) * 8 takes 0x48 / 0x50 by the last letter.
void f_06014d2c() {
    if (G<byte>(0x06085f89).get() == 0 && (G<ushort>(0x06063d9a).get() & 0x800) != 0) {
        const std::uint32_t idx = G<ushort>(0x06085f90);
        const bool goal = (G<uint>(0x0607ebf4).get() & 1) != 0;
        const std::uint32_t last = goal ? 23 : 22;  // the skip-to-end range is 12 .. last - 1
        if (idx > 11 && idx < last) {
            G<byte>(0x06085f89) = 1;
            for (std::uint32_t r = 8; r < 16; ++r) f_060172e4(ushort(r));
            G<ushort>(0x06085f94) = 1;
            G<ushort>(0x06085f90) = goal ? (idx > 20 ? 38 : 35) : (idx > 20 ? 34 : 32);
        } else if (idx >= 4 && idx < last) {
            G<byte>(0x06085f89) = 1;
            G<ushort>(0x06085f94) = 1;
            G<ushort>(0x06085f90) = ushort(idx + (goal ? 19 : 18));
        }
    }
    if (G<byte>(0x06085f8a).get() != 0) f_06020cf4();
    f_06014f34();
    f_0601712c();
    const std::uint32_t base = G<uint>(0x06085f98);
    const std::uint32_t last_word = 0x06063f64 + (base + 6) * 8 + 6;
    for (std::uint32_t n = 0; n < 8; ++n) {
        const int v = G<int>(0x06084fc8 + n * 0x44 + 0x2c);
        const bool turned = v != 0 && v != 0x8000 && v != 0x10000;
        G<ushort>(0x06063f64 + (n + base) * 8 + 6) = turned ? 0x44 : 0x4c;
        G<ushort>(last_word) = turned ? 0x48 : 0x50;
    }
}

// 0x06014f34: the effect script. The script by scene: 0x0605b7a6 (to entry 40) in scene 0x19 with the goal,
// 0x0605b821 (to 6) in scene 0x15, else 0x0605b73a (to 35); entries of three bytes: effect type, wait after it,
// parameter. While the index 0x06085f90 is in range (100 ends it), the wait 0x06085f94 counts down by the frame's
// field count 0x0606bdf8; at 0 or below, entries start in free effect records (0x06017372; none free at 17 stops)
// until one with a wait; type 21 ends the script.
void f_06014f34() {
    std::uint32_t script = 0x0605b73a;
    std::uint32_t limit = 0x23;
    if (((G<uint>(0x0605ad10).get() == 0x19 ? 1u : 0u) & G<uint>(0x0607ebf4).get() & 1u) != 0) {
        script = 0x0605b7a6;
        limit = 0x28;
    } else if (G<uint>(0x0605ad10).get() == 0x15) {
        script = 0x0605b821;
        limit = 6;
    }
    const std::uint32_t idx = G<ushort>(0x06085f90);
    if (idx > limit || idx == 100) return;
    G<ushort>(0x06085f94) = ushort(G<ushort>(0x06085f94).get() - G<uint>(0x0606bdf8).get());
    if (G<short>(0x06085f94).get() > 0) return;
    do {
        const std::uint32_t slot = f_06017372(0) & 0xff;
        if (slot == 0x11) return;
        const std::uint32_t rec = 0x06084fc8 + std::uint32_t(std::int16_t(slot * 0x44));
        const std::uint32_t e = script + std::uint32_t(G<ushort>(0x06085f90).get()) * 3;
        G<byte>(rec) = G<byte>(e).get();
        G<byte>(rec + 0x40) = G<byte>(e + 2).get();
        G<ushort>(0x06085f94) = G<byte>(e + 1).get();
        G<ushort>(0x06085f90) = ushort(G<ushort>(0x06085f90).get() + 1);
        if (G<byte>(rec).get() == 0x15) G<ushort>(0x06085f90) = 100;
    } while (G<ushort>(0x06085f94).get() == 0);
}

}  // namespace spe::game
