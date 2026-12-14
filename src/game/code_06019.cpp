// 0x06019000-0x06019FFF.
#include "game/functions.h"
#include "game/options.h"
#include "sat/machine.h"

namespace spe::game {

namespace {

// The sound data swap of 0x060190b8 and its three siblings (as 0x06019058 without its last command): 0x06086050 = 0,
// the commands 0xae0001ff and 0xae0005ff (type 0xf), the wait 0x060192e8, the file `load` into sound RAM 0x3000 and
// the word 0x25a02dbe cleared unless 0x06086050 was set meanwhile, and 0xae0001ff again.
void swap_sound_data(void (*load)()) {
    G<uint>(0x06086050) = 0;
    f_0601d5f4(0xf, 0xae0001ff);
    f_0601d5f4(0xf, 0xae0005ff);
    f_060192e8();
    if (G<uint>(0x06086050) == 0) {
        load();
        G<ushort>(0x25a02dbe) = 0;
    }
    f_0601d5f4(0xf, 0xae0001ff);
}

}  // namespace

// 0x060190b8: the name entry's sound data (NAMD.BIN, 0x06012f20).
void f_060190b8() { swap_sound_data(f_06012f20); }

// 0x060190f4, 0x0601914c, 0x06019188: the music sets MUSICD.BIN, MUSIC2D.BIN, MUSIC3D.BIN (0x06012f50 / 58 / 60).
void f_060190f4() { swap_sound_data(f_06012f50); }
void f_0601914c() { swap_sound_data(f_06012f58); }
void f_06019188() { swap_sound_data(f_06012f60); }

// 0x060191e0, 0x06019248: the options' sound test banks, as the swaps above but copied from work RAM-L (0x0602760c,
// 0x6d000 bytes to sound RAM 0x3000): GAMED.BIN's image at 0x200000 (sounds 0-35) or SLCTD.BIN's at 0x26d000 (36-49),
// both loaded there by 0x06012ec4 / 0x06012f00.
void f_060191e0() {
    swap_sound_data([] { f_0602760c(0x25a03000, 0x200000, 0x6d000); });
}
void f_06019248() {
    swap_sound_data([] { f_0602760c(0x25a03000, 0x26d000, 0x6d000); });
}

// 0x060192b4: clears sound RAM byte by byte (0x7ffff bytes: the SH-2 loop stops one short of 512 KiB).
void f_060192b4() {
    for (uint a = 0; a < 0x7ffff; ++a) G<byte>(0x25a00000 + a) = 0;
}

// 0x060192ca: the race's car sounds off: engine pitch (type 1), the type-3 flag and the speed (type 2) to 0.
void f_060192ca() {
    f_0601d5f4(1, 0);
    f_0601d5f4(3, 0);
    f_0601d5f4(2, 0);
}

// 0x060192e8: waits (up to 100000 reads) for the sound driver's word 0x25a02dbe to read 0xffff; a time-out sets the
// flag 0x06086050 to 1 (the driver taken for dead: 0x0601d5f4 then drops every command). The 68000 answers only once
// no voice sounds (src/snd/titan.cpp main_loop_check), so the answer can take sound time: after the selects (scene
// 0xe's 0x06018ff8) six voices are still releasing. Each read lets the native driver take the park request; while it
// has not answered, a field passes (the vblank handlers and the driver's samples run, as they do during the SH-2's
// loop). The loop's 100000 reads (dt, a B-bus read of sound RAM, compare, branch: some 30 cycles each, ~3M cycles)
// last about six fields on the Saturn (estimated, not measured): the port gives up after as many.
void f_060192e8() {
    constexpr int kTimeoutFields = 6;
    for (int fields = 0;; ++fields) {
        sat::machine().sound.service();
        if (G<ushort>(0x25a02dbe) == 0xffff) return;
        if (fields == kTimeoutFields) {
            G<uint>(0x06086050) = 1;
            return;
        }
        wait_field();
    }
}

// 0x06019324: the mode select's screen priorities and colour offsets (0x06038bd4: 0x100 -> 1, 4 -> 4, 8 -> 5,
// 0x10 -> 6, 0x20 -> 7, 1 -> 0) and flag 0x40000000 in 0x0605b6d8.
void f_06019324() {
    f_06038bd4(0x100, 1);
    f_06038bd4(4, 4);
    f_06038bd4(8, 5);
    f_06038bd4(0x10, 6);
    f_06038bd4(0x20, 7);
    f_06038bd4(1, 0);
    G<uint>(0x0605b6d8) |= 0x40000000;
}

// 0x0601938c: the mode select's colours, by the CPU: 0x20 bytes to colour RAM 0x540 from 0x0605ce9c, 0x20 to 0x000
// from 0x0605cd9c, 0x20 to 0x600 from 0x0605cf9c, 0xe0 to 0x620 from 0x0605cebc and 0x80 to 0x780 from 0x06049dc4.
void f_0601938c() {
    f_0602761e(0x25f00540, 0x0605ce9c, 0x20);
    f_0602761e(0x25f00000, 0x0605cd9c, 0x20);
    f_0602761e(0x25f00600, 0x0605cf9c, 0x20);
    f_0602761e(0x25f00620, 0x0605cebc, 0xe0);
    f_0602761e(0x25f00780, 0x06049dc4, 0x80);
}

// 0x060193f4: the mode select's set-up (scene 6): its state bytes (0x06085ff0..0x06085ff5, 0x0605d245), the sound
// command 0xae0003ff (type 0xf), flag 0x80000000 in 0x0605b6d8, two frames waited, its colours (0x0601938c) and music
// (0x0601a73e), the two scroll pictures unpacked into VDP2 VRAM (0x0600511e: 0x14000 at 0x25e76174 with 9,
// 0x17700 at 0x25e761fc with 8), screens 8, 0x10 and 0x20 off (0x06014884), screens 4 and 0xc on (0x0602853e), flag
// 4 in 0x0605b6d8, 0x06028560, the title map (0x06028400 with the record at 0x06063af8, +0xa000 to its second word)
// and the priorities (0x06019324, a tail call).
void f_060193f4() {
    G<byte>(0x06085ff0) = 0;
    G<byte>(0x0605d245) = 0;
    G<byte>(0x06085ff1) = 1;
    G<byte>(0x06085ff2) = 0;
    G<byte>(0x06085ff3) = 0;
    G<byte>(0x06085ff5) = 0;
    f_0601d5f4(0xf, 0xae0003ff);
    G<uint>(0x0605b6d8) |= 0x80000000;
    f_06026ce0();
    f_06026ce0();
    f_0601938c();
    f_0601a73e();
    f_0600511e(0x25e76174, 0x14000, 0, 9);
    f_0600511e(0x25e761fc, 0x17700, 0, 8);
    f_06014884(8, 0, 0);
    f_06014884(0x10, 0, 0);
    f_06014884(0x20, 0, 0);
    f_0602853e(4);
    f_0602853e(0xc);
    G<uint>(0x0605b6d8) |= 4;
    f_06028560();
    f_06028400(4, Ptr<short>(G<uint>(0x06063af8)), 0, int(G<uint>(0x06063afc).get()) + 0xa000);
    f_06019324();
}

namespace {

// The mode select's entry `i` (0..3: Arcade, Saturn, Ranking, Options) drawn with the colour bank `bank`: its text
// record (0x06063750 + 8 x the halfword at 0x06049af4 + 2i: map pointer, word) at the cell (column, row) of the bytes
// 0x06049aec + 2i, +1 (0x06028400 on table 0xc, `bank` added to the record's word).
void mode_entry(int i, int bank) {
    const std::uint32_t rec = 0x06063750 + std::uint32_t(G<ushort>(0x06049af4 + i * 2).get()) * 8;
    const std::uint32_t cell = 0x06049aec + std::uint32_t(i * 2);
    const int offset = (int(G<byte>(cell + 1).get()) * 0x40 + int(G<byte>(cell).get())) * 2;
    f_06028400(0xc, Ptr<short>(G<uint>(rec)), offset, int(G<uint>(rec + 4).get()) + bank);
}

}  // namespace

// 0x0601950c: the mode select's drawing: when the redraw flag 0x06085ff1 is set, the heading (record 0x06063b00 at
// offset 20, +0x1000) and the entries other than the cursor's (0x0605d244) in bank 0x2000, clearing the flag. Then,
// unless 0x06085ff5 is set, the cursor's entry blinks on the counter 0x0605d242: up to 15 in bank 0x4000, above it
// blanked (0x060284ae with the text 0x0605d4ec on its row and the row below), the counter wrapping to 0 above 30.
void f_0601950c() {
    if (G<byte>(0x06085ff1).get() != 0) {
        f_06028400(0xc, Ptr<short>(G<uint>(0x06063b00)), 20, int(G<uint>(0x06063b04).get()) + 0x1000);
        for (int i = 0; i < 4; ++i) {
            if (i != G<sbyte>(0x0605d244).get()) mode_entry(i, 0x2000);
            G<byte>(0x06085ff1) = 0;
        }
    }
    if (G<byte>(0x06085ff5).get() != 0) return;
    if (G<byte>(0x0605d242).get() <= 15) {
        mode_entry(G<sbyte>(0x0605d244).get(), 0x4000);
        return;
    }
    const std::uint32_t cell = 0x06049aec + std::uint32_t(G<sbyte>(0x0605d244).get() * 2);
    const int col = G<byte>(cell).get(), row = G<byte>(cell + 1).get();
    f_060284ae(0xc, (row * 0x40 + col) * 2, 0x90, Ptr<char>(G<uint>(0x0605d4ec)));
    f_060284ae(0xc, ((row + 2) * 0x40 + col) * 2, 0x90, Ptr<char>(G<uint>(0x0605d4ec)));
    if (G<byte>(0x0605d242).get() > 30) G<byte>(0x0605d242) = 0;
}

// 0x060196a4: the mode select's input (scene 7). The key-assign tables are checked (0x06026110). On the pad edge
// 0x100 (B) the cursor's entry is drawn unlit (bank 0x2000), a cursor above 1 goes back to 0 and the scene word to 4
// (the title), with the redraw flags 0x06085ff1 / 0x06085ff5 set. Down (0x2000) and up (0x1000) move the cursor
// 0x0605d244 round 0..3 (redraw, blink counter 0x0605d242 = 5). Then the counters 0x0605d243 and 0x0605d242 count up
// and the entry's handler runs from the jump table 0x0605d250 (a tail jump, r4 = 0x0605d243).
void f_060196a4() {
    f_06026110();
    const std::uint16_t edge = G<ushort>(0x06063d9a);
    if ((edge & 0x100) != 0) {
        mode_entry(G<sbyte>(0x0605d244).get(), 0x2000);
        if (G<sbyte>(0x0605d244).get() > 1) G<sbyte>(0x0605d244) = 0;
        G<uint>(0x06059f44) = 0;
        G<byte>(0x0605d242) = 0;
        G<uint>(0x0605ad10) = 4;
        G<byte>(0x06085ff1) = 1;
        G<byte>(0x06085ff5) = 1;
        return;
    }
    if ((edge & 0x2000) != 0) {
        G<byte>(0x06085ff1) = 1;
        G<byte>(0x0605d242) = 5;
        G<sbyte>(0x0605d244) = sbyte(G<sbyte>(0x0605d244).get() + 1);
        if (G<sbyte>(0x0605d244).get() >= 4) G<sbyte>(0x0605d244) = 0;
    } else if ((edge & 0x1000) != 0) {
        G<byte>(0x06085ff1) = 1;
        G<byte>(0x0605d242) = 5;
        G<sbyte>(0x0605d244) = sbyte(G<sbyte>(0x0605d244).get() - 1);
        if (G<sbyte>(0x0605d244).get() < 0) G<sbyte>(0x0605d244) = 3;
    }
    G<byte>(0x0605d243) = byte(G<byte>(0x0605d243).get() + 1);
    G<byte>(0x0605d242) = byte(G<byte>(0x0605d242).get() + 1);
    call(G<uint>(0x0605d250 + std::uint32_t(G<sbyte>(0x0605d244).get()) * 4).get(), 0x0605d243);
}

// 0x060197f4: a mode select entry's confirm: on the pad edge 0x600 (A or C) the scene word goes to `scene`, the
// counters 0x06059f44 and 0x0605d242 are cleared, the cursor's entry is drawn lit (bank 0x4000) and a frame is waited.
void f_060197f4(uint scene) {
    if ((G<ushort>(0x06063d9a).get() & 0x600) == 0) return;
    G<uint>(0x06059f44) = 0;
    G<byte>(0x0605d242) = 0;
    G<uint>(0x0605ad10) = scene;
    mode_entry(G<sbyte>(0x0605d244).get(), 0x4000);
    f_06026ce0();
}

// 0x060198a4: Arcade Mode: the bytes 0x06078663 and 0x06085ff4 and the word 0x0605aa98 cleared; confirm to scene 0xc.
void f_060198a4() {
    G<byte>(0x06078663) = 0;
    G<uint>(0x0605aa98) = 0;
    G<byte>(0x06085ff4) = 0;
    f_060197f4(0xc);
}

// 0x060198b8: Saturn Mode: as Arcade Mode with 0x06085ff4 = 1; confirm to scene 0xc.
void f_060198b8() {
    G<byte>(0x06078663) = 0;
    G<uint>(0x0605aa98) = 0;
    G<byte>(0x06085ff4) = 1;
    f_060197f4(0xc);
}

// 0x060198cc: item 3 (table 0x0605d250 [3]), Options: confirm to scene 8 (0x06008b78; its loop 0x06019a48 holds the
// key assign).
void f_060198cc() { f_060197f4(8); }

// 0x060198d0: item 2 (table [2]), Ranking: confirm to scene 0xa (0x06008bd8; its loop 0x0601b418 holds the course
// and mode tables).
void f_060198d0() { f_060197f4(0xa); }

// The options screen (scenes 8 / 9): its rows and counters are described in game/options.h.

// 0x060198e0: the options' set-up (scene 8): table 0xc cleared (0x0602853e, 0x06028560), the redraw flag 0x06085ff1
// and the sound-bank flags 0x06085ff6 = 1, 0x06085ff7 = 0xff, then the rows drawn (0x06019928) and the music and
// sound test rows shown (0x0601a80c, 0x0601a940).
void f_060198e0() {
    f_0602853e(0xc);
    f_06028560();
    G<byte>(0x06085ff1) = 1;
    G<byte>(0x06085ff6) = 1;
    G<byte>(0x06085ff7) = 0xff;
    f_06019928();
    f_0601a80c();
    f_0601a940();
}

namespace {
int option_cell(std::uint32_t row) { return options::cell(row); }
}  // namespace

// 0x06019928: the options' rows, redrawn when 0x06085ff1 is 1: flag 4 in 0x0605b6d8, the eight labels on table 8,
// the cursor's label again on table 0xc with the cursor mark (0x06049e44) at column 1, the blank 0x0605d4f0 after
// the key-assign label (column + 13) unless the cursor is on it, the choices of rows 0-3 (0x06019bc8, 0x06019db8,
// 0x06019fb2, 0x0601a65e); 0x06085ff1 cleared.
void f_06019928() {
    if (G<sbyte>(0x06085ff1).get() != 1) return;
    G<uint>(0x0605b6d8) |= 4;
    for (std::uint32_t i = 0; i < 8; ++i)
        f_060284ae(8, option_cell(i), 0x90, P<char>(G<uint>(0x0605d294 + i * 4).get()));
    const std::uint32_t row = std::uint32_t(G<sbyte>(0x06085ff0).get());
    f_060284ae(0xc, option_cell(row), 0x90, P<char>(G<uint>(0x0605d294 + row * 4).get()));
    const std::uint32_t cell = 0x06049afc + row * 2;
    f_060284ae(0xc, (int(G<byte>(cell + 1).get()) * 0x40 + 1) * 2, 0x90, P<char>(0x06049e44));
    if (G<sbyte>(0x06085ff0).get() != 6)
        f_060284ae(0xc, option_cell(6) + 13 * 2, 0x90, P<char>(G<uint>(0x0605d4f0).get()));
    f_06019bc8();
    f_06019db8();
    f_06019fb2();
    f_0601a65e();
    G<byte>(0x06085ff1) = 0;
}

// 0x06019a48: scene 9, the options' input (0x06008b9c). Unless the key assign holds the screen (0x06085ff3): B
// (0x100) blanks the cursor's label (0x0605d4f0 on table 0xc) and, on EXIT (row 7), sets the scene word to 7 (back to
// the mode select without saving), else moves the cursor to EXIT (redraw flag set, 0x06059f44 = 0, a frame waited);
// down (0x2000) and up (0x1000) blank the label and move the cursor round 0..7 (redraw). Then the counters
// 0x0605d243 and 0x0605d242 count up and the row's handler runs (table 0x0605d260, a tail jump; r4 = 0x0605d242).
void f_06019a48() {
    auto blank = [] {
        f_060284ae(0xc, option_cell(std::uint32_t(G<sbyte>(0x06085ff0).get())), 0x90,
                   P<char>(G<uint>(0x0605d4f0).get()));
    };
    if (G<byte>(0x06085ff3).get() == 0) {
        const std::uint16_t edge = G<ushort>(0x06063d9a);
        if ((edge & 0x100) != 0) {
            blank();
            if (G<sbyte>(0x06085ff0).get() == 7) {
                G<uint>(0x0605ad10) = 7;
            } else {
                G<sbyte>(0x06085ff0) = 7;
                G<sbyte>(0x06085ff1) = 1;
                G<uint>(0x06059f44) = 0;
                f_06026ce0();
            }
        } else if ((edge & 0x2000) != 0) {
            blank();
            G<sbyte>(0x06085ff0) = sbyte(G<sbyte>(0x06085ff0).get() + 1);
            if (G<sbyte>(0x06085ff0).get() >= 8) G<sbyte>(0x06085ff0) = 0;
            G<sbyte>(0x06085ff1) = 1;
        } else if ((edge & 0x1000) != 0) {
            blank();
            G<sbyte>(0x06085ff0) = sbyte(G<sbyte>(0x06085ff0).get() - 1);
            if (G<sbyte>(0x06085ff0).get() < 0) G<sbyte>(0x06085ff0) = 7;
            G<sbyte>(0x06085ff1) = 1;
        }
    }
    G<byte>(0x0605d243) = byte(G<byte>(0x0605d243).get() + 1);
    G<byte>(0x0605d242) = byte(G<byte>(0x0605d242).get() + 1);
    call(G<uint>(0x0605d260 + std::uint32_t(G<sbyte>(0x06085ff0).get()) * 4).get(), 0x0605d242);
}

// 0x06019bc8: the game mode row's choices (3: Normal, Grand Prix, Endurance; value 0x0605ad00, records 0x06049b12,
// cells 0x06049b0c), cursor row 0.
undefined4 f_06019bc8() {
    options::choices(0, 0x0605ad00, 3, 0x06049b12, 0x06049b0c);
    return 0;  // r0: a leftover the callers do not read
}

// 0x06019d14: row 0's handler: right / left (held: every 25 frames) step the game mode round 0..2; redrawn
// (0x06019bc8).
void f_06019d14() {
    options::step<int>(0x0605ad00, 25);
    if (G<int>(0x0605ad00).get() > 2) G<int>(0x0605ad00) = 0;
    if (G<int>(0x0605ad00).get() < 0) G<int>(0x0605ad00) = 2;
    f_06019bc8();
}

// 0x06019db8: the difficulty row's choices (5; value 0x0605ad0c, records 0x06049b2c, cells 0x06049b18), row 1.
undefined4 f_06019db8() {
    options::choices(1, 0x0605ad0c, 5, 0x06049b2c, 0x06049b18);
    return 0;
}

// 0x06019ef0: row 1's handler: right / left step the difficulty, held every 25 frames (6 with button bit 1 held),
// kept within 0..4; redrawn (0x06019db8).
void f_06019ef0() {
    options::step<int>(0x0605ad0c, (G<ushort>(0x06063d98).get() & 1) != 0 ? 6 : 25);
    if (G<int>(0x0605ad0c).get() >= 5) G<int>(0x0605ad0c) = 4;
    if (G<int>(0x0605ad0c).get() < 0) G<int>(0x0605ad0c) = 0;
    f_06019db8();
}

// 0x06019fb2: the enemy level row's choices (5; value 0x0605ad04, records 0x06049b2c, cells 0x06049b22), row 2.
undefined4 f_06019fb2() {
    options::choices(2, 0x0605ad04, 5, 0x06049b2c, 0x06049b22);
    return 0;
}

}  // namespace spe::game
