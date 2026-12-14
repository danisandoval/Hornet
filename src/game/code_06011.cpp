// 0x06011000-0x06011FFF.
#include "game/functions.h"

namespace spe::game {

namespace {

// The selects' sprite records (24 bytes at 0x060786cc, drawn by 0x06011dc0; the count 0x0605aaa0): the address of
// field `off` (from 0x060786d0, the record's +4) of the current record.
std::uint32_t sprite_field(std::uint32_t off) {
    return 0x060786d0 + std::uint32_t(std::int32_t(std::int16_t(G<short>(0x0605aaa0).get() * 0x18))) + off;
}

// Ends a record: its texture entry `entry` (+6), the bytes +4 = 0 and +5 = `polygon`, and the count up one.
void sprite_end(ushort entry, std::uint8_t polygon) {
    G<ushort>(sprite_field(2)) = entry;
    G<byte>(sprite_field(0)) = 0;
    G<byte>(sprite_field(1)) = polygon;
    G<short>(0x0605aaa0) = short(G<short>(0x0605aaa0).get() + 1);
}

// The 16.16 integer part (0x0602754c).
short whole(std::uint32_t v) { return short(f_0602754c(v)); }

// The panel's highlight banks for 0x06011094 / 0x06011310: 4 (lit) or 3 when blinking off: in state 3 / 11 by bit 0
// of the frame count 0x0607ebc8, otherwise lit on two frames of four.
int blink_bank(std::uint8_t confirmed_state) {
    const std::uint32_t frames = G<uint>(0x0607ebc8);
    if (G<byte>(0x0607887f).get() == confirmed_state) return (frames & 1) == 0 ? 4 : 3;
    return (frames & 3) < 2 ? 3 : 4;
}

}  // namespace

// 0x06011094: the circuit select's course names (three rows of the tables 0x0605ac70 / 0x0605ac7c / 0x0605ac88 by
// 0x06078644 on table 4 at 0x282 / 0x29e / 0x2ba, and their difficulty texts 0x0605ab98 / 0x0605aba4 / 0x0605abb0 by
// 0x0605ad00 on table 8 at 0x48c / 0x4a8 / 0x4c4): the chosen course 0x0607eadc in the blinking bank (0x06011094's
// blink_bank), the others in bank 3; the banks of the three rows are 0, 2 and 4 apart (x 0x1000, + 0x06063824 or
// 0x06063834).
void f_06011094() {
    const int lit = blink_bank(3);
    const int course = G<int>(0x0607eadc);
    const int names = G<int>(0x06063824), texts = G<int>(0x06063834);
    const std::uint32_t mode = G<uint>(0x06078644), level = G<uint>(0x0605ad00);
    static constexpr std::uint32_t kNames[3] = {0x0605ac70, 0x0605ac7c, 0x0605ac88};
    static constexpr std::uint32_t kTexts[3] = {0x0605ab98, 0x0605aba4, 0x0605abb0};
    static constexpr int kNameAt[3] = {0x282, 0x29e, 0x2ba}, kTextAt[3] = {0x48c, 0x4a8, 0x4c4};
    for (int i = 0; i < 3; ++i) {
        const int bank = ((course == i ? lit : 3) + 2 * i) * 0x1000;
        f_06028400(4, Ptr<short>(G<uint>(kNames[i] + mode * 4)), kNameAt[i], bank + names);
        f_06028400(8, Ptr<short>(G<uint>(kTexts[i] + level * 4)), kTextAt[i], bank + texts);
    }
}

// 0x060111e2: the Saturn mode's transmission texts: bank 3 (4 in state 11 on even frames) for automatic
// (0x0607eab8 == 0: the map 0x0605a7fc), + 2 for manual (0x0605a8b6), at 0x2a0 on table 4; the car's row of 0x0605abbc
// (2 * car 0x06078868 + (0x06078644 != 0)) at 0x530, and the map 0x0605a9b8 (0x0605a9b0 with 0x06078644) at 0x534.
void f_060111e2() {
    int bank = (G<byte>(0x0607887f).get() == 0xb && (G<uint>(0x0607ebc8).get() & 1) == 0) ? 4 : 3;
    const bool manual = G<int>(0x0607eab8).get() != 0;
    if (manual) bank += 2;
    const int add = G<int>(0x0606382c).get() + bank * 0x1000;
    const std::uint32_t alt = G<int>(0x06078644).get() != 0 ? 1 : 0;
    f_06028400(4, Ptr<short>(manual ? 0x0605a8b6 : 0x0605a7fc), 0x2a0, add);
    f_06028400(4, Ptr<short>(G<uint>(0x0605abbc + (G<uint>(0x06078868).get() * 2 + alt) * 4)), 0x530, add);
    f_06028400(4, Ptr<short>(alt ? 0x0605a9b0 : 0x0605a9b8), 0x534, add);
}

// 0x06011310: the mission select's transmission texts (Arcade mode): automatic (0x0605a7fc at 0x288, 0x0605a9b8 /
// 0x0605a9b0 at 0x51c, 0x0605a978 / 0x0605a998 at 0x518) in the blinking bank when chosen (0x0607eadc == 0), else 3;
// manual (0x0605a8b6 at 0x2b6, 0x0605a9b8 / 0x0605a9b0 at 0x54a, 0x0605a980 / 0x0605a9a0 at 0x546) 2 banks on; the
// alternative maps with 0x06078644 set; + 0x0606382c, table 4.
void f_06011310() {
    const int lit = blink_bank(0xb);
    const int choice = G<int>(0x0607eadc);
    const bool alt = G<int>(0x06078644).get() != 0;
    const int base = G<int>(0x0606382c);
    int add = (choice != 0 ? 3 : lit) * 0x1000 + base;
    f_06028400(4, Ptr<short>(0x0605a7fc), 0x288, add);
    f_06028400(4, Ptr<short>(alt ? 0x0605a9b0 : 0x0605a9b8), 0x51c, add);
    f_06028400(4, Ptr<short>(alt ? 0x0605a998 : 0x0605a978), 0x518, add);
    add = ((choice != 1 ? 3 : lit) + 2) * 0x1000 + base;
    f_06028400(4, Ptr<short>(0x0605a8b6), 0x2b6, add);
    f_06028400(4, Ptr<short>(alt ? 0x0605a9b0 : 0x0605a9b8), 0x54a, add);
    f_06028400(4, Ptr<short>(alt ? 0x0605a9a0 : 0x0605a980), 0x546, add);
}

// 0x0601143e: the circuit select's heading (the map 0x0605a634 at 0xe on table 4, + 0xd000 + 0x0606382c).
void f_0601143e() { f_06028400(4, Ptr<short>(0x0605a634), 0xe, int(G<uint>(0x0606382c).get()) + 0xd000); }

// 0x06011450: the mission select's heading (the map 0x0605a718 at 0x10 on table 4, + 0xe000 + 0x0606382c).
void f_06011450() { f_06028400(4, Ptr<short>(0x0605a718), 0x10, int(G<uint>(0x0606382c).get()) + 0xe000); }

// 0x06011494: the panel's slide: 0x0607eadc = 0 and the position 0x06078860 = the first target of row `row` of
// 0x060447a8 (16 bytes a row).
void f_06011494(ushort row) {
    G<uint>(0x0607eadc) = 0;
    G<uint>(0x06078860) = G<uint>(0x060447a8 + std::uint32_t(row) * 0x10).get();
}

// 0x060114ac: the selects' choice panel: its position 0x06078860 moves half way (rounded towards 0) to the target of
// row `row` for the choice 0x0607eadc (0x060447a8 + 16 * row + 4 * choice); unless the choice blinks off (states 3 and
// 11 on odd frames of 0x0607ebc8), the frame sprite (0x060116a8 at the position, y 0x060447b4[row], angle -0x8000,
// scale 1.0, entry 0x060447a4[row]) and the two arrows (0x06011978 with the shapes 0x06044764 and 0x06044784).
void f_060114ac(uint row) {
    const std::uint32_t r = row & 0xffff;
    const int target = G<int>(0x060447a8 + G<uint>(0x0607eadc).get() * 4 + r * 0x10);
    const int diff = target - G<int>(0x06078860).get();
    G<int>(0x06078860) = G<int>(0x06078860).get() + ((diff + (diff < 0 ? 1 : 0)) >> 1);
    const std::uint8_t state = G<byte>(0x0607887f);
    if ((state == 3 || state == 0xb) && (G<uint>(0x0607ebc8).get() & 1) != 0) return;
    const ushort entry = ushort(G<short>(0x060447a4 + r * 2).get());
    const std::uint32_t y = G<uint>(0x060447b4 + r * 0x10);
    f_060116a8(G<uint>(0x06078860), y, short(-0x8000), 0x10000, entry);
    f_06011978(Ptr<int>(0x06044764), G<int>(0x06078860), int(y), entry);
    f_06011978(Ptr<int>(0x06044784), G<int>(0x06078860), int(y), entry);
}

// 0x0601155e: the mission select's picture strip `strip`: 28 rows of two halfwords from the map 0x06063788 (+4, rows
// of 0x58 bytes, at the halfword `strip`) into 0x0605aaa6, drawn (0x06028400 with the map 0x0605aaa2 on table 8 at
// (strip & 0x3f) * 2, + 0xf000 + 0x0606378c).
void f_0601155e(ushort strip) {
    const std::uint32_t src = G<uint>(0x06063788).get() + 4;
    for (std::uint32_t i = 0; i < 0x1c; ++i) {
        const std::uint32_t p = i * 0x58 + std::uint32_t(strip) * 2 + src;
        G<ushort>(0x0605aaa6 + i * 4) = G<ushort>(p).get();
        G<ushort>(0x0605aaa8 + i * 4) = G<ushort>(p + 2).get();
    }
    f_06028400(8, Ptr<short>(0x0605aaa2), (strip & 0x3f) << 1, int(G<uint>(0x0606378c).get()) + 0xf000);
}

// 0x060115f0: the circuit select's wipe: the line scroll on (0x0601164a), 0x0607886e counts up and the 256 line
// offsets at VDP2 RAM 0x5f800 get +-0x80000 x the count (odd lines right, even lines left).
void f_060115f0() {
    f_0601164a();
    G<ushort>(0x0607886e) = ushort(G<ushort>(0x0607886e).get() + 1);
    for (std::uint32_t i = 0; i < 0x100; ++i) {
        const int dir = f_06035c2c(2, int(i)) != 0 ? 0x80000 : -0x80000;
        G<uint>(0x25e5f800 + i * 4) = uint(dir * int(G<ushort>(0x0607886e).get()));
    }
}

// 0x0601164a: the line scroll table address (VDP2 LSTA0 = 0x12f2fc00) and its mode (SCRCTL = 0x200).
void f_0601164a() {
    G<uint>(0x25f800a4) = 0x12f2fc00;
    G<ushort>(0x25f8009a) = 0x200;
}

// 0x06011678: the line scroll on (0x0601164a) with its 256 offsets cleared.
void f_06011678() {
    f_0601164a();
    for (std::uint32_t i = 0; i < 0x100; ++i) G<uint>(0x25e5f800 + i * 4) = 0;
}

// 0x060116a8: a panel frame sprite (a polygon record): the corners (-0x38, -0x1e), (0x38, -0x1e), (0x38, 0x1e),
// (-0x38, 0x1e) turned by `angle` and scaled by `scale` around (x, y) (16.16), entry `entry`.
void f_060116a8(undefined4 x, undefined4 y, short angle, undefined4 scale, undefined2 entry) {
    SatStack frame;
    const Ptr<undefined4> s = frame.alloc<undefined4>(), c = frame.alloc<undefined4>();
    f_06027358(angle, s, c);
    const int sn = int(s[0].get()), cs = int(c[0].get());
    struct Corner { int u, v; };
    static constexpr Corner kCorners[4] = {{-0x380000, 0x1e0000}, {0x380000, 0x1e0000}, {0x380000, -0x1e0000},
                                           {-0x380000, -0x1e0000}};
    for (int k = 0; k < 4; ++k) {
        const int u = kCorners[k].u, v = kCorners[k].v;
        const int a = int(f_06027552(int(f_06027552(u, cs)) - int(f_06027552(v, sn)), int(scale)));
        G<short>(sprite_field(4 + k * 4)) = short(whole(x) + whole(uint(a)));
        const int b = int(f_06027552(int(f_06027552(u, sn)) + int(f_06027552(v, cs)), int(scale)));
        G<short>(sprite_field(6 + k * 4)) = short(whole(y) + whole(uint(b)));
    }
    sprite_end(entry, 1);
}

// 0x06011978: a shape of four corners (16.16 pairs at `shape`) moved by (x, y), entry `entry` (a polygon record).
void f_06011978(Ptr<int> shape, int x, int y, undefined2 entry) {
    for (int k = 0; k < 4; ++k) {
        G<short>(sprite_field(4 + k * 4)) = whole(uint(shape[k * 2].get() + x));
        G<short>(sprite_field(6 + k * 4)) = whole(uint(shape[k * 2 + 1].get() + y));
    }
    sprite_end(entry, 1);
}

// 0x06011af4: a course picture (a textured record): the corners (-w, -h), (w, -h), (w, h), (-w, h) turned by
// `angle` and scaled by `scale` around (x, y), each x = x - ..., y = y + ... as the SH-2 computes them; entry `entry`.
void f_06011af4(undefined4 x, undefined4 y, int w, int h, short angle, undefined4 scale, undefined2 entry) {
    SatStack frame;
    const Ptr<undefined4> s = frame.alloc<undefined4>(), c = frame.alloc<undefined4>();
    f_06027358(angle, s, c);
    const int sn = int(s[0].get()), cs = int(c[0].get());
    struct Corner { int u, v; };
    const Corner corners[4] = {{-w, h}, {w, h}, {w, -h}, {-w, -h}};
    for (int k = 0; k < 4; ++k) {
        const int u = corners[k].u, v = corners[k].v;
        const int a = int(f_06027552(int(f_06027552(u, cs)) - int(f_06027552(v, sn)), int(scale)));
        G<short>(sprite_field(4 + k * 4)) = short(whole(x) - whole(uint(a)));
        const int b = int(f_06027552(int(f_06027552(u, sn)) + int(f_06027552(v, cs)), int(scale)));
        G<short>(sprite_field(6 + k * 4)) = short(whole(y) + whole(uint(b)));
    }
    sprite_end(entry, 0);
}

// 0x06011e7c: the Saturn mode's two transmission labels (records 0x060638b0 at 0x4be and 0x060638a0 at 0x486 on table
// 0xc, + 0x4000).
void f_06011e7c() {
    f_06028400(0xc, Ptr<short>(G<uint>(0x060638b0)), 0x4be, int(G<uint>(0x060638b4).get()) + 0x4000);
    f_06028400(0xc, Ptr<short>(G<uint>(0x060638a0)), 0x486, int(G<uint>(0x060638a4).get()) + 0x4000);
}

// 0x06011eb4: the mission select's transmission label at 0x420 on table 0xc (+0x4000): the record 0x060638b0 for
// manual (0x0607eadc), else 0x060638a0; in Saturn mode both (0x06011e7c).
void f_06011eb4() {
    if (G<byte>(0x06085ff4).get() != 0) {
        f_06011e7c();
        return;
    }
    const std::uint32_t rec = G<uint>(0x0607eadc).get() != 0 ? 0x060638b0 : 0x060638a0;
    f_06028400(0xc, Ptr<short>(G<uint>(rec)), 0x420, int(G<uint>(rec + 4).get()) + 0x4000);
}

// 0x06011f1c: darkens 16 colours (RGB555) at `colours` a step: red - 2, green - 2, blue - 2, each down to 0.
void f_06011f1c(uint colours) {
    for (std::uint32_t i = 0; i < 0x10; ++i) {
        const std::uint32_t p = colours + i * 2;
        const std::int32_t v = G<short>(p).get();
        std::int32_t r = (v & 0x1f) - 2, g = (v & 0x3e0) - 0x40, b = (v & 0x7c00) - 0x800;
        if (r < 1) r = 0;
        if (g < 1) g = 0;
        if (b < 1) b = 0;
        G<ushort>(p) = ushort(r | g | b);
    }
}

// 0x06011f92: 16 colours at `colours` a step towards those at `target`: red + 1 while below the target's whole value
// (compared as a signed halfword), else the target's red; green and blue take the target's at once (the SH-2's
// compare masks them out, so their step never applies).
void f_06011f92(uint colours, uint target) {
    for (std::uint32_t i = 0; i < 0x10; ++i) {
        const std::uint32_t p = colours + i * 2, q = target + i * 2;
        const std::int32_t v = G<short>(p).get(), t = G<short>(q).get();
        const std::int32_t r = (v & 0x1f) + 1;
        const std::int32_t red = r < t ? r : (t & 0x1f);
        G<ushort>(p) = ushort(red | (t & 0x3e0) | (t & 0x7c00));
    }
}

// 0x06011dc0: appends the *0x0605aaa0 (a word) 24-byte records at 0x060786cc to the VDP1 command list at 0x060785fc
// (+0x20 each, counting 0x0605a008): a record with byte +5 clear as a textured command (0x060280f8), else as a polygon
// (0x060280c4) and its byte +5 is cleared. The count is cleared.
void f_06011dc0() {
    for (std::uint32_t i = 0; i < G<ushort>(0x0605aaa0).get(); i = std::uint16_t(i + 1)) {
        const std::uint32_t rec = 0x060786cc + std::uint32_t(std::int32_t(std::int16_t(i * 0x18)));
        const auto cmd = P<undefined2>(G<uint>(0x060785fc).get());
        if (G<byte>(rec + 5).get() == 0) {
            f_060280f8(int(rec), cmd);
        } else {
            f_060280c4(int(rec), cmd);
            G<byte>(rec + 5) = 0;
        }
        G<uint>(0x0605a008) = G<uint>(0x0605a008).get() + 1;
        G<uint>(0x060785fc) = G<uint>(0x060785fc).get() + 0x20;
    }
    G<ushort>(0x0605aaa0) = 0;
}

}  // namespace spe::game
