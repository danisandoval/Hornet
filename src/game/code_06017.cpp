// 0x06017000-0x06017FFF.
#include "game/functions.h"
#include "game/rate.h"

namespace spe::game {

namespace {

// Effect record `i` of the race end (code_06015.cpp).
std::uint32_t effect(std::uint32_t i) { return 0x06084fc8 + std::uint32_t(std::int16_t((i & 0xff) * 0x44)); }

}  // namespace

// 0x060170fc: effect type 20: CD track 18 played (0x06018ddc(0x12, 0x12, 0)); the record is freed.
void f_060170fc(undefined1 index) {
    f_06018ddc(0x12, 0x12, 0);
    f_060172e4(byte(index));
}

// 0x06017116: effect type 22: 0x06018e1e(0x12); the record is freed.
void f_06017116(undefined1 index) {
    f_06018e1e(0x12);
    f_060172e4(byte(index));
}

// 0x0601712c: runs the race end's effects: each of the 18 records with a type calls that type's handler from the
// table 0x0605bc14 (copied to the stack by the SH-2) with its index.
// At 60 (D0007) the effects step in whole ticks on sub-step 0, so their states, counters and scripts are the 20 Hz
// game's exactly; the letters' sprite corners move by thirds (Machine::Rate::sprite_follow): a
// sprite showing the same character before and after the tick spreads the tick's change of its corners over the
// three steps, any other takes its new corners at once.
void f_0601712c() {
    if (rate::thirds()) {
        auto& follow = rate::state().sprite_follow;
        constexpr std::uint32_t kSprites = 12;
        auto sprite = [](std::uint32_t k) { return 0x06085490 + k * 0x18; };
        const int sub = rate::sub();
        // The effects that read the pad (the time attack's choice, effect type 21) see the tick's edges: those of
        // sub-steps 1 and 2 are kept for the next sub-step 0.
        auto& edge_latch = rate::state().effect_edge;
        if (sub != 0) {
            edge_latch = std::uint16_t(edge_latch | G<ushort>(0x06063d9a).get());
            for (std::uint32_t k = 0; k < kSprites; ++k)
                for (std::uint32_t w = 0; w < 8; ++w) {
                    const std::uint32_t a = sprite(k) + 8 + w * 2;
                    G<ushort>(a) = ushort(G<ushort>(a).get() + rate::third_of(follow[k][w], sub));
                }
            return;
        }
        std::array<std::array<std::uint16_t, 8>, kSprites> before{};
        std::array<std::uint32_t, kSprites> key{};
        for (std::uint32_t k = 0; k < kSprites; ++k) {
            key[k] = G<uint>(sprite(k) + 4);
            for (std::uint32_t w = 0; w < 8; ++w) before[k][w] = G<ushort>(sprite(k) + 8 + w * 2);
        }
        {
            const std::uint16_t edges = G<ushort>(0x06063d9a);
            G<ushort>(0x06063d9a) = std::uint16_t(edges | edge_latch);
            edge_latch = 0;
            rate::WholeTicks ticks;
            f_0601712c();
            G<ushort>(0x06063d9a) = edges;
        }
        for (std::uint32_t k = 0; k < kSprites; ++k) {
            const bool same = key[k] == G<uint>(sprite(k) + 4).get() && G<ushort>(sprite(k) + 6).get() != 0;
            for (std::uint32_t w = 0; w < 8; ++w) {
                const std::uint32_t a = sprite(k) + 8 + w * 2;
                const std::int16_t d = same ? std::int16_t(G<ushort>(a).get() - before[k][w]) : 0;
                follow[k][w] = d;
                G<ushort>(a) = ushort(G<ushort>(a).get() - (d - rate::third_of(d, 0)));
            }
        }
        return;
    }
    for (std::uint32_t i = 0; i < 0x12; ++i) {
        const std::uint32_t type = G<byte>(effect(i));
        if (type != 0) call(G<uint>(0x0605bc14 + (type - 1) * 4), i);
    }
}

// 0x060172bc: clears the 18 effect records and their sprite records.
void f_060172bc() {
    for (std::uint32_t i = 0; i < 0x12; ++i) {
        f_060172e4(ushort(i));
        f_06017330(ushort(i));
    }
}

// 0x060172e4: frees effect record `index`: its bytes +0..+2, longwords +4..+0x38 and bytes +0x40 / +0x41 cleared.
void f_060172e4(ushort index) {
    const std::uint32_t r = effect(index);
    G<byte>(r + 2) = 0;
    G<byte>(r + 1) = 0;
    G<byte>(r) = 0;
    for (std::uint32_t o = 0x0c; o >= 4; o -= 4) G<uint>(r + o) = 0;
    for (std::uint32_t o = 0x18; o >= 0x10; o -= 4) G<uint>(r + o) = 0;
    for (std::uint32_t o = 0x24; o >= 0x1c; o -= 4) G<uint>(r + o) = 0;
    for (std::uint32_t o = 0x30; o >= 0x28; o -= 4) G<uint>(r + o) = 0;
    G<uint>(r + 0x38) = 0;
    G<uint>(r + 0x34) = 0;
    G<byte>(r + 0x41) = 0;
    G<byte>(r + 0x40) = 0;
}

// 0x06017330: clears sprite record `index` (0x06085490 + index * 0x18): bytes +4 / +5, the character word +6 and the
// eight corner words +8..+0x16. Returns 0.
undefined4 f_06017330(ushort index) {
    const std::uint32_t s = 0x06085490 + std::uint32_t(std::int16_t((index & 0xff) * 0x18));
    G<byte>(s + 4) = 0;
    G<ushort>(s + 6) = 0;
    G<byte>(s + 5) = 0;
    for (std::uint32_t i = 0; i < 8; ++i) G<ushort>(s + 8 + i * 2) = 0;
    return 0;
}

// 0x06017372: the first effect record whose type is `type` (0: a free one); 18 when none.
byte f_06017372(char type) {
    std::uint32_t i = 0;
    for (; i < 0x12; ++i)
        if (G<byte>(effect(i)).get() == byte(type)) break;
    return byte(i);
}

// 0x060173ac: the result texts written into the text columns 0x06085640 (0x06017784; table 0x06044b84, 0x06044bb4 in
// a time-attack, of column / row word pairs): three labels (0x06063a28 / 0x06063a38 / 0x06063a30 with the tiles of
// 0x06063a2c + 0x3000); the race time (0x060786a4 at most 599999; without the goal 0x0607ebd0 * 5) and the player's
// best lap (+0x240) as eight-character pictures (0x06005dd4's digits through the glyph tables 0x0605bc90 copied to the
// stack, tiles 0x06063a0c + 0x3000, into a 8 x 2 picture copied from 0x0605bc6c); in a time-attack the label
// 0x06063a40 (tiles 0x06063a44 + 0x5000), else the place (+0x224 + 1): its suffix (st / nd / rd / th by the last
// digit, th for 11-13; 0x06063a98.. with 0x06063a9c + 0x6000) and its digits (0x06063750 + (n + 95) * 8 with
// 0x06063a4c + 0x5000, the tens only when not 0). Returns 0x06017784's r0.
undefined4 f_060173ac() {
    SatStack frame;
    const Ptr<ushort> picture = frame.alloc<ushort>(18);
    f_06035228(36, picture.addr, 0x0605bc6c);
    const std::uint32_t glyph_top = 0x0605bc90, glyph_bottom = 0x0605bc90 + 28;  // two tables of 14 words
    std::uint32_t layout = 0x06044b84;
    if (G<uint>(0x0607eae0).get() != 0) layout = 0x06044bb4;
    const auto word = [&](std::uint32_t n) { return ushort(G<ushort>(layout + n * 2).get()); };
    const std::uint32_t labels = 0x06063750 + 0x2d8;
    f_06017784(Ptr<ushort>(G<uint>(labels).get()), short(G<uint>(labels + 4).get() + 0x3000), word(0), word(1));
    f_06017784(Ptr<ushort>(G<uint>(0x06063750 + 0x2e8).get()), short(G<uint>(labels + 4).get() + 0x3000), word(3), word(4));
    f_06017784(Ptr<ushort>(G<uint>(0x06063750 + 0x2e0).get()), short(G<uint>(labels + 4).get() + 0x3000), word(9), word(10));
    const std::uint32_t player = 0x06078900;
    const std::uint32_t best_lap = G<uint>(player + 0x240);
    int time = G<int>(0x060786a4);
    if (time >= 0x927bf) time = 0x927bf;
    if ((G<uint>(0x0607ebf4).get() & 1) == 0) time = int(G<uint>(0x0607ebd0).get() * 5);
    const auto fill = [&](std::uint32_t digits) {
        for (std::uint32_t i = 0; i < 8; ++i) {
            const std::uint32_t d = G<byte>(digits + i);
            G<ushort>(picture.addr + 4 + i * 2) = G<ushort>(glyph_top + d * 2).get();
            G<ushort>(picture.addr + 20 + i * 2) = G<ushort>(glyph_bottom + d * 2).get();
        }
    };
    fill(f_06005dd4(undefined4(time)).addr);
    const std::uint32_t times = G<uint>(0x06063750 + 0x2bc);
    f_06017784(picture, short(times + 0x3000), word(6), word(7));
    fill(f_06005dd4(undefined4(best_lap)).addr);
    f_06017784(picture, short(times + 0x3000), word(12), word(13));
    const int place = G<int>(player + 0x224).get() + 1;
    const int tens = f_06034fe0(10, place);
    const int ones = f_06035c2c(10, place);
    if (G<uint>(0x0607eae0).get() != 0)
        return f_06017784(Ptr<ushort>(G<uint>(0x06063750 + 0x2f0).get()), short(G<uint>(0x06063750 + 0x2f4).get() + 0x5000),
                          word(15), word(16)),
               0;
    const std::uint32_t suffix_tiles = G<uint>(0x06063750 + 0x34c).get() + 0x6000;
    std::uint32_t suffix = 0x06063750 + 0x360;  // "th"
    if (place < 11 || place > 13) {
        if (ones == 1) suffix = 0x06063750 + 0x348;
        else if (ones == 2) suffix = 0x06063750 + 0x350;
        else if (ones == 3) suffix = 0x06063750 + 0x358;
    }
    f_06017784(Ptr<ushort>(G<uint>(suffix).get()), short(suffix_tiles), word(21), word(22));
    const std::uint32_t digit_tiles = G<uint>(0x06063750 + 0x2fc).get() + 0x5000;
    if (tens != 0)
        f_06017784(Ptr<ushort>(G<uint>(0x06063750 + std::uint32_t(tens + 95) * 8).get()), short(digit_tiles), word(15), word(16));
    f_06017784(Ptr<ushort>(G<uint>(0x06063750 + std::uint32_t(ones + 95) * 8).get()), short(digit_tiles), word(18), word(19));
    return 0;
}

// 0x0601772e: draws the text columns from `first` to the right edge (columns 0 .. 43 - first of 0x06085640) into map
// 12 at the map columns first + 64 on (0x06028400).
void f_0601772e(int first) {
    const std::uint32_t count = std::uint32_t(0x2c - first) & 0xff;
    for (std::uint32_t i = 0; i < count; ++i, ++first)
        f_06028400(12, Ptr<short>(0x06085640 + std::uint32_t(std::int16_t(i * 0x36))), (first + 0x40) * 2, 0);
}

// 0x06017784: copies a picture (width, height, then its tile words) into the text columns 0x06085640 at column `col`
// and row `row` (columns of 0x36 bytes: two header words, then the rows), each tile plus `add`.
void f_06017784(Ptr<ushort> picture, short add, ushort col, int row) {
    const std::uint32_t w = G<ushort>(picture.addr), h = G<ushort>(picture.addr + 2);
    std::uint32_t r = std::uint32_t(row + 2);
    for (std::uint32_t y = 0; y < h; ++y, ++r) {
        for (std::uint32_t x = 0; x < w; ++x, ++col) {
            const std::uint32_t dst = 0x06085640 + std::uint32_t(std::int16_t((col & 0xff) * 54)) + (r & 0xff) * 2;
            G<ushort>(dst) = ushort(G<ushort>(picture.addr + 4 + (y * w + x) * 2).get() + ushort(add));
        }
        col = ushort(col - w);
    }
}

// 0x06017814: course 0's animated scenery, drawn by the master after its cell walk (0x06006868). Three models, each
// under a pushed matrix (0x06026dbc ... 0x06026df8), transformed by 0x06031d8c and projected by 0x06031a28 (r5 the
// word 0x06089e98 as the flag unless noted):
// - the angle 0x06085fac falls by 0x333 a field; translated by (0x06048128, 0x0604812c, -0x06048130) and turned
//   (0x06026ede) by it: 8 vertices at 0x00237d88, 6 polygons at 0x00237de8;
// - the angle 0x06085fbc rises by 0x333 a field, except every eleventh (the word counter 0x0605be18 reaching 10 is
//   reset and the angle falls by 0x1ccb); translated by (0x06048134, 0x06048138, -0x0604813c) and turned (0x06026f2a):
//   4 vertices at 0x00237e78, 1 polygon at 0x00237ea8; the counter then counts up;
// - 4 vertices at 0x00237ec0, 1 polygon at 0x00237ef0, its flag the word 0x06089e98 or 0x06089e9a by bit 2 of the
//   counter.
// Then the course-end model by state 0x0605be1a (2 when the player's +0x21c has reached 0x06063f28 - 1 (unsigned),
// else 0 with the byte 0x06078636 set, else 1): vertex list / count and polygon list / count from the tables at
// 0x06062290 / 0x060622b4 and 0x0606229c / 0x060622a8. Last the three animated sign counters 0x0605be24, 0x0605be22 and
// 0x0605be20 (words; 0x0605be26 picks which are stepped by 0x06017c9c, the others count down by 1, 2, 3; a value below 1
// restarts at 48), and their colour slots 0x06063f64 + 8 * the words 0x06069a06 / 0x06069a08 / 0x06069a0a take
// 3 * the counter + 0x0606a4f0. 0x0605be26 advances (mod 4) on each new press of bit 0x40 of 0x06063d98 while
// 0x0607ead0 is 0 and the mode word 0x0607ebc4 has a bit of 0x000a0000 (0x0605be2a holds the press); otherwise it, the
// press and 0x0605be28 are cleared.
void f_06017814() {
    // At 60 (D0007): the turning models by thirds (the second one's snap back and its counter once a tick, its first
    // third with them; the in-between steps of the snap's tick hold it); the sign counters once a tick.
    const bool tick = rate::full();
    f_06026dbc();
    G<int>(0x06085fac) = G<int>(0x06085fac).get() - rate::third(0x333);
    f_06026e2e(G<uint>(0x06048128).get(), G<uint>(0x0604812c).get(), 0u - G<uint>(0x06048130).get());
    f_06026ede(G<int>(0x06085fac).get());
    f_06031d8c(Ptr<uint>(0x00237d88u), 8);
    f_06031a28(0x00237de8, G<ushort>(0x06089e98).get(), 6);
    f_06026df8();

    f_06026dbc();
    if (tick && G<ushort>(0x0605be18).get() == 10) {
        G<ushort>(0x0605be18) = 0;
        G<int>(0x06085fbc) = G<int>(0x06085fbc).get() - 0x1ccb;
    } else if (tick || G<ushort>(0x0605be18).get() != 1) {
        G<int>(0x06085fbc) = G<int>(0x06085fbc).get() + rate::third(0x333);
    }
    f_06026e2e(G<uint>(0x06048134).get(), G<uint>(0x06048138).get(), 0u - G<uint>(0x0604813c).get());
    f_06026f2a(G<int>(0x06085fbc).get());
    f_06031d8c(Ptr<uint>(0x00237e78u), 4);
    f_06031a28(0x00237ea8, G<ushort>(0x06089e98).get(), 1);
    f_06026df8();

    if (tick) G<ushort>(0x0605be18) = ushort(G<ushort>(0x0605be18).get() + 1);
    f_06026dbc();
    f_06031d8c(Ptr<uint>(0x00237ec0u), 4);
    const std::uint32_t pick = (G<ushort>(0x0605be18).get() & 4u) >> 2;
    f_06031a28(0x00237ef0, G<ushort>(0x06089e44 + 2 * (pick + 42)).get(), 1);
    f_06026df8();

    if (G<uint>(G<uint>(0x0607e940).get() + 0x21c).get() >= G<uint>(0x06063f28).get() - 1u)
        G<ushort>(0x0605be1a) = 2;
    else
        G<ushort>(0x0605be1a) = G<byte>(0x06078636).get() != 0 ? 0 : 1;
    f_06026dbc();
    {
        const std::uint32_t s = 4u * G<ushort>(0x0605be1a).get();
        f_06031d8c(Ptr<uint>(G<uint>(0x06062290 + s).get()), G<int>(0x060622b4 + s).get());
        f_06031a28(G<int>(0x0606229c + s).get(), G<ushort>(0x06089e98).get(), G<int>(0x060622a8 + s).get());
    }
    f_06026df8();

    if (G<uint>(0x0607ead0).get() == 0 && (G<uint>(0x0607ebc4).get() & 0x000a0000u) != 0) {
        if ((G<ushort>(0x06063d98).get() & 0x40) == 0) {
            G<short>(0x0605be2a) = 0;
        } else if (G<short>(0x0605be2a).get() == 0) {
            G<short>(0x0605be2a) = 1;
            G<short>(0x0605be26) = short(G<short>(0x0605be26).get() + 1);
            G<short>(0x0605be26) = short(G<short>(0x0605be26).get() & 3);
        }
    } else {
        G<short>(0x0605be28) = 0;
        G<short>(0x0605be26) = 0;
        G<short>(0x0605be2a) = 0;
    }

    auto add = [](std::uint32_t a, int d) { G<short>(a) = short(G<short>(a).get() + d); };
    switch (tick ? G<short>(0x0605be26).get() : -1) {
    case 0:
        add(0x0605be24, -1);
        add(0x0605be22, -2);
        add(0x0605be20, -3);
        break;
    case 1:
        f_06017c9c(Ptr<short>(0x0605be24u));
        add(0x0605be22, -2);
        add(0x0605be20, -3);
        break;
    case 2:
        f_06017c9c(Ptr<short>(0x0605be22u));
        if (G<byte>(0x06085fcc).get() == 0) f_06017c78();
        add(0x0605be20, -3);
        break;
    case 3:
        f_06017c9c(Ptr<short>(0x0605be20u));
        if (G<short>(0x0605be28).get() == 0) f_06017bf4();
        break;
    default: break;
    }
    if (G<short>(0x0605be24).get() < 1) G<short>(0x0605be24) = 48;
    if (G<short>(0x0605be20).get() < 1) G<short>(0x0605be20) = 48;
    if (G<short>(0x0605be22).get() < 1) G<short>(0x0605be22) = 48;
    const std::int32_t base = G<int>(0x0606a4f0).get();
    G<int>(0x06063f64 + 8u * G<ushort>(0x06069a06).get()) = G<short>(0x0605be24).get() * 3 + base;
    G<int>(0x06063f64 + 8u * G<ushort>(0x06069a08).get()) = G<short>(0x0605be22).get() * 3 + base;
    G<int>(0x06063f64 + 8u * G<ushort>(0x06069a0a).get()) = G<short>(0x0605be20).get() * 3 + base;
}

// 0x06017bf4: in mode 0x00020000 only, when the three sign counters 0x0605be24 / 0x0605be22 / 0x0605be20 are equal at
// 42 or 18: 0x0607eaac gains 140 or 100, 0x0605be28 is set and the sound command 0xae1117ff is posted (type 0).
void f_06017bf4() {
    if (G<uint>(0x0607ebc4).get() != 0x00020000) return;
    const std::int16_t a = G<short>(0x0605be24).get();
    if (a != G<short>(0x0605be22).get() || a != G<short>(0x0605be20).get()) return;
    if (a == 42) G<uint>(0x0607eaac) = G<uint>(0x0607eaac).get() + 0x8c;
    else if (a == 18) G<uint>(0x0607eaac) = G<uint>(0x0607eaac).get() + 100;
    else return;
    G<short>(0x0605be28) = 1;
    f_0601d5f4(0, 0xae1117ffu);
}

// 0x06017c78: when the counters 0x0605be24 and 0x0605be22 are equal at 42, the byte 0x06085fcc is set and the sound
// command 0xae1118ff is posted (type 0).
void f_06017c78() {
    if (G<short>(0x0605be24).get() != G<short>(0x0605be22).get() || G<short>(0x0605be24).get() != 42) return;
    G<byte>(0x06085fcc) = 1;
    f_0601d5f4(0, 0xae1118ffu);
}

// 0x06017c9c: snaps a sign counter (a word, taken unsigned) to the nearest multiple of six: r = the value mod 6
// (0x06035c2c); below 4 the value loses r, else it gains 6 - r. The result (r0) is not read.
uint f_06017c9c(Ptr<short> param_1) {
    const std::uint32_t v = G<ushort>(param_1.addr).get();
    const std::uint32_t q = std::uint16_t(f_06035c2c(6, int(v)));
    if (std::int32_t(q) < 4) G<ushort>(param_1.addr) = std::uint16_t(v - q);
    else G<ushort>(param_1.addr) = std::uint16_t(v - q + 6);
    return 0;
}

// 0x06017cec: course 1's animated scenery, drawn by the master after its cell walk (0x06006868). The sprite slots of
// the table at 0x06063f64 (8 bytes each: a word, a halfword at +6) named by the halfword indexes at 0x06069b7e.. are
// stepped: the counters 0x0605be2c and 0x0605be2e count up; slot [0x06069b7e]'s +6 is 0x3a8 while the player's section
// (+0x21c of 0x0607e944) is below 0x06063f28 - 1, else 0x3bc; slots [0x06069b7e] and [0x06069b96] move on 0x90 per
// field for five fields, then restart from 0x06089e28 (0x06089e2c past that section) and 0x06089e30. Every fourth field
// the ten slots [0x06069bf4..0x06069c3e] restart from 0x06089e34 / 0x06089e38, otherwise they move on 0x40. Slot
// [0x06069ba4] is 0x06089e40, +0x100 when bit 0x10 of 0x0605be2e is set. The player's course position +0x1ec sets
// the flags 0x0605be36 (1 within 0xa8..0xc1) and 0x0605be38 (4 within 0x4b..0x57); within 0x89..0xb6 the two angles
// 0x0605be10 (+0x333) and 0x0605be14 (+0x666) turn the 14 models placed by the 12-byte records at 0x06048078 (push,
// translate by x, y, -z, turn 0xc000 about one axis and the angle of record parity plus (n & 3) * 0x1555 about another,
// the model at 0x00288734 / 0x002887c4 with the texture entry 0x06089e98, pop). Then 0x06021178 and 0x06018278.
void f_06017cec() {
    constexpr std::uint32_t kSlots = 0x06063f64;
    auto slot = [](std::uint32_t index_at) { return kSlots + 8u * G<ushort>(index_at).get(); };
    const std::uint32_t player = G<uint>(0x0607e944);
    // At 60 (D0007 step 10): the counters and the sprite slots' frames once a tick (sub-step 0); the turning models
    // by thirds.
    const bool tick = rate::full();
    if (tick) G<short>(0x0605be2c) = short(G<short>(0x0605be2c).get() + 1);
    if (tick) G<short>(0x0605be2e) = short(G<short>(0x0605be2e).get() + 1);
    std::uint32_t first;
    if (G<uint>(player + 0x21c).get() < G<uint>(0x06063f28).get() - 1u) {
        G<ushort>(slot(0x06069b7e) + 6) = 0x3a8;
        first = G<uint>(0x06089e28);
    } else {
        G<ushort>(slot(0x06069b7e) + 6) = 0x3bc;
        first = G<uint>(0x06089e2c);
    }
    if (!tick) {
    } else if (G<short>(0x0605be2c).get() > 5) {
        G<uint>(slot(0x06069b7e)) = first;
        G<uint>(slot(0x06069b96)) = G<uint>(0x06089e30).get();
        G<short>(0x0605be2c) = 0;
    } else {
        G<int>(slot(0x06069b7e)) = G<int>(slot(0x06069b7e)).get() + 0x90;
        G<int>(slot(0x06069b96)) = G<int>(slot(0x06069b96)).get() + 0x90;
    }
    static constexpr std::uint32_t kGroupA[5] = {0x06069bf4, 0x06069c0c, 0x06069c1e, 0x06069c2e, 0x06069c3e};
    static constexpr std::uint32_t kGroupB[5] = {0x06069bfc, 0x06069c04, 0x06069c14, 0x06069c26, 0x06069c36};
    static constexpr std::uint32_t kStepped[10] = {0x06069bf4, 0x06069bfc, 0x06069c04, 0x06069c0c, 0x06069c14,
                                                   0x06069c1e, 0x06069c26, 0x06069c2e, 0x06069c36, 0x06069c3e};
    if (!tick) {
    } else if ((G<ushort>(0x0605be2e).get() & 3) == 0) {
        for (std::uint32_t a : kGroupA) G<uint>(slot(a)) = G<uint>(0x06089e34).get();
        for (std::uint32_t b : kGroupB) G<uint>(slot(b)) = G<uint>(0x06089e38).get();
    } else {
        for (std::uint32_t s : kStepped) G<int>(slot(s)) = G<int>(slot(s)).get() + 0x40;
    }
    if ((G<ushort>(0x0605be2e).get() & 0x10) != 0) G<int>(slot(0x06069ba4)) = G<int>(0x06089e40).get() + 0x100;
    else G<int>(slot(0x06069ba4)) = G<int>(0x06089e40).get();
    const int at = G<int>(player + 0x1ec);
    G<ushort>(0x0605be36) = (at >= 0xa8 && at <= 0xc1) ? 1 : 0;
    G<ushort>(0x0605be38) = (at >= 0x4b && at <= 0x57) ? 4 : 0;
    if (at >= 0x89 && at <= 0xb6) {
        G<int>(0x0605be10) = G<int>(0x0605be10).get() + rate::third(0x333);
        G<int>(0x0605be14) = G<int>(0x0605be14).get() + rate::third(0x666);
        for (std::uint32_t n = 0; n < 14; ++n) {
            f_06026dbc();
            const std::uint32_t rec = 0x06048078 + ((n & 0xff) * 12 & 0xff);
            f_06026e2e(G<uint>(rec).get(), G<uint>(rec + 4).get(), 0u - G<uint>(rec + 8).get());
            f_06026ede(0xc000);
            f_06026f2a(int(G<uint>(0x0605be10 + (n & 1) * 4).get() + (n & 3) * 0x1555));
            f_06031d8c(Ptr<uint>(0x00288734u), 12);
            f_06031a28(0x002887c4, G<ushort>(0x06089e98).get(), 3);
            f_06026df8();
        }
    }
    f_06021178();
    f_06018278();
}

// 0x060171ac: in scenes 0x15 and 0x19, while the byte 0x06084fc8 is set and 0x06084fc9 clear, appends the textured
// commands (0x060280f8) of the 24-byte records 0x06085538, 0x06085520, 0x06085508, 0x060854f0 (scene 0x19 only), then
// 0x060854d8, 0x060854c0, 0x060854a8, 0x06085490 at the command pointer 0x060785fc (+0x20 each), counting 0x0605a008.
void f_060171ac() {
    const std::uint32_t scene = G<uint>(0x0605ad10).get();
    if (scene != 0x15 && scene != 0x19) return;
    if (!(G<byte>(0x06084fc8).get() != 0 && G<byte>(0x06084fc9).get() == 0)) return;
    auto put = [](std::uint32_t rec) {
        f_060280f8(int(rec), P<undefined2>(G<uint>(0x060785fc).get()));
        G<uint>(0x0605a008) = G<uint>(0x0605a008).get() + 1;
        G<uint>(0x060785fc) = G<uint>(0x060785fc).get() + 0x20;
    };
    if (scene == 0x19) {
        put(0x06085538);
        put(0x06085520);
        put(0x06085508);
        put(0x060854f0);
    }
    put(0x060854d8);
    put(0x060854c0);
    put(0x060854a8);
    put(0x06085490);
}

}  // namespace spe::game
