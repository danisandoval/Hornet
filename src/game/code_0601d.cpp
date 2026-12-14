// 0x0601D000-0x0601DFFF.
#include "game/functions.h"
#include "game/rate.h"
#include "sat/machine.h"

namespace spe::game {

namespace {

// 0x0601d6d4, 0x0601d6f8, 0x0601d72c, 0x0601d778, 0x0601d79c (tail calls of 0x0601d5f4): posts `command` unless it
// is the one last posted on this channel (cached at `last`). Returns r0: 0x0601db84's, or `channel` untouched.
uint post_cached(uint channel, uint last, uint command) {
    if (G<uint>(last) == command) return channel;
    const uint r0 = f_0601db84();
    G<uint>(last) = command;
    G<uint>(0x0608604c) = command;
    G<uint>(0x25a02c20) = command;
    return r0;
}

// The logo maps of a logo record pair (0x06028400 at 0x518 on maps 4 and 0: the record's picture and its tile base).
void logo_maps(uint rec4, uint rec0) {
    f_06028400(4, P<short>(G<uint>(rec4)), 0x518, int(G<uint>(rec4 + 4).get()));
    f_06028400(0, P<short>(G<uint>(rec0)), 0x518, int(G<uint>(rec0 + 4).get()));
}

}  // namespace

// 0x0601d014: the second logo: colour RAM bank 0 from 0x0604884c (0x40 bytes, SCU DMA), its maps from the records at
// 0x06063968 and 0x06063970; the fade step 0x06086020 restarts.
void f_0601d014() {
    f_0602766c(0x25f00000, 0x0604884c, 0x40);
    logo_maps(0x06063968, 0x06063970);
    G<uint>(0x06086020) = 0;
}

// 0x0601d074: the third logo: 0x0602853e(4), colour RAM bank 0 from 0x0605d17c (0x40 bytes), its maps from the
// records at 0x06063cf8 and 0x06063d00; the fade step 0x06086020 restarts.
void f_0601d074() {
    f_0602853e(4);
    f_0602766c(0x25f00000, 0x0605d17c, 0x40);
    logo_maps(0x06063cf8, 0x06063d00);
    G<uint>(0x06086020) = 0;
}

// 0x0601d0bc: splits a colour (RGB 5:5:5) into its red, green and blue fields.
void f_0601d0bc(ushort colour, Ptr<ushort> r, Ptr<ushort> g, Ptr<ushort> b) {
    *r = ushort(colour & 0x1f);
    *g = ushort((colour >> 5) & 0x1f);
    *b = ushort((colour >> 10) & 0x1f);
}

// 0x0601d12c: the logo screens' cheat code on pad 1's new presses 0x06063d9a: the state 0x0608602c moves on through
// the sequence 0x1000, 0x1000, 0x2000, 0x2000, 0x4000, 0x8000, 0x4000, 0x8000, 0x400, 0x100, 0x200; any other press
// resets it. At the end the flag byte 0x06086030 is set, the state reset and the sound command 0xae1146ff posted.
void f_0601d12c() {
    static constexpr ushort kSequence[11] = {0x1000, 0x1000, 0x2000, 0x2000, 0x4000, 0x8000,
                                             0x4000, 0x8000, 0x0400, 0x0100, 0x0200};
    const int old = G<int>(0x0608602c);
    const ushort pressed = G<ushort>(0x06063d9a);
    if (old >= 0 && old <= 10 && (pressed & kSequence[old]) != 0) G<int>(0x0608602c) = old + 1;
    if (G<int>(0x0608602c).get() == old && pressed != 0) G<int>(0x0608602c) = 0;
    if (G<int>(0x0608602c).get() == 11) {
        G<byte>(0x06086030) = 1;
        G<int>(0x0608602c) = 0;
        f_0601d5f4(0, 0xae1146ff);
    }
}

// 0x0601d2dc: the title screen's set-up (scene 4): 0x060149e0, the scroll priorities (0x06038bd4), 0x0600a026, a
// picture unpacked into VRAM bank A (0x0600511e), colour RAM from 0x0604842c and 0x0604888c (SCU DMA), two pictures
// unpacked from VRAM into work RAM (0x06028654: 0x06094fa8 and 0x06095f48), the second laid out on map 8 with 0x1000 added
// (0x06028400); the title step 0x0607887f = 0, and 0x060149cc as a tail call.
void f_0601d2dc() {
    f_060149e0();
    f_06038bd4(0x100, 0);
    f_06038bd4(4, 0);
    f_06038bd4(8, 0);
    f_06038bd4(0x10, 6);
    f_06038bd4(0x20, 7);
    f_0600a026();
    f_0600511e(0x25e6f9c4, 0x00017700, 0, 8);
    f_0602766c(0x25f00600, 0x0604842c, 0x40);
    f_0602766c(0x25f00660, 0x0604888c, 0x60);
    f_0602766c(0x25f00000, 0x0604842c, 0x60);
    f_06028654(P<byte>(0x25e759ec), P<byte>(0x06094fa8));
    f_06028654(P<byte>(0x25e75ddc), P<byte>(0x06095f48));
    f_06028400(8, P<short>(0x06095f48), 0, 0x1000);
    G<byte>(0x0607887f) = 0;
    f_060149cc();
}

// 0x0601d3c0: the title screen's step. Start (bit 0x800 of 0x06063d9a) the first time (0x06086024 clear): two
// cheat pads on pad 1's word 0x06063d98 (0xaaa8 sets bits 7 in 0x0605ab16; 0x5d50 in 0x0605ab16 and 0x0605ab17),
// 0x06014884(0x20, 0, 0), the title map from 0x06094fa8 on map 0xc (0x06028400), the counter 0x0607ebcc = 12 and the
// step 0x0607887f = 4. Then the step's handler runs (the table at 0x0605df80).
void f_0601d3c0() {
    if (G<int>(0x06086024).get() == 0 && (G<ushort>(0x06063d9a).get() & 0x800) != 0) {
        if (G<ushort>(0x06063d98).get() == 0xaaa8) G<byte>(0x0605ab16) = byte(G<byte>(0x0605ab16).get() | 7);
        if (G<ushort>(0x06063d98).get() == 0x5d50) {
            G<byte>(0x0605ab16) = byte(G<byte>(0x0605ab16).get() | 7);
            G<byte>(0x0605ab17) = byte(G<byte>(0x0605ab17).get() | 7);
        }
        f_06014884(0x20, 0, 0);
        f_06028400(0xc, P<short>(0x06094fa8), 0, 0);
        G<uint>(0x0607ebcc) = 12;
        G<byte>(0x0607887f) = 4;
        G<uint>(0x06086024) = 1;
    }
    call(G<uint>(0x0605df80 + uint(G<byte>(0x0607887f).get()) * 4));
}

// 0x0601d478: title step 0: 0x0605aaa2 = 2, the scroll offset 0x0607885c = 0x01500000 (0x06014884(0x20, it, 0)), the
// wipe row 0x0607886e = 42 (0x0601d57c), next step.
void f_0601d478() {
    G<ushort>(0x0605aaa2) = 2;
    G<uint>(0x0607885c) = 0x01500000;
    f_06014884(0x20, G<uint>(0x0607885c), 0);
    G<ushort>(0x0607886e) = 42;
    f_0601d57c(42);
    G<byte>(0x0607887f) = byte(G<byte>(0x0607887f).get() + 1);
}

// 0x0601d4a8: title step 1: while the wipe row 0x0607886e is not 0 the offset 0x0607885c drops by 0x00100000
// (0x06014884), the row by 2 (0x0601d57c with the new row); then the offset drops once more and the step moves on.
void f_0601d4a8() {
    if (G<ushort>(0x0607886e).get() != 0) {
        G<int>(0x0607885c) = G<int>(0x0607885c).get() - 0x00100000;
        f_06014884(0x20, G<uint>(0x0607885c), 0);
        G<ushort>(0x0607886e) = ushort(G<ushort>(0x0607886e).get() - 2);
        f_0601d57c(G<ushort>(0x0607886e));
        return;
    }
    G<byte>(0x0607887f) = byte(G<byte>(0x0607887f).get() + 1);
    G<int>(0x0607885c) = G<int>(0x0607885c).get() - 0x00100000;
}

// 0x0601d50c: title step 2 (no Ghidra function): while the offset 0x0607885c is not 0 it shakes out: on fields with
// bit 0 of 0x0607ebc8 set it is halved (towards 0) and stored, on the others its negation is used without storing;
// 0x06014884(0x20, that, 0) as a tail call. At 0 the step moves on.
void f_0601d50c() {
    const int offset = G<int>(0x0607885c);
    if (offset == 0) {
        G<byte>(0x0607887f) = byte(G<byte>(0x0607887f).get() + 1);
        return;
    }
    int value;
    if ((G<uint>(0x0607ebc8).get() & 1) != 0) {
        value = offset / 2;
        G<int>(0x0607885c) = value;
    } else {
        value = -offset;
    }
    f_06014884(0x20, uint(value), 0);
}

// 0x0601d546: title step 3 (no Ghidra function): 0x0600338c(0x0607ebcc, 23) as a tail call.
void f_0601d546() { f_0600338c(G<uint>(0x0607ebcc), 23); }

// 0x0601d568: title step 4 (after Start): the scene word 0x0605ad10 goes to 6 once the counter 0x0607ebcc is below 1.
void f_0601d568() {
    if (G<int>(0x0607ebcc).get() < 1) G<uint>(0x0605ad10) = 6;
}

// 0x0601d57c: the title wipe at `row`: 28 longwords of the table at 0x06094fac (records of 0x58 bytes, from column
// `row`) go to 0x0605aaa6 (two halfwords each), and the line-scroll block at 0x0605aaa2 is laid out on map 0xc at
// (row & 0x3f) * 2 (0x06028400).
void f_0601d57c(ushort row) {
    for (uint i = 0; i < 28; ++i) {
        const uint src = 0x06094fac + i * 0x58 + uint(row) * 2;
        G<ushort>(0x0605aaa6 + i * 4) = G<ushort>(src).get();
        G<ushort>(0x0605aaa8 + i * 4) = G<ushort>(src + 2).get();
    }
    f_06028400(0xc, P<short>(0x0605aaa2), int((row & 0x3f) * 2), 0);
}

// 0x0601d5f4: posts a sound command to the driver's mailbox 0x25a02c20 (also kept at 0x0608604c). Type 0 and 0xf
// post a raw command (bits 31 and 29 set); types 1, 2, 3 and 5 build one from a number (0xa07000ff + n * 0x100 and
// so on) and, like type 4 (raw), skip it when it repeats that channel's last one. Nothing is posted once the driver
// stopped answering (0x06086050). Returns r0 as the SH-2 leaves it (callers pass it on).
uint f_0601d5f4(int type, uint command) {
    const uint dead = G<uint>(0x06086050);
    if (dead != 0) return dead;
    switch (type) {
    case 0:
    case 0xf: {
        if ((command & 0xa0000000) != 0xa0000000) return uint(type);
        const uint r0 = f_0601db84();
        G<uint>(0x25a02c20) = command;
        G<uint>(0x0608604c) = command;
        return r0;
    }
    case 1:
        return post_cached(1, 0x0605df94, (command << 8) + 0xa07000ff);
    case 2:
        return post_cached(2, 0x0605df98, (command << 8) + 0xa17000ff);
    case 3:
        return post_cached(3, 0x0605df9c, (command << 8) + 0xa27000ff);
    case 4:
        return post_cached(4, 0x0605dfa4, command);
    case 5:
        return post_cached(5, 0x0605dfa8, (command << 8) + 0xa37000ff);
    default:
        return uint(type);
    }
}

// 0x0601db84: waits until the driver has taken the last command (the mailbox reads 0), at most 100000 polls; on
// timeout marks the driver dead (0x06086050 = 1). The sound CPU runs alongside the SH-2: here each poll lets the
// native driver take its mailbox. Returns r0: 0, or on timeout the mailbox's last value.
uint f_0601db84() {
    uint value = 0;
    for (uint n = 100000;;) {
        if (--n == 0) {
            G<uint>(0x06086050) = 1;
            return value;
        }
        sat::machine().sound.service();
        value = G<uint>(0x25a02c20);
        if (value == 0) return 0;
    }
}

// 0x0601d7d0: the checkpoint call (on a checkpoint, from 0x0600db64). The checkpoints left (the table 0x0604a50c, 3
// words per course 0x0607ead8, by the difficulty 0x0605ad00, minus the player's lap +0x21c) set the remark counter
// 0x06086058 (counted up when near the end: within 8 / 4 / 2 by course; the first time with a difficulty set only the
// flag 0x06087060 is set, and on course 0 the counter cleared). Past half the course: 0xae1121ff on the final lap
// (once, 0x06086034; 0x06086056 = 0x06086054 = 80) or 0xae1127ff; before half 0xae1126ff (0x06086054 = 1200,
// 0x06086056 = 20). In a time-attack (0x06085ff4): 0xae1121ff on the final lap once (0x06086054 = 80), else 0xae1146ff.
void f_0601d7d0() {
    const std::uint32_t course = G<uint>(0x0607ead8);
    const std::uint32_t row = std::uint32_t(int(std::int8_t(std::uint8_t(course * 12))));
    const int total = G<int>(0x0604a50c + row + G<uint>(0x0605ad00).get() * 4);
    const std::uint32_t obj = G<uint>(0x0607e944);
    const int lap = G<int>(obj + 0x21c);
    const bool final_lap = lap == int(G<uint>(0x06063f28).get() - 1) && G<uint>(0x06086034).get() == 0;
    if (G<byte>(0x06085ff4).get() != 0) {
        if (final_lap) {
            f_0601d5f4(0, 0xae1121ff);
            G<ushort>(0x06086054) = 80;
            G<uint>(0x06086034) = 1;
        } else {
            f_0601d5f4(0, 0xae1146ff);
        }
        return;
    }
    const auto remark = [&](int within, bool clear) {
        if (total - G<int>(obj + 0x21c).get() > within) return;
        if (G<byte>(0x06087060).get() == 0 && G<uint>(0x0605ad00).get() != 0) {
            G<byte>(0x06087060) = 1;
            if (clear) G<ushort>(0x06086058) = 0;
        } else {
            G<ushort>(0x06086058) = ushort(G<ushort>(0x06086058).get() + 1);
        }
    };
    if (G<uint>(0x0607ead8).get() == 0) remark(8, true);
    if (G<uint>(0x0607ead8).get() == 1) remark(4, false);
    if (G<uint>(0x0607ead8).get() == 2) remark(2, false);
    const int half = total / 2;
    if (G<int>(obj + 0x21c).get() + 1 > half) {
        if (G<int>(obj + 0x21c).get() == int(G<uint>(0x06063f28).get() - 1) && G<uint>(0x06086034).get() == 0) {
            f_0601d5f4(0, 0xae1121ff);
            G<ushort>(0x06086056) = 80;
            G<ushort>(0x06086054) = 80;
            G<uint>(0x06086034) = 1;
        } else {
            f_0601d5f4(0, 0xae1127ff);
            G<ushort>(0x06086054) = 0x4b0;
            G<ushort>(0x06086056) = 20;
        }
    } else {
        f_0601d5f4(0, 0xae1126ff);
        G<ushort>(0x06086054) = 0x4b0;
        G<ushort>(0x06086056) = 20;
    }
}

// 0x0601d9b0: the delayed remark: unless in a time-attack (0x06085ff4), the delay 0x06086056 (not while 0x0608605a
// is 1) counts down and at its end the remark 0x06086058 of the course plays (course 0: 1 0xae1129ff, 2 0xae112bff, 3
// 0xae112aff (20 frames), 4 0xae112bff, 5 0xae112cff (20), 6 0xae112bff; course 1: 1 and 3 0xae112bff, 6 0xae112dff;
// course 2: 8 0xae112fff; 40 frames in 0x06086054 unless noted; course 0 or 1 without a remark: 100); with
// 0x0608605a = 1 the delay ends in 0xae1120ff (0x0608605a, 0x06086056 cleared, 0x06086054 = 40).
void f_0601d9b0() {
    if (G<byte>(0x06085ff4).get() != 0) return;
    if (!rate::full()) return;  // (its delay counts ticks: sub-step 0 at 60, D0007 step 11)
    const auto play = [](uint sound, std::uint16_t hold) {
        G<ushort>(0x06086056) = 0;
        f_0601d5f4(0, sound);
        G<ushort>(0x06086054) = hold;
    };
    const std::uint16_t delay = G<ushort>(0x06086056);
    if (delay != 0 && G<byte>(0x0608605a).get() != 1) {
        G<ushort>(0x06086056) = ushort(delay - 1);
        if (delay == 1) {
            const std::uint32_t course = G<uint>(0x0607ead8);
            const std::uint16_t r = G<ushort>(0x06086058);
            if (course == 0) {
                switch (r) {
                case 1: play(0xae1129ff, 40); break;
                case 2: play(0xae112bff, 40); break;
                case 3: play(0xae112aff, 20); break;
                case 4: play(0xae112bff, 40); break;
                case 5: play(0xae112cff, 20); break;
                case 6: play(0xae112bff, 40); break;
                default: G<ushort>(0x06086054) = 100; break;
                }
            } else if (course == 1) {
                switch (r) {
                case 1:
                case 3: play(0xae112bff, 40); break;
                case 6: play(0xae112dff, 40); break;
                default: G<ushort>(0x06086054) = 100; break;
                }
            } else if (course == 2 && r == 8) {
                play(0xae112fff, 40);
            }
        }
    }
    if (G<byte>(0x0608605a).get() != 1) return;
    const std::uint16_t d = G<ushort>(0x06086056);
    G<ushort>(0x06086056) = ushort(d - 1);
    if (d != 1) return;
    G<byte>(0x0608605a) = 0;
    G<ushort>(0x06086056) = 0;
    G<ushort>(0x06086054) = 40;
    f_0601d5f4(0, 0xae1120ff);
}

namespace {

constexpr std::uint32_t kPlayer = 0x06078900;
constexpr std::uint32_t kClockMap = 0x0605dff4;  // the time glyph map 0x0601e26c fills
constexpr std::uint32_t kClockClamp = 599999;    // 9'59"99

// A text record of the table 0x06063750 (`offset`: its map pointer, then its bank word) at `cell` of screen 8.
void ta_record(std::uint32_t offset, int cell, int bank) {
    f_06028400(8, Ptr<short>(G<uint>(0x06063750 + offset)), cell, int(G<uint>(0x06063750 + offset + 4).get()) + bank);
}

// The time glyph map at `cell` of screen 8 in `bank` (+ the clock record's bank word 0x060639fc).
void ta_clock(int cell, int bank) {
    f_06028400(8, Ptr<short>(kClockMap), cell, int(G<uint>(0x060639fc).get()) + bank);
}

std::uint32_t clamped(std::uint32_t t) { return t >= kClockClamp ? kClockClamp : t; }

// Bit 7 of the blink byte `addr` after it grows by 0x40 (on for two of four frames).
bool blink_off(std::uint32_t addr) {
    G<byte>(addr) = std::uint8_t(G<byte>(addr).get() + 0x40);
    return (G<byte>(addr).get() & 0x80) != 0;
}

}  // namespace

// 0x0601dbb8: the time-attack's lap panel off course 0 (0x060786ac set: the panel rows cleared, 0x0601ddf6). Once
// (0x06087068) at the goal bit 0 of 0x0607ebf4, or with 0x0607eabc set while the player's +3 has no bit 8: shown 160
// frames (0x0608706a) with the lap time 0x06087070 = the split 0x060786a0 against the course's lap record (the table
// 0x0605ddb4, three laps; 0x0605ddd4 and six on course 2: index (+0x230 - 1) % 0x06087074 by 0x060350b0) in
// 0x0608706c, the label 9, or 10 (a new record, which the table takes). Then, while 0x0605dfed (+0x30 a frame) is
// below 0xc0: the lap's label (0x0605e008 + 14 x index at 0x7c8), the record's label at 0x842 (bank label << 12),
// "LAP" at 0x942, the record and the lap time (clamped to 9'59"99) at 0x8c4 / 0x9c4; else the rows cleared. At the
// end of the 160 frames the panel goes (0x0601ddf6).
void f_0601dbb8() {
    // At 60 (D0007 step 11) once a tick, on sub-step 0: its 160 frames, its blink (+0x30) and the lap's catch are
    // ticks (the rows it writes stay in the VDP2 between).
    if (!rate::full()) return;
    if (G<uint>(0x060786ac).get() != 0) {
        f_0601ddf6();
        return;
    }
    const bool fresh = G<byte>(0x06087068).get() == 0;
    const bool goal = (G<uint>(0x0607ebf4).get() & 1) != 0;
    const bool lap = (G<uint>(0x0607eabc).get() & 1) != 0 && (G<byte>(kPlayer + 3).get() & 8) == 0;
    if (fresh && (goal || lap)) {
        G<byte>(0x06087068) = 1;
        G<ushort>(0x0608706a) = 0xa0;
        G<byte>(0x0605dfed) = 0;
        G<uint>(0x06087070) = G<uint>(0x060786a0).get();
        std::uint32_t table = 0x0605ddb4;
        G<uint>(0x06087074) = 3;
        if (G<uint>(0x0607ead8).get() == 2) {
            table = 0x0605ddd4;
            G<uint>(0x06087074) = 6;
        }
        const auto index = [] { return f_060350b0(G<uint>(0x06087074), G<uint>(kPlayer + 0x230).get() - 1); };
        G<uint>(0x0608706c) = G<uint>(table + index() * 4).get();
        G<byte>(0x0608707c) = 9;
        if (G<uint>(0x06087070).get() < G<uint>(0x0608706c).get()) {
            G<byte>(0x0608707c) = 10;
            G<uint>(0x0608706c) = G<uint>(0x06087070).get();
            G<uint>(table + index() * 4) = G<uint>(0x06087070).get();
        }
    }
    if (G<byte>(0x06087068).get() == 0) return;
    G<byte>(0x0605dfed) = std::uint8_t(G<byte>(0x0605dfed).get() + 0x30);
    if (G<byte>(0x0605dfed).get() < 0xc0) {
        const std::uint32_t index = f_060350b0(G<uint>(0x06087074), G<uint>(kPlayer + 0x230).get() - 1);
        f_06028400(8, Ptr<short>(0x0605e008 + index * 14), 0x7c8, int(G<uint>(0x060639fc).get()) + 0x9000);
        f_06028400(8, Ptr<short>(G<uint>(0x060639d8)), 0x842,
                   int(G<uint>(0x060639e4).get()) + (int(G<byte>(0x0608707c).get()) << 12));
        f_06028400(8, Ptr<short>(G<uint>(0x060639e0)), 0x942, int(G<uint>(0x060639e4).get()) + 0x9000);
        f_0601e26c(G<uint>(0x0608706c));
        ta_clock(0x8c4, 0x9000);
        f_0601e26c(clamped(G<uint>(0x06087070)));
        ta_clock(0x9c4, 0x9000);
    } else {
        f_0601ddf6();
    }
    G<ushort>(0x0608706a) = ushort(G<ushort>(0x0608706a).get() - 1);
    if (G<ushort>(0x0608706a).get() == 0) {
        G<byte>(0x06087068) = 0;
        f_0601ddf6();
    }
}

// 0x0601ddf6: the time-attack's lap panel cleared: rows 0x7c2 and 0x8c2 (0x060284ae) and 0x9c2 (palette 0xe000) of
// screen 8 with the blank 0x0605ace3.
void f_0601ddf6() {
    f_060284ae(8, 0x7c2, 0x90, Ptr<char>(0x0605ace3));
    f_060284ae(8, 0x8c2, 0x90, Ptr<char>(0x0605ace3));
    f_060283e0(8, 0x9c2, -0x2000, Ptr<char>(0x0605ace3));  // 0xe000
}

// 0x0601de50: the time-attack's race clock: the race frames 0x0607ebd0 x 5 (clamped to 9'59"99) at 0x644; while the
// best lap (the player's +0x240) beats the stored best 0x06086008 and the lap count +0x21c is set, the best lap goes
// to the record of course and mode (0x0605de24[course * 2 + 0x0607eae0] + 4), the label 0x060639c8 at 0x3c2 and the
// best lap at 0x444 blinking (0x0605dfec; off: row 0x442 blanked).
void f_0601de50() {
    f_0601e26c(clamped(G<uint>(0x0607ebd0).get() * 5));
    ta_clock(0x644, 0x9000);
    const std::uint32_t best = G<uint>(kPlayer + 0x240);
    if (!(best < G<uint>(0x06086008).get() && G<uint>(kPlayer + 0x21c).get() != 0)) return;
    const std::uint32_t slot = G<uint>(0x0605de24 + (G<uint>(0x0607ead8).get() * 2 + G<uint>(0x0607eae0).get()) * 4);
    G<uint>(slot + 4) = best;
    ta_record(0x278, 0x3c2, 0xa000);
    if (blink_off(0x0605dfec)) {
        f_060283e0(8, 0x442, -0x2000, Ptr<char>(0x0605ace3));  // 0xe000
        return;
    }
    f_0601e26c(G<uint>(kPlayer + 0x240));
    ta_clock(0x444, 0xa000);
}

// 0x0601df88: the time-attack's times after the race: the best lap (the player's +0x240) at 0x444 under the label
// 0x060639c8 when it beats 0x06086008; the race time 0x0607863c at 0x644; when that beats the stored 0x06086004 the
// label 0x060639d0 at 0x4c2 and the time at 0x544 blinking (0x0605dfec; off: row 0x542 blanked), 0x644 again clamped.
void f_0601df88() {
    if (G<uint>(kPlayer + 0x240).get() < G<uint>(0x06086008).get()) {
        ta_record(0x278, 0x3c2, 0xa000);
        f_0601e26c(G<uint>(kPlayer + 0x240));
        ta_clock(0x444, 0xa000);
    }
    f_0601e26c(G<uint>(0x0607863c));
    ta_clock(0x644, 0x9000);
    if (G<uint>(0x0607863c).get() >= G<uint>(0x06086004).get()) return;
    ta_record(0x280, 0x4c2, 0xa000);
    f_0601e26c(clamped(G<uint>(0x0607863c)));
    ta_clock(0x644, 0x9000);
    if (blink_off(0x0605dfec)) {
        f_060283e0(8, 0x542, -0x2000, Ptr<char>(0x0605ace3));  // 0xe000
        return;
    }
    f_0601e26c(clamped(G<uint>(0x0607863c)));
    ta_clock(0x544, 0xa000);
}

}  // namespace spe::game
