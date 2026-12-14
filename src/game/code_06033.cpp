// 0x06033000-0x06033FFF.
#include "game/functions.h"
#include "game/rate.h"

namespace spe::game {

namespace {

// The race map HUD (0x060333d8 and its helpers, 0x06033020..0x06033894) is hand-written assembly passing values in
// registers; it is ported as plain functions over the same data. The player's car record is 0x06078900, the cars are
// 0x268 bytes apart (count 0x0607ea98): +0x10 x, +0x18 z, +0x20 / +0x1d8 / +0x1cc the heading terms, +0x224 the place.
constexpr std::uint32_t kPlayer = 0x06078900;
constexpr std::uint32_t kCarSize = 0x268;
constexpr std::uint32_t kSprite = 0x06062970;  // the 24-byte sprite record the HUD fills for 0x060280f8

// 0x06033550: a car's map position into the record below `top` (counting down, as the SH-2's r1): the heading
// 0x06033630[course] - (car +0x20 + +0x1d8 + +0x1cc) at top - 4, then (x, z) turned by the course's map angle
// 0x0603363c[course] (0x060335f4: s = 0x06027348, c = 0x06027344): x*c - z*s at top - 8, x*s + z*c at top - 12.
void map_position(std::uint32_t car, std::uint32_t top) {
    const std::uint32_t course = G<uint>(0x0607ead8);
    const std::int32_t heading = G<int>(0x06033630 + course * 4).get() -
                                 (G<int>(car + 0x20).get() + G<int>(car + 0x1d8).get() + G<int>(car + 0x1cc).get());
    G<int>(top - 4) = heading;
    const int angle = G<int>(0x0603363c + course * 4);
    const int s = f_06027348(angle), c = f_06027344(angle);
    const int x = G<int>(car + 0x10), z = G<int>(car + 0x18);
    const int xc = int(f_06027552(x, c)), xs = int(f_06027552(x, s));
    const int zc = int(f_06027552(z, c)), zs = int(f_06027552(z, s));
    G<int>(top - 8) = xc - zs;
    G<int>(top - 12) = xs + zc;
}

// 0x06033504: the next VDP1 command (count 0x0605a008 + 1, pointer 0x060785fc + 0x20).
void next_command() {
    G<uint>(0x0605a008) = G<uint>(0x0605a008).get() + 1;
    G<uint>(0x060785fc) = G<uint>(0x060785fc).get() + 0x20;
}

// The sprite record's head (0x06033520 / 0x06033470): +0 = 0, +4 = 1, +5 = 0x0605b734 >> 6, +6 = `entry`.
void sprite_head(std::uint16_t entry) {
    G<uint>(kSprite) = 0;
    G<byte>(kSprite + 4) = 1;
    G<byte>(kSprite + 5) = byte(G<uint>(0x0605b734).get() >> 6);
    G<ushort>(kSprite + 6) = entry;
}

// 0x06033700: a car marker on the map from the position record `rec` (+0 z', +4 x', +8 heading, halfwords +0xc the
// marker's entry base, +0xe its half size): the map point (0x06033894[course]: halfword x, y, the mirrored offsets,
// the longs dividing the position, 16.16 by 0x0602755c), mirrored with 0x06078663; the marker turned in one of four
// corner orders (0x060337fc's jump table) by the heading's sixteenth (0x06033a8c: entry offset byte, order byte).
void map_marker(std::uint32_t rec) {
    const std::uint32_t t = 0x06033894 + G<uint>(0x0607ead8).get() * 16;
    const bool mirror = std::int8_t(G<byte>(0x06078663).get()) > 0;
    std::int32_t across = std::int16_t(std::uint32_t(f_0602755c(G<int>(rec + 4), G<int>(t + 12))) >> 16);
    std::int32_t down = std::int16_t(std::uint32_t(f_0602755c(G<int>(rec), G<int>(t + 8))) >> 16);
    std::int32_t heading = G<int>(rec + 8);
    std::uint32_t turn = 0xffffc800;
    if (mirror) {
        heading = -heading;
        down = -down;
        turn = 0x4800;
    }
    std::int32_t x = G<short>(t).get() - down;
    std::int32_t y = G<short>(t + 2).get() - across;
    if (mirror) {
        x += G<short>(t + 4).get();
        y += G<short>(t + 6).get();
    }
    const std::uint32_t sixteenth = ((std::uint32_t(heading) + turn) & 0xffff) >> 12;
    const std::uint32_t pick = 0x06033a8c + sixteenth * 2;
    const std::int32_t entry = std::int8_t(G<byte>(pick).get()) + G<short>(rec + 0xc).get();
    const std::int32_t order = std::int8_t(G<byte>(pick + 1).get());
    const std::int32_t h = G<short>(rec + 0xe);
    // The corners as the SH-2's r5..r12: (x-h, y-h), (x+h, y-h), (x+h, y+h), (x-h, y+h).
    const std::int32_t r[8] = {x - h, y - h, x + h, y - h, x + h, y + h, x - h, y + h};
    sprite_head(std::uint16_t(entry));
    // 0x060337fc: the corner pairs stored from +0x16 down; order k starts at corner k... rotated.
    static constexpr int kStart[4] = {0, 3, 2, 1};
    if (order >= 0 && order < 4) {
        for (int k = 0; k < 4; ++k) {
            const int c = (kStart[order] + k) & 3;
            G<short>(kSprite + 8 + std::uint32_t(k) * 4) = short(r[c * 2]);
            G<short>(kSprite + 10 + std::uint32_t(k) * 4) = short(r[c * 2 + 1]);
        }
    } else {
        unported(0x0603380c + std::uint32_t(order) * 4);
    }
    f_060280f8(int(kSprite), P<undefined2>(G<uint>(0x060785fc).get()));
    next_command();
}

// 0x06033470: the course map (0x060338c4[course]: halfwords x, y, width, height; mirrored left-right with 0x06078663)
// as a sprite of entry 14.
void map_picture() {
    const std::uint32_t t = 0x060338c4 + G<uint>(0x0607ead8).get() * 8;
    const std::int16_t x = G<short>(t), y = G<short>(t + 2);
    std::int16_t left = x, right = std::int16_t(G<short>(t + 4).get() + x);
    if (std::int8_t(G<byte>(0x06078663).get()) > 0) std::swap(left, right);
    sprite_head(14);
    G<short>(kSprite + 8) = left;
    G<short>(kSprite + 20) = left;
    G<short>(kSprite + 12) = right;
    G<short>(kSprite + 16) = right;
    G<short>(kSprite + 10) = y;
    G<short>(kSprite + 14) = y;
    const std::int16_t bottom = std::int16_t(G<short>(t + 6).get() + y);
    G<short>(kSprite + 18) = bottom;
    G<short>(kSprite + 22) = bottom;
    f_060280f8(int(kSprite), P<undefined2>(G<uint>(0x060785fc).get()));
    next_command();
}

// 0x06033278: a pixel of colour `colour` (4 bits; the high nibble path passes the SH-2's whole shifted value) at the
// 16.16 point (x, y) of the 72x56 4-bit map texture 0x060629ac (9 cells of 8x8 a row), offset by (0x24, 0x1c) and
// clipped to 4..0x46 / 4..0x36, rounded.
void map_pixel(std::uint32_t x, std::uint32_t y, std::uint32_t colour) {
    if (colour == 0) return;
    x += 0x240000;
    y += 0x1c0000;
    if (std::int32_t(x) < 0x40000 || std::int32_t(y) < 0x40000) return;
    if (std::int32_t(x) > 0x460000 || std::int32_t(y) > 0x360000) return;
    if ((y & 0x8000) != 0) y += 0x10000;
    if ((x & 0x8000) != 0) x += 0x10000;
    const std::int32_t py = std::int16_t(y >> 16), px = std::int16_t(x >> 16);
    const std::uint32_t offset = std::uint32_t((py & 0xf8) * 36 + (py & 7) * 4 + (px & 0xf8) * 4 + ((px & 7) >> 1));
    const std::uint32_t at = 0x060629ac + offset;
    std::uint32_t mask = 0xfffffff0;
    if ((px & 1) == 0) {
        mask = 0xf;
        colour <<= 4;
    }
    G<byte>(at) = byte((std::uint32_t(G<byte>(at).get()) & mask) | colour);
}

// 0x0603320c: the 8x6 marker `shape` (0x0603390c, 24 bytes a shape, two pixels a byte) centred on (x, y).
void map_shape(std::uint32_t shape, std::uint32_t x, std::uint32_t y) {
    x -= 0x30000;
    y -= 0x30000;
    std::uint32_t src = 0x0603390c + shape * 24;
    for (int row = 0; row < 6; ++row) {
        for (int col = 0; col < 4; ++col) {
            const std::uint32_t b = std::uint32_t(std::int32_t(std::int8_t(G<byte>(src++).get())));
            map_pixel(x, y, b >> 4);
            x += 0x10000;
            map_pixel(x, y, b & 0xf);
            x += 0x10000;
        }
        x -= 0x80000;
        y += 0x10000;
    }
}

// 0x0603316c: a car's heading for the map (+0x20 + 2 * +0x1d8).
std::int32_t map_heading(std::uint32_t car) { return G<int>(car + 0x20).get() + 2 * G<int>(car + 0x1d8).get(); }

// 0x060330a0: the other cars near the player (within 0x220000 across, with the across distance taken 1.5 times, and
// 0x1a0000 along) plotted on the map texture as shapes by their relative heading (16 steps), turned to the player's
// heading (0x06033188: sine and cosine into 0x0606318c / 0x06063190), mirrored with 0x06078663.
void map_others() {
    const std::int32_t me = -map_heading(kPlayer);
    const std::int32_t px = G<int>(kPlayer + 0x10), pz = G<int>(kPlayer + 0x18);
    std::uint32_t car = kPlayer + kCarSize;
    std::int32_t n = G<int>(0x0607ea98).get() - 1;
    do {
        std::int32_t dx = px - G<int>(car + 0x10).get();
        const std::int32_t dz = pz - G<int>(car + 0x18).get();
        dx += dx >> 1;
        const std::int32_t ax = dx < 0 ? -dx : dx, az = dz < 0 ? -dz : dz;
        if (ax <= 0x220000 && az <= 0x1a0000) {
            f_06027358(int(std::uint32_t(me) & 0xffff), Ptr<undefined4>(0x0606318c), Ptr<undefined4>(0x06063190));
            const int s = G<int>(0x0606318c), c = G<int>(0x06063190);
            std::int32_t x = int(f_06027552(c, dx)) - int(f_06027552(s, dz));
            const std::int32_t y = int(f_06027552(s, dx)) + int(f_06027552(c, dz));
            std::int32_t rel = map_heading(car) + me;
            const bool mirror = std::int8_t(G<byte>(0x06078663).get()) > 0;
            if (!mirror) rel = -rel;
            const std::uint32_t shape = ((std::uint32_t(rel) + 0x700) & 0xffff) >> 12;
            if (!mirror) x = -x;
            map_shape(shape, std::uint32_t(x), std::uint32_t(y));
        }
        car += kCarSize;
        --n;
    } while (n > 0);
}

}  // namespace

// 0x06033020: the pit jack: the lift 0x06082a28 moves half way to 0x3333 (flag 1 of 0x06082a25 set) or to 0 (the
// difference halved arithmetically), and is added to *p (the player's height +0x14).
void f_06033020(Ptr<int> param_1) {
    const int target = (G<byte>(0x06082a25).get() & 1) != 0 ? 0x3333 : 0;
    // (At 60 the halving's cube root each sub-step, D0007 step 11; ease(0x8000) is the arithmetic halving at 20 Hz.)
    const int lift = G<int>(0x06082a28).get() + rate::ease(0x8000, target - G<int>(0x06082a28).get());
    G<int>(0x06082a28) = lift;
    *param_1 = (*param_1).get() + lift;
}

// 0x060333d8: the race's map HUD (from 0x06007bcc in the race modes): the player's map position record at 0x0606299c
// (marker base 2, half size 8; 0x06033550), the record of the car shown beside it at 0x0606298c (0x06033648: half size
// 8, base 6, or 6 + 4 * place for the leader / second; the car whose place +0x224 is 1 (or the player's place - 1 in
// Saturn mode with button 0x10 held), searched among the cars; skipped with Start held 0x0607eae0 in one-player mode),
// the course map sprite (0x06033470), the second car's marker (two players 0x06078635, or 0x0607eae0 not set) and the
// player's (0x06033700); then, with 0x0607eae0 not set, the map texture reset from 0x060430ce (0x06033330) and the
// other cars plotted on it (0x060330a0).
undefined4 f_060333d8(undefined4 param_1, undefined4 param_2, undefined4 param_3, undefined4 param_4) {
    G<short>(0x060629aa) = 8;
    G<short>(0x060629a8) = 2;
    map_position(kPlayer, 0x060629a8);
    G<short>(0x0606299a) = 8;
    // 0x06033648
    const bool two = std::int8_t(G<byte>(0x06078635).get()) > 0;
    if (two || G<int>(0x0607eae0).get() <= 0) {
        std::int32_t n = two ? 1 : G<int>(0x0607ea98).get() - 1;
        const std::int32_t place = G<int>(kPlayer + 0x224);
        std::int32_t want = place == 0 ? 1 : 0;
        // 0x060336c8
        if (std::int8_t(G<byte>(0x06085ff4).get()) > 0 && (G<ushort>(0x06063d98).get() & 0x10) != 0 &&
            std::int8_t(G<byte>(0x0605d240).get()) <= 0 && place > 0)
            want = place - 1;
        std::uint32_t car = kPlayer;
        do {
            car += kCarSize;
            if (G<int>(car + 0x224).get() == want) break;
            --n;
        } while (n > 0);
        std::int16_t base = 6;
        if (!two && want <= 1) base = std::int16_t(want * 4 + 6);
        G<short>(0x06062998) = base;
        map_position(car, 0x06062998);
    }
    map_picture();
    if (two || G<int>(0x0607eae0).get() <= 0) map_marker(0x0606298c);
    map_marker(0x0606299c);
    // 0x0603307c
    if (G<int>(0x0607eae0).get() <= 0) {
        f_0602761e(0x060629ac, 0x060430ce, 0x7e0);  // 0x06033330
        map_others();
    }
    return 0;
}

// 0x06033354: builds the 0x7e0-byte block copied to 0x25e03700 (VDP2 VRAM): 6 byte pairs from the table at 0x060338dc
// (0x060338e8 when the value the pointer at 0x06033868 points to is positive) to 0x06062d95 (every 4 bytes), 6 blocks
// copied from the table at 0x060430ce to the work buffer 0x060629ac (offset and size pairs from the table at
// 0x060338f4), then the buffer to VRAM through 0x0602761e.
void f_06033354() {
    std::uint32_t src = 0x060338dc;
    if (G<int>(G<uint>(0x06033868)).get() > 0) src = 0x060338e8;
    std::uint32_t dst = 0x06062d95;
    for (int i = 0; i < 6; ++i) {
        G<byte>(dst) = G<byte>(src).get();
        G<byte>(dst + 1) = G<byte>(src + 1).get();
        src += 2;
        dst += 4;
    }
    std::uint32_t entry = 0x060338f4;
    for (int i = 0; i < 6; ++i) {
        const std::int32_t offset = G<short>(entry);
        const std::int32_t size = G<short>(entry + 2);
        entry += 4;
        f_0602761e(int(0x060629ac + offset), int(0x060430ce + offset), size);
    }
    f_0602761e(0x25e03700, 0x060629ac, 0x7e0);
}

// 0x06033aac: builds the 45 course-object records (0x2c bytes from 0x06082a7c) from the 14-byte table at 0x060631bc:
// the number at +0 and the byte at +1 from the table, +0x10, +0x11, +0x26, +0x28 cleared, four halfwords << 16 at
// +0x14..+0x20, halfwords at +2 and +0x12, and the signed byte at table +12 << 8 at +0x24. Then 0x06083254 and
// 0x06083250 are cleared and the two cells listed at 0x060631ac are pointed at the 20-byte records from 0x0607eb94
// (each given its number at +6).
void f_06033aac() {
    for (std::uint32_t k = 0; k < 45; ++k) {
        const std::uint32_t d = 0x06082a7c + k * 0x2c;
        const std::uint32_t s = 0x060631bc + k * 14;
        G<byte>(d) = byte(k);
        G<byte>(d + 0x10) = 0;
        G<byte>(d + 0x11) = 0;
        G<byte>(d + 0x26) = 0;
        G<byte>(d + 0x28) = 0;
        for (std::uint32_t w = 0; w < 4; ++w) G<int>(d + 0x14 + w * 4) = int(G<short>(s + w * 2).get()) * 0x10000;
        G<ushort>(d + 2) = G<ushort>(s + 8).get();
        G<ushort>(d + 0x12) = G<ushort>(s + 10).get();
        G<ushort>(d + 0x24) = ushort(int(G<char>(s + 12).get()) << 8);
        G<byte>(d + 1) = G<byte>(s + 13).get();
    }
    G<byte>(0x06083254) = 0;
    G<uint>(0x06083250) = 0;
    for (std::uint32_t i = 0; i < 2; ++i) {
        G<uint>(G<uint>(0x060631ac + i * 4).get()) = 0x0607eb94 + i * 0x14;
        G<byte>(0x0607eb94 + i * 0x14 + 6) = byte(i);
    }
}

// 0x06033bc8: course 2's moving objects in a race frame, by the player's course position (+0x1ec of 0x0607e944):
// objects 0-2 run (0x06033f54) within 0xdc..0xec, else the first five are reset (0x0603446c); objects 5-24 run within
// 0xed..0x104; within 0x1b8..0x1e0, unless 0x0607eae0 is clear, object 25 runs and the timer 0x06083250 (read once)
// adds objects 26-29 above 0x13a, 30-34 above 0x275 and 35-44 above 0x3b0, then counts up to 0xec4; outside that
// range the timer is cleared. Returns the SH-2's r0 (the timer, or 0), not used by its caller.
int f_06033bc8() {
    auto at = [] { return G<int>(G<uint>(0x0607e944).get() + 0x1ec).get(); };
    int p = at();
    if (p >= 0xdc && p <= 0xec) {
        f_06033f54(0);
        f_06033f54(1);
        f_06033f54(2);
    } else {
        f_0603446c();
    }
    p = at();
    if (p >= 0xed && p <= 0x104) {
        for (ushort n = 5; n <= 0x18; ++n) f_06033f54(n);
    }
    p = at();
    if (p < 0x1b8 || p > 0x1e0) {
        G<int>(0x06083250) = 0;
        return 0;
    }
    if (G<uint>(0x0607eae0).get() == 0) return 0;
    f_06033f54(0x19);
    const int timer = G<int>(0x06083250).get();
    if (timer >= 0x13b) {
        for (ushort n = 0x1a; n <= 0x1d; ++n) f_06033f54(n);
        if (timer >= 0x276) {
            for (ushort n = 0x1e; n <= 0x22; ++n) f_06033f54(n);
            if (timer >= 0x3b1) {
                for (ushort n = 0x23; n <= 0x2c; ++n) f_06033f54(n);
            }
        }
    }
    int next = G<int>(0x06083250).get() + (rate::full() ? 1 : 0);  // (ticks at 60, D0007 step 10)
    if (next >= 0xec4) next = 0xec4;
    G<int>(0x06083250) = next;
    return next;
}

// 0x06033f54: runs course object n (record 0x06082a7c + n * 0x2c): kinds 1 and 4 move (0x06034000), draw (0x06034168)
// and animate (0x060346c0). Other kinds by state (+0x26): 0 checks the player's distance (0x0603449c) then as kinds 1
// and 4; 1 starts following (0x06034560) and then as 2; 2 checks the distance, follows (0x0603458c), draws
// (0x06034640) and animates; other states as kinds 1 and 4.
void f_06033f54(ushort n) {
    const std::uint32_t rec = 0x06082a7c + std::uint32_t(n) * 0x2c;
    const std::uint32_t player = G<uint>(0x0607e944).get();
    const int kind = G<char>(rec + 1).get();
    const int state = G<char>(rec + 0x26).get();
    if (kind != 1 && kind != 4 && (state == 1 || state == 2)) {
        if (state == 1) f_06034560(rec, player);
        f_0603449c(rec, player);
        f_0603458c(rec);
        f_06034640(rec);
        f_060346c0(rec);
        return;
    }
    if (kind != 1 && kind != 4 && state == 0) f_0603449c(rec, player);
    f_06034000(rec);
    f_06034168(rec);
    f_060346c0(rec);
}

}  // namespace spe::game
