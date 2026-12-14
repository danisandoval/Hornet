// 0x0601a000-0x0601afff.
#include "game/functions.h"
#include "game/options.h"
#include "game/rate.h"

namespace spe::game {

// 0x0601a0f0: the options' row 2 handler (enemy level, 0x0605ad04): as row 1's 0x06019ef0, within 0..4; redrawn
// (0x06019fb2).
void f_0601a0f0() {
    options::step<int>(0x0605ad04, (G<ushort>(0x06063d98).get() & 1) != 0 ? 6 : 25);
    if (G<int>(0x0605ad04).get() >= 5) G<int>(0x0605ad04) = 4;
    if (G<int>(0x0605ad04).get() < 0) G<int>(0x0605ad04) = 0;
    f_06019fb2();
}

// 0x0601a1a8 (no Ghidra function; the options' table 0x0605d260 [6]): the key assign row, a jump through the table
// 0x0605d280 by its state 0x06085ff2: 0x0601a1ba (the row), 0x0601a2bc and 0x0601a344 (the screen's set-up), the key
// assign screen 0x06024d14 and 0x0601a574 (back to the options).
void f_0601a1a8() { call(G<uint>(0x0605d280 + std::uint32_t(G<byte>(0x06085ff2).get()) * 4).get()); }

// 0x0601a1ba: key assign state 0, the row: A or C (0x600) steps the states 0x06085ff2 and 0x06085ff3 (the input
// held), clears 0x0605d245 and 0x06059f44, turns the display off (flag 0x80000000) and waits a frame, redraw flag
// set. Then "PRESS NEXT" (0x06049e48) blinks after the key assign label (column + 13, table 0xc) on 0x0605d242: shown
// below 8, else blanked (0x0605d4f0) and the counter restarted above 16.
void f_0601a1ba() {
    if ((G<ushort>(0x06063d9a).get() & 0x600) != 0) {
        G<byte>(0x06085ff2) = byte(G<byte>(0x06085ff2).get() + 1);
        G<byte>(0x06085ff3) = byte(G<byte>(0x06085ff3).get() + 1);
        G<byte>(0x0605d245) = 0;
        G<uint>(0x06059f44) = 0;
        G<uint>(0x0605b6d8) |= 0x80000000;
        f_06026ce0();
        G<byte>(0x06085ff1) = 1;
    }
    const int at = options::cell(6) + 13 * 2;
    if (G<byte>(0x0605d242).get() < 8) {
        f_060284ae(0xc, at, 0x90, P<char>(0x06049e48));
        return;
    }
    f_060284ae(0xc, at, 0x90, P<char>(G<uint>(0x0605d4f0).get()));
    if (G<byte>(0x0605d242).get() > 16) G<byte>(0x0605d242) = 0;
}

// 0x0601a2bc: key assign state 1: the display off (flag 0x80000000), two frames, tables 4, 8 and 0xc cleared, the
// two scroll pictures (0x0600511e: 0x17700 at 0x25e76efc with 8 and at 0x25e77b18 with 9); state 2 next.
void f_0601a2bc() {
    G<uint>(0x0605b6d8) |= 0x80000000;
    f_06026ce0();
    f_06026ce0();
    f_0602853e(4);
    f_0602853e(8);
    f_0602853e(0xc);
    f_06028560();
    f_0600511e(0x25e76efc, 0x17700, 0, 8);
    f_0600511e(0x25e77b18, 0x17700, 0, 9);
    G<byte>(0x06085ff2) = byte(G<byte>(0x06085ff2).get() + 1);
}

// 0x0601a344: key assign state 2: the colours (0x0602761e: 0x60 bytes of 0x0605cf9c to 0x020 and 0x620, 0x40 of
// 0x0605d01c to 0x400), the priorities (0x06019324), the pad picture's map on table 4 (record 0x06063c90 for the pad
// word 0x06063d9e = 0x10, else 0x06063c98 with +0x1000), a frame waited; state 3 next.
void f_0601a344() {
    f_0602761e(0x25f00020, 0x0605cf9c, 0x60);
    f_0602761e(0x25f00620, 0x0605cf9c, 0x60);
    f_0602761e(0x25f00400, 0x0605d01c, 0x40);
    f_06019324();
    if (G<ushort>(0x06063d9e).get() == 0x10)
        f_06028400(4, Ptr<short>(G<uint>(0x06063c90)), 0, int(G<uint>(0x06063c94).get()));
    else
        f_06028400(4, Ptr<short>(G<uint>(0x06063c98)), 0, int(G<uint>(0x06063c9c).get()) + 0x1000);
    f_06026ce0();
    G<byte>(0x06085ff2) = byte(G<byte>(0x06085ff2).get() + 1);
}

// 0x0601a3f4: blanks key assign entry `index` of the pad type `kind` (0xa8: the table at 0x06049ccc, else
// 0x06049c14): its run of cells (count byte [index], first cell byte 0x06049cd4 / 0x06049c1e [index]; the cell pairs
// at 0x06049c28 / 0x06049b36) gets the text 0x06049e54 (0x060283e0), then the blank 0x06049e58 at the entry's
// function cell (0x06059084 / 0x06059060 + 2 x index; 0x060284ae). The table is 8 for entries 1 and 4 (0xa8) or 5
// and 8 (other), else 0xc.
void f_0601a3f4(ushort param_1, short param_2) {
    const std::uint32_t index = param_1;
    const bool a8 = std::uint16_t(param_2) == 0xa8;
    const std::uint32_t first = a8 ? 0x06049cd4 : 0x06049c1e;
    const std::uint32_t counts = a8 ? 0x06049ccc : 0x06049c14;
    const std::uint32_t cells = a8 ? 0x06049c28 : 0x06049b36;
    const std::uint32_t name = a8 ? 0x06059084 : 0x06059060;
    const bool narrow = a8 ? (index == 1 || index == 4) : (index == 5 || index == 8);
    const int table = (narrow ? 2 : 3) * 4;
    const std::uint32_t start = G<byte>(first + index).get();
    for (std::uint32_t k = 0; k < G<byte>(counts + index).get(); k = (k + 1) & 0xff) {
        const std::uint32_t at = cells + (start + k) * 2;
        f_060283e0(table, (int(G<byte>(at + 1).get()) * 0x40 + int(G<byte>(at).get())) * 2, 0, P<char>(0x06049e54));
    }
    const std::uint32_t at = name + index * 2;
    f_060284ae(table, (int(G<byte>(at + 1).get()) * 0x40 + int(G<byte>(at).get())) * 2, 0x60, P<char>(0x06049e58));
}

// 0x0601a574: key assign state 4, back to the options: 0x06059f44 = 0, the display off, two frames, the options'
// scroll pictures (0x0600511e as the mode select's set-up), the title map (record 0x06063af8, +0xa000, table 4), the
// rows redrawn (0x06019928, 0x0601a65e, 0x0601a80c, 0x0601a940), the states 0x06085ff2 / 0x06085ff3 / 0x0605d245
// cleared, the priorities (0x06019324) and the colours (0x0601938c, a tail call).
void f_0601a574() {
    G<uint>(0x06059f44) = 0;
    G<uint>(0x0605b6d8) |= 0x80000000;
    f_06026ce0();
    f_06026ce0();
    f_0600511e(0x25e76174, 0x14000, 0, 9);
    f_0600511e(0x25e761fc, 0x17700, 0, 8);
    f_06028400(4, Ptr<short>(G<uint>(0x06063af8)), 0, int(G<uint>(0x06063afc).get()) + 0xa000);
    G<byte>(0x06085ff1) = 1;
    f_06019928();
    f_0601a65e();
    f_0601a80c();
    f_0601a940();
    G<byte>(0x06085ff2) = 0;
    G<byte>(0x06085ff3) = 0;
    G<byte>(0x0605d245) = 0;
    f_06019324();
    f_0601938c();
}

// 0x0601a5f8: the pad type code for the pad word 0x06063d9e: 0xa8 when it holds 0x10, else 0xa9.
undefined4 f_0601a5f8() {
    return G<ushort>(0x06063d9e).get() == 0x10 ? 0xa8 : 0xa9;
}

// 0x0601a73e: the mode select's music: the sound command 0xae0006ff (type 0xf), or 0xae0007ff when the byte
// 0x0605d241 is set.
void f_0601a73e() {
    f_0601d5f4(0xf, G<byte>(0x0605d241).get() == 0 ? 0xae0006ff : 0xae0007ff);
}

// 0x0601a65e: the sound mode row's choices: STEREO (record 0x06063b68 at 0x624) and MONAURAL (0x06063b70 at 0x63c)
// on table 0xc. On the cursor's row (3) the chosen one blinks between banks 6 and 7 on 0x0605d242 (restarting above
// 16) and the other is bank 3; elsewhere banks 6 and 5. 0x0605d241: 0 stereo, else monaural.
void f_0601a65e() {
    int chosen = 6, other = 5;
    if (G<sbyte>(0x06085ff0).get() == 3) {
        other = 3;
        if (G<byte>(0x0605d242).get() >= 8) {
            chosen = 7;
            if (G<byte>(0x0605d242).get() > 16) G<byte>(0x0605d242) = 0;
        }
    }
    const bool mono = G<byte>(0x0605d241).get() != 0;
    f_06028400(0xc, Ptr<short>(G<uint>(0x06063b68)), 0x624, (mono ? other : chosen) * 0x1000 + int(G<uint>(0x06063b6c).get()));
    f_06028400(0xc, Ptr<short>(G<uint>(0x06063b70)), 0x63c, (mono ? chosen : other) * 0x1000 + int(G<uint>(0x06063b74).get()));
}

// 0x0601a7ac: the options' row 3 handler: left (0x4000) sets stereo (0x0605d241 = 0), right (0x8000) monaural; the
// row redrawn (0x0601a65e) and the driver's output mode command sent (0x0601a73e, a tail call).
void f_0601a7ac() {
    const std::uint16_t edge = G<ushort>(0x06063d9a);
    if ((edge & 0x4000) != 0) G<byte>(0x0605d241) = 0;
    else if ((edge & 0x8000) != 0) G<byte>(0x0605d241) = 1;
    f_0601a65e();
    f_0601a73e();
}

// 0x0601a80c: the options' row 4 handler, the music test: right / left (held: every 20 frames) step the track
// 0x0605d248 (a longword); R, X, Y, Z or L (0xf8) set it to 0; it wraps round 0..20; A or C (0x600) plays the CD-DA
// track 0x0605d248 + 2 (0x06018ddc(n, n, 0)). The track's two text lines (pointers 0x0605d2b4 [2n], [2n + 1]) at 0x79c
// and 0x81c on table 0xc, each first blanked (0x06049cdc; 0x060283e0, bank 0 then 0xe000).
void f_0601a80c() {
    options::step<int>(0x0605d248, 20);
    if ((G<ushort>(0x06063d9a).get() & 0xf8) != 0) G<int>(0x0605d248) = 0;
    if (G<int>(0x0605d248).get() >= 21) G<int>(0x0605d248) = 0;
    if (G<int>(0x0605d248).get() < 0) G<int>(0x0605d248) = 20;
    if ((G<ushort>(0x06063d9a).get() & 0x600) != 0) {
        const auto track = byte(G<int>(0x0605d248).get() + 2);
        f_06018ddc(track, track, 0);
    }
    const std::uint32_t n = G<uint>(0x0605d248);
    f_060283e0(0xc, 0x79c, 0, P<char>(0x06049cdc));
    f_060283e0(0xc, 0x81c, 0, P<char>(0x06049cdc));
    f_060283e0(0xc, 0x79c, short(-0x2000), P<char>(G<uint>(0x0605d2b4 + n * 8).get()));
    f_060283e0(0xc, 0x81c, short(-0x2000), P<char>(G<uint>(0x0605d2b4 + n * 8 + 4).get()));
}

// 0x0601a940: the options' row 5 handler, the sound test: right / left (held: every 20 frames) step the sound
// 0x0605d24c (a byte) round 0..49; R, X, Y, Z or L (0xf8) set it to 0. A or C (0x600): on the first press the two
// sound files are loaded to work RAM-L (GAMED.BIN at 0x200000 and SLCTD.BIN at 0x26d000: 0x06012ec4, 0x06012f00;
// 0x06085ff6 cleared); the bank in sound RAM follows the sound (below 36 GAMED's, 0x060191e0, else SLCTD's,
// 0x06019248; 0x06085ff7 = 0 / 1 holds which); then the commands 0xae0001ff and the sound's (0x06049cfc [n], both type
// 0). The sound's two text lines (pointers 0x0605d35c [2n], [2n + 1]) at 0x91c and 0x99c on table 0xc, first blanked.
void f_0601a940() {
    options::step<sbyte>(0x0605d24c, 20);
    if (G<sbyte>(0x0605d24c).get() >= 50) G<sbyte>(0x0605d24c) = 0;
    if (G<sbyte>(0x0605d24c).get() < 0) G<sbyte>(0x0605d24c) = 49;
    if ((G<ushort>(0x06063d9a).get() & 0xf8) != 0) G<sbyte>(0x0605d24c) = 0;
    if ((G<ushort>(0x06063d9a).get() & 0x600) != 0) {
        if (G<byte>(0x06085ff6).get() != 0) {
            f_06012ec4();
            f_06012f00();
            G<byte>(0x06085ff6) = 0;
        }
        if (G<sbyte>(0x0605d24c).get() < 36) {
            if (G<sbyte>(0x06085ff7).get() != 0) {
                f_060191e0();
                G<sbyte>(0x06085ff7) = 0;
            }
        } else if (G<sbyte>(0x06085ff7).get() != 1) {
            f_06019248();
            G<sbyte>(0x06085ff7) = 1;
        }
        f_0601d5f4(0, 0xae0001ff);
        f_0601d5f4(0, G<uint>(0x06049cfc + std::uint32_t(std::int32_t(G<sbyte>(0x0605d24c).get()) * 4)).get());
    }
    const std::uint32_t n = std::uint32_t(std::int32_t(G<sbyte>(0x0605d24c).get()));
    f_060283e0(0xc, 0x99c, 0, P<char>(0x06049cdc));
    f_060283e0(0xc, 0x91c, 0, P<char>(0x06049cdc));
    f_060283e0(0xc, 0x91c, short(-0x2000), P<char>(G<uint>(0x0605d35c + n * 8).get()));
    f_060283e0(0xc, 0x99c, short(-0x2000), P<char>(G<uint>(0x0605d35c + n * 8 + 4).get()));
}

// 0x0601aae8: the options' row 7 handler, EXIT: A, B or C (0x700) sends the scene to 0x1e (the save, then the mode
// select: 0x0605e0a2 = 1) with the options' state reset (cursor 0x06085ff0, 0x0605d245, 0x06085ff2, 0x06085ff3 = 0,
// redraw flag set), table 0xc cleared, flag 4, the mode select's labels (0x0601950c), the command 0xae0001ff (type
// 0xf) and the CD seek (0x06018e70, a tail call).
void f_0601aae8() {
    if ((G<ushort>(0x06063d9a).get() & 0x700) == 0) return;
    G<uint>(0x0605ad10) = 0x1e;
    G<byte>(0x0605e0a2) = 1;
    G<byte>(0x06085ff0) = 0;
    G<byte>(0x0605d245) = 0;
    G<byte>(0x06085ff1) = 1;
    G<byte>(0x06085ff2) = 0;
    G<byte>(0x06085ff3) = 0;
    f_0602853e(0xc);
    G<uint>(0x0605b6d8) |= 4;
    f_06028560();
    f_0601950c();
    f_0601d5f4(0xf, 0xae0001ff);
    f_06018e70();
}

// 0x0601ab8c: the course's best times for the race screen: 0x06086004 = the word of 0x0605de40 at 12 * course
// (a signed byte) + 4 * the difficulty 0x0605ad00, 0x06086008 = the second word of the block 0x0605de24[2 * course +
// 0x0607eae0].
void f_0601ab8c() {
    const std::uint32_t course = G<uint>(0x0607ead8);
    const std::int32_t row = std::int8_t(std::int8_t(course) * 12);
    G<uint>(0x06086004) = G<uint>(0x0605de40 + std::uint32_t(row) + G<uint>(0x0605ad00).get() * 4).get();
    G<uint>(0x06086008) = G<uint>(G<uint>(0x0605de24 + (course * 2 + G<uint>(0x0607eae0).get()) * 4).get() + 4).get();
}

// 0x0601abc6: the record check at the end of a race: 0x06085ff8 / 0x06085ff9 and the name pointers 0x06085ffc /
// 0x06086000 cleared; the time-attack records updated (0x0601adb0); 0x06085ff9 = 1 for a best lap 0x06078638 (above
// 0) under the course's best lap (+4 of the block 0x0605de24[2 * course]); after the goal (0x0607ebf4) 0x06085ff8 = 1
// for a race time 0x060786a4 under (unsigned) the +0xe8 longword of the block 0x0605dd6c[6 * course + 2 * the
// difficulty 0x0605ad00]. Returns r0: 0 without the goal, else 0xe8.
undefined4 f_0601abc6() {
    G<byte>(0x06085ff8) = 0;
    G<byte>(0x06085ff9) = 0;
    G<uint>(0x06085ffc) = 0;
    G<uint>(0x06086000) = 0;
    f_0601adb0();
    const std::uint32_t course = G<uint>(0x0607ead8);
    const int lap = G<int>(0x06078638);
    if (lap < G<int>(G<uint>(0x0605de24 + course * 8).get() + 4).get() && lap > 0) G<byte>(0x06085ff9) = 1;
    if (G<uint>(0x0607ebf4).get() == 0) return 0;
    const std::uint32_t block = G<uint>(0x0605dd6c + (course * 6 + G<uint>(0x0605ad00).get() * 2) * 4);
    if (G<uint>(0x060786a4).get() < G<uint>(block + 0xe8).get()) G<byte>(0x06085ff8) = 1;
    return 0xe8;
}

// 0x0601adb0: the time-attack records (0x0607eae0 set): the block 0x0605de24[2 * course + 1] takes the player's best lap
// (+0x240 of 0x06078900) at +4 when 0x06078638 (above 0) is under it; after the goal (0x0607ebf4) the race time
// 0x060786a4 replaces the longword of 0x0605de40 at 12 * course (a signed byte) + 4 * the difficulty when under it
// (unsigned). Returns r0 (0 outside a time-attack or without the goal, else that longword's address).
Ptr<undefined1> f_0601adb0() {
    const std::uint32_t course = G<uint>(0x0607ead8);
    const std::uint32_t ta = G<uint>(0x0607eae0);
    const std::uint32_t block = G<uint>(0x0605de24 + (course * 2 + ta) * 4);
    if (ta == 0) return Ptr<undefined1>(0);
    const int lap = G<int>(0x06078638);
    if (lap < G<int>(block + 4).get() && lap > 0) G<uint>(block + 4) = G<uint>(0x06078900 + 0x240).get();
    const std::uint32_t row = 0x0605de40 + std::uint32_t(std::int32_t(std::int8_t(std::int8_t(course) * 12)));
    const std::uint32_t at = row + G<uint>(0x0605ad00).get() * 4;
    if (G<uint>(0x060786a4).get() >= G<uint>(at).get()) return Ptr<undefined1>(row);
    if (G<uint>(0x0607ebf4).get() == 0) return Ptr<undefined1>(0);
    G<uint>(at) = G<uint>(0x060786a4).get();
    return Ptr<undefined1>(row);
}

// 0x0601ac7c: the records' new entries before the name entry: the race-time table (the block 0x0605dd6c[6 * course +
// 2 * the difficulty 0x0605ad00], 20 entries of 12 bytes from +0, the time at +4): a race time 0x060786a4 under the
// last entry's (+0xe8, unsigned) after the goal (0x0607ebf4) moves the slower entries down one (0x06035168, 12 bytes
// each, from the 19th) and takes their place: +4 the time, +8 the car (0x0601ae2c), +9 the byte 0x0605de3c, +10 the
// time-attack byte 0x0607eae0, +0 = 0 (the name follows); 0x06085ffc points at it and 0x06086012 is its rank (0..19),
// else 0x06085ffc = 0. A best lap 0x06078638 (above 0) under the course's (+4 of 0x0605de24[2 * course]) replaces it
// and 0x06086000 points at that block, else 0. Returns r0: 0xe8 when the time is not a record, 0 without the goal,
// else the time-attack byte.
uint f_0601ac7c() {
    const std::uint32_t course = G<uint>(0x0607ead8);
    const std::uint32_t table = G<uint>(0x0605dd6c + (course * 6 + G<uint>(0x0605ad00).get() * 2) * 4);
    const std::uint32_t lap_block = G<uint>(0x0605de24 + course * 8);
    uint result = 0xe8;
    if (G<uint>(0x060786a4).get() < G<uint>(table + 0xe8).get() && (result = 0, G<uint>(0x0607ebf4).get() != 0)) {
        std::uint8_t rank = 19;
        do {
            if (G<uint>(0x060786a4).get() >= G<uint>(table + (rank - 1u) * 12 + 4).get()) break;
            f_06035168(12, table + rank * 12u, table + (rank - 1u) * 12);
            --rank;
        } while (rank != 0);
        const std::uint32_t entry = table + rank * 12u;
        G<uint>(entry + 4) = G<uint>(0x060786a4).get();
        G<byte>(entry + 8) = byte(f_0601ae2c());
        G<byte>(entry + 9) = G<byte>(0x0605de3c).get();
        result = G<uint>(0x0607eae0).get() & 0xff;
        G<byte>(entry + 10) = byte(result);
        G<byte>(entry) = 0;
        G<uint>(0x06085ffc) = entry;
        G<byte>(0x06086012) = rank;
    } else {
        G<uint>(0x06085ffc) = 0;
    }
    const int lap = G<int>(0x06078638);
    if (lap < G<int>(lap_block + 4).get() && lap > 0) {
        G<int>(lap_block + 4) = lap;
        G<uint>(0x06086000) = lap_block;
    } else {
        G<uint>(0x06086000) = 0;
    }
    return result;
}

// 0x0601ae2c: the car byte of a record: the car 0x06078868 (in Saturn mode 0x06083255 the byte of 0x0607eab8 + 10),
// as a byte, + 12 with the automatic gearbox flag 0x06078663.
uint f_0601ae2c() {
    std::uint32_t car = G<byte>(0x06083255).get() != 0 ? (G<uint>(0x0607eab8).get() & 0xff) + 10 : G<uint>(0x06078868).get();
    car &= 0xff;
    if (G<byte>(0x06078663).get() != 0) car += 12;
    return car;
}

// 0x0601ae80: clears the bytes 0x06086010 and 0x06086011, sets 0x0608600f to 0x28, copies colour data to colour RAM
// (0x60 bytes to 0x25f006c0 from 0x0604866c, 0x20 bytes to 0x25f00180 from 0x060485cc, by the CPU) and starts the
// DMA of 0x180 bytes from 0x0604996c to 0x25f00000 (0x0602766c).
void f_0601ae80() {
    G<byte>(0x06086010) = 0;
    G<byte>(0x0608600f) = 0x28;
    G<byte>(0x06086011) = 0;
    f_0602761e(0x25f006c0, 0x0604866c, 0x60);
    f_0602761e(0x25f00180, 0x060485cc, 0x20);
    f_0602766c(0x25f00000, 0x0604996c, 0x180);
}

// 0x0601aeb6: the best-times panel of the demo race (run by 0x06008a18 once the demo counter is below 0x245), a state
// machine on the byte 0x06086011 (jump table 0x0605dec8; the byte 0x0608600f is its wait count, 0x06086010 the first
// row shown, the word 0x06086014 the window's bottom edge):
//   0, 5, 10, 15: the window (0x06039100: window 0 from (1, 0x30) to (0x160, 0xa7)) and the empty rows (0x0601b0d8),
//                 wait 20, next state;
//   1, 7, 12, 17: the course name (0x06028400 with the record at 0x060638c8, +0xc000 to its second word) and five rows
//                 of the table (0x0601b09a: course 0x0607ead8, mode 0x0605ad00 as bytes, first row 0x06086010, which
//                 then grows by 5), wait 10, next state;
//   3, 8, 13, 18: the window's bottom edge grows from 0x30 by 2 a step; past 0xa6 the next state with a wait of 40;
//   20:           the empty rows again and two blank lines (0x060284ae, 0x0604a480, at 0x96 and 0x196);
//   21:           nothing;
//   the others:   the wait counts down; at 0 the next state (the count still drops by one).
void f_0601aeb6() {
    // At 60 (D0007 step 10) once a tick, on sub-step 0: its waits and the window's growth are counts of ticks (what it
    // writes, the window and the rows, stays in the VDP2's registers and VRAM between).
    if (!rate::full()) return;
    auto next = [](std::uint8_t wait) {
        G<byte>(0x0608600f) = wait;
        G<byte>(0x06086011) = std::uint8_t(G<byte>(0x06086011).get() + 1);
    };
    auto window = [](std::uint32_t bottom) { f_06039100(0, 0x30, 0x30, 0, 1, short(bottom), 0x160, 0xa7); };
    switch (G<byte>(0x06086011).get()) {
    case 0: case 5: case 10: case 15:
        G<uint>(0x06086014) = 0x30;
        window(0x30);
        f_0601b0d8();
        next(20);
        return;
    case 1: case 7: case 12: case 17: {
        const std::uint32_t rec = 0x060638c8;
        f_06028400(8, P<short>(G<uint>(rec).get()), 0x96, int(G<uint>(rec + 4).get() + 0xc000));
        f_0601b09a(char(G<uint>(0x0607ead8).get()), char(G<uint>(0x0605ad00).get()), char(G<byte>(0x06086010).get()));
        G<byte>(0x06086010) = std::uint8_t(G<byte>(0x06086010).get() + 5);
        next(10);
        return;
    }
    case 3: case 8: case 13: case 18: {
        window(G<uint>(0x06086014).get() & 0xffff);
        const std::uint32_t bottom = G<uint>(0x06086014).get() + 2;
        G<uint>(0x06086014) = bottom;
        if (bottom >= 0xa7) next(40);
        return;
    }
    case 20:
        f_0601b0d8();
        f_060284ae(8, 0x96, 0x60, P<char>(0x0604a480));
        f_060284ae(8, 0x196, 0x60, P<char>(0x0604a480));
        return;
    case 21:
        return;
    case 2: case 4: case 6: case 9: case 11: case 14: case 16: case 19:
        if (G<byte>(0x0608600f).get() == 0) G<byte>(0x06086011) = std::uint8_t(G<byte>(0x06086011).get() + 1);
        G<byte>(0x0608600f) = std::uint8_t(G<byte>(0x0608600f).get() - 1);
        return;
    default:
        unported(G<uint>(0x0605dec8 + 4u * G<byte>(0x06086011).get()).get());  // past the table: its data words
    }
}

}  // namespace spe::game
