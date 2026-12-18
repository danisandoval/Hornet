// 0x06018000-0x06018FFF.
#include "game/functions.h"
#include "game/rate.h"

namespace spe::game {

// 0x06018eac: the CD drive's state: the low five bits of the CDC periodic status byte.
uint f_06018eac() {
    SatStack frame;
    Ptr<byte> status = frame.alloc<byte>(16);
    f_060349c4(status);
    return status[0] & 0x1f;
}

// 0x06018634: clears the lap-display words at 0x0605be1c..38 that the course uses: course 0 clears 0x20..0x2a and
// 0x36, 0x38; course 1 also 0x1c and 0x1e (with 0x36, 0x38); course 2 only 0x36 and 0x38.
void f_06018634() {
    const std::uint32_t course = G<uint>(0x0607ead8);
    if (course == 0) {
        for (std::uint32_t a = 0x0605be20; a <= 0x0605be28; a += 2) G<ushort>(a) = 0;
        G<ushort>(0x0605be2a) = 0;
    } else if (course == 1) {
        G<ushort>(0x0605be1c) = 0;
        G<ushort>(0x0605be1e) = 0;
    } else if (course != 2) {
        return;
    }
    G<ushort>(0x0605be36) = 0;
    G<ushort>(0x0605be38) = 0;
}

// 0x06018738: course 0's race init (the table at 0x0605d1bc): the loaded course files (at 0x00200000, 0x00240000,
// ...) copied to their work areas (0x060d5840, 0x060c6000, 0x060d6900, 0x060a6000, 0x060bf000, 0x060c2000, 0x002f8000),
// eight pointers at 0x06085fd0 made from the offsets at 0x0605d1dc plus 0x060d6900, the course's textures (0x06012e08)
// and the sprite registry (0x0602304c).
void f_06018738() {
    f_06027630(0x060d5840, 0x00200000, 0x7dc);
    f_06027630(0x060c6000, 0x002007dc, 0x3100);
    f_06027630(0x060d6900, 0x002038dc, 0x4f80);
    f_06027630(0x060a6000, 0x00240000, 0x18000);
    f_06027630(0x060bf000, 0x0024a660, 0x3000);
    f_06027630(0x060c2000, 0x00246660, 0x4000);
    f_06027630(0x002f8000, 0x0024b108, 0x3000);
    for (std::uint32_t k = 0; k < 8; ++k) G<uint>(0x06085fd0 + k * 4) = 0x060d6900 + G<uint>(0x0605d1dc + k * 4);
    f_06012e08(int(G<uint>(0x0607ead8)));
    f_0602304c();
}

// 0x06018278: course 1's secret on pad 1's new presses 0x06063d9a, while 0x0605be1c is clear: the step 0x0605be1e moves
// on when the press has bit 1 << (the byte at 0x06048120 + step) (0x06035280), else it restarts; at step 7 it is
// cleared, 0x0605be1c set and sprite slot [0x06069bb6] of 0x06063f64 gets 0x06089e3c and +6 = 0x460. The SH-2's r0 is
// not used by its caller.
short f_06018278() {
    const std::uint32_t pressed = G<ushort>(0x06063d9a).get();
    if (G<ushort>(0x0605be1c).get() != 0 || pressed == 0) return 0;
    const std::uint32_t step = G<ushort>(0x0605be1e).get();
    if ((f_06035280(1, G<byte>(0x06048120 + step).get()) & pressed) == 0) {
        G<ushort>(0x0605be1e) = 0;
        return 0;
    }
    G<ushort>(0x0605be1e) = ushort(G<ushort>(0x0605be1e).get() + 1);
    if (G<ushort>(0x0605be1e).get() == 7) {
        G<ushort>(0x0605be1e) = 0;
        G<ushort>(0x0605be1c) = 1;
        const std::uint32_t s = 0x06063f64 + 8u * G<ushort>(0x06069bb6).get();
        G<uint>(s) = G<uint>(0x06089e3c).get();
        G<ushort>(s + 6) = 0x460;
    }
    return 0;
}

// 0x06018834: course 1's race init (the table at 0x0605d1bc), as 0x06018738 with course 1's file layout: the loaded
// course files copied to their work areas, the eight pointers at 0x06085fd0 from the offsets at 0x0605d1fc plus
// 0x060d6900, the course's textures (0x06012e08) and its sprite registry (0x06023290).
void f_06018834() {
    f_06027630(0x060d5840, 0x00200000, 0xcc8);
    f_06027630(0x060c6000, 0x00200cc8, 0x7a00);
    f_06027630(0x060d6900, 0x002086c8, 0xbd00);
    f_06027630(0x060a6000, 0x00240000, 0x19000);
    f_06027630(0x060bf000, 0x0025c0b8, 0x3000);
    f_06027630(0x060c2000, 0x002580b8, 0x4000);
    f_06027630(0x002f8000, 0x0025dfe8, 0x3000);
    for (std::uint32_t k = 0; k < 8; ++k) G<uint>(0x06085fd0 + k * 4) = 0x060d6900 + G<uint>(0x0605d1fc + k * 4);
    f_06012e08(int(G<uint>(0x0607ead8)));
    f_06023290();
}

// 0x06018938: course 2's race init (the table at 0x0605d1bc), as 0x06018834 with course 2's file layout: the loaded
// course files copied to their work areas, the eight pointers at 0x06085fd0 from the offsets at 0x0605d21c plus
// 0x060d6900, the course's textures (0x06012e08) and its sprite registry (0x06023574).
void f_06018938() {
    f_06027630(0x060d5840, 0x00200000, 0x10a0);
    f_06027630(0x060c6000, 0x002010a0, 0xf800);
    f_06027630(0x060d6900, 0x002108a0, 0x17a00);
    f_06027630(0x060a6000, 0x00240000, 0x19000);
    f_06027630(0x060bf000, 0x0025c598, 0x3000);
    f_06027630(0x060c2000, 0x00258598, 0x4000);
    f_06027630(0x002f8000, 0x0025eea0, 0x3000);
    for (std::uint32_t k = 0; k < 8; ++k) G<uint>(0x06085fd0 + k * 4) = 0x060d6900 + G<uint>(0x0605d21c + k * 4);
    f_06012e08(int(G<uint>(0x0607ead8)));
    f_06023574();
}

// 0x06018166: course 2's animated scenery, drawn by the master after its cell walk (0x06006868). The counter 0x0605be2c
// counts up; sprite slots [0x06069b04] and [0x06069b1c] of the table at 0x06063f64 move on 0x90 per field for five
// fields, then restart from 0x06089e28 (0x06089e2c once the player's section, +0x21c of 0x0607e944, reaches
// 0x06063f28 - 1) and 0x06089e30; slot [0x06069b04]'s +6 is 0x534 before that section, 0x56c from it. Then the
// rotating model: 0x060185d8 when bit 0x800000 of 0x0607ebc4 is set, else 0x06018320.
void f_06018166() {
    constexpr std::uint32_t kSlots = 0x06063f64;
    auto slot = [](std::uint32_t index_at) { return kSlots + 8u * G<ushort>(index_at).get(); };
    // At 60 (D0007 step 10): the counter and the sprite slots' frames once a tick (sub-step 0).
    const bool tick = rate::full();
    if (tick) G<short>(0x0605be2c) = short(G<short>(0x0605be2c).get() + 1);
    const bool before = G<uint>(G<uint>(0x0607e944) + 0x21c).get() < G<uint>(0x06063f28).get() - 1u;
    const std::uint32_t first = before ? G<uint>(0x06089e28).get() : G<uint>(0x06089e2c).get();
    if (!tick) {
    } else if (G<short>(0x0605be2c).get() > 5) {
        G<uint>(slot(0x06069b04)) = first;
        G<uint>(slot(0x06069b1c)) = G<uint>(0x06089e30).get();
        G<short>(0x0605be2c) = 0;
    } else {
        G<int>(slot(0x06069b04)) = G<int>(slot(0x06069b04)).get() + 0x90;
        G<int>(slot(0x06069b1c)) = G<int>(slot(0x06069b1c)).get() + 0x90;
    }
    G<ushort>(slot(0x06069b04) + 6) = before ? 0x534 : 0x56c;
    if ((G<uint>(0x0607ebc4).get() & 0x800000) != 0) f_060185d8();
    else f_06018320();
}

namespace {

// The model shared by 0x06018320 and 0x060185d8: translated to the vector at 0x06048140, turned by 0x38e3 + the
// angle 0x06085fc4 about one axis (0x06026ede) and, for 0x06018320, by 0x06085fc0 about another (0x06026e94); the
// polygons at 0x002babe0 (0x178) with the texture entry 0x06089e98 (0x002bbd80, 0x145).
void course2_model(bool second_turn) {
    f_06026dbc();
    f_06026e2e(G<uint>(0x06048140).get(), G<uint>(0x06048144).get(), G<uint>(0x06048148).get());
    f_06026ede(G<int>(0x06085fc4).get() * int(second_turn) + 0x38e3);
    if (second_turn) f_06026e94(G<int>(0x06085fc0).get());
    f_06031d8c(Ptr<uint>(0x002babe0u), 0x178);
    f_06031a28(0x002bbd80, G<ushort>(0x06089e98).get(), 0x145);
    f_06026df8();
}

}  // namespace

// 0x06018320: course 2's turning model while the current object (0x0607e940) is at course position 0x86..0x9f (+0x1ec);
// elsewhere the angles 0x06085fc0 / 0x06085fc4 and the bytes 0x0605be32 (step), 0x0605be33 (in range), 0x0605be35
// (held) are cleared. In range: 0x0605be34 keeps the last 0x0605be33, which is set; the new presses of pad bit 0x40
// (0x06063d98 against 0x0605be30, which keeps the bit). 0x0605be35 is set when 0x0605de3c is set, or on entering the
// range with bit 3 of the object's byte +3 clear on a field where 0x0605a010 & 0x3f is 0. Without 0x06085ff4, a press
// while the object's +8 is 0 steps the angles: step 0 turns 0x06085fc4 by 0x1000 up to 0x10000 (then both 0x8000,
// step 1), step 1 turns it on to 0x18000 with 0x06085fc0 at 0x8000 (then both 0, step 2), later steps hold both at 0.
// With 0x06085ff4 the turn runs by itself: step 0 waits for such a press; steps 1-4 turn 0x06085fc4 by 0x100 to 0x10000,
// 0x06085fc0 by 0x200 to 0x8000, 0x06085fc4 to 0x20000, 0x06085fc0 to 0x10000 (wrapping to 0), each then the next
// step; later steps hold both at 0. With 0x0605be35 set both angles are 0x8000. Then the model is drawn.
void f_06018320() {
    constexpr std::uint32_t kStep = 0x0605be32, kHeld = 0x0605be35, kA = 0x06085fc0, kB = 0x06085fc4;
    const std::uint8_t was_in = G<byte>(0x0605be33).get();
    G<byte>(0x0605be34) = was_in;
    const std::uint32_t obj = G<uint>(0x0607e940);
    const int at = G<int>(obj + 0x1ec);
    if (at < 0x86 || at > 0x9f) {
        G<int>(kA) = 0;
        G<int>(kB) = 0;
        G<byte>(0x0605be33) = 0;
        G<byte>(kHeld) = 0;
        G<byte>(kStep) = 0;
        return;
    }
    G<byte>(0x0605be33) = 1;
    const std::uint32_t bit = G<ushort>(0x06063d98).get() & 0x40;
    const std::uint32_t press = (G<ushort>(0x0605be30).get() ^ bit) & bit;
    G<ushort>(0x0605be30) = ushort(bit);
    if (G<byte>(0x0605de3c).get() != 0) {
        G<byte>(kHeld) = 1;
    } else if (((1u ^ was_in) & ((G<byte>(obj + 3).get() & 8) == 0 ? 1u : 0u)) != 0 &&
               (G<uint>(0x0605a010).get() & 0x3f) == 0) {
        G<byte>(kHeld) = 1;
    }
    const bool pressed = G<int>(obj + 8).get() == 0 && press != 0;
    auto next = [] { G<byte>(kStep) = byte(G<byte>(kStep).get() + 1); };
    if (G<byte>(0x06085ff4).get() == 0) {
        if (pressed) {
            switch (G<byte>(kStep).get()) {
            case 0:
                G<int>(kA) = 0;
                G<int>(kB) = G<int>(kB).get() + 0x1000;
                if (G<int>(kB).get() >= 0x10000) {
                    G<int>(kA) = 0x8000;
                    G<int>(kB) = 0x8000;
                    next();
                }
                break;
            case 1:
                G<int>(kA) = 0x8000;
                G<int>(kB) = G<int>(kB).get() + 0x1000;
                if (G<int>(kB).get() >= 0x18000) {
                    G<int>(kA) = 0;
                    G<int>(kB) = 0;
                    next();
                }
                break;
            default:
                G<int>(kA) = 0;
                G<int>(kB) = 0;
                break;
            }
        }
    } else {
        switch (G<byte>(kStep).get()) {
        case 0:
            G<int>(kA) = 0;
            G<int>(kB) = 0;
            if (pressed) next();
            break;
        // (The turn by itself by thirds at 60, D0007 step 10; a press's step stays one press.)
        case 1:
            G<int>(kB) = G<int>(kB).get() + rate::advance(kB, 0x100);
            if (G<int>(kB).get() >= 0x10000) {
                G<int>(kB) = 0x10000;
                next();
            }
            break;
        case 2:
            G<int>(kA) = G<int>(kA).get() + rate::advance(kA, 0x200);
            if (G<int>(kA).get() >= 0x8000) {
                G<int>(kA) = 0x8000;
                next();
            }
            break;
        case 3:
            G<int>(kB) = G<int>(kB).get() + rate::advance(kB, 0x100);
            if (G<int>(kB).get() >= 0x20000) {
                G<int>(kB) = 0x20000;
                next();
            }
            break;
        case 4:
            G<int>(kA) = G<int>(kA).get() + rate::advance(kA, 0x200);
            if (G<int>(kA).get() >= 0x10000) {
                G<int>(kA) = 0;
                next();
            }
            break;
        default:
            G<int>(kA) = 0;
            G<int>(kB) = 0;
            break;
        }
    }
    if (G<byte>(kHeld).get() != 0) {
        G<int>(kA) = 0x8000;
        G<int>(kB) = 0x8000;
    }
    course2_model(true);
}

// 0x060185d8: course 2's model at rest (bit 0x800000 of 0x0607ebc4): drawn only when the byte 0x06083254 is 3.
void f_060185d8() {
    if (G<byte>(0x06083254).get() == 3) course2_model(false);
}

// 0x06018a3c: the race set-up. Two flags from the 0x06078868 count (>= 10, >= 12); on the first run after a scene
// change (0x0605ad08 is 0) the course's line data, its set-up (the table at 0x0605d1bc by course) and polygons are
// loaded; then the colour offsets of the bar/gauge screens, the race table pointers and constants from the course
// tables at 0x06048xxx, the palette copy, a frame wait, and the race's own inits (the table at 0x0605d1cc by course
// and the sub-inits).
void f_06018a3c() {
    const std::uint32_t count = G<uint>(0x06078868);
    G<byte>(0x06083255) = count >= 10 ? 1 : 0;
    G<byte>(0x0607867c) = count >= 12 ? 1 : 0;
    const std::uint32_t course = G<uint>(0x0607ead8);
    if (G<uint>(0x0605ad08) == 0) {
        f_0600736c();
        f_06012db4(int(course));
        call(G<uint>(0x0605d1bc + G<uint>(0x0607ead8) * 4));
        f_06012d7c(int(G<uint>(0x0607ead8)));
        if (G<byte>(0x06078635) == 0) f_06012e7c();
        if (G<ushort>(0x0607ed8c) == 0) f_06018ff8();
    }
    if (G<ushort>(0x0607ed8c) != 0) f_06018ff8();
    if ((G<uint>(0x0607ebc4) & 0x4000) == 0) {
        f_06018ddc(3, 3, 0);
    } else if (G<byte>(0x0605ab18) != 0) {
        const int v = G<char>(0x0605d23c + G<byte>(0x06078648));
        f_06018ddc(std::uint8_t(v), std::uint8_t(v), 15);
    } else if (G<uint>(0x0605ad00) == 2) {
        f_06018e1e(std::uint8_t(G<byte>(0x06078648) + 6));
        SatStack frame;
        Ptr<byte> req = frame.alloc<byte>(20);  // the request record of 0x06034d1c
        G<uint>(req.addr) = 2;
        req[4] = 6;
        req[5] = 1;
        G<uint>(req.addr + 8) = 2;
        req[12] = 9;
        req[13] = 99;
        req[16] = 0x8f;
        f_06034d1c(int(req.addr));
    } else {
        const int v = std::uint8_t(G<byte>(0x06078648) + 6);
        f_06018ddc(std::uint8_t(v), std::uint8_t(v), 15);
    }
    G<uint>(0x0607ebe4) = 0;
    const std::uint32_t c2 = G<uint>(0x0607ead8) * 2;
    G<uint>(0x0607ea9c) = G<ushort>(0x0604806c + c2);
    G<uint>(0x0607eb84) = 0x060d5840;
    G<uint>(0x0607eb88) = 0x060c6000;
    G<uint>(0x06063f3c) = 0x0604800c + G<uint>(0x0607ead8) * 8;
    G<uint>(0x06063f18) = f_06035280(1, G<uint>(0x0604800c + G<uint>(0x0607ead8) * 8) + 1) - 1;
    G<uint>(0x060786ac) = 0;
    G<uint>(0x06063f1c) = 1;
    G<uint>(0x06063f20) = 0;
    G<uint>(0x06063f24) = 0;
    G<uint>(0x06086034) = 0;
    const std::int32_t d6 = std::int8_t(std::int8_t(G<uint>(0x0605ad00)) * 6);
    G<uint>(0x06063f28) = G<ushort>(0x0604805a + c2 + std::uint32_t(d6));
    G<uint>(0x0607ea98) = G<ushort>(0x06048072 + c2);
    G<uint>(0x0607eaa0) = G<ushort>(0x06048024 + c2);
    const std::int32_t e6 = std::int8_t(std::int8_t(G<uint>(0x0605ad0c)) * 6);
    G<uint>(0x0607eaac) = G<ushort>(0x0604802a + c2 + std::uint32_t(d6)) +
                          G<ushort>(0x0604803c + c2 + std::uint32_t(e6)) * G<uint>(0x06063f28);
    f_0602761e(int(0x25c00220 + G<uint>(0x06059ffc) * 8), 0x0605cddc, 0xa0);
    f_060149e0();
    f_060148fc();
    f_06026ce0();
    G<uint>(0x06059f44) = 0;
    f_0600a026();
    G<uint>(0x0605ad08) = 0;
    G<uint>(0x0607e944) = 0x06078900;
    f_06010994();
    f_060038d4();
    f_060039c8();
    call(G<uint>(0x0605d1cc + G<uint>(0x0607ead8) * 4));
    f_060032d4();
    f_06003430();
    f_06014994();
    f_06021128();
}

// 0x06018ec8: the CD-DA input levels: EFSDL 7, EFPAN 0 in the effect-out registers of SCSP slots 16 and 17 (the
// mixer's EXTS 0 and 1 inputs, left and right).
void f_06018ec8() {
    G<byte>(0x25b00217) = 0xe0;
    G<byte>(0x25b00237) = 0xe0;
}

// 0x06018ddc: a CD-DA play request through the CD library (0x06034d1c, a 20-byte request record: word 2 at +0, a at +4,
// 1 at +5, word 2 at +8, b at +12, 99 at +13, c at +16).
void f_06018ddc(undefined1 a, undefined1 b, undefined1 c) {
    SatStack frame;
    Ptr<byte> req = frame.alloc<byte>(20);
    G<uint>(req.addr) = 2;
    req[4] = a;
    req[5] = 1;
    G<uint>(req.addr + 8) = 2;
    req[12] = b;
    req[13] = 99;
    req[16] = c;
    f_06034d1c(int(req.addr));
}

// 0x06018e70: a CD seek (0x06034dea) with an 8-byte record on the stack whose type word is 3 (no position the drive
// model knows: it pauses where it is). Returns the library's result.
undefined4 f_06018e70() {
    SatStack frame;
    Ptr<uint> rec = frame.alloc<uint>(2);
    rec[0] = 3u;
    f_06034dea(int(rec.addr));
    return 0;
}

// 0x06018e1e: a CD library request (0x06034dea) with an 8-byte record: type 2, `a`, 1.
void f_06018e1e(undefined1 a) {
    SatStack frame;
    Ptr<byte> req = frame.alloc<byte>(8);
    G<uint>(req.addr) = 2;
    req[4] = a;
    req[5] = 1;
    f_06034dea(int(req.addr));
}

// 0x06018ee4: sound init. SNDOFF, sound RAM cleared, the SCSP in 512 KiB mode, the driver (SOUNDS.BIN) and the game's
// sound data (GAMED.BIN) loaded, SNDON; then waits for the driver's "OK" at 0x25a02dbc and sends it two set-up
// commands (0x0601d5f4 type 0xf). The SMPC commands complete at once in the port, so the SF waits pass.
void f_06018ee4() {
    while ((G<byte>(0x20100063) & 1) == 1) {
    }
    G<byte>(0x20100063) = 1;
    G<byte>(0x2010001f) = 7;
    while ((G<byte>(0x20100063) & 1) != 0) {
    }
    f_060192b4();
    G<ushort>(0x25b00400) = 0x200;
    f_06012e84();
    f_06012ebc();
    while ((G<byte>(0x20100063) & 1) == 1) {
    }
    G<byte>(0x20100063) = 1;
    G<byte>(0x2010001f) = 6;
    while ((G<byte>(0x20100063) & 1) != 0) {
    }
    while (G<short>(0x25a02dbc) != 0x4f4b) {
    }
    f_0601d5f4(0xf, 0xae0600ff);
    f_0601d5f4(0xf, 0xae0007ff);
    G<uint>(0x06086038) = 0;
    f_06018ec8();
}

// 0x06018fa4: loads the selection screens' sound data: as 0x06018ff8 with SLCTD.BIN (0x06012edc) and only the
// closing command 0xae0001ff.
void f_06018fa4() {
    G<uint>(0x06086050) = 0;
    f_0601d5f4(0xf, 0xae0001ff);
    f_0601d5f4(0xf, 0xae0005ff);
    f_060192e8();
    if (G<uint>(0x06086050) == 0) {
        f_06012edc();
        G<ushort>(0x25a02dbe) = 0;
    }
    f_0601d5f4(0xf, 0xae0001ff);
}

// 0x06018ff8: reloads the game's sound data: two driver commands (0x0601d5f4 type 0xf), a wait for the driver's
// acknowledgement (0x060192e8, which sets 0x06086050 on a time-out); when it came, GAMED.BIN is loaded again and the
// driver word 0x25a02dbe cleared; then two more driver commands.
void f_06018ff8() {
    G<uint>(0x06086050) = 0;
    f_0601d5f4(0xf, 0xae0001ff);
    f_0601d5f4(0xf, 0xae0005ff);
    f_060192e8();
    if (G<uint>(0x06086050) == 0) {
        f_06012ebc();
        G<ushort>(0x25a02dbe) = 0;
    }
    f_0601d5f4(0xf, 0xae0600ff);
    f_0601d5f4(0xf, 0xae0001ff);
}

// 0x06019058: the race end's sound data, as 0x06018ff8 (OVERD.BIN through 0x06012f10), the last two commands in the
// other order (0xae0001ff, then 0xae0600ff).
void f_06019058() {
    G<uint>(0x06086050) = 0;
    f_0601d5f4(0xf, 0xae0001ff);
    f_0601d5f4(0xf, 0xae0005ff);
    f_060192e8();
    if (G<uint>(0x06086050) == 0) {
        f_06012f10();
        G<ushort>(0x25a02dbe) = 0;
    }
    f_0601d5f4(0xf, 0xae0001ff);
    f_0601d5f4(0xf, 0xae0600ff);
}

}  // namespace spe::game
