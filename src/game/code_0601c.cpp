// 0x0601C000-0x0601CFFF.
#include "game/functions.h"
#include "game/rate.h"

namespace spe::game {

// 0x0601c978: the logo screens' set-up (scene 0): the cheat-code state 0x0608602c and its flag byte 0x06086030 are
// cleared, the fade colour 0x06086028 = 0x77bd; 0x060149e0, 0x060148fc, a frame waited, 0x0600a026; the logo timer
// 0x0608601c = 300, the fade step 0x06086020 and the skip state 0x06086024 = 0. Colour RAM banks 0x200 and 0x400 are
// filled with the fade colour (32 halfwords each), bank 0 gets the 0x40 bytes at 0x0604880c (SCU DMA, 0x0602766c),
// two pictures are unpacked into VRAM bank B (0x0600511e), the two logo maps are laid out (0x06028400, the records at
// 0x06063958 and 0x06063960, at 0x518), the scroll priorities set (0x06038bd4), the back colour 0x25f00ffe set from
// the fade colour (0x06036e90), flag 0x40000000 set in 0x0605b6d8 and a frame waited.
void f_0601c978() {
    G<uint>(0x0608602c) = 0;
    G<byte>(0x06086030) = 0;
    G<ushort>(0x06086028) = 0x77bd;
    f_060149e0();
    f_060148fc();
    f_06026ce0();
    G<uint>(0x06059f44) = 0;
    f_0600a026();
    G<uint>(0x0608601c) = 300;
    G<uint>(0x06086020) = 0;
    G<uint>(0x06086024) = 0;
    for (uint i = 0; i < 32; ++i) G<ushort>(0x25f00200 + i * 2) = G<ushort>(0x06086028).get();
    for (uint i = 0; i < 32; ++i) G<ushort>(0x25f00400 + i * 2) = G<ushort>(0x06086028).get();
    f_0602766c(0x25f00000, 0x0604880c, 0x40);
    f_0600511e(0x25e70e40, 0x00014000, 0, 9);
    f_0600511e(0x25e7b168, 0x00016bc0, 0, 9);
    f_06028400(4, P<short>(G<uint>(0x06063958)), 0x518, int(G<uint>(0x0606395c).get()));
    f_06028400(0, P<short>(G<uint>(0x06063960)), 0x518, int(G<uint>(0x06063964).get()));
    f_06038bd4(0x100, 0);
    f_06038bd4(4, 1);
    f_06038bd4(8, 2);
    f_06038bd4(0x10, 0);
    f_06038bd4(0x20, 0);
    f_06036e90(0x25f00ffe, 1, 0x06086028);
    G<uint>(0x0605b6d8) |= 0x40000000;
    f_06026ce0();
    G<uint>(0x06059f44) = 0;
}

// 0x0601caee: scene 1, the logos, one frame. The timer 0x0608601c counts down from 300. Start (bit 0x800 of pad 1's
// word 0x06063d98) with no skip yet picks the skip state 0x06086024 by the timer: 1 above 192, 2 above 90, else 3. The
// cheat-code step 0x0601d12c runs. Without a skip the timer drives the fades (the SH-2 compares the timer as a double
// through the library's soft-float helpers 0x060358ec, 0x06035844 (greater) and 0x06035b34 (not equal); integer
// compares give the same answers): above 294 nothing; above 234 fade in (0x0601cdc0), at 234 the fade step restarts;
// above 192 fade out (0x0601cefc), at 192 the second logo (0x0601d014); above 132 fade in, at 132 restart; above 90
// fade out, at 90 the third logo (0x0601d074); above 30 fade in, at 30 restart; above 0 fade out; then the scene word
// 0x0605ad10 goes to 2. A skip sets the colours of its logo (1: 0x0604880c/0x0604882c; 2: the second logo, then
// 0x0604884c/0x0604886c; 3: 0x0605d17c/0x0605d19c into colour RAM banks 0x200/0x400) and ends the scene at once.
// Every path ends with a frame waited.
void f_0601caee() {
    G<int>(0x0608601c) = G<int>(0x0608601c).get() - 1;
    if ((G<ushort>(0x06063d98).get() & 0x800) != 0 && G<int>(0x06086024).get() == 0) {
        const int t = G<int>(0x0608601c);
        G<uint>(0x06086024) = t > 192 ? 1u : t > 90 ? 2u : 3u;
    }
    f_0601d12c();
    const int skip = G<int>(0x06086024);
    bool end_scene = true;
    if (skip == 0) {
        const int t = G<int>(0x0608601c);
        end_scene = false;
        if (t > 294) {
        } else if (t > 234) {
            f_0601cdc0();
        } else {
            if (t == 234) G<uint>(0x06086020) = 0;
            if (t > 192) f_0601cefc();
            else if (t == 192) f_0601d014();
            else if (t > 132) f_0601cdc0();
            else {
                if (t == 132) G<uint>(0x06086020) = 0;
                if (t > 90) f_0601cefc();
                else if (t == 90) f_0601d074();
                else if (t > 30) f_0601cdc0();
                else {
                    if (t == 30) G<uint>(0x06086020) = 0;
                    if (t > 0) f_0601cefc();
                    else end_scene = true;
                }
            }
        }
    } else {
        if (skip == 1) {
            f_0602766c(0x25f00200, 0x0604880c, 0x20);
            f_0602766c(0x25f00400, 0x0604882c, 0x20);
        }
        if (G<int>(0x06086024).get() == 2) {
            f_0601d014();
            f_0602766c(0x25f00200, 0x0604884c, 0x20);
            f_0602766c(0x25f00400, 0x0604886c, 0x20);
        }
        if (G<int>(0x06086024).get() == 3) {
            f_0602766c(0x25f00200, 0x0605d17c, 0x20);
            f_0602766c(0x25f00400, 0x0605d19c, 0x20);
        }
    }
    if (end_scene) G<uint>(0x0605ad10) = 2;
    f_06026ce0();
    G<uint>(0x06059f44) = 0;
}

namespace {

// 0x0601cdc0 and 0x0601cefc: one step of a logo fade (the step 0x06086020 indexes the 18 halfword percentages at
// 0x0605df58, 100 down to 15). Each of the 32 colours of colour RAM bank 0 is split (0x0601d0bc) and every channel
// mixed with the level 29: `in` mixes channel * (100 - p) + 29 * p, the fade-out channel * p + 29 * (100 - p), divided
// by 100 (0x06034fe0). The 32 results (built on the stack) go to banks 0x200 and 0x400, 16 each (SCU DMA). The step
// counts up, also past the table.
void logo_fade(bool in) {
    const int step = G<int>(0x06086020);
    if (step < 18) {
        SatStack frame;
        Ptr<ushort> rgb = frame.alloc<ushort>(6);  // three channels, each in a longword slot as on the SH-2
        Ptr<ushort> out = frame.alloc<ushort>(32);
        const int p = G<short>(0x0605df58 + uint(step) * 2).get();
        const int keep = in ? 100 - p : p;
        const int level = 29 * (in ? p : 100 - p);
        for (uint i = 0; i < 32; ++i) {
            f_0601d0bc(G<ushort>(0x25f00000 + i * 2).get(), rgb, rgb + 2, rgb + 4);
            for (int c = 0; c < 3; ++c)
                rgb[c * 2] = ushort(f_06034fe0(100, int(rgb[c * 2].get()) * keep + level));
            out[int(i)] = ushort(rgb[4].get() * 0x400 + rgb[2].get() * 0x20 + rgb[0].get());
        }
        f_0602766c(0x25f00200, out.addr, 0x20);
        f_0602766c(0x25f00400, out.addr + 0x20, 0x20);
    }
    G<int>(0x06086020) = G<int>(0x06086020).get() + 1;
}

}  // namespace

// 0x0601cdc0: a fade-in step of the logos (logo_fade).
void f_0601cdc0() { logo_fade(true); }

// 0x0601cefc: a fade-out step of the logos (logo_fade).
void f_0601cefc() { logo_fade(false); }

namespace {

// 0x0601c3e4's draw of an effect model: entry `k` of the model tables (0x0606212c / 0x060621d8 to 0x06032158, then
// 0x060620d8 / 0x06062180 with the colour word 0x06089e9c to 0x06031df4), the matrix popped (0x0608a52c -= 0x30).
void draw_effect(std::uint32_t k) {
    f_06032158(P<uint>(G<uint>(0x0606212c + 4 * k).get()), G<int>(0x060621d8 + 4 * k).get());
    f_06031df4(int(G<uint>(0x060620d8 + 4 * k).get()), G<ushort>(0x06089e9c).get(), G<int>(0x06062180 + 4 * k).get());
    G<uint>(0x0608a52c) = G<uint>(0x0608a52c).get() - 0x30;
}

// A backfire flame: matrix pushed (0x06027080), moved to (x, 0.5, z) (0x060270f2), scaled 0x6666 on the twin-exhaust
// car (0x06063e1c and 0x06063e20 both 1; z then -1.75), turned by `angle`; the frame byte `frame` (0..2) picks model
// 18 + frame; the timer `timer` counts down.
void flame(int x, int z_single, std::uint32_t frame, std::uint32_t timer, bool twin_ok, int angle) {
    f_06027080();
    if (twin_ok && G<uint>(0x06063e1c).get() == 1 && G<uint>(0x06063e20).get() == 1) {
        f_060270f2(uint(x), 0x8000, 0xfffe4000u);
        f_06027124(0x6666, 0x6666, 0x6666);
    } else {
        f_060270f2(uint(x), 0x8000, uint(z_single));
    }
    f_060271a2(angle);
    draw_effect(18 + G<byte>(frame).get());
    if (!rate::full()) return;  // (drawn every field; its frame and count step once a tick at 60, D0007 step 11)
    G<byte>(frame) = byte(G<byte>(frame).get() + 1);
    if (G<byte>(frame).get() >= 3) G<byte>(frame) = 0;
    G<ushort>(timer) = ushort(G<ushort>(timer).get() - 1);
}

}  // namespace

// 0x0601c3e4: the player's (0x0607e944) exhaust effects, while the camera shows the car (0x06063e1c and 0x06063e20 not
// 0; else the flame flags 0x1901, 0x1801, 0x1701, 0x1601 are cleared): the backfire flags (byte +3 bits 0x40, 0x80,
// byte +2 bits 1, 2; each cleared) start 8-frame flames (0x0605df4e, 0x0605df50, 0x0605df52, 0x0605df54); the first
// running one is drawn (left 0x14872 / right -0x14872 exhausts, or the side ones at 0x1620c / -0x1620c, z 0x13333;
// angles 0x1000 / 0x7000; frames 0x0605df56 / 0x0605df57). With the effects on (0x06059f30), a skid (+0x166) or a
// wheelspin (+0x152) draws the smoke puff at the rear (0x06044670: x, y - 0.2, -z - 0.625; angle 0x8000; model
// 14 + the cycle 0x0605df46[0x0605df44], 0..3; the cycle restarts when neither runs).
void f_0601c3e4() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    if (G<uint>(0x06063e1c).get() == 0 || G<uint>(0x06063e20).get() == 0) {
        f_06034f78(0, 0x1901, obj);
        f_06034f78(0, 0x1801, obj);
        f_06034f78(0, 0x1701, obj);
        f_06034f78(0, 0x1601, obj);
        return;
    }
    if ((G<byte>(obj + 3).get() & 0x40) != 0) {
        G<ushort>(0x0605df4e) = 8;
        f_06034f78(0, 0x1901, obj);
    }
    if ((G<byte>(obj + 3).get() & 0x80) != 0) {
        G<ushort>(0x0605df50) = 8;
        f_06034f78(0, 0x1801, obj);
    }
    if ((G<byte>(obj + 2).get() & 1) != 0) {
        G<ushort>(0x0605df52) = 8;
        f_06034f78(0, 0x1701, obj);
    }
    if ((G<byte>(obj + 2).get() & 2) != 0) {
        G<ushort>(0x0605df54) = 8;
        f_06034f78(0, 0x1601, obj);
    }
    if (G<ushort>(0x0605df4e).get() != 0) {
        flame(0x00014872, int(0xffff0000u), 0x0605df56, 0x0605df4e, true, 0x1000);
    } else if (G<ushort>(0x0605df50).get() != 0) {
        flame(int(0xfffeb78eu), int(0xffff0000u), 0x0605df57, 0x0605df50, true, 0x7000);
    } else if (G<ushort>(0x0605df52).get() != 0) {
        flame(0x0001620c, 0x00013333, 0x0605df56, 0x0605df52, false, 0x1000);
    } else if (G<ushort>(0x0605df54).get() != 0) {
        flame(int(0xfffe9df4u), 0x00013333, 0x0605df57, 0x0605df54, false, 0x7000);
    }
    if (G<uint>(0x06059f30).get() == 0) return;
    if (G<short>(obj + 0x166).get() == 0 && G<short>(obj + 0x152).get() == 0) G<short>(0x0605df44) = 0;
    if (G<short>(obj + 0x166).get() == 0 && G<short>(obj + 0x152).get() == 0) return;
    f_06027080();
    f_060270f2(G<uint>(0x06044670).get(), G<uint>(0x06044674).get() - 0x3333,
               uint(0xffff6000u - G<uint>(0x06044678).get()));
    f_060271a2(0x8000);
    const std::uint32_t at = 0x0605df46 + std::uint32_t(G<short>(0x0605df44).get() * 2);
    draw_effect(std::uint32_t(G<short>(at).get() + 14));
    if (!rate::full()) return;  // (the puff's cycle once a tick at 60, D0007 step 11)
    const short n = short(G<short>(0x0605df44).get() + 1);
    G<short>(0x0605df44) = n >= 4 ? 0 : n;
}

}  // namespace spe::game
