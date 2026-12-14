// 0x06015000-0x06015FFF: the race end's effects (types of the table 0x0605bc14, records 0x06084fc8, 0x44 bytes each).
#include "game/functions.h"

namespace spe::game {

namespace {

// Effect record `i` (0x06084fc8 + i * 0x44, the SH-2's signed 16-bit offset): +0 type, +1 done flag, +2 state, +4/+8
// position, +0xc scale, +0x10.. speeds, +0x2c / +0x30 angles, +0x34 target, +0x38 / +0x3c limits, +0x40 parameter,
// +0x41 counter.
std::uint32_t rec(std::uint32_t i) { return 0x06084fc8 + std::uint32_t(std::int16_t((i & 0xff) * 0x44)); }

}  // namespace

// 0x0601503a: effect type 5, the end of the result screen: in a time-attack replay with the goal (0x06085ff4,
// 0x0607ebf4, no ghost, 0x0607eae0 set) and a replay shorter than 0x2a94 frames (0x0607ed88, unsigned) the replay
// screen starts: map 12 on, "REPLAY" and its frame texts on map 12, the record freed, 0x06085f8b-0x06085f8e = 0, 0,
// 14, 10. A longer replay clears 0x0607ed8c; otherwise (and then) 0x06015338 leaves the race end.
undefined4 f_0601503a(undefined1 index) {
    if (G<byte>(0x06085ff4).get() == 0 || G<uint>(0x0607ebf4).get() == 0 || G<byte>(0x06078635).get() != 0 ||
        G<uint>(0x0607eae0).get() == 0) {
        f_06015338();
        return 0;
    }
    if (G<uint>(0x0607ed88).get() < 0x2a94) {
        f_0602853e(12);
        f_06028560();
        f_060032d4();
        f_060284ae(12, 800, 0x60, Ptr<char>(0x06044c78));
        f_060284ae(12, 0x51e, 0x60, Ptr<char>(0x06044c80));
        f_060284ae(12, 0x532, 0x60, Ptr<char>(0x06044c84));
        f_060284ae(12, 0x51c, 0x90, Ptr<char>(0x06044c88));
        f_060172e4(index);
        G<byte>(0x06085f8c) = 0;
        G<byte>(0x06085f8d) = 14;
        G<byte>(0x06085f8e) = 10;
        G<byte>(0x06085f8b) = 0;
        return 0;
    }
    G<ushort>(0x0607ed8c) = 0;
    f_06015338();
    return 0;
}

// 0x06015150: effect type 21, the time attack's choice after the goal script (screen 12, the cursor at row 0x06085f8e,
// column 0x06085f8d, bytes): Right (0x8000 of the edges 0x06063d9a) erases it (0x06044c8c) and picks choice 1 at
// column 0x18, Left choice 0 at column 0xe (0x06085f8b; the blink byte 0x06085f8c = 0). C (0x200) on row 0xc adds 2
// to the choice; then choice 0 replays (0x0607ed8c = 1, 0x0605ad08 = 1, 0x06085f92 = 1, 0x0607ed88 = 8,
// 0x06015338, scene 0xe), 2 saves (0x0601f5e0), 3 saves the ghost (0x0601f784), 1 leaves as B (0x100) does
// (0x0607ed8c = 0, 0x06085f92 = 0, 0x0607ed88 = 8, 0x06015338). The blink byte steps by 0x40: the cursor 0x06044c88
// on the three non-zero steps, blank at 0.
void f_06015150() {
    const auto cell = [] {
        return int((std::uint32_t(G<sbyte>(0x06085f8e).get()) * 0x40 + std::uint32_t(G<sbyte>(0x06085f8d).get())) * 2);
    };
    const std::uint32_t edges = G<ushort>(0x06063d9a);
    if ((edges & 0x8000) != 0) {
        f_060284ae(0xc, cell(), 0x90, Ptr<char>(0x06044c8c));
        G<byte>(0x06085f8b) = 1;
        G<byte>(0x06085f8d) = 0x18;
        G<byte>(0x06085f8c) = 0;
    } else if ((edges & 0x4000) != 0) {
        f_060284ae(0xc, cell(), 0x90, Ptr<char>(0x06044c8c));
        G<byte>(0x06085f8d) = 0xe;
        G<byte>(0x06085f8b) = 0;
        G<byte>(0x06085f8c) = 0;
    }
    bool leave = false;
    if ((edges & 0x200) != 0) {
        if (G<byte>(0x06085f8e).get() == 0xc) G<byte>(0x06085f8b) = byte(G<byte>(0x06085f8b).get() + 2);
        const std::uint8_t choice = G<byte>(0x06085f8b);
        if (choice == 1) {
            leave = true;
        } else if (choice == 0) {
            G<ushort>(0x0607ed8c) = 1;
            G<uint>(0x0605ad08) = 1;
            G<ushort>(0x06085f92) = 1;
            G<uint>(0x0607ed88) = 8;
            f_06015338();
            G<uint>(0x0605ad10) = 0xe;
        } else if (choice == 2) {
            f_0601f5e0();
        } else if (choice == 3) {
            f_0601f784();
        }
    } else if ((edges & 0x100) != 0) {
        leave = true;
    }
    if (leave) {
        G<ushort>(0x0607ed8c) = 0;
        G<ushort>(0x06085f92) = 0;
        G<uint>(0x0607ed88) = 8;
        f_06015338();
    }
    G<byte>(0x06085f8c) = byte(G<byte>(0x06085f8c).get() + 0x40);
    f_060284ae(0xc, cell(), 0x90, Ptr<char>(G<byte>(0x06085f8c).get() != 0 ? 0x06044c88 : 0x06044c8c));
}

// 0x06015338: leaves the race end: 0x06018e70, screen 0x100's priority 0, 0x06085f8a = 0, scene 0x1e, the record
// check (0x0601abc6: a best lap 0x06085ff9 or race time 0x06085ff8 into the records goes to the name entry, scene 0x1a,
// with 0x0601ac7c unless 0x06085f92); the effect records cleared; priorities 0x100 -> 0, 4 -> 1, 0x10 -> 6; display
// off; two empty frames (0x06020cf4 and the frame end 0x060078dc) after a frame wait; maps 4 and 12 on, 0x06028560,
// 0x060032d4, flag 4 in 0x0605b6d8 and another frame wait; priorities 0x100 -> 4, 4 -> 0; and the course's scroll set
// (the table 0x0605b724 by 0x0607ead8, a tail call).
void f_06015338() {
    f_06018e70();
    f_06038bd4(0x100, 0);
    G<byte>(0x06085f8a) = 0;
    G<uint>(0x0605ad10) = 0x1e;
    f_0601abc6();
    if ((G<byte>(0x06085ff8).get() | G<byte>(0x06085ff9).get()) != 0) {
        if (G<ushort>(0x06085f92).get() == 0) f_0601ac7c();
        G<uint>(0x0605ad10) = 0x1a;
    }
    f_060172bc();
    f_06038bd4(0x100, 0);
    f_06038bd4(4, 1);
    f_06038bd4(0x10, 6);
    f_060149e0();
    G<uint>(0x0605a00c) = 0;
    f_06026ce0();
    G<ushort>(0x0605a016) = 3;
    f_06020cf4();
    f_060078dc();
    f_06020cf4();
    f_060078dc();
    f_0602853e(4);
    f_0602853e(12);
    f_06028560();
    f_060032d4();
    G<uint>(0x0605b6d8) = G<uint>(0x0605b6d8).get() | 4;
    G<uint>(0x0605a00c) = 0;
    f_06026ce0();
    f_06038bd4(0x100, 4);
    f_06038bd4(4, 0);
    call(G<uint>(0x0605b724 + G<uint>(0x0607ead8).get() * 4));
}

// 0x06015474: effect type 17, a pause in the goal's script: the record is freed.
void f_06015474(uint index) { f_060172e4(ushort(index & 0xff)); }

// 0x06015482: effect type 18, the goal's end: 0x06085f8a = 0, 0x06085f92 = 0 (halfword), the goal bit 0 of
// 0x0607ebf4; to the ending (scene 0x16) outside a time trial (0x0607eae0) in places 1-3 (the player's +0x224 below
// 3) or with player 2's A held (0x400 of 0x06063da0), else to the result screen (0x18); 0x0601e0de; the record freed.
void f_06015482(undefined1 index) {
    G<byte>(0x06085f8a) = 0;
    G<ushort>(0x06085f92) = 0;
    G<uint>(0x0607ebf4) = G<uint>(0x0607ebf4).get() | 1;
    const bool top = G<uint>(0x0607eae0).get() == 0 && G<int>(G<uint>(0x0607e944).get() + 0x224).get() < 3;
    if (top || (G<ushort>(0x06063da0).get() & 0x400) != 0) G<uint>(0x0605ad10) = 0x16;
    else G<uint>(0x0605ad10) = 0x18;
    f_0601e0de();
    f_060172e4(ushort(byte(index)));
}

// 0x0601550c: effect type 19 state 0: the four GOAL letters (records 0-3) get the path start +0x1c and step +0x20
// from 0x0605b838 (8 bytes each) and the speed +0x24 = 0x60 (0x50 for letters 1 and 2); the next state.
void f_0601550c(ushort index) {
    for (std::uint32_t i = 0; i < 4; ++i) {
        const std::uint32_t r = rec(i);
        G<uint>(r + 0x1c) = G<uint>(0x0605b838 + i * 8).get();
        G<uint>(r + 0x20) = G<uint>(0x0605b83c + i * 8).get();
        G<uint>(r + 0x24) = 0x60;
        if (i == 1 || i == 2) G<uint>(r + 0x24) = 0x50;
    }
    const std::uint32_t r = rec(index);
    G<byte>(r + 2) = byte(G<byte>(r + 2).get() + 1);
}

// 0x060155a4: effect type 19 state 1, the GOAL letters' wobble: letters 0 and 3 take +0x10 = 0x06027552(+0x1c,
// 0xddb2) and +0x14 = |0x06027552(+0x1c, 0x8000)|, letters 1 and 2 +0x10 = +0x1c; each: +0x18 += +0x24 and +0x1c +=
// +0x20.
void f_060155a4() {
    for (std::uint32_t i = 0; i < 4; ++i) {
        const std::uint32_t r = rec(i);
        if (i == 3 || i == 0) {
            G<uint>(r + 0x10) = f_06027552(G<int>(r + 0x1c), 0xddb2);
            const int v = int(f_06027552(G<int>(r + 0x1c), 0x8000));
            G<int>(r + 0x14) = v;
            if (v < 0) G<int>(r + 0x14) = -G<int>(r + 0x14).get();
        } else {
            G<uint>(r + 0x10) = G<uint>(r + 0x1c).get();
        }
        G<int>(r + 0x18) = G<int>(r + 0x18).get() + G<int>(r + 0x24).get();
        G<int>(r + 0x1c) = G<int>(r + 0x1c).get() + G<int>(r + 0x20).get();
    }
}

// 0x06015678: effect type 19: runs the record's state from the table 0x0605b858.
void f_06015678(uint index) { call(G<uint>(0x0605b858 + std::uint32_t(G<byte>(rec(index) + 2).get()) * 4), index & 0xff); }

// 0x060156a6: effect type 16 state 0, a GOAL letter (the record index `index` picks it): position +4, +8, scale +0xc
// and the end +0x34 from 0x0605b860 (16 bytes each); its corners (0x06016dd8); its sprite record (0x06085490 +
// index * 0x18): the character word +6 from the bytes 0x0605b8a0 (copied to the stack), +4 = 1, +5 = 0x3a; the
// counter +0x41 = 60; the next state.
void f_060156a6(byte index) {
    const std::uint32_t r = rec(index);
    const std::uint32_t t = 0x0605b860 + std::uint32_t(index) * 16;
    G<uint>(r + 4) = G<uint>(t).get();
    G<uint>(r + 8) = G<uint>(t + 4).get();
    G<uint>(r + 0xc) = G<uint>(t + 8).get();
    G<uint>(r + 0x34) = G<uint>(t + 12).get();
    f_06016dd8(index);
    const std::uint32_t s = 0x06085490 + std::uint32_t(std::int16_t(std::uint32_t(index) * 0x18));
    G<ushort>(s + 6) = G<byte>(0x0605b8a0 + index).get();
    G<byte>(s + 4) = 1;
    G<byte>(s + 5) = 0x3a;
    G<byte>(r + 0x41) = 0x3c;
    G<byte>(r + 2) = byte(G<byte>(r + 2).get() + 1);
}

// 0x0601574c: effect type 16 state 1, a GOAL letter flying in: +4/+8/+0xc move by +0x10/+0x14/+0x18; x +4 stops at
// the end +0x34 (from below for letters 1 and 3: at or past it, else from above), y +8 at 0 (not above), the scale
// +0xc at 0x10000 (not above); the corners (0x06016dd8); the counter +0x41 counts down and at 0 the next state.
void f_0601574c(byte index) {
    const std::uint32_t r = rec(index);
    G<int>(r + 4) = G<int>(r + 4).get() + G<int>(r + 0x10).get();
    G<int>(r + 8) = G<int>(r + 8).get() + G<int>(r + 0x14).get();
    G<int>(r + 0xc) = G<int>(r + 0xc).get() + G<int>(r + 0x18).get();
    if (index == 1 || index == 3) {
        if (G<int>(r + 4).get() >= G<int>(r + 0x34).get()) G<int>(r + 4) = G<int>(r + 0x34).get();
    } else if (!(G<int>(r + 4).get() > G<int>(r + 0x34).get())) {
        G<int>(r + 4) = G<int>(r + 0x34).get();
    }
    if (G<int>(r + 8).get() >= 0) G<int>(r + 8) = 0;
    if (G<int>(r + 0xc).get() >= 0x10000) G<int>(r + 0xc) = 0x10000;
    f_06016dd8(index);
    G<byte>(r + 0x41) = byte(G<byte>(r + 0x41).get() - 1);
    if (G<byte>(r + 0x41).get() == 0) G<byte>(r + 2) = byte(G<byte>(r + 2).get() + 1);
}

// 0x060158a4: state 2 of the table 0x0605b8a4: nothing (an rts).
void f_060158a4(uint) {}

// 0x060158b0: effect type 16: runs the record's state from the table 0x0605b8a4.
void f_060158b0(uint index) { call(G<uint>(0x0605b8a4 + std::uint32_t(G<byte>(rec(index) + 2).get()) * 4), index & 0xff); }

// 0x060158de: effect type 8, the place call: outside a time-attack (0x0607eae0) the record is marked done and the
// announcer's command for the player's place (+0x224 of 0x06078900) from 0x06044bd8 is posted; in a time-attack the
// script's wait is set to 1. The record is freed.
void f_060158de(byte index) {
    if (G<uint>(0x0607eae0).get() == 0) {
        G<byte>(rec(index) + 1) = 1;
        f_0601d5f4(0, G<uint>(0x06044bd8 + G<uint>(0x06078900 + 0x224).get() * 4).get());
    } else {
        G<ushort>(0x06085f94) = 1;
    }
    f_060172e4(index);
}

// 0x06015954: effect type 7: the eight letters (records 0-7) back to state 2 with +0x30 = 0, their angle +0x2c turned
// home by 0x2000 a frame (down from 1-0x7fff, up to 0x10000 from above 0x8000) and each drawn (0x06016dd8); when all
// eight are home (0 or exactly 0x8000, set to 0) the record is freed.
void f_06015954(undefined1 index) {
    int home = 0;
    for (std::uint32_t b = 0; b < 8; ++b) {
        const std::uint32_t r = rec(b);
        G<int>(r + 0x30) = 0;
        G<byte>(r + 2) = 2;
        const int v = G<int>(r + 0x2c);
        if (v < 0x8000 && v > 0) {
            const int n = v - 0x2000;
            G<int>(r + 0x2c) = n;
            if (n < 0) G<int>(r + 0x2c) = 0;
        } else if (v > 0x8000) {
            const int n = v + 0x2000;
            G<int>(r + 0x2c) = n;
            if (n > 0x10000) G<int>(r + 0x2c) = 0x10000;
        } else {
            G<int>(r + 0x2c) = 0;
            ++home;
        }
        f_06016dd8(byte(b));
    }
    if (home == 8) f_060172e4(byte(index));
}

// 0x06015aa4: state 0 of effect type 6: marked done; each letter's +0x30 = -0x2000 and, with the parameter 1, its
// state 2; the next state.
void f_06015aa4(ushort index) {
    G<byte>(rec(index) + 1) = 1;
    for (std::uint32_t b = 0; b < 8; ++b) {
        G<uint>(rec(b) + 0x30) = 0xffffe000u;
        if (G<byte>(rec(index) + 0x40).get() == 1) G<byte>(rec(b) + 2) = 2;
    }
    G<byte>(rec(index) + 2) = byte(G<byte>(rec(index) + 2).get() + 1);
}

// 0x06015b48: state 1 of effect type 6: letters 0-6 tilt back by 0xc00 a frame to 0, letter 7 down by 0xc00 to 0
// (from below it is 0 at once), each drawn; when all eight are at 0 the record is freed.
void f_06015b48(undefined1 index) {
    int done = 0;
    for (std::uint32_t b = 0; b < 8; ++b) {
        const std::uint32_t a = rec(b) + 0x30;
        if (b < 7) {
            const int n = G<int>(a).get() + 0xc00;
            G<int>(a) = n;
            if (n >= 0) {
                G<int>(a) = 0;
                ++done;
            }
        } else {
            const int n = G<int>(a).get() - 0xc00;
            G<int>(a) = n;
            if (n < 1) {
                G<int>(a) = 0;
                ++done;
            }
        }
        f_06016dd8(byte(b));
    }
    if (done == 8) f_060172e4(byte(index));
}

// 0x06015c30: effect type 6: runs the record's state from the table 0x0605b8b0.
void f_06015c30(uint index) { call(G<uint>(0x0605b8b0 + std::uint32_t(G<byte>(rec(index) + 2).get()) * 4), index & 0xff); }

// 0x06015c5e: effect type 14 (the goal script): the eight letters (records 0-7) tilted back, +0x30 = -0x2000; this
// record is freed.
void f_06015c5e(undefined1 index) {
    for (std::uint32_t i = 0; i < 8; ++i) G<uint>(rec(i) + 0x30) = 0xffffe000u;
    f_060172e4(ushort(std::uint8_t(index)));
}

// 0x06015cac: effect type 15 (the goal script): each letter's tilt +0x30 comes up by 0x800 a frame and stops at 0;
// this record is freed once all eight are there.
void f_06015cac(undefined1 index) {
    int done = 0;
    for (std::uint32_t i = 0; i < 8; ++i) {
        const int v = G<int>(rec(i) + 0x30).get() + 0x800;
        G<int>(rec(i) + 0x30) = v;
        if (v >= 0) {
            G<int>(rec(i) + 0x30) = 0;
            ++done;
        }
    }
    if (done == 8) f_060172e4(ushort(std::uint8_t(index)));
}

// 0x06015d30: effect type 12 (the goal script): each letter's tilt +0x30 = 0 and a letter in state 2 goes to state
// 5; this record is freed.
void f_06015d30(undefined1 index) {
    for (std::uint32_t i = 0; i < 8; ++i) {
        G<uint>(rec(i) + 0x30) = 0;
        if (G<byte>(rec(i) + 2).get() == 2) G<byte>(rec(i) + 2) = 5;
    }
    f_060172e4(ushort(std::uint8_t(index)));
}

// 0x06015d94: effect type 13 (the goal script): the eight letters to state 9 with the swing count +0x41 = 3; this
// record is freed.
void f_06015d94(undefined1 index) {
    for (std::uint32_t i = 0; i < 8; ++i) {
        G<byte>(rec(i) + 2) = 9;
        G<byte>(rec(i) + 0x41) = 3;
    }
    f_060172e4(ushort(std::uint8_t(index)));
}

// 0x06015de8: effect type 10: the record named by the parameter (+0x40) goes to state 5; this record is freed.
void f_06015de8(uint index) {
    const std::uint32_t target = G<byte>(rec(index) + 0x40);
    G<byte>(rec(target) + 2) = 5;
    f_060172e4(ushort(index & 0xff));
}

// 0x06015e26: effect type 11: records 0-7 to state 8 with x +4 = the end +0x34 and +0x2c, +0x30 = 0; this record is
// freed.
void f_06015e26(undefined1 index) {
    for (std::uint32_t i = 0; i < 8; ++i) {
        const std::uint32_t r = rec(i);
        G<byte>(r + 2) = 8;
        G<uint>(r + 4) = G<uint>(r + 0x34).get();
        G<uint>(r + 0x2c) = 0;
        G<uint>(r + 0x30) = 0;
    }
    f_060172e4(ushort(byte(index)));
}

// 0x06015e78: type 9 state 8: the swing count +0x41 = 0, the first swing (0x06015eb8, which steps the state).
void f_06015e78(byte index) {
    const std::uint32_t r = rec(index);
    G<byte>(r + 0x41) = 0;
    f_06015eb8(index);
    G<byte>(r + 2) = byte(G<byte>(r + 2).get() + 1);
}

// 0x06015eb8: type 9 state 9, a swing's set-up: the entry ((+0x41 * 4 + index * 16) & 0xff) of the 16-byte table
// 0x0605b8b8 gives the end +0x34, the speed +0x10 (+0x1c = 1 when it is +-0x100000, else 0), the angle end +0x38 and
// its step +0x18; after a Start skip (0x06085f89) the angle +0x30 and x +4 take entry index * 16 + 8's +8 and +0; the
// next state.
void f_06015eb8(uint index) {
    const std::uint32_t r = rec(index);
    const std::uint32_t k = (std::uint32_t(G<byte>(r + 0x41).get()) * 4 + (index & 0xff) * 16) & 0xff;
    const std::uint32_t e = 0x0605b8b8 + k * 4;
    G<uint>(r + 0x34) = G<uint>(e).get();
    G<uint>(r + 0x10) = G<uint>(e + 4).get();
    G<uint>(r + 0x1c) = 0;
    if (f_06035438(G<int>(r + 0x10)) == 0x100000) G<uint>(r + 0x1c) = 1;
    G<uint>(r + 0x38) = G<uint>(e + 8).get();
    G<uint>(r + 0x18) = G<uint>(e + 12).get();
    if (G<byte>(0x06085f89).get() != 0) {
        const std::uint32_t s = 0x0605b8b8 + ((index & 0xff) * 16 + 8) * 4;
        G<uint>(r + 0x30) = G<uint>(s + 8).get();
        G<uint>(r + 4) = G<uint>(s).get();
    }
    G<byte>(r + 2) = byte(G<byte>(r + 2).get() + 1);
}

// 0x06015fb0: type 9 state 10, a swing: the angle +0x30 steps by +0x18 to the end +0x38 (from either side) unless
// already there; x +4 moves by +0x10 and within 0xf0000 of the end +0x34 the speed brakes (+-0x40000 and an
// acceleration of 0x800 against it, both doubled with +0x1c set); at the end (passed in the speed's direction) x
// stops there: the swing count +0x41 steps and below 4 the state goes back (to 9), else to 2. The corners
// (0x06016dd8) before.
void f_06015fb0(byte index) {
    const std::uint32_t r = rec(index);
    bool arrived = false;
    if (G<int>(r + 0x30).get() != G<int>(r + 0x38).get()) {
        const int a = G<int>(r + 0x30).get() + G<int>(r + 0x18).get();
        G<int>(r + 0x30) = a;
        if (G<int>(r + 0x18).get() < 0 && a <= G<int>(r + 0x38).get()) G<int>(r + 0x30) = G<int>(r + 0x38).get();
        if (G<int>(r + 0x38).get() <= G<int>(r + 0x30).get() && G<int>(r + 0x18).get() >= 0)
            G<int>(r + 0x30) = G<int>(r + 0x38).get();
    }
    const int x = G<int>(r + 4).get() + G<int>(r + 0x10).get();
    G<int>(r + 4) = x;
    if (f_06035438(x - G<int>(r + 0x34).get()) < 0xf0001) {
        int acc;
        if (G<int>(r + 0x10).get() < 0) {
            acc = -0x800;
            G<int>(r + 0x10) = int(0xfffc0000u);
        } else {
            G<int>(r + 0x10) = 0x40000;
            acc = 0x800;
        }
        if (G<int>(r + 0x1c).get() != 0) {
            G<int>(r + 0x10) = G<int>(r + 0x10).get() << 1;
            acc <<= 1;
        }
        G<int>(r + 0x10) = G<int>(r + 0x10).get() - acc;
    }
    if (G<int>(r + 0x10).get() < 0 && G<int>(r + 4).get() <= G<int>(r + 0x34).get()) {
        G<int>(r + 4) = G<int>(r + 0x34).get();
        arrived = true;
    } else if (G<int>(r + 0x34).get() <= G<int>(r + 4).get() && G<int>(r + 0x10).get() >= 0) {
        G<int>(r + 4) = G<int>(r + 0x34).get();
        arrived = true;
    }
    f_06016dd8(index);
    if (arrived) {
        G<byte>(r + 0x41) = byte(G<byte>(r + 0x41).get() + 1);
        if (G<byte>(r + 0x41).get() < 4) G<byte>(r + 2) = byte(G<byte>(r + 2).get() - 1);
        else G<byte>(r + 2) = 2;
    }
}

}  // namespace spe::game
