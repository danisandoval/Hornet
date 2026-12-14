// 0x0600d000-0x0600dfff.
#include "game/functions.h"
#include "game/game.h"
#include "game/rate.h"

namespace spe::game {

namespace {

// The lane target +0x1f8 of the current car (0x0607e940) is kept within 0..0x800.
void set_lane_target(std::uint32_t car, int lane) {
    if (lane < 0) G<int>(car + 0x1f8) = 0;
    else if (lane > 0x800) G<int>(car + 0x1f8) = 0x800;
    else G<int>(car + 0x1f8) = lane;
}

}  // namespace

// 0x0600d0b8: with a nearness flag (0x00c00000 in the current car's first word), the car's lane target +0x1f8 is the
// player's lane (+0x1fc of 0x0607e944) moved 0x200 towards the car's own (+0x200 when the player's is below it, else
// -0x200), within 0..0x800, and the timer +0x204 = 0x200.
void f_0600d0b8() {
    const std::uint32_t car = G<uint>(0x0607e940);
    const std::uint32_t player = G<uint>(0x0607e944);
    if ((G<uint>(car).get() & 0x00c00000) == 0) return;
    const int lp = G<int>(player + 0x1fc).get();
    set_lane_target(car, lp < G<int>(car + 0x1fc).get() ? lp + 0x200 : lp - 0x200);
    G<int>(car + 0x204) = 0x200;
}

// 0x0600d12c: the current car moves out of the way of the car it follows. The candidate is the car at +0x234 (the last
// one avoided) while it is less than 0x80000 ahead (its x + z less the car's), else the car at +0x118 unless that one
// is 0xf0000 or more ahead (then nothing). When the candidate's lane +0x1fc is within 0x300 of the car's, the lane
// target +0x1f8 is the candidate's lane -0x300 (above 0x400) or +0x300, within 0..0x800, the timer +0x204 = 0x100
// and +0x234 the candidate. The SH-2 leaves 0x234 or 0x1fc in r0 (nothing reads it).
undefined4 f_0600d12c() {
    const std::uint32_t car = G<uint>(0x0607e940);
    auto ahead = [&](std::uint32_t other) {
        return std::int32_t(G<uint>(other + 0x10).get() - G<uint>(car + 0x10).get() + G<uint>(other + 0x18).get() -
                            G<uint>(car + 0x18).get());
    };
    std::uint32_t target = G<uint>(car + 0x118);
    const std::uint32_t last = G<uint>(car + 0x234);
    if (last != 0 && ahead(last) < 0x80000) target = last;
    else if (ahead(target) >= 0xf0000) return 0x234;
    const int lane = G<int>(target + 0x1fc).get();
    const int d = lane - G<int>(car + 0x1fc).get();
    if (d < -0x300 || d > 0x300) return 0x1fc;
    set_lane_target(car, lane > 0x400 ? lane - 0x300 : lane + 0x300);
    G<int>(car + 0x204) = 0x100;
    G<uint>(car + 0x234) = target;
    return 0x234;
}

// 0x0600d210: when the player's lane (+0x1fc of 0x0607e944) is within 0x300 of the current car's, the car's lane target
// +0x1f8 is the player's lane moved 0x10 away from the car's own (-0x10 when the car's is above it, else +0x10),
// within 0..0x800, and the timer +0x204 = 0x40. r0 as the SH-2 leaves it (0x204 or 0x1fc; nothing reads it).
undefined4 f_0600d210() {
    const std::uint32_t car = G<uint>(0x0607e940);
    const int lp = G<int>(G<uint>(0x0607e944).get() + 0x1fc).get();
    const int d = lp - G<int>(car + 0x1fc).get();
    if (d < -0x300 || d > 0x300) return 0x1fc;
    set_lane_target(car, G<int>(car + 0x1fc).get() > lp ? lp - 0x10 : lp + 0x10);
    G<int>(car + 0x204) = 0x40;
    return 0x204;
}

// 0x0600d266: an empty routine (a bare return).
void f_0600d266() {}

// 0x0600d280: rebuilds the two rank lists (0x0607e94c and 0x0607e9ec, 40 object pointers each): both cleared (0x28
// longwords, two per pass), then filled with the race objects (0x268 bytes from 0x06078900) in reverse order, the last
// first; the three words at 0x0607ea8c.. are cleared.
void f_0600d280() {
    for (std::uint32_t i = 0; i < 0x28; ++i) G<uint>(0x0607e94c + i * 4) = 0;
    for (std::uint32_t i = 0; i < 0x28; ++i) G<uint>(0x0607e9ec + i * 4) = 0;
    G<uint>(0x0607ea8c) = 0;
    G<uint>(0x0607ea90) = 0;
    G<uint>(0x0607ea94) = 0;
    const std::uint32_t count = G<uint>(0x0607ea98);
    for (std::uint32_t n = 1; n <= count; ++n) G<uint>(0x0607e94c + (n - 1) * 4) = 0x06078900 + (count - n) * 0x268;
    for (std::uint32_t n = 1; n <= count; ++n) G<uint>(0x0607e9ec + (n - 1) * 4) = 0x06078900 + (count - n) * 0x268;
}

// 0x0600d31c: the race order of the cars: 0x0600d37c unless bit 0x00200000 of 0x0607ebc4 is set, 0x0600d3c4, 0x0600d50c.
void f_0600d31c() {
    if ((G<uint>(0x0607ebc4).get() & 0x00200000) == 0) f_0600d37c();
    f_0600d3c4();
    f_0600d50c();
}

// 0x0600d37c: one bubble pass over the rank list 0x0607e94c (count 0x0607ea98) putting the object with the larger
// +0x1f4 (signed) first, the position score; each object's +0x224 is its place in the list after the pass.
void f_0600d37c() {
    const std::uint32_t list = 0x0607e94c;
    std::uint32_t n = G<uint>(0x0607ea98);
    std::uint32_t index = 0;
    std::uint32_t at = list;
    int carry = G<int>(G<uint>(list).get() + 0x1f4).get();
    while (n > 1) {
        const std::uint32_t next = G<uint>(at + 4);
        const int s = G<int>(next + 0x1f4).get();
        if (s > carry) {
            G<uint>(at + 4) = G<uint>(at).get();
            G<uint>(at) = next;
        } else {
            carry = s;
        }
        G<uint>(G<uint>(at).get() + 0x224) = index;
        --n;
        ++index;
        at += 4;
    }
    G<uint>(G<uint>(at).get() + 0x224) = index;
}

// 0x0600d3c4: the lap-order list 0x0607e9ec (count 0x0607ea98, the section score +0x1ec unsigned, the last leader's
// score in 0x060786b4). When the first object's score is not below it, one bubble pass puts the larger scores first. When
// it is (the leader's score wrapped at the line) the first 1..3 objects (up to the first whose score is not below it)
// move to the end (through 0x0607ea8c; the last entry of the list is left as it is). Then every object's neighbours
// +0x238 (before) and +0x23c (after) are set round the ring and 0x060786b4 = the last one's score.
void f_0600d3c4() {
    const std::uint32_t L = 0x0607e9ec;
    const std::uint32_t T = 0x0607ea8c;
    const std::uint32_t n = G<uint>(0x0607ea98);
    const std::uint32_t previous = G<uint>(0x060786b4);
    auto score = [](std::uint32_t obj) { return G<uint>(obj + 0x1ec).get(); };
    if (previous > score(G<uint>(L))) {
        std::uint32_t k = 1;
        while (previous > score(G<uint>(L + k * 4)) && k < 3) ++k;
        for (std::uint32_t i = 0; i < k; ++i) G<uint>(T + i * 4) = G<uint>(L + i * 4).get();
        std::uint32_t src = L + k * 4, dst = L;
        std::uint32_t m = n - k;
        if (m > 1) {
            do {
                G<uint>(dst) = G<uint>(src).get();
                src += 4;
                dst += 4;
                --m;
            } while (m > 1);
        }
        for (std::uint32_t i = 0; i < k; ++i, dst += 4) G<uint>(dst) = G<uint>(T + i * 4).get();
    } else if (n > 1) {
        std::uint32_t at = L;
        std::uint32_t carry = score(G<uint>(L));
        for (std::uint32_t left = n; left > 1; --left, at += 4) {
            const std::uint32_t next = G<uint>(at + 4);
            const std::uint32_t s = score(next);
            if (s > carry) {
                G<uint>(at + 4) = G<uint>(at).get();
                G<uint>(at) = next;
            } else {
                carry = s;
            }
        }
    }
    for (std::uint32_t i = 1; i + 1 < n; ++i) {
        const std::uint32_t obj = G<uint>(L + i * 4);
        G<uint>(obj + 0x238) = G<uint>(L + (i - 1) * 4).get();
        G<uint>(obj + 0x23c) = G<uint>(L + (i + 1) * 4).get();
    }
    const std::uint32_t last = G<uint>(L + (n - 1) * 4);
    G<uint>(G<uint>(L) + 0x238) = last;
    G<uint>(G<uint>(L) + 0x23c) = G<uint>(L + 4).get();
    G<uint>(last + 0x238) = G<uint>(L + (n - 2) * 4).get();
    G<uint>(last + 0x23c) = G<uint>(L).get();
    G<uint>(0x060786b4) = score(last);
}

// 0x0600d50c: the cars' nearness flags in the first word of each object: all flags 0x00800000 / 0x00400000 /
// 0x00200000 / 0x01000000 / 0x02000000 (bits 8, 9, 10, 7, 6 from the top, by 0x06034f78) and +0x218 cleared;
// then, walking out from the player along the lap-order ring (+0x238 backwards, +0x23c forwards, setting +0x218 to the
// count left), the car behind within 0x0c0000 (|dx| + |dz| from a point 5 or 7 units in front of the player, the
// player's heading +0x20, or the camera's 0x06063ef0 outside the race modes 0x10060000) gets bit 8 (3 at most), within
// 0x230000 bit 9 (7 at most), within 0x780000 bit 10; the player gets bit 8; and by the section difference d to the
// player (+0x1ec): 0 < d < 3 gives bit 7 and -2 < d <= 0 bit 6. 0x0607ebdc is cleared.
void f_0600d50c() {
    const std::uint32_t count = G<uint>(0x0607ea98);
    G<uint>(0x0607ebdc) = 0;
    int near1 = 0, near2 = 0;
    for (std::uint32_t i = 0; i < count; ++i) {
        const std::uint32_t obj = G<uint>(0x0607e94c + i * 4);
        G<uint>(obj + 0x218) = 0;
        f_06034f78(0, 0x0801, obj);
        f_06034f78(0, 0x0901, obj);
        f_06034f78(0, 0x0a01, obj);
        f_06034f78(0, 0x0701, obj);
        f_06034f78(0, 0x0601, obj);
    }
    const std::uint32_t player = G<uint>(0x0607e944);
    SatStack frame;
    const auto v = frame.alloc<int>(2);
    int x, z;
    if ((G<uint>(0x0607ebc4).get() & 0x10060000) == 0) {
        f_06027358(G<int>(0x06063ef0).get(), Ptr<undefined4>(v.addr), Ptr<undefined4>(v.addr + 4));
        x = int(f_06027552(-G<int>(v.addr).get(), 0x70000)) + G<int>(0x06063df8).get();
        z = int(f_06027552(G<int>(v.addr + 4).get(), 0x70000)) + G<int>(0x06063e00).get();
    } else {
        f_06027358(G<int>(player + 0x20).get(), Ptr<undefined4>(v.addr), Ptr<undefined4>(v.addr + 4));
        x = int(f_06027552(-G<int>(v.addr).get(), 0x50000)) + G<int>(player + 0x10).get();
        z = int(f_06027552(G<int>(v.addr + 4).get(), 0x50000)) + G<int>(player + 0x18).get();
    }
    std::uint32_t behind = player, ahead = player;
    for (std::uint32_t left = count; left > 1; --left) {
        behind = G<uint>(behind + 0x238);
        ahead = G<uint>(ahead + 0x23c);
        G<uint>(behind + 0x218) = left;
        G<uint>(ahead + 0x218) = left;
        int dx = x - G<int>(behind + 0x10).get();
        if (dx < 0) dx = -dx;
        int dz = z - G<int>(behind + 0x18).get();
        if (dz < 0) dz = -dz;
        const int d = dx + dz;
        if (d < 0xc0000 && near1 < 3) {
            f_06034f78(1, 0x0801, behind);
            ++near1;
        } else if (d < 0x230000 && near2 < 7) {
            f_06034f78(1, 0x0901, behind);
            ++near2;
        } else if (d < 0x780000) {
            f_06034f78(1, 0x0a01, behind);
        }
    }
    f_06034f78(1, 0x0801, player);
    const int mine = G<int>(player + 0x1ec).get();
    for (std::uint32_t i = 1; i < count; ++i) {
        const std::uint32_t obj = 0x06078900 + i * 0x268;
        const int d = G<int>(obj + 0x1ec).get() - mine;
        f_06034f78(0, 0x0701, obj);
        f_06034f78(0, 0x0601, obj);
        if (d > 0 && d < 3) f_06034f78(1, 0x0701, obj);
        if (d <= 0 && d > -2) f_06034f78(1, 0x0601, obj);
    }
}

// 0x0600d84c: the current car's (0x0607e940) checkpoint section +0x1e8: it follows the section +0x1ec when that is
// 1..15 ahead; otherwise only at the half-lap sections (0x0607ea9c / 2, or 2 more), which also copy the lap +0x228 to
// 0x06063f20.
void f_0600d84c() {
    const std::uint32_t obj = G<uint>(0x0607e940);
    const int section = G<int>(obj + 0x1ec);
    const int ahead = section - G<int>(obj + 0x1e8).get();
    if (ahead >= 1 && ahead <= 0xf) {
        G<int>(obj + 0x1e8) = section;
        return;
    }
    const int half = G<int>(0x0607ea9c).get() / 2;
    if (section == half || section == half + 2) {
        G<int>(obj + 0x1e8) = section;
        G<uint>(0x06063f20) = G<uint>(obj + 0x228).get();
    }
}

// 0x0600d92c: the current car (0x0607e940) completed a lap: past the last lap (+0x21c above 0x06063f28 - 1) the goal
// 0x0607ebf4 = 3 and +0x230 counts; the lap flash 0x0607eac0 = 40; 0x0600dcc8; the lap time +0x220 = the race clock
// 0x060786b0 - the lap start +0x22c (which takes the clock, also into 0x060786a4), kept in 0x0607ebf8[lap - 1] and as
// the best +0x240 when lower or the first.
void f_0600d92c();

// 0x0600d780 (r4 = a flag; set: count only): the lap count of the current car (0x0607e940) from its course segment
// +0x1ec against the last one +0x1f0: back over the line (2 or more down) the lap +0x228 counts up, and when the
// segment counter +0x1e8 had reached 0x0607ea9c the lap is done (+0x1e8 = 0, 0x06063f1c = 0x06063f18, 0x0600d9bc(0),
// 0x0600d92c, 0x0605de3c = 0); 2 or more up (backwards) it counts down and, past half the course, the same with
// 0x0605de3c = 1; one segment either way runs the checks 0x0600d84c and 0x0600d8a4.
void f_0600d780(int count_only) {
    const std::uint32_t obj = G<uint>(0x0607e940);
    const int d = G<int>(obj + 0x1ec).get() - G<int>(obj + 0x1f0).get();
    if (d == 0) return;
    const auto lap_done = [&](byte back) {
        G<int>(obj + 0x1e8) = 0;
        G<uint>(0x06063f1c) = G<uint>(0x06063f18).get();
        f_0600d9bc(0);
        f_0600d92c();
        G<byte>(0x0605de3c) = back;
    };
    if (d < -1) {
        G<int>(obj + 0x228) = G<int>(obj + 0x228).get() + 1;
        if (G<int>(obj + 0x1e8).get() == G<int>(0x0607ea9c).get() && count_only == 0) lap_done(0);
    } else if (d > 1) {
        G<int>(obj + 0x228) = G<int>(obj + 0x228).get() - 1;
        const int half = G<int>(0x0607ea9c).get() / 2;
        if (G<int>(obj + 0x1e8).get() >= half && count_only == 0) lap_done(1);
    } else if (count_only == 0) {
        f_0600d84c();
        f_0600d8a4(0);
    }
}

// 0x0600d8a4 (r4 = a flag): the split checks: for each entry k of the list at *0x06063f3c (count, then a pointer to
// the segments) equal to the current car's segment +0x1ec, with the flag clear, 0x0600d9bc(k + 1), and 0x060786ac = 1
// when the player has flag 8 of byte +3.
void f_0600d8a4(int param_1) {
    const std::uint32_t n = G<uint>(G<uint>(0x06063f3c).get());
    for (std::uint32_t k = 0; k < n; ++k) {
        const std::uint32_t list = G<uint>(G<uint>(0x06063f3c).get() + 4);
        if (G<int>(list + k * 4).get() != G<int>(G<uint>(0x0607e940).get() + 0x1ec).get()) continue;
        if (param_1 != 0) continue;
        f_0600d9bc(int(k + 1));
        if ((G<byte>(G<uint>(0x0607e944).get() + 3).get() & 8) != 0) G<uint>(0x060786ac) = 1;
    }
}

// 0x0600d9bc (r4 = the split, 0 for the line): on the line with all splits of the lap passed (0x06063f18 ==
// 0x06063f1c) and a new lap +0x228 (not 0x06063f20): 0x06063f20 = it, the lap number 0x06063f24 counts into +0x21c and,
// below the lap total 0x06063f28, the splits 0x06063f1c are cleared. A split not yet passed (bit 1 << split of
// 0x06063f1c) is marked, the current car's flag 0x1501 set (0x06034f78), +0x230 counts and, on a course (0x0607ead8)
// at a split for a car without flag 8 of byte +3, 0x0600dd88 runs.
void f_0600d9bc(int split) {
    const std::uint32_t obj = G<uint>(0x0607e940);
    if (split == 0 && G<uint>(0x06063f18).get() == G<uint>(0x06063f1c).get() &&
        G<int>(obj + 0x228).get() != G<int>(0x06063f20).get()) {
        G<int>(0x06063f20) = G<int>(obj + 0x228).get();
        const std::uint32_t lap = G<uint>(0x06063f24).get() + 1;
        G<uint>(0x06063f24) = lap;
        G<uint>(obj + 0x21c) = lap;
        if (G<uint>(0x06063f24).get() < G<uint>(0x06063f28).get()) G<uint>(0x06063f1c) = 0;
    }
    const std::uint32_t bit = f_06035280(1, std::uint32_t(split));
    if ((G<uint>(0x06063f1c).get() & bit) != 0) return;
    G<uint>(0x06063f1c) = G<uint>(0x06063f1c).get() | bit;
    f_06034f78(1, 0x1501, obj);
    G<int>(obj + 0x230) = G<int>(obj + 0x230).get() + 1;
    if (G<uint>(0x0607ead8).get() != 0 && split != 0 && (G<byte>(obj + 3).get() & 8) == 0) f_0600dd88(split);
}

void f_0600d92c() {
    const std::uint32_t obj = G<uint>(0x0607e940);
    if (G<uint>(obj + 0x21c).get() > G<uint>(0x06063f28).get() - 1) {
        G<uint>(0x0607ebf4) = 3;
        G<int>(obj + 0x230) = G<int>(obj + 0x230).get() + 1;
    }
    G<uint>(0x0607eac0) = 40;
    f_0600dcc8();
    const int clock = G<int>(0x060786b0);
    const int time = clock - G<int>(obj + 0x22c).get();
    G<int>(obj + 0x22c) = clock;
    G<int>(0x060786a4) = clock;
    G<int>(obj + 0x220) = time;
    G<int>(0x0607ebf8 + (G<uint>(obj + 0x21c).get() - 1) * 4) = time;
    const int best = G<int>(obj + 0x240);
    if (time < best || best == 0) G<int>(obj + 0x240) = time;
}

// 0x0600db64: a checkpoint passed by the current car (flag 4 of byte +2, cleared): +0x15c counts, the "EXTENDED
// TIME" flash 0x0607eabc = 40, the time 0x0607eaac grows by 0x0607eaa0, and 0x0601d7d0.
void f_0600db64() {
    const std::uint32_t obj = G<uint>(0x0607e940);
    if ((G<byte>(obj + 2).get() & 4) == 0) return;
    G<byte>(obj + 2) = byte(G<byte>(obj + 2).get() & 0xfb);
    G<int>(obj + 0x15c) = G<int>(obj + 0x15c).get() + 1;
    G<uint>(0x0607eabc) = 40;
    G<int>(0x0607eaac) = G<int>(0x0607eaac).get() + G<int>(0x0607eaa0).get();
    f_0601d7d0();
}

// 0x0600da7c: the wrong-way warning of the current car (0x0607e940): its heading +0x28 and +0x20 against the road's
// direction (the halfword at +0xe of the segment record +0x1e0 + 24 x +0x1e4, x 4) both 0x4000..0xc000 off (low 16 bits)
// set flag 0x1c01 (0x06034f78), count the blink 0x06078698 and set 0x0607869a, then 0x0600db9e draws it; otherwise
// the flag, the count and 0x0607869a are cleared and the text erased (0x0600dc74). With +0xb8 set only a running
// warning goes on.
void f_0600da7c() {
    const std::uint32_t obj = G<uint>(0x0607e940);
    if (G<uint>(obj + 0xb8).get() != 0) {
        if (G<ushort>(0x0607869a).get() != 0) {
            f_06034f78(1, 0x1c01, obj);
            if (rate::full()) G<ushort>(0x06078698) = ushort(G<ushort>(0x06078698).get() + 1);  // (blink ticks, D0007)
            f_0600db9e();
        }
        return;
    }
    const std::uint32_t rec = G<uint>(obj + 0x1e4).get() * 24 + G<uint>(obj + 0x1e0).get();
    const std::uint32_t road = std::uint32_t(int(G<short>(rec + 14).get())) << 2;
    const std::uint32_t a = (G<uint>(obj + 0x28).get() - road) & 0xffff;
    const std::uint32_t b = (G<uint>(obj + 0x20).get() - road) & 0xffff;
    if (a >= 0x4000 && a <= 0xc000 && b >= 0x4000 && b <= 0xc000) {
        f_06034f78(1, 0x1c01, obj);
        if (rate::full()) G<ushort>(0x06078698) = ushort(G<ushort>(0x06078698).get() + 1);  // (blink ticks, D0007)
        G<ushort>(0x0607869a) = 1;
        f_0600db9e();
        return;
    }
    f_06034f78(0, 0x1c01, obj);
    G<ushort>(0x06078698) = 0;
    G<ushort>(0x0607869a) = 0;
    f_0600dc74();
}

// 0x0600db9e: the wrong-way text blinks: for 4 of every 8 counts (0x06078698) the map block at *0x060637f8 (course 1,
// 0x06078644) or *0x06063808 is copied to screen 8 at 0xac0 / 0xb3c (tiles + the next word + 0x4000), else the rows are
// erased (0x0600dc74); every 64 counts the voice 0xae1138ff plays, 0xae1139ff on course 1 every 7th time (with
// 0x06086054 = 40 then; 0x060786a8 counts).
uint f_0600db9e() {
    if ((G<ushort>(0x06078698).get() & 7) < 4) {
        const std::uint32_t block = G<uint>(0x06078644).get() == 1 ? 0x060637f8u : 0x06063808u;
        const int at = block == 0x060637f8u ? 0xac0 : 0xb3c;
        f_06028400(8, Ptr<short>(G<uint>(block).get()), at, G<int>(block + 4).get() + 0x4000);
    } else {
        f_0600dc74();
    }
    const std::uint32_t count = G<ushort>(0x06078698);
    // (The count steps once a tick at 60: its voice once, on sub-step 0, D0007 step 11.)
    if ((count & 0x3f) != 0 || !rate::full()) return count;
    const std::uint32_t n = G<uint>(0x060786a8).get() + 1;
    G<uint>(0x060786a8) = n;
    if (n < 7) return f_0601d5f4(0, 0xae1138ff);
    const uint r = f_0601d5f4(0, G<uint>(0x06078644).get() == 1 ? 0xae1139ffu : 0xae1138ffu);
    G<ushort>(0x06086054) = 0x28;
    G<int>(0x060786a8) = 0;
    return r;
}

// 0x0600dc74: clears the two text rows at 0xabc and 0xbbc of screen 8 (the blank 0x0605ace8).
void f_0600dc74() {
    f_060284ae(8, 0xabc, 0x60, Ptr<char>(0x0605ace8));
    f_060284ae(8, 0xbbc, 0x60, Ptr<char>(0x0605ace8));
}

namespace {

// The shared tail of 0x0600dcc8 / 0x0600dd88: the fraction of a frame to the line, (|dx| + |dz| from the object
// (0x0607e940, +0x10 / +0x18) to the record `rec`'s point (x +0, z +4)) / the speed +0xc, into 0x0607869c; the clock
// 0x060786b0 = 0x0607ebd0 * 5 - it.
void line_clock(std::uint32_t obj, std::uint32_t rec) {
    int dx = G<int>(rec).get() - G<int>(obj + 0x10).get();
    if (dx < 0) dx = G<int>(obj + 0x10).get() - G<int>(rec).get();
    int dz = G<int>(rec + 4).get() - G<int>(obj + 0x18).get();
    if (dz < 0) dz = G<int>(obj + 0x18).get() - G<int>(rec + 4).get();
    const int part = f_06034fe0(G<int>(obj + 0xc), dx + dz);
    G<int>(0x0607869c) = part;
    G<int>(0x060786b0) = G<int>(0x0607ebd0).get() * 5 - part;
}

}  // namespace

// 0x0600dcc8: the race clock at the line (record 0x0607ea9c of the table +0x1e0; line_clock); off course 0 the split
// 0x060786a0 = the clock - 0x0605a21c, which takes the clock. Returns the course 0x0607ead8 (r0).
int f_0600dcc8() {
    const std::uint32_t obj = G<uint>(0x0607e940);
    line_clock(obj, G<uint>(0x0607ea9c).get() * 0x18 + G<uint>(obj + 0x1e0).get());
    const int course = G<int>(0x0607ead8);
    if (course != 0) {
        G<int>(0x060786a0) = G<int>(0x060786b0).get() - G<int>(0x0605a21c).get();
        G<int>(0x0605a21c) = G<int>(0x060786b0).get();
    }
    return course;
}

// 0x0600dd88: the race clock at checkpoint `n` (the record numbered by longword n - 1 of the list at
// *(*0x06063f3c + 4); line_clock); the split 0x060786a0 = the clock - 0x0605a21c, which takes the clock.
void f_0600dd88(int n) {
    const std::uint32_t obj = G<uint>(0x0607e940);
    const std::uint32_t list = G<uint>(G<uint>(0x06063f3c).get() + 4).get();
    const std::uint32_t index = G<uint>(list + std::uint32_t(n - 1) * 4).get();
    line_clock(obj, G<uint>(obj + 0x1e0).get() + index * 0x18);
    G<int>(0x060786a0) = G<int>(0x060786b0).get() - G<int>(0x0605a21c).get();
    G<int>(0x0605a21c) = G<int>(0x060786b0).get();
}

// 0x0600df66: the object update after the goal: 0x060786ca (halfword) = the object count 0x0607ea98 / 2 (arithmetic);
// the player by 0x06083261 (0: 0x0600e410, 1 or 2: 0x0600e47c), then the others (0x0600e0c0, a tail call).
void f_0600df66() {
    if (rate::thirds()) follow_none();  // (every sub-step at 60, as 0x0600de40)
    G<short>(0x060786ca) = short(G<int>(0x0607ea98).get() >> 1);
    const std::uint8_t mode = G<byte>(0x06083261);
    if (mode == 0) f_0600e410();
    else if (mode == 1 || mode == 2) f_0600e47c();
    f_0600e0c0();
}

// 0x0600de40: the object update of a race frame: 0x060786ca (halfword) = the object count 0x0607ea98 / 2, the player's
// object (0x0600e410), then the others (0x0600e0c0, a tail call).
void f_0600de40() {
    // At 60 (D0007 step 10) every object here is driven by the course line, the player's too, and steps every
    // sub-step as the race's computer cars (step 9): the motion by thirds, the bookkeeping on sub-step 0.
    if (rate::thirds()) follow_none();
    G<ushort>(0x060786ca) = ushort(G<int>(0x0607ea98).get() >> 1);
    f_0600e410();
    f_0600e0c0();
}

// 0x0600de54: the object update of an intro frame: as 0x0600de40, with 0x0607e940 = the player's object and the
// player held at the start (0x0600e99c) before the others (0x0600e0c0, a tail call).
void f_0600de54() {
    if (rate::thirds()) follow_none();  // (every sub-step at 60, as 0x0600de40)
    G<ushort>(0x060786ca) = ushort(G<int>(0x0607ea98).get() >> 1);
    G<uint>(0x0607e940) = G<uint>(0x0607e944).get();
    f_0600e99c();
    f_0600e0c0();
}

// 0x0600de70: the object update of a race frame: 0x060786ca = the object count 0x0607ea98 through 0x06035340 with
// a count of -4 (which leaves it whole); for each of the 0x06078634 cars driven here the player step 0x0600e4f2 (with
// the ghost 0x06078635: car 0 the ghost 0x06078b68 replaying, car 1 the player 0x06078900 with the record index
// stepped back and the camera yaw 0x06063ef0 restored; without it 0x0607eae4 is set to 1); then 0x0600a8bc, the car
// sounds (0x0602f7ea, or 0x06034900 in Saturn mode), 0x0602f99c and the other objects (0x0600e0c0, a tail call).
void f_0600de70() {
    G<ushort>(0x060786ca) = ushort(std::int16_t(f_06035340(G<uint>(0x0607ea98), std::uint32_t(-4))));
    const std::uint32_t yaw = G<uint>(0x06063ef0);
    for (std::uint16_t car = 0; car < G<byte>(0x06078634).get(); ++car) {
        if (G<byte>(0x06078635).get() == 0) {
            if (G<uint>(0x0607eae4).get() == 0) G<uint>(0x0607eae4) = 1;
        } else if (car == 0) {
            G<ushort>(0x0607ed8c) = 1;
            G<uint>(0x0607e944) = 0x06078b68;
            G<uint>(0x0607e940) = 0x06078b68;
        } else {
            G<ushort>(0x0607ed8c) = 0;
            // (At 60, D0007: the ghost's record steps once a tick, on sub-step 0 as the pad step's.)
            if (rate::full()) G<int>(0x0607ed88) = G<int>(0x0607ed88).get() - 2;
            G<uint>(0x0607e944) = 0x06078900;
            G<uint>(0x06063ef0) = yaw;
            G<uint>(0x0607e940) = 0x06078900;
        }
        f_0600e4f2();
    }
    // At 60 (D0007) the road-scroll phase (whole steps of a 16-step cycle), the car sounds and the announcer (sound
    // commands, their countdowns) run once a tick.
    if (rate::full()) {
        f_0600a8bc();
        if (G<byte>(0x06083255).get() == 0)
            f_0602f7ea();
        else
            f_06034900();
        f_0602f99c();
    }
    f_0600e0c0();
}

// 0x0600dfd0: the pit stop's first object update: 0x060786ca (halfword) = the object count 0x0607ea98 / 2; the player
// (0x0607e944) made current (0x0607e940, the ghost 0x06078b68 in 0x0607e948); the pit stop's set-up 0x0602db00; the
// road cell 0x060786b8 (0x06006838), 0x06005ecc and the four wheel probes (0x06027ca4); the others (0x0600e0c0, a
// tail call).
void f_0600dfd0() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    G<ushort>(0x060786ca) = ushort(G<int>(0x0607ea98).get() >> 1);
    G<uint>(0x0607e940) = obj;
    G<uint>(0x0607e948) = 0x06078b68;
    f_0602db00();
    G<uint>(0x060786b8) = uint(f_06006838(G<int>(obj + 0x10), G<int>(obj + 0x18)));
    f_06005ecc();
    f_06027ca4(Ptr<uint>(0x06063eb0), 0);
    f_06027ca4(Ptr<uint>(0x06063e9c), 1);
    f_06027ca4(Ptr<uint>(0x06063ed8), 2);
    f_06027ca4(Ptr<uint>(0x06063ec4), 3);
    f_0600e0c0();
}

}  // namespace spe::game
