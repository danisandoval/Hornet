// 0x06016000-0x06016FFF: the race end's letters ("GAME OVER" / "GOAL", effect type 2, records 0-7) and the wipe-in
// (type 1); the effect records are described in code_06015.cpp.
#include "game/functions.h"

namespace spe::game {

namespace {

std::uint32_t rec(std::uint32_t i) { return 0x06084fc8 + std::uint32_t(std::int16_t((i & 0xff) * 0x44)); }

void next_state(std::uint32_t i) { G<byte>(rec(i) + 2) = byte(G<byte>(rec(i) + 2).get() + 1); }

}  // namespace

// 0x06016228: type 9 state 5 (set by type 10): the angle +0x2c = 0; from the 8-byte entry `index` of 0x0605bab8 (signed
// halfwords, << 16): the end +0x34 (+0), the speed +0x10 (+2) and its size |+2| into +0x24, the turn x +0x20 (+6); the
// next state.
void f_06016228(uint index) {
    const std::uint32_t r = rec(index);
    const std::uint32_t e = 0x0605bab8 + (index & 0xff) * 8;
    G<uint>(r + 0x2c) = 0;
    G<int>(r + 0x34) = int(G<short>(e).get()) << 16;
    G<int>(r + 0x10) = int(G<short>(e + 2).get()) << 16;
    G<int>(r + 0x24) = f_06035438(int(G<short>(e + 2).get())) << 16;
    G<int>(r + 0x20) = int(G<short>(e + 6).get()) << 16;
    next_state(index);
}

// 0x06016298: type 9 state 6, a letter sliding to its end +0x34: x +4 moves by +0x10; the first letter (0x0605baf8
// clear) within +0x24 of the end sets 0x0605baf8, jumps x to the turn +0x20 and divides its speed by 10; letters 0-3
// stop at the end from above (x <= end), the others from below; after a Start skip (0x06085f89) the angle +0x30
// rises by 0x800 to 0. Drawn (0x06016dd8); stopped letters go to state 7.
void f_06016298(byte index) {
    const std::uint32_t r = rec(index);
    bool stopped = false;
    const int x = G<int>(r + 4).get() + G<int>(r + 0x10).get();
    G<int>(r + 4) = x;
    const int d = f_06035438(x - G<int>(r + 0x34).get());
    if (!(d > G<int>(r + 0x24).get()) && G<byte>(0x0605baf8).get() == 0) {
        G<byte>(0x0605baf8) = 1;
        G<uint>(r + 4) = G<uint>(r + 0x20).get();
        G<int>(r + 0x10) = f_06034fe0(10, G<int>(r + 0x10));
    }
    if (index < 4 && !(G<int>(r + 4).get() > G<int>(r + 0x34).get())) {
        G<int>(r + 4) = G<int>(r + 0x34).get();
        stopped = true;
    } else if (G<int>(r + 0x34).get() <= G<int>(r + 4).get() && index > 3) {
        G<int>(r + 4) = G<int>(r + 0x34).get();
        stopped = true;
    }
    if (G<byte>(0x06085f89).get() != 0) {
        const int a = G<int>(r + 0x30).get() + 0x800;
        G<int>(r + 0x30) = a;
        if (a >= 0) G<int>(r + 0x30) = 0;
    }
    f_06016dd8(index);
    if (stopped) G<byte>(r + 2) = 7;
}

// 0x06016410: type 9 state 7: after a Start skip (0x06085f89) the angle +0x30 rises by 0x800 to 0 and the letter is
// drawn; otherwise nothing.
void f_06016410(byte index) {
    if (G<byte>(0x06085f89).get() == 0) return;
    const std::uint32_t r = rec(index);
    const int a = G<int>(r + 0x30).get() + 0x800;
    G<int>(r + 0x30) = a;
    if (a >= 0) G<int>(r + 0x30) = 0;
    f_06016dd8(index);
}

// 0x06016468: type 9 state 0: as letter state 0 (0x06016a18: placed, dropping from scale 0xb0000, speed 0x40000
// slowing by 0xc000, the next state), or straight to state 3 after a Start skip (0x06085f89).
void f_06016468(byte index) {
    const std::uint32_t r = rec(index);
    f_06016cdc(index, G<byte>(r + 0x40));
    G<uint>(r + 0xc) = 0xb0000;
    G<uint>(r + 0x18) = 0x40000;
    G<uint>(r + 0x24) = 0xc000;
    next_state(index);
    if (G<byte>(0x06085f89).get() != 0) G<byte>(rec(index) + 2) = 3;
}

// 0x060164ce: type 9 state 1: as letter state 1 (0x06016a60, the drop; landing steps the state), or after a Start
// skip (0x06085f89) the angle +0x2c = 0 and state 3. Drawn.
void f_060164ce(byte index) {
    const std::uint32_t r = rec(index);
    if (G<byte>(0x06085f89).get() == 0) {
        if (G<int>(r + 0xc).get() < 0x10001) {
            G<uint>(r + 0xc) = 0x10000;
            G<uint>(r + 0x24) = 0;
            G<uint>(r + 0x18) = 0;
            next_state(index);
        } else {
            G<int>(r + 4) = G<int>(r + 4).get() + G<int>(r + 0x10).get();
            if (index < 4) {
                if (G<int>(r + 0x34).get() <= G<int>(r + 4).get()) G<int>(r + 4) = G<int>(r + 0x34).get();
            } else if (G<int>(r + 4).get() <= G<int>(r + 0x34).get()) {
                G<int>(r + 4) = G<int>(r + 0x34).get();
            }
            G<int>(r + 0xc) = G<int>(r + 0xc).get() - G<int>(r + 0x18).get();
            const int speed = G<int>(r + 0x18).get() - G<int>(r + 0x24).get();
            G<int>(r + 0x18) = speed;
            if (speed < 0x20001) {
                G<uint>(r + 0x18) = 0x600;
                G<uint>(r + 0x10) = 0;
            }
        }
    } else {
        G<uint>(r + 0x2c) = 0;
        G<byte>(r + 2) = 3;
    }
    f_06016dd8(index);
}

// 0x06016630: type 9 state 2: after a Start skip (0x06085f89) the angle +0x2c = 0, x +4 = the halfword `index` of
// 0x0605bafa (copied to the stack) << 16, and the letter is drawn; otherwise nothing.
void f_06016630(byte index) {
    if (G<byte>(0x06085f89).get() == 0) return;
    const std::uint32_t r = rec(index);
    G<uint>(r + 0x2c) = 0;
    G<int>(r + 4) = int(G<short>(0x0605bafa + std::uint32_t(index) * 2).get()) << 16;
    f_06016dd8(index);
}

// 0x0601667a: effect type 4: the eight letters to state 6 (the bounce, 0x06016724); the record is marked done and
// freed.
void f_0601667a(byte index) {
    for (std::uint32_t b = 0; b < 8; ++b) G<byte>(rec(b) + 2) = 6;
    G<byte>(rec(index) + 1) = 1;
    f_060172e4(index);
}

// 0x060166e4: effect type 3: the letter named by the parameter (+0x40) to state 4 (its spin, 0x060168da); the record
// is marked done and freed.
void f_060166e4(uint index) {
    const std::uint32_t target = G<byte>(rec(index) + 0x40);
    G<byte>(rec(target) + 2) = 4;
    G<byte>(rec(index) + 1) = 1;
    f_060172e4(ushort(index & 0xff));
}

// 0x06016724: letter state 6: +0x38 and the step +0x40 to 0, the next state.
void f_06016724(uint index) {
    G<uint>(rec(index) + 0x38) = 0;
    G<byte>(rec(index) + 0x40) = 0;
    next_state(index);
}

// 0x06016750: letter state 7: the bounce's next height +0x3c from the table 0x0605bb0c (copied to the stack: 0x2c00,
// 0x8000, 0xac00, 0x10000) by the step +0x40, then state 8; past step 4 state 2. Step 4 reads the word after the
// four-entry copy, the saved return address: 0x06017182 (in 0x0601712c, the only way here). Returns r0.
undefined4 f_06016750(ushort index) {
    const std::uint32_t r = rec(index);
    const std::uint32_t step = G<byte>(r + 0x40);
    G<uint>(r + 0x3c) = step < 4 ? G<uint>(0x0605bb0c + step * 4).get() : 0x06017182u;
    next_state(index);
    G<byte>(r + 0x40) = byte(step + 1);
    if (G<byte>(r + 0x40).get() > 4) {
        G<byte>(r + 2) = 2;
        return 2;
    }
    return 0x40;
}

// 0x060167c8: letter state 8: the angle +0x2c turns by 0xf00 up to the height +0x3c; a tilt +0x30 eases back to 0
// (letters 0-6 from below, 0x1800 a frame; letter 7 from above); drawn; at the height the pause +0x41 = 4 and state 3.
void f_060167c8(byte index) {
    const std::uint32_t r = rec(index);
    const int angle = G<int>(r + 0x2c).get() + 0xf00;
    G<int>(r + 0x2c) = angle;
    const int top = G<int>(r + 0x3c);
    if (top <= angle) G<int>(r + 0x2c) = top;
    if (G<int>(r + 0x30).get() != 0) {
        if (index < 7) {
            const int t = G<int>(r + 0x30).get() + 0x1800;
            G<int>(r + 0x30) = t;
            if (t >= 0) G<int>(r + 0x30) = 0;
        } else {
            const int t = G<int>(r + 0x30).get() - 0x1800;
            G<int>(r + 0x30) = t;
            if (t < 1) G<int>(r + 0x30) = 0;
        }
    }
    f_06016dd8(index);
    if (top <= angle) {
        G<byte>(r + 0x41) = 4;
        G<byte>(r + 2) = 3;
    }
}

// 0x060168da: letter state 4: the spin's end tilt +0x38 = index * 0x800 - 0x4000 for letters 0-6, 0x4000 for letter
// 7; the next state.
void f_060168da(uint index) {
    const std::uint32_t i = index & 0xff;
    G<uint>(rec(i) + 0x38) = i < 7 ? (i << 11) + 0xffffc000u : 0x4000u;
    next_state(i);
}

// 0x06016940: letter state 5: the tilt +0x30 moves by a quarter of the end tilt +0x38 a frame (0x06034fe0) until it
// passes it (letters 0-6 go down, letter 7 up and is drawn once more each frame); drawn; at the end tilt state 2.
void f_06016940(uint index) {
    const std::uint32_t i = index & 0xff;
    const std::uint32_t r = rec(i);
    bool done = false;
    if (i < 7) {
        const int t = G<int>(r + 0x30).get() + f_06034fe0(4, G<int>(r + 0x38));
        G<int>(r + 0x30) = t;
        if (!(t > G<int>(r + 0x38).get())) {
            G<int>(r + 0x30) = G<int>(r + 0x38).get();
            done = true;
        }
    } else {
        G<int>(r + 0x30) = G<int>(r + 0x30).get() + f_06034fe0(4, G<int>(r + 0x38));
        f_06016dd8(byte(i));
        if (G<int>(r + 0x30).get() >= G<int>(r + 0x38).get()) {
            G<int>(r + 0x30) = G<int>(r + 0x38).get();
            done = true;
        }
    }
    f_06016dd8(byte(i));
    if (done) G<byte>(r + 2) = 2;
}

// 0x06016a18: letter state 0: placed (0x06016cdc with the letter number +0x40), dropping from scale 0xb0000 with
// speed 0x40000 slowing by 0xc000; the next state.
void f_06016a18(byte index) {
    const std::uint32_t r = rec(index);
    f_06016cdc(index, G<byte>(r + 0x40));
    G<uint>(r + 0xc) = 0xb0000;
    G<uint>(r + 0x18) = 0x40000;
    G<uint>(r + 0x24) = 0xc000;
    next_state(index);
}

// 0x06016a60: letter state 1, the drop: at scale 0x10000 or less it lands (scale 0x10000, speeds 0, state 2);
// otherwise x moves by +0x10 towards its place +0x34 (letters 0-3 from the left, the others from the right), the scale
// falls by the speed +0x18, which slows by +0x24 down to 0x20000 (then 0x600 and no more x motion). Drawn.
void f_06016a60(byte index) {
    const std::uint32_t r = rec(index);
    if (G<int>(r + 0xc).get() < 0x10001) {
        G<uint>(r + 0xc) = 0x10000;
        G<uint>(r + 0x24) = 0;
        G<uint>(r + 0x18) = 0;
        G<byte>(r + 2) = 2;
    } else {
        G<int>(r + 4) = G<int>(r + 4).get() + G<int>(r + 0x10).get();
        if (index < 4) {
            if (G<int>(r + 0x34).get() <= G<int>(r + 4).get()) G<int>(r + 4) = G<int>(r + 0x34).get();
        } else if (G<int>(r + 4).get() <= G<int>(r + 0x34).get()) {
            G<int>(r + 4) = G<int>(r + 0x34).get();
        }
        G<int>(r + 0xc) = G<int>(r + 0xc).get() - G<int>(r + 0x18).get();
        const int speed = G<int>(r + 0x18).get() - G<int>(r + 0x24).get();
        G<int>(r + 0x18) = speed;
        if (speed < 0x20001) {
            G<uint>(r + 0x18) = 0x600;
            G<uint>(r + 0x10) = 0;
        }
    }
    f_06016dd8(index);
}

// 0x06016b8e: letter state 2: resting (an rts).
void f_06016b8e(uint) {}

// 0x06016b98: letter state 3: the pause +0x41 counts down; at 0 state 7 (the next bounce).
void f_06016b98(uint index) {
    const std::uint32_t r = rec(index);
    G<byte>(r + 0x41) = byte(G<byte>(r + 0x41).get() - 1);
    if (G<byte>(r + 0x41).get() == 0) G<byte>(rec(index) + 2) = 7;
}

// 0x06016bd8: effect type 9, a result letter: runs its state from the table 0x0605bb1c.
void f_06016bd8(uint index) { call(G<uint>(0x0605bb1c + std::uint32_t(G<byte>(rec(index) + 2).get()) * 4), index & 0xff); }

// 0x06016c06: effect type 2, a letter: runs its state from the table 0x0605bb48.
void f_06016c06(uint index) { call(G<uint>(0x0605bb48 + std::uint32_t(G<byte>(rec(index) + 2).get()) * 4), index & 0xff); }

// 0x06016c40: effect type 1 state 0: marked done, the wipe's column 0x06085f88 = 39, the next state.
void f_06016c40(uint index) {
    G<byte>(rec(index) + 1) = 1;
    G<byte>(0x06085f88) = 39;
    next_state(index);
}

// 0x06016c6a: effect type 1 state 1, the wipe-in of the result texts: the text columns from 0x06085f88 drawn
// (0x0601772e), the column moves 6 left; at 0 or below all columns are drawn and the record is freed.
void f_06016c6a(undefined1 index) {
    f_0601772e(std::int8_t(G<byte>(0x06085f88).get()));
    G<byte>(0x06085f88) = byte(G<byte>(0x06085f88).get() - 6);
    if (std::int8_t(G<byte>(0x06085f88).get()) > 0) return;
    f_0601772e(0);
    f_060172e4(byte(index));
}

// 0x06016ca4: effect type 1: runs its state from the table 0x0605bb6c.
void f_06016ca4(uint index) { call(G<uint>(0x0605bb6c + std::uint32_t(G<byte>(rec(index) + 2).get()) * 4), index & 0xff); }

// 0x06016cdc: a letter placed: not done; after the goal (0x0607ebf4 bit 0, before a skip 0x06085f89) the second half
// of the table and the angle +0x2c = 0x8000 (turned over); x, y, scale, x speed and the x target from the five words
// (high halves) of 0x0605bb74 at letter * 5 (+ 40); drawn; its sprite record 0x06085490 + index * 0x18: character
// 0x17 + letter, kind 1, colour 0x3a.
void f_06016cdc(byte index, byte letter) {
    const std::uint32_t r = rec(index);
    G<byte>(r + 1) = 0;
    std::uint32_t half = 0;
    if (((G<byte>(0x06085f89).get() == 0 ? 1u : 0u) & G<uint>(0x0607ebf4).get() & 1u) != 0) {
        half = 40;
        G<uint>(r + 0x2c) = 0x8000;
    }
    const std::uint32_t t = 0x0605bb74 + (std::uint32_t(letter) * 5 + half) * 2;
    G<int>(r + 4) = int(std::uint32_t(std::int32_t(G<short>(t).get())) << 16);
    G<int>(r + 8) = int(std::uint32_t(std::int32_t(G<short>(t + 2).get())) << 16);
    G<int>(r + 0xc) = int(std::uint32_t(std::int32_t(G<short>(t + 4).get())) << 16);
    G<int>(r + 0x10) = int(std::uint32_t(std::int32_t(G<short>(t + 6).get())) << 16);
    G<int>(r + 0x34) = int(std::uint32_t(std::int32_t(G<short>(t + 8).get())) << 16);
    f_06016dd8(index);
    const std::uint32_t s = 0x06085490 + std::uint32_t(std::int16_t(index * 0x18));
    G<ushort>(s + 6) = ushort(letter + 0x17);
    G<byte>(s + 4) = 1;
    G<byte>(s + 5) = 0x3a;
}

// 0x06016dd8: a letter's four corners onto its sprite record (0x06085490 + index * 0x18, +8: x, y words). The corners
// (+-16, +-12; +-32, +-24 in scene 0x15) are turned by the tilt +0x30 in the picture plane (0x06027358's pair), then
// by the angle +0x2c (+0x8000 with 0x06078663 set) about the vertical axis with a perspective step: x' = x + x / d,
// y' = y - (y / d) / 6 for depth d; then scaled by +0xc and placed at the position +4 / +8 (whole parts, 0x0602754c).
void f_06016dd8(byte index) {
    const std::uint32_t r = rec(index);
    int w = 16, h = 12;
    if (G<uint>(0x0605ad10).get() == 0x15) {
        w = 32;
        h = 24;
    }
    const short xs[4] = {short(-w), short(w), short(w), short(-w)};
    const short ys[4] = {short(-h), short(-h), short(h), short(h)};
    SatStack frame;
    const Ptr<undefined4> c = frame.alloc<undefined4>(2);
    f_06027358(G<int>(r + 0x30), c, c + 1);
    int x1[4], y1[4], z1[4];
    for (int i = 0; i < 4; ++i) {
        const int c0 = int(G<uint>(c.addr).get()), c1 = int(G<uint>(c.addr + 4).get());
        const int xw = int(std::uint32_t(std::int32_t(xs[i])) << 16), yw = int(std::uint32_t(std::int32_t(ys[i])) << 16);
        x1[i] = int(f_06027552(yw, c0) + f_06027552(xw, c1));
        y1[i] = int(f_06027552(yw, c1) - f_06027552(xw, c0));
        z1[i] = 0;
    }
    const int saved = G<int>(r + 0x2c);
    if (G<byte>(0x06078663).get() != 0) G<int>(r + 0x2c) = G<int>(r + 0x2c).get() + 0x8000;
    f_06027358(G<int>(r + 0x2c), c, c + 1);
    int x2[4], y2[4];
    for (int i = 0; i < 4; ++i) {
        const int c0 = int(G<uint>(c.addr).get()), c1 = int(G<uint>(c.addr + 4).get());
        const int depth = int(f_06027552(z1[i], c1) + f_06027552(x1[i], c0));
        x2[i] = int(f_06027552(x1[i], c1) - f_06027552(z1[i], c0));
        y2[i] = y1[i];
        if (depth != 0) {
            x2[i] = x2[i] + f_0602755c(x2[i], depth);
            y2[i] = y2[i] - f_06034fe0(6, f_0602755c(y2[i], depth));
        }
    }
    G<int>(r + 0x2c) = saved;
    const std::uint32_t s = 0x06085490 + std::uint32_t(std::int16_t(index * 0x18)) + 8;
    for (std::uint32_t i = 0; i < 4; ++i) {
        const int scale = G<int>(r + 0xc);
        G<ushort>(s + i * 4) = ushort(std::int16_t(f_0602754c(undefined4(G<int>(r + 4).get() + int(f_06027552(x2[i], scale))))));
        G<ushort>(s + i * 4 + 2) =
            ushort(std::int16_t(f_0602754c(undefined4(G<int>(r + 8).get() + int(f_06027552(y2[i], scale))))));
    }
}

}  // namespace spe::game
