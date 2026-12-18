// 0x06012000-0x06012FFF: the file loader (GFS, lib_gfs.cpp) and its per-file wrappers.
#include "game/functions.h"
#include "game/rate.h"
#include "game/select_textures.h"

namespace spe::game {

namespace {

// The GFS directory table header the game passes to GFS_Init: GFS_DIR_NAME, 0x50 entries at 0x0608436c.
void set_dir_table() {
    G<int>(0x06084360) = 1;
    G<uint>(0x06084368) = 0x0608436c;
    G<int>(0x06084364) = 0x50;
}

}  // namespace

// 0x06012050: the circuit select's screen priorities (0x06038bd4): NBG1 7, NBG0 6, sprites 5, NBG2 3, RBG0 1 (by the
// game's screen bits 0x10, 8, 0x100, 0x20, 4).
void f_06012050() {
    f_06038bd4(0x10, 7);
    f_06038bd4(8, 6);
    f_06038bd4(0x100, 5);
    f_06038bd4(0x20, 3);
    f_06038bd4(4, 1);
}

// 0x06012080: the mission select's slide-in priorities: 8 at 7, 0x100 at 5, 0x10 at 4.
void f_06012080() {
    f_06038bd4(8, 7);
    f_06038bd4(0x100, 5);
    f_06038bd4(0x10, 4);
}

// 0x0601209e: the mission select's priorities: 0x20 at 7, 8 at 6, 0x100 at 5, 0x10 at 4.
void f_0601209e() {
    f_06038bd4(0x20, 7);
    f_06038bd4(8, 6);
    f_06038bd4(0x100, 5);
    f_06038bd4(0x10, 4);
}

// 0x060120c8: the race intro's camera set-up: 0x06078636 = 1, 0x060788f8 = 0, screen 0x20 off (0x06014884); the
// camera position 0x060788b4 = (0, 0x80000, 0xf3333) and the three 12-byte copies 0x060788cc, 0x060788d8, 0x060788e4
// of (0, 0x20000, 0x53333) (0x060788c0, 0x06035168); the turn 0x060788b0 = 0x1000, 0x060788b2 = 0, 0x060788f0 = 0.
// Course 0 (rolling start): 0x060788ac = 60, 0x060788f4 = 0; else 0x060788ac = 1, 0x060788f4 = 20 and the first
// frame of the standing start's fly-in (0x0601228a, a tail call).
void f_060120c8() {
    G<byte>(0x06078636) = 1;
    G<uint>(0x060788f8) = 0;
    f_06014884(0x20, 0, 0);
    G<uint>(0x060788b4) = 0;
    G<uint>(0x060788b8) = 0x80000;
    G<uint>(0x060788bc) = 0xf3333;
    G<uint>(0x060788c0) = 0;
    G<uint>(0x060788c4) = 0x20000;
    G<uint>(0x060788c8) = 0x53333;
    f_06035168(12, 0x060788cc, 0x060788c0);
    f_06035168(12, 0x060788d8, 0x060788c0);
    f_06035168(12, 0x060788e4, 0x060788c0);
    G<ushort>(0x060788b0) = 0x1000;
    G<ushort>(0x060788b2) = 0;
    G<byte>(0x060788f0) = 0;
    if (G<uint>(0x0607ead8).get() == 0) {
        G<uint>(0x060788ac) = 60;
        G<uint>(0x060788f4) = 0;
        return;
    }
    G<uint>(0x060788ac) = 1;
    G<uint>(0x060788f4) = 20;
    f_0601228a();
}

// 0x060121a8: one frame of the start's break-up off course 0 (scenes 16 and 17 while 0x06078636 is set), by the
// counter 0x060788ac (counted up first): below 20 the text record *0x06063af0 at 0x390 of screen 8 (bank
// *0x06063af4 + 0xb000) and the start signal (0x060125d0); at 20 the call 0xae110eff and the rows 0x390, 0x490 and
// 0x590 blanked (0x0605acf0); 21-40 the four parts fly apart (0x06012344) and are drawn (0x06012400); above 40 the
// intro ends (0x06078636 = 0) with 0xae110fff.
void f_060121a8() {
    G<int>(0x060788ac) = G<int>(0x060788ac).get() + 1;
    if (G<int>(0x060788ac).get() < 0x14) {
        f_06028400(8, Ptr<short>(G<uint>(0x06063af0)), 0x390, int(G<uint>(0x06063af4).get()) + 0xb000);
        f_060125d0();
    }
    const int counter = G<int>(0x060788ac);
    if (counter == 0x14) {
        f_0601d5f4(0, 0xae110eff);
        f_060284ae(8, 0x390, 0x90, Ptr<char>(0x0605acf0));
        f_060284ae(8, 0x490, 0x90, Ptr<char>(0x0605acf0));
        f_060283e0(8, 0x590, -0x2000, Ptr<char>(0x0605acf0));  // 0xe000
        return;
    }
    if (counter > 0x28) {
        G<byte>(0x06078636) = 0;
        f_0601d5f4(0, 0xae110fff);
        return;
    }
    if (counter > 0x14) {
        f_06012344();
        f_06012400();
    }
}

// 0x06012344: the four parts of the start fly apart: with t = (0x060788ac / 2, toward zero) << 16, a = t x 0x7ae,
// b = t x 0x170a, d = t x 0x2666 (0x06027552, fixed point), the positions 0x060788c0 (-2a, +b, +d), 0x060788cc (-b,
// -a, -a), 0x060788d8 (+2a, -d / 4 (0x06034fe0 with r0 4, r1 d), -d) and 0x060788e4 (+b, +b, +d).
void f_06012344() {
    const int c = G<int>(0x060788ac);
    const int t = int(std::uint32_t(c / 2) << 16);
    const int a = int(f_06027552(t, 0x7ae));
    const int b = int(f_06027552(t, 0x170a));
    const int d = int(f_06027552(t, 0x2666));
    auto add = [](std::uint32_t address, int v) { G<int>(address) = G<int>(address).get() + v; };
    add(0x060788c0, -2 * a);
    add(0x060788c4, b);
    add(0x060788c8, d);
    add(0x060788cc, -b);
    add(0x060788d0, -a);
    add(0x060788d4, -a);
    add(0x060788d8, 2 * a);
    add(0x060788dc, -f_06034fe0(4, d));
    add(0x060788e0, -d);
    add(0x060788e4, b);
    add(0x060788e8, b);
    add(0x060788ec, d);
}

// 0x06012400: draws the start's four parts (0x06012450 at 0x060788c0, 0x060788cc, 0x060788d8, 0x060788e4), the call
// 0xae110fff once (0x060788f0).
void f_06012400() {
    if (G<byte>(0x060788f0).get() == 0) {
        f_0601d5f4(0, 0xae110fff);
        G<byte>(0x060788f0) = 1;
    }
    f_06012450(Ptr<undefined4>(0x060788c0), 0);
    f_06012450(Ptr<undefined4>(0x060788cc), 1);
    f_06012450(Ptr<undefined4>(0x060788d8), 2);
    f_06012450(Ptr<undefined4>(0x060788e4), 3);
}

// 0x06012450: draws one part of the start (`part` 0-3) at the position `pos` (x, y, z), turned by (part % 2) x
// 0xc000 + 0x1000 (0x06035c2c, 0x06026e94): the course's model (0x06063564 / 0x0606355c[course - 1], 0x06063570 /
// 0x0606356c, the word 0x06089ea0) on a pushed matrix (0x06026dbc, 0x06026e0c, ..., 0x06026df8).
void f_06012450(Ptr<undefined4> pos, int part) {
    f_06026dbc();
    f_06026e0c();
    f_06026e2e(G<uint>(pos.addr).get(), G<uint>(pos.addr + 4).get(), G<uint>(pos.addr + 8).get());
    const int half = f_06035c2c(2, int(std::uint8_t(part)));
    f_06026e94(half * 0xc000 + 0x1000);
    const std::uint32_t course = G<uint>(0x0607ead8).get() - 1;
    f_06031d8c(Ptr<uint>(G<uint>(0x06063564 + course * 4).get()), G<int>(0x06063570).get());
    f_06031a28(G<int>(0x0606355c + course * 4).get(), ushort(G<short>(0x06089ea0).get()),
               G<int>(0x0606356c).get());
    f_06026df8();
}

// 0x0601228a: one frame of the standing start's fly-in by the counter 0x0607ebcc: above 0x6d the camera closes in
// (0x060122f4) and the start line model is drawn (0x0601250c); above 99 drawn level; above 0x27 the signal model with
// its lamps (0x060125d0); each with the countdown's sounds (0x06012710). From 0x27 down: the counter to 1, the scene
// word to 0x10 and 0x06078636 = 1.
void f_0601228a() {
    const int counter = G<int>(0x0607ebcc);
    if (counter > 0x6d) {
        f_060122f4();
        f_0601250c();
        f_06012710();
    } else if (counter > 99) {
        G<ushort>(0x060788b2) = 0;
        f_0601250c();
        f_06012710();
    } else if (counter > 0x27) {
        G<ushort>(0x060788b2) = 0;
        f_060125d0();
        f_06012710();
    } else {
        G<uint>(0x0607ebcc) = 1;
        G<uint>(0x0605ad10) = 0x10;
        G<byte>(0x06078636) = 1;
    }
}

// 0x060122f4: the fly-in camera closes in: y 0x060788b8 drops by 0x2999 to 0x20000 at least, z 0x060788bc by 0x4000
// to 0x4cccc at least, and the roll 0x060788b2 grows by 0x1800.
void f_060122f4() {
    G<int>(0x060788b8) = G<int>(0x060788b8).get() - 0x2999;
    G<int>(0x060788bc) = G<int>(0x060788bc).get() - 0x4000;
    if (G<int>(0x060788b8).get() < 0x20000) G<int>(0x060788b8) = 0x20000;
    if (G<int>(0x060788bc).get() < 0x4cccc) G<int>(0x060788bc) = 0x4cccc;
    G<ushort>(0x060788b2) = ushort(G<ushort>(0x060788b2).get() + 0x1800);
}

// 0x0601250c: draws the start model of the course (0x0606354c / 0x06063544[course - 1]) at the fly-in camera
// (0x060788b4.. translated, rolled by 0x060788b2, and turned a quarter (0x1000) while the counter is 100 or more).
void f_0601250c() {
    f_06026dbc();
    f_06026e0c();
    f_06026e2e(G<uint>(0x060788b4), G<uint>(0x060788b8), G<uint>(0x060788bc));
    f_06026f2a(G<short>(0x060788b2).get());
    f_06026ede(0);
    f_06026e94(0);
    if (G<int>(0x0607ebcc).get() >= 100) f_06026e94(0x1000);
    const std::uint32_t course = G<uint>(0x0607ead8);
    f_06031d8c(Ptr<uint>(G<uint>(0x0606354c + (course - 1) * 4)), G<int>(0x06063558));
    f_06031a28(int(G<uint>(0x06063544 + (course - 1) * 4).get()), G<ushort>(0x06089ea0), G<int>(0x06063554));
    f_06026df8();
}

// 0x060125d0: draws the start signal: the lamp text record (0x06063750 + 8 x the halfword of the table 0x0605acf8,
// copied to the stack by 0x06035228, at (counter - 20) / 20) at 0x390 of screen 8 (bank 0xb000); the turn 0x060788b0
// steps by -0x1000 until it equals the halfword of 0x0605ac94 at that index; the model drawn as 0x0601250c's, turned
// by 0x060788b0.
void f_060125d0() {
    SatStack frame;
    const Ptr<ushort> lamps = frame.alloc<ushort>(4);
    f_06035228(8, lamps.addr, 0x0605acf8);
    f_06026dbc();
    f_06026e0c();
    f_06026e2e(G<uint>(0x060788b4), G<uint>(0x060788b8), G<uint>(0x060788bc));
    f_06026f2a(G<short>(0x060788b2).get());
    const int index = f_06034fe0(20, G<int>(0x0607ebcc).get() - 20);
    const std::uint32_t rec = 0x06063750 + std::uint32_t(lamps[index].get()) * 8;
    f_06028400(8, Ptr<short>(G<uint>(rec)), 0x390, int(G<uint>(rec + 4).get()) + 0xb000);
    if (G<short>(0x060788b0).get() != G<short>(0x0605ac94 + index * 2).get())
        G<ushort>(0x060788b0) = ushort(G<ushort>(0x060788b0).get() - 0x1000);
    f_06026ede(0);
    f_06026e94(G<short>(0x060788b0).get());
    const std::uint32_t course = G<uint>(0x0607ead8);
    f_06031d8c(Ptr<uint>(G<uint>(0x0606354c + (course - 1) * 4)), G<int>(0x06063558));
    f_06031a28(int(G<uint>(0x06063544 + (course - 1) * 4).get()), G<ushort>(0x06089ea0), G<int>(0x06063554));
    f_06026df8();
}

// 0x06012710: the standing start's sounds by the counter 0x0607ebcc: at 100 the view 0x06078654 = 1, 0x06063ef0 = the
// player's +0x30 and the commands 0xae1122ff then 0xae1115ff; at 80 0xae1123ff, at 60 0xae1124ff (each then
// 0xae1115ff); at 40 0xae1125ff, 0xae1116ff, 0x06086056 = 60 and 0x0608605a = 1. Above 0x6e, every fourth frame
// (counter divisible by 4), 0xae110cff.
void f_06012710() {
    if (!rate::full()) return;  // (keyed on the tick counter 0x0607ebcc: once a tick at 60, D0007 step 11)
    const int counter = G<int>(0x0607ebcc);
    if (counter == 40) {
        f_0601d5f4(0, 0xae1125ff);
        f_0601d5f4(0, 0xae1116ff);
        G<ushort>(0x06086056) = 60;
        G<byte>(0x0608605a) = 1;
    } else if (counter == 60 || counter == 80 || counter == 100) {
        std::uint32_t command = counter == 60 ? 0xae1124ff : counter == 80 ? 0xae1123ff : 0xae1122ff;
        if (counter == 100) {
            G<byte>(0x06078654) = 1;
            G<uint>(0x06063ef0) = G<uint>(G<uint>(0x0607e944).get() + 0x30).get();
        }
        f_0601d5f4(0, command);
        f_0601d5f4(0, 0xae1115ff);
    }
    const int rem = f_06035c2c(4, G<int>(0x0607ebcc).get());
    if (rem == 0 && G<int>(0x0607ebcc).get() > 0x6e) f_0601d5f4(0, 0xae110cff);
}

// 0x06012198: one frame of the intro camera: the standing start's fly-in (0x0601228a) off course 0, the rolling
// start's countdown (0x060127e0) on it.
void f_06012198() {
    if (G<uint>(0x0607ead8).get() != 0)
        f_0601228a();
    else
        f_060127e0();
}

namespace {

// Draws the text record at 0x06063750 + `offset` (map pointer, then its word) at `cell` of screen `screen`.
void draw_record(int screen, std::uint32_t offset, int cell, int bank) {
    const std::uint32_t rec = 0x06063750 + offset;
    f_06028400(screen, Ptr<short>(G<uint>(rec)), cell, int(G<uint>(rec + 4).get()) + bank);
}

}  // namespace

// 0x060127e0: the rolling start's countdown, by the step 0x060788f4 and the player's course section (+0x1ec):
// 0x0605b714 = the scroll 0x060788f8, which then grows by 0x4cccc (0x0605b6d8 |= 0x80). Step 0: the records 0x98 and
// 0xa0 at 0x880 / 0x88c of screen 12. Step 1: at section 0x52 the lamp rows 0x61c/0x69c/0x71c cleared (0x0605acdd,
// 0x060283e0), the record 0x78 at 0x626 (bank 0x3000) and the call 0xae1122ff; before it the record 0x88 (0x90 with
// the accelerator 0x0608188c held or a ghost playing) at 0x61c, bank 0x4000. Step 2 at section 0x58: the record 0x70,
// the view 0x06078654 = 1, 0x06063ef0 = the player's +0x30, 0xae1123ff. Step 3 at 0x5d: the record 0x68,
// 0xae1124ff. Step 4 at 0x61: the record 0x80 at 0x520, 0xae1125ff, 0x06086056 = 20, 0x0608605a = 1. Step 0x13: the
// text rows cleared and 0x0605b714 = 0, 0x06078636 = 0. Any other step counts up.
void f_060127e0() {
    G<uint>(0x0605b714) = G<uint>(0x060788f8).get();
    G<uint>(0x0605b6d8) = G<uint>(0x0605b6d8).get() | 0x80;
    G<uint>(0x060788f8) = G<uint>(0x060788f8).get() + rate::advance(0x060788f8, 0x4cccc);  // (a rate: thirds at 60, D0007)
    const int section = G<int>(G<uint>(0x0607e944).get() + 0x1ec);
    const Ptr<char> blank(0x0605acdd);
    constexpr short kClear = -0x1000;  // 0xf000
    switch (G<uint>(0x060788f4).get()) {
    case 0:
        draw_record(12, 0x98, 0x880, 0);
        draw_record(12, 0xa0, 0x88c, 0);
        G<uint>(0x060788f4) = G<uint>(0x060788f4).get() + 1;
        break;
    case 1:
        if (section == 0x52) {
            G<uint>(0x060788f4) = 2;
            f_060283e0(8, 0x61c, kClear, blank);
            f_060283e0(8, 0x69c, kClear, blank);
            f_060283e0(8, 0x71c, kClear, blank);
            draw_record(8, 0x78, 0x626, 0x3000);
            f_0601d5f4(0, 0xae1122ff);
        } else {
            const bool held = (G<ushort>(0x06063d98).get() & G<ushort>(0x0608188c).get()) != 0 ||
                              G<ushort>(0x0607ed8c).get() != 0;
            draw_record(8, held ? 0x90 : 0x88, 0x61c, 0x4000);
        }
        break;
    case 2:
        if (section == 0x58) {
            G<uint>(0x060788f4) = 3;
            draw_record(8, 0x70, 0x626, 0x3000);
            G<byte>(0x06078654) = 1;
            G<uint>(0x06063ef0) = G<uint>(G<uint>(0x0607e944).get() + 0x30).get();
            f_0601d5f4(0, 0xae1123ff);
        }
        break;
    case 3:
        if (section == 0x5d) {
            G<uint>(0x060788f4) = 4;
            draw_record(8, 0x68, 0x626, 0x3000);
            f_0601d5f4(0, 0xae1124ff);
        }
        break;
    case 4:
        if (section == 0x61) {
            G<uint>(0x060788f4) = 5;
            draw_record(8, 0x80, 0x520, 0x3000);
            f_0601d5f4(0, 0xae1125ff);
            G<ushort>(0x06086056) = 20;
            G<byte>(0x0608605a) = 1;
        }
        break;
    case 0x13:
        f_060284ae(8, 0x520, 0x90, blank);
        f_060284ae(8, 0x620, 0x90, blank);
        f_060284ae(8, 0x720, 0x90, blank);
        f_060283e0(8, 0x820, kClear, blank);
        f_060284ae(12, 0x880, 0x90, Ptr<char>(0x0605ac9c));
        f_060284ae(12, 0x980, 0x90, Ptr<char>(0x0605ac9c));
        G<uint>(0x0605b714) = 0;
        G<byte>(0x06078636) = 0;
        break;
    default:
        if (rate::full()) G<uint>(0x060788f4) = G<uint>(0x060788f4).get() + 1;  // (ticks at 60, D0007)
        break;
    }
}

// 0x06012ac4: the pit stop's text rows 0x61c, 0x69c and 0x71c of screen 8 blanked (the text 0x0605acdd, palette
// 0xf000).
void f_06012ac4() {
    f_060283e0(8, 0x61c, -0x1000, Ptr<char>(0x0605acdd));  // 0xf000
    f_060283e0(8, 0x69c, -0x1000, Ptr<char>(0x0605acdd));
    f_060283e0(8, 0x71c, -0x1000, Ptr<char>(0x0605acdd));
}

// 0x06012afa: the pit stop's blinking text: with the bit 4 (value) of the counter 0x060788fc the map block *0x06063800 at 0x61c
// of screen 8 (its second word + 0x4000), else the rows blanked (0x06012ac4); the counter steps.
void f_06012afa() {
    if ((G<uint>(0x060788fc).get() & 4) != 0)
        f_06028400(8, Ptr<short>(G<uint>(0x06063800).get()), 0x61c, G<int>(0x06063804).get() + 0x4000);
    else
        f_06012ac4();
    G<uint>(0x060788fc) = G<uint>(0x060788fc).get() + 1;
}

// 0x06012b58: GFS start after the disc was changed: GFS_Init four times, then the disc is accepted (0x06084aec = 0)
// when it has at least three entries and holds APROG.BIN.
void f_06012b58() {
    int count = -1;
    set_dir_table();
    for (int tries = 1; tries < 5; ++tries) count = f_0603ac1c(5, 0x06083274, P<int>(0x06084360));
    if (count < 3) G<byte>(0x06084aec) = 1;
    else G<byte>(0x06084aec) = f_0603ae08(0x060448c8) < 0 ? 1 : 0;  // "APROG.BIN"
}

// 0x06012c3c: loads the file `name` whole to `buffer`: waits for the right disc (0x06012bdc) while 0x06084aec is
// set, then GFS_NameToId and GFS_Load, each tried up to five times before a reset to the BIOS.
void f_06012c3c(undefined4 name, undefined4 buffer) {
    while (G<byte>(0x06084aec).get() != 0) f_06012bdc();
    int fid;
    int tries = 0;
    do {
        fid = f_0603ae08(name);
        if (++tries > 4) call(G<uint>(0x0600026c));
    } while (fid < 0);
    tries = 0;
    int loaded;
    do {
        loaded = f_0603b1b6(undefined4(fid), 0, buffer, -1);
        if (++tries > 4) call(G<uint>(0x0600026c));
    } while (loaded < 0);
}

// 0x06012cf4: GFS start at boot: GFS_Init until it finds at least three entries (a reset to the BIOS after five
// tries).
void f_06012cf4() {
    G<byte>(0x06084aec) = 0;
    set_dir_table();
    int tries = 0;
    int count;
    do {
        count = f_0603ac1c(5, 0x06083274, P<int>(0x06084360));
        if (++tries > 4) call(G<uint>(0x0600026c));
    } while (count < 3);
}

// 0x06012d7c: the course polygons of course `course` (0 to 2) to 0x00200000.
void f_06012d7c(int course) {
    if (course == 1) f_06012c3c(0x060448e8, 0x00200000);       // CS1POLY.BIN
    else if (course == 2) f_06012c3c(0x060448f4, 0x00200000);  // CS2POLY.BIN
    else f_06012c3c(0x06044900, 0x00200000);                   // CS0POLY.BIN
}

// 0x06012db4: the course line data to 0x00200000 and the course to 0x00240000.
void f_06012db4(int course) {
    if (course == 1) {
        f_06012c3c(0x0604490c, 0x00200000);  // CS1_LINE.BIN
        f_06012c3c(0x0604491c, 0x00240000);  // COURSE1.BIN
    } else if (course == 2) {
        f_06012c3c(0x06044928, 0x00200000);  // CS2_LINE.BIN
        f_06012c3c(0x06044938, 0x00240000);  // COURSE2.BIN
    } else {
        f_06012c3c(0x06044944, 0x00200000);  // CS0_LINE.BIN
        f_06012c3c(0x06044954, 0x00240000);  // COURSE0.BIN
    }
}

// 0x06012e00: the player cars' textures to 0x002a0000.
void f_06012e00() { f_06012c3c(0x06044960, 0x002a0000); }  // TEX_PL.BIN

// 0x06012e08: the course textures to 0x002a8000.
void f_06012e08(int course) {
    if (course == 1) f_06012c3c(0x0604496c, 0x002a8000);       // TEX_C1.BIN
    else if (course == 2) f_06012c3c(0x06044978, 0x002a8000);  // TEX_C2.BIN
    else f_06012c3c(0x06044984, 0x002a8000);                   // TEX_C0.BIN
}

// 0x06012e62: the scroll (VDP2) data to 0x002a0000.
void f_06012e62() { f_06012c3c(0x06044990, 0x002a0000); }  // SCROLL.BIN

// 0x06012e6a: the tables to 0x002f0000 and the shared polygons to 0x060f8000.
void f_06012e6a() {
    f_06012c3c(0x0604499c, 0x002f0000);  // TABLE.BIN
    f_06012c3c(0x060449a8, 0x060f8000);  // POLYGON.BIN
}

// 0x06012e7c: the pit data to 0x002f8000.
void f_06012e7c() { f_06012c3c(0x060449b4, 0x002f8000); }  // PIT.BIN

// 0x06012e84: the sound driver to sound RAM 0.
void f_06012e84() { f_06012c3c(0x060449bc, 0x25a00000); }  // SOUNDS.BIN

// 0x06012ebc: the game's sound data to sound RAM 0x3000.
void f_06012ebc() { f_06012c3c(0x060449c8, 0x25a03000); }  // GAMED.BIN

// 0x06012ec4, 0x06012f00: the game's and the selection screens' sound data to work RAM-L (0x200000, 0x26d000), for
// the options' sound test (0x0601a940).
void f_06012ec4() { f_06012c3c(0x060449c8, 0x200000); }  // GAMED.BIN
void f_06012f00() { f_06012c3c(0x060449ec, 0x26d000); }  // SLCTD.BIN

// 0x06012edc: the selection screens' sound data to sound RAM 0x3000.
void f_06012edc() { f_06012c3c(0x060449ec, 0x25a03000); }  // SLCTD.BIN

// 0x06012f10: the race end's sound data to sound RAM 0x3000.
void f_06012f10() { f_06012c3c(0x06044a04, 0x25a03000); }  // OVERD.BIN

// 0x06012f20: the name entry's sound data to sound RAM 0x3000.
void f_06012f20() { f_06012c3c(0x06044a1c, 0x25a03000); }  // NAMD.BIN

// 0x06012f50, 0x06012f58, 0x06012f60: the music sets to sound RAM 0x3000 (after a name the game knows).
void f_06012f50() { f_06012c3c(0x06044a34, 0x25a03000); }  // MUSICD.BIN
void f_06012f58() { f_06012c3c(0x06044a40, 0x25a03000); }  // MUSIC2D.BIN
void f_06012f60() { f_06012c3c(0x06044a4c, 0x25a03000); }  // MUSIC3D.BIN

// 0x06012f80: the name entry's set-up (scene 0x1a): the record pointers 0x06084fa8/ac/b0 (0x06084b28, 0x06084ca8,
// 0x06084e28); 0x060149e0 and a frame waited; the VDP1 table (0x06039250 on 0x06063f5c) and the clip (0x060393fc: 0, 0,
// 0, 0x15f, 0xdf); the command count 0x0605a008 = 0 and an end command at the table's start; maps 0, 4, 8, 12 off;
// TEX_PL.BIN loaded (0x06012e00) with vblank-in, vblank-out and the SMPC masked; the texture entries reset (0x0606a4f4 =
// 0, slot offset 0x0606a4ec = 0x20d8, 0x06089e4a = 2, 0x06089e44 = 0) and registered as the selection screens do
// (select_textures.h), then the letters 0x8a-0xa7; the colours (0x0602761e); priorities 0x10 -> 4, 0x100 -> 5, 8 -> 6
// (0x06038bd4); the course's tables 0x06084b00 / 0x06084b1c (0x0605ad14 / 0x0605ad20 by 0x0607ead8); the screen
// (0x06013c58); the cursor 0x06084b08 = 0x06084b0c = 15, no letters (0x06084b18 = 0, 0x06084b14..17 cleared), the
// letter 0x06084b20 = 'P', the timer word 0x06084af0 = 1200, 0x0607ebcc = 1500, state 0x06084af2 = 0; the cursor's
// angle word 0x06084af8 and height 0x06084afc (+0x20c) from its letter record (0x0605ad5c + 32 * 15); 0x0605aaa0 = 0
// (word), the sound command 0xab1100ff, 0x060149cc and a frame waited (a tail call).
void f_06012f80() {
    G<uint>(0x06084fa8) = 0x06084b28;
    G<uint>(0x06084fac) = 0x06084ca8;
    G<uint>(0x06084fb0) = 0x06084e28;
    f_060149e0();
    f_06026ce0();
    f_06039250(Ptr<int>(0x06063f5c));
    f_060393fc(0, 0, 0, 0x15f, 0xdf);
    G<uint>(0x0605a008) = 0;
    G<ushort>(G<uint>(0x06063f5c).get()) = 0x8000;
    f_0602853e(0);
    f_0602853e(4);
    f_0602853e(8);
    f_0602853e(0xc);
    call(G<uint>(0x06000344), 0xffffffff, 0x83);  // BIOS SCU mask: mask vblank-in, vblank-out and SMPC
    f_06012e00();
    call(G<uint>(0x06000344), 0xffffff7c, 0);  // BIOS SCU mask: unmask vblank-in, vblank-out and SMPC
    G<uint>(0x0606a4f4) = 0;
    G<uint>(0x0606a4ec) = 0x20d8;
    G<ushort>(0x06089e4a) = 2;
    G<ushort>(0x06089e44) = 0;
    for (const SelectEntry& e : kSelectEntries) f_06007658(e.index, e.size, e.value, 0x002a0000 + e.data);
    G<ushort>(0x06089e46) = 1;
    for (const SelectCopy& c : kSelectCopies) f_06007540(c.index, c.source, c.value);
    // The letters (index, size word, third word, offset in TEX_PL.BIN).
    static constexpr SelectEntry kLetters[] = {
        {0x8a, 0x730, 0x74, 0x63f6}, {0x8b, 0x630, 0x74, 0x64cb}, {0x8c, 0x630, 0x74, 0x6587},
        {0x8d, 0x730, 0x74, 0x663f}, {0x8e, 0x630, 0x74, 0x6709}, {0x8f, 0x630, 0x74, 0x67bd},
        {0x90, 0x630, 0x74, 0x686d}, {0x91, 0x830, 0x74, 0x6928}, {0x92, 0x430, 0x74, 0x69fb},
        {0x93, 0x540, 0x74, 0x6a6a}, {0x94, 0x630, 0x74, 0x6b18}, {0x95, 0x530, 0x74, 0x6be9},
        {0x96, 0x830, 0x74, 0x6c7e}, {0x97, 0x730, 0x74, 0x6da1}, {0x98, 0x730, 0x74, 0x6e7f},
        {0x99, 0x630, 0x74, 0x6f4b}, {0x9a, 0x840, 0x74, 0x6ffe}, {0x9b, 0x630, 0x74, 0x711e},
        {0x9c, 0x530, 0x74, 0x71df}, {0x9d, 0x630, 0x74, 0x7293}, {0x9e, 0x730, 0x74, 0x734a},
        {0x9f, 0x630, 0x74, 0x7408}, {0xa0, 0x930, 0x74, 0x74d0}, {0xa1, 0x730, 0x74, 0x75f5},
        {0xa2, 0x630, 0x74, 0x76d2}, {0xa3, 0x730, 0x74, 0x778e}, {0xa4, 0x630, 0x74, 0x784a},
        {0xa5, 0x630, 0x74, 0x78e3}, {0xa6, 0x730, 0x74, 0x7987}, {0xa7, 0x310, 0x70, 0x7d47},
    };
    for (const SelectEntry& e : kLetters) f_06007658(e.index, e.size, e.value, 0x002a0000 + e.data);
    f_0602761e(0x25f00000, 0x0604878c, 0x20);
    f_0602761e(0x25f00600, 0x0604814c, 0x60);
    f_0602761e(0x25f00660, 0x0604848c, 0x40);
    f_0602761e(0x25f006a0, 0x060484cc, 0x40);
    f_0602761e(0x25f006e0, 0x060485ac, 0x40);
    f_0602761e(0x25f004e0, 0x060485ac, 0x40);
    f_0602761e(0x25f00720, 0x0605cd9c, 0x20);
    f_06038bd4(0x10, 4);
    f_06038bd4(0x100, 5);
    f_06038bd4(8, 6);
    const std::uint32_t course = G<uint>(0x0607ead8);
    G<uint>(0x06084b00) = G<uint>(0x0605ad14 + course * 4).get();
    G<uint>(0x06084b1c) = G<uint>(0x0605ad20 + course * 4).get();
    f_06013c58();
    G<uint>(0x06084b08) = 15;
    G<uint>(0x06084b0c) = 15;
    G<uint>(0x06084b18) = 0;
    G<uint>(0x06084b20) = 0x50;
    G<ushort>(0x06084af0) = 0x4b0;
    G<uint>(0x0607ebcc) = 0x5dc;
    G<byte>(0x06084af2) = 0;
    for (std::uint32_t a = 0x06084b14; a < 0x06084b18; ++a) G<byte>(a) = 0;
    const std::uint32_t letter = 0x0605ad5c + G<uint>(0x06084b08).get() * 32;
    G<ushort>(0x06084af8) = G<ushort>(letter + 24).get();
    G<uint>(0x06084afc) = G<uint>(letter).get() + 0x20c;
    G<ushort>(0x0605aaa0) = 0;
    f_0601d5f4(0, 0xab1100ff);
    f_060149cc();
    f_06026ce0();
}

}  // namespace spe::game
