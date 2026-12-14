// 0x06013000-0x06013fff: the name entry (scenes 0x1a / 0x1b).
#include "game/functions.h"

namespace spe::game {

namespace {

// The letter records: 29 of 32 bytes at 0x0605ad5c (to 0x0605b0fc): +0 the height, +4/+8/+12 the fly-out offsets,
// +16 the fly-out scale, +24 the angle word, +26/+28/+30 the fly-out turns (words).
constexpr std::uint32_t kLetters = 0x0605ad5c;
constexpr std::uint32_t kLettersEnd = 0x0605b0fc;

// A letter's model: the vertex list 0x06062338[i] (4) and the polygon list 0x060622c0[i] with the word 0x06089e4a,
// then the master's matrix stack pops (0x06089edc - 0x30).
void draw_letter(std::uint32_t i) {
    f_06031d8c(Ptr<uint>(G<uint>(0x06062338 + i * 4).get()), 4);
    f_06031a28(int(G<uint>(0x060622c0 + i * 4).get()), ushort(G<short>(0x06089e4a).get()), 1);
    G<uint>(0x06089edc) = G<uint>(0x06089edc).get() - 0x30;
}

// The timer word 0x06084af6 as 16.16.
int af6_fixed() { return int(std::uint32_t(G<ushort>(0x06084af6).get()) * 0x10000u); }

}  // namespace

// 0x0601389e: scene 0x1b's step: the state routine (the table 0x0605b6b8 by the byte 0x06084af2), the backdrop picture
// (0x06011af4 at (0, 0x960000), 0x10000 x 0x10000, angle 0x8000, scale 0x10000, entry 0) and the frame end 0x060078dc
// (a tail call).
void f_0601389e() {
    call(G<uint>(0x0605b6b8 + std::uint32_t(G<byte>(0x06084af2).get()) * 4));
    f_06011af4(0, 0x960000, 0x10000, 0x10000, short(-0x8000), 0x10000, 0);
    f_060078dc();
}

// 0x06013930 (no Ghidra function): state 0, the letters' drop: state 1, the drop timer word 0x06084af4 = 32, and
// state 1's step.
void f_06013930() {
    G<byte>(0x06084af2) = 1;
    G<ushort>(0x06084af4) = 32;
    f_06013948();
}

// 0x06013948: state 1: the timer word 0x06084af4 counts down (state 2 at 0); the 29 letters (0x06026e0c, then per
// letter record: matrix pushed, moved (0, -0x8000, 0x10000), turned by its angle +24, dropped by timer x 0x7ae
// (0x06027552 of timer << 16) above its height +0, turned back, rolled by timer << 11, scaled 0x4ccc, drawn).
void f_06013948() {
    G<ushort>(0x06084af4) = ushort(G<ushort>(0x06084af4).get() - 1);
    if (G<ushort>(0x06084af4).get() == 0) G<byte>(0x06084af2) = 2;
    f_06026e0c();
    std::uint32_t i = 0;
    for (std::uint32_t rec = kLetters; rec < kLettersEnd; rec += 32, ++i) {
        f_06026dbc();
        f_06026e2e(0, 0xffff8000u, 0x10000);
        f_06026f2a(G<short>(rec + 24).get());
        const int drop = int(f_06027552(int(std::uint32_t(G<ushort>(0x06084af4).get()) * 0x10000u), 0x7ae));
        f_06026e2e(0, G<uint>(rec).get() + std::uint32_t(drop), 0);
        f_06026f2a(-G<short>(rec + 24).get());
        f_06026ede(int(std::uint32_t(G<ushort>(0x06084af4).get()) << 11));
        f_06026e60(0x4ccc, 0x4ccc, 0x4ccc);
        draw_letter(i);
    }
}

// 0x06013a74: states 2 and 3, the entry: the letter wheel (0x06014360), the name so far (0x0601416c), the cursor
// (0x0601424c), the next letter (0x060140c4), the seconds left (0x0601444c); the wheel turns by the analog pad
// (0x06014466, pad type word 0x06063d9e = 0x10) or the d-pad (0x0601450c); the buttons (0x060145bc); Start ends it
// (0x060146d2), as do three letters entered (0x06084b18 >= 4 unsigned) or the timer word 0x06084af0 counting down to 0.
void f_06013a74() {
    f_06014360();
    f_0601416c();
    f_0601424c();
    f_060140c4();
    f_0601444c();
    if (G<ushort>(0x06063d9e).get() == 0x10) f_06014466();
    else f_0601450c();
    f_060145bc();
    if ((G<ushort>(0x06063d9a).get() & 0x800) != 0) f_060146d2();
    if (G<uint>(0x06084b18).get() < 4) {
        G<ushort>(0x06084af0) = ushort(G<ushort>(0x06084af0).get() - 1);
        if (G<short>(0x06084af0).get() > 0) return;
    }
    f_060146d2();
}

// 0x06013ada (no Ghidra function): state 4: state 5, the timer word 0x06084af6 = 0, and state 5's step.
void f_06013ada() {
    G<byte>(0x06084af2) = 5;
    G<ushort>(0x06084af6) = 0;
    f_06013b04();
}

// 0x06013b04: state 5, the name read out: the timer word 0x06084af6 counts; the letters fly out (0x06013e3c) and the
// name is drawn (0x0601416c). From the timer's 31st count, every 32 counts (t = timer - 31, t & 31 = 31) for
// t >> 5 = 0..2 the voice of the name's letter t >> 5 (0x0605b0fc[letter - 'A'], 0xab1102ff below 'A'); at t >> 5 = 3,
// for a name the game knows (0x06084fb8 set): the music stops (0x06018e70), the music set of its table index 0x06084fb4
// is loaded (0x060190f4 below 37, 0x0601914c below 68, else 0x06019188) and played (0xae1000ff + the word
// 0x0605b294[index - 1] << 8).
void f_06013b04() {
    G<ushort>(0x06084af6) = ushort(G<ushort>(0x06084af6).get() + 1);
    f_06013e3c();
    f_0601416c();
    int t = int(std::uint32_t(G<ushort>(0x06084af6).get())) - 31;
    if (t < 0) t = 0;
    const std::uint32_t step = std::uint32_t(t) >> 5;
    if (step >= 4 || (t & 31) != 31) return;
    if (step == 3 && G<ushort>(0x06084fb8).get() != 0) {
        f_06018e70();
        const std::uint32_t index = G<uint>(0x06084fb4);
        if (index < 37) f_060190f4();
        else if (index < 68) f_0601914c();
        else f_06019188();
        f_0601d5f4(0, (G<uint>(0x0605b294 + (G<uint>(0x06084fb4).get() - 1) * 4).get() << 8) + 0xae1000ffu);
        return;
    }
    if (step >= 3) return;
    const int letter = int(G<byte>(0x06084b14 + step).get()) - 0x41;
    f_0601d5f4(0, letter < 0 ? 0xab1102ffu : G<uint>(0x0605b0fc + std::uint32_t(letter) * 4).get());
}

// 0x06013c10 (no Ghidra function): state 6: state 7, the timer word 0x06084af6 = 0, and state 7's step.
void f_06013c10() {
    G<byte>(0x06084af2) = 7;
    G<ushort>(0x06084af6) = 0;
    f_06013c20();
}

// 0x06013c20: state 7 (a name replaced): the timer word 0x06084af6 counts to 20, the letters shrink (0x06013fc4) and
// the name is drawn (0x0601416c, a tail call).
void f_06013c20() {
    std::uint32_t t = std::uint32_t(G<ushort>(0x06084af6).get()) + 1;
    if (int(t) > 20) t = 20;
    G<ushort>(0x06084af6) = ushort(t);
    f_06013fc4();
    f_0601416c();
}

// 0x06013c58: the name entry's screen: maps 4 and 12 off, 0x06028560; the backdrop map (0x06028400 on screen 8 from
// the pair at 0x06063840), map 4 off, two panels and the title (FASTEST LAP / the race time, by 0x06085ff4) on
// screen 4 (+0x7000 each); screens 8, 0x10 and 0x20 at (0, 0) (0x06014884); on screen 12 the best lap (0x06078b40,
// the player's +0x240) and the race time 0x060786a4 (at most 599999), as digits (0x06005dd4, 0x060284ae); then for a
// race time record (0x06085ff8) the rank 0x06086012 + 1 (0x06028430) and its ordinal picture (the pair 0x48 + the
// rank, at most 3), else the text FASTEST LAP (0x060283e0, a tail call).
void f_06013c58() {
    f_0602853e(4);
    f_0602853e(0xc);
    f_06028560();
    auto pair = [](std::uint32_t off, int screen, int pos, int add) {
        f_06028400(screen, Ptr<short>(G<uint>(0x06063750 + off).get()), pos, int(G<uint>(0x06063750 + off + 4).get()) + add);
    };
    pair(0xf0, 8, 0, 0);
    f_0602853e(4);
    pair(0x228, 4, 0x18, 0x7000);
    pair(0x230, 4, 0xcb0, 0x7000);
    pair(G<byte>(0x06085ff4).get() == 0 ? 0x238 : 0x588, 4, 0xc84, 0x7000);
    f_06014884(8, 0, 0);
    f_06014884(0x10, 0, 0);
    f_06014884(0x20, 0, 0);
    f_060284ae(0xc, 0xcc4, 0x9c, Ptr<char>(f_06005dd4(G<uint>(0x06078900 + 0x240)).addr));
    std::uint32_t time = G<uint>(0x060786a4);
    if (time > 599999) time = 599999;
    f_060284ae(0xc, 0xc98, 0x9c, Ptr<char>(f_06005dd4(time).addr));
    if (G<byte>(0x06085ff8).get() == 0) {
        f_060283e0(0xc, 0x102, short(-0x1000), Ptr<char>(0x06044a58));  // FASTEST LAP
        return;
    }
    f_06028430(0xc, 0x104, 0x30, std::uint32_t(G<byte>(0x06086012).get()) + 1);
    std::uint32_t rank = G<byte>(0x06086012);
    if (int(rank) >= 3) rank = 3;
    pair((rank + 0x48) * 8, 0xc, 0x10c, 0);
}

// 0x06013e12: the cursor letter's wobble: when the frame word 0x0607ebc8 & 0x1f is above 16, a roll of that << 12
// (as a signed word; 0x06026ede, a tail call).
void f_06013e12() {
    const int v = int(std::int16_t(G<uint>(0x0607ebc8).get() & 0x1f));
    if (v > 16) f_06026ede(int(std::int16_t(v << 12)));
}

// 0x06013e3c: the letters fly out (state 5): per letter record the matrix is pushed, moved (0, timer x 0x51e - 0x8000,
// 0x10000), turned by +24, moved by (+4, -+8, +12) x timer above the height +0, turned back, turned by the words +26,
// +28, +30 x timer (0x06026e94, 0x06026ede, 0x06026f2a), scaled 0x4ccc + +16 x timer and drawn.
void f_06013e3c() {
    f_06026e0c();
    std::uint32_t i = 0;
    for (std::uint32_t rec = kLetters; rec < kLettersEnd; rec += 32, ++i) {
        f_06026dbc();
        const int rise = int(f_06027552(af6_fixed(), 0x51e));
        f_06026e2e(0, std::uint32_t(rise) + 0xffff8000u, 0x10000);
        f_06026f2a(G<short>(rec + 24).get());
        const std::uint32_t dx = f_06027552(G<int>(rec + 4).get(), af6_fixed());
        const std::uint32_t dy = G<uint>(rec).get() - f_06027552(G<int>(rec + 8).get(), af6_fixed());
        const std::uint32_t dz = f_06027552(G<int>(rec + 12).get(), af6_fixed());
        f_06026e2e(dx, dy, dz);
        f_06026f2a(-G<short>(rec + 24).get());
        const int timer = int(G<ushort>(0x06084af6).get());
        f_06026e94(G<short>(rec + 26).get() * timer);
        f_06026ede(G<short>(rec + 28).get() * timer);
        f_06026f2a(G<short>(rec + 30).get() * timer);
        const int scale = int(f_06027552(G<int>(rec + 16).get(), af6_fixed())) + 0x4ccc;
        f_06026e60(scale, scale, scale);
        draw_letter(i);
    }
}

// 0x06013fc4: the letters shrink (state 7): per letter record pushed, moved (0, -0x8000, 0x10000), turned by +24, up
// by its height +0, turned back, scaled 0x3d7 x timer - 0x4ccc and drawn.
void f_06013fc4() {
    f_06026e0c();
    std::uint32_t i = 0;
    for (std::uint32_t rec = kLetters; rec < kLettersEnd; rec += 32, ++i) {
        f_06026dbc();
        f_06026e2e(0, 0xffff8000u, 0x10000);
        f_06026f2a(G<short>(rec + 24).get());
        f_06026e2e(0, G<uint>(rec).get(), 0);
        f_06026f2a(-G<short>(rec + 24).get());
        const int scale = int(f_06027552(0x3d7, af6_fixed())) - 0x4ccc;
        f_06026e60(scale, scale, scale);
        draw_letter(i);
    }
}

}  // namespace spe::game
