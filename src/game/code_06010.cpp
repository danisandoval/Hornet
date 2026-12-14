// 0x06010000-0x06010FFF.
#include "game/functions.h"
#include "game/rate.h"
#include "game/wide.h"

namespace spe::game {

// 0x060100a4: a course picture of the circuit select (`course` 0..2): its colours (0x20 bytes of 0x0605d0bc, block
// `course` when it is the chosen one 0x0607ead8, else `course` + 3) to the VDP1 slot 0x06078888[course] by DMA, then the
// picture as a rotated sprite (0x06011af4) at the position of 0x060447c8 + 16 * course, entry 0x101 + course. From state
// 5 on the pictures zoom out (0x06078870[course] counts to 30, the chosen one to 32 with its position moving by the
// steps 0x060447f8 / 0x060447fc + 12 * course and the size 0x10000 - 0x20c per step; the others shrink 0x72b a step
// until 30), turning -0x800 a step from -0x8000; from state 12 on its y is 0x960000. The width is the half of the word
// 0x06044844[0x0605aa98] in the high half.
void f_060100a4(uint course) {
    const std::uint32_t c = course & 0xff;
    int x = G<int>(0x060447c8 + c * 0x10).get();
    int y = G<int>(0x060447cc + c * 0x10).get();
    int angle = -0x8000;
    int scale = 0x10000;
    const bool chosen = c == G<uint>(0x0607ead8).get();
    f_0602766c(G<uint>(0x06078888 + c * 4).get(), 0x0605d0bc + (chosen ? c : c + 3) * 0x20, 0x20);
    if (G<byte>(0x0607887f).get() > 4) {
        const std::uint32_t zoom = 0x06078870 + c * 2;
        std::uint32_t step;
        int shrink;
        if (chosen) {
            if (G<ushort>(zoom).get() < 0x1e) G<ushort>(zoom) = ushort(G<ushort>(zoom).get() + 1);
            else G<ushort>(zoom) = 0x20;
            step = G<ushort>(zoom);
            const std::uint32_t move = 0x060447f8 + std::uint32_t(std::int32_t(std::int8_t(std::uint8_t(c * 12))));
            x += int(G<uint>(move).get() * step);
            y += int(G<uint>(move + 4).get() * step);
            shrink = int(step * 0x20c);
        } else {
            if (G<ushort>(zoom).get() >= 0x1e) return;
            G<ushort>(zoom) = ushort(G<ushort>(zoom).get() + 1);
            step = G<ushort>(zoom);
            shrink = int(step * 0x72b);
        }
        angle = int(-0x8000 - std::int32_t(step * 0x800));
        scale = 0x10000 - shrink;
    }
    if (G<byte>(0x0607887f).get() >= 0xc) y = 0x960000;
    const std::uint32_t width = (G<uint>(0x06044844 + G<uint>(0x0605aa98).get() * 4).get() >> 1) << 16;
    f_06011af4(uint(x), uint(y), int(width), 0x200000, short(angle), uint(scale), ushort(c + 0x101));
}

// 0x06010238: the circuit select's course by the steering wheel's position (the low byte of ~0x06063d9c): above 0x80
// course 1, above 0xc0 course 2; 0x0607887e and 0x0607ead8 follow 0x0607eadc.
void f_06010238() {
    const std::uint32_t wheel = (G<ushort>(0x06063d9c).get() ^ 0xffff) & 0xff;
    std::uint32_t c = wheel > 0x80 ? 1 : 0;
    if (wheel > 0xc0) ++c;
    G<uint>(0x0607eadc) = c;
    G<byte>(0x0607887e) = byte(c);
    G<uint>(0x0607ead8) = c;
}

// 0x060102a8: the circuit select's course by the pad: right (0x8000) up to 2, left (0x4000) down to 0; 0x0607887e and
// 0x0607ead8 follow 0x0607eadc.
void f_060102a8(ushort edge) {
    if ((edge & 0x8000) != 0 && G<int>(0x0607eadc).get() < 2) G<int>(0x0607eadc) = G<int>(0x0607eadc).get() + 1;
    if ((edge & 0x4000) != 0 && G<int>(0x0607eadc).get() > 0) G<int>(0x0607eadc) = G<int>(0x0607eadc).get() - 1;
    G<byte>(0x0607887e) = byte(G<uint>(0x0607eadc).get());
    G<uint>(0x0607ead8) = G<uint>(0x0607eadc).get();
}

// 0x060102ea: the circuit select's countdown and confirm: 0x0607ebcc counts down; B (0x100) goes back to the mode
// select (scene 6); at the end of the time or on C (0x200) the course's sound command (0x0604481c[course]), the timer
// 0, state 2, the view 0x06078648 = the course, and the karaoke flag 0x0605ab18 set when in Arcade mode on difficulty
// 0 with up (0x1000) held.
void f_060102ea(ushort edge) {
    if (rate::full()) G<int>(0x0607ebcc) = G<int>(0x0607ebcc).get() - 1;  // (ticks at 60, D0007)
    if ((edge & 0x100) != 0) {
        G<uint>(0x0605ad10) = 6;
        return;
    }
    if (G<int>(0x0607ebcc).get() >= 1 && (edge & 0x200) == 0) return;
    f_0601d5f4(0, G<uint>(0x0604481c + G<uint>(0x0607eadc).get() * 4).get());
    G<uint>(0x0607ebcc) = 0;
    G<byte>(0x0607887f) = 2;
    G<byte>(0x06078648) = byte(G<uint>(0x0607ead8).get());
    G<byte>(0x0605ab18) = 0;
    if (G<byte>(0x06085ff4).get() == 0 && G<int>(0x0605ad00).get() == 0 && (G<ushort>(0x06063d98).get() & 0x1000) != 0)
        G<byte>(0x0605ab18) = 1;
}

namespace {

// The transmission's car colours: two palettes of 0xc0 bytes by DMA to the VDP1 slots 0x06078884 and 0x06078880
// (0x0605d05c[0] and [11] for automatic, [10] and [1] for manual).
void transmission_colours(bool manual) {
    f_0602766c(G<uint>(0x06078884).get(), G<uint>(manual ? 0x0605d084 : 0x0605d05c).get(), 0xc0);
    f_0602766c(G<uint>(0x06078880).get(), G<uint>(manual ? 0x0605d060 : 0x0605d088).get(), 0xc0);
}

}  // namespace

// 0x060103b8: the mission select's transmission by the pad: right (0x8000) to manual, left (0x4000) to automatic;
// 0x0607eab8 and 0x06078868 follow 0x0607eadc, and the cars' colours with it.
void f_060103b8(ushort edge) {
    if ((edge & 0x8000) != 0 && G<int>(0x0607eadc).get() < 1) G<int>(0x0607eadc) = G<int>(0x0607eadc).get() + 1;
    if ((edge & 0x4000) != 0 && G<int>(0x0607eadc).get() > 0) G<int>(0x0607eadc) = G<int>(0x0607eadc).get() - 1;
    G<uint>(0x0607eab8) = G<uint>(0x0607eadc).get();
    G<uint>(0x06078868) = G<uint>(0x0607eadc).get();
    transmission_colours(G<uint>(0x0607eadc).get() != 0);
}

// 0x06010470: the mission select's transmission by the wheel (manual above 0xc0), as 0x060103b8.
void f_06010470() {
    const std::uint32_t manual = ((G<ushort>(0x06063d9c).get() ^ 0xffff) & 0xff) > 0xc0 ? 1 : 0;
    G<uint>(0x0607eadc) = manual;
    G<uint>(0x0607eab8) = manual;
    G<uint>(0x06078868) = manual;
    transmission_colours(manual != 0);
}

namespace {

// Saturn mode's last car: 3, 5 for 0x0605ab16 in 1, 2, 4, 7 for 3, 5, 6, 9 for 7; 11 when 0x0605ab17 is 7, 13 when
// it is 15 (the horses).
int saturn_last_car() {
    const std::uint8_t a = G<byte>(0x0605ab16);
    int last = 3;
    if (a == 1 || a == 2 || a == 4) last = 5;
    else if (a == 3 || a == 5 || a == 6) last = 7;
    else if (a == 7) last = 9;
    const std::uint8_t b = G<byte>(0x0605ab17);
    if (b == 7) last = 0xb;
    if (b == 0xf) last = 0xd;
    return last;
}

// One step of Saturn mode's car choice: 0x0607eadc moves by `step` and wraps over 0..`last`; the car slides
// (0x0607889c = -step << 16) and the side 0x060788a8 flips: the side that comes in starts at `x` (0x06078894 and
// car 0x060788a0 on side 0, 0x06078898 and 0x060788a4 on side 1).
void saturn_car_step(int step, int last, std::uint32_t x) {
    G<uint>(0x0607889c) = step > 0 ? 0xffff0000u : 0x00010000u;
    int car = G<int>(0x0607eadc).get() + step;
    G<int>(0x0607eadc) = car;
    if (step > 0 && car > last) G<int>(0x0607eadc) = 0;
    if (step < 0 && car < 0) G<int>(0x0607eadc) = last;
    if (G<byte>(0x060788a8).get() != 0) {
        G<byte>(0x060788a8) = 0;
        G<uint>(0x06078894) = x;
        G<uint>(0x060788a0) = G<uint>(0x0607eadc).get();
    } else {
        G<byte>(0x060788a8) = 1;
        G<uint>(0x06078898) = x;
        G<uint>(0x060788a4) = G<uint>(0x0607eadc).get();
    }
}

// The chosen car's name colours: 0x40 bytes of 0x0605ca9c[car, cars 12 and up two lower] to colour RAM
// (0x0607eab8 * 2 + 0x23) * 0x20.
void saturn_car_name_colours() {
    std::uint32_t car = G<uint>(0x06078868);
    if (car >= 0xc) car -= 2;
    f_0602761e(int(0x25f00000 + (G<uint>(0x0607eab8).get() * 2 + 0x23) * 0x20), int(0x0605ca9c + car * 0x40), 0x40);
}

}  // namespace

// 0x060104e0: Saturn mode's car by the pad: right (0x8000) the next car, left (0x4000) the one before, wrapping
// (saturn_last_car); the incoming car starts at x 12.0 (right, the SH-2 multiplies the doubles 12.0 and 65536.0 by
// 0x060359e4 and truncates by 0x060357b8: 0x000c0000) or -12.0 (left). 0x06078868 and 0x0607eab8 (bit 0) follow;
// for a car below 10 its palette 0x0605d05c[car] goes by DMA to the VDP1 slot of the new side (0x06078880 on side 1,
// 0x06078884 on side 0); on a press, the name colours. The result is not read.
uint f_060104e0(ushort edge) {
    const int last = saturn_last_car();
    if ((edge & 0x8000) != 0) saturn_car_step(1, last, 0x000c0000);
    else if ((edge & 0x4000) != 0) saturn_car_step(-1, last, 0xfff40000);
    G<uint>(0x06078868) = G<uint>(0x0607eadc).get();
    G<uint>(0x0607eab8) = G<uint>(0x0607eadc).get() & 1;
    const std::uint32_t car = G<uint>(0x06078868);
    if (car < 10) {
        const std::uint32_t slot = G<byte>(0x060788a8).get() != 0 ? 0x06078880 : 0x06078884;
        f_0602766c(G<uint>(slot).get(), G<uint>(0x0605d05c + car * 4).get(), 0xc0);
    }
    if ((edge & 0xc000) != 0) saturn_car_name_colours();
    return 0;
}

// 0x06010760: Saturn mode's car by the wheel (the low byte of ~0x06063d9c): above 0x90 the next car, below 0x70 the
// one before, as 0x060104e0 (x 12.0 / -12.0), each turn holding the next for 30 fields (0x0605aa9c, counted down by
// the caller). For a car below 10 its palette goes to the VDP1 block (0x06063f5c, page 0x06059ffc * 8) at +0x100 on
// side 1, +0x40 on side 0, every call; on a turn, the name colours. The result is not read.
uint f_06010760() {
    const int last = saturn_last_car();
    const std::uint32_t wheel = (G<ushort>(0x06063d9c).get() ^ 0xffffu) & 0xff;
    if (wheel > 0x90) {
        G<int>(0x0605aa9c) = 0x1e;
        saturn_car_step(1, last, 0x000c0000);
    }
    if (wheel < 0x70) {
        G<int>(0x0605aa9c) = 0x1e;
        saturn_car_step(-1, last, 0xfff40000);
    }
    G<uint>(0x06078868) = G<uint>(0x0607eadc).get();
    G<uint>(0x0607eab8) = G<uint>(0x0607eadc).get() & 1;
    const std::uint32_t car = G<uint>(0x06078868);
    if (car < 10) {
        const std::uint32_t base = G<uint>(0x06059ffc) * 8 + G<uint>(0x06063f5c);
        const std::uint32_t page = G<byte>(0x060788a8).get() != 0 ? 0x100 : 0x40;
        f_0602761e(int(base + page), int(G<uint>(0x0605d05c + car * 4)), 0xc0);
    }
    if (wheel < 0x70 || wheel > 0x90) saturn_car_name_colours();
    return 0;
}

// 0x06010aa4: the mission select's countdown and confirm: 0x0607ebcc counts down; B (0x100) goes back to state 0; once
// below 0x6fd, at the end of the time or on C (0x200): the pad type 0x06063d9e kept in 0x06063f42 (0 for the types
// 0xe1, 0xe2 and 4), the timer 0, the choice's sound (0x06010b54), state 10 and, for a car below 10, the line 0x7a2
// blanked.
void f_06010aa4(ushort edge) {
    if (rate::full()) G<int>(0x0607ebcc) = G<int>(0x0607ebcc).get() - 1;  // (ticks at 60, D0007)
    if ((edge & 0x100) != 0) {
        G<byte>(0x0607887f) = 0;
        return;
    }
    if (G<int>(0x0607ebcc).get() >= 0x6fd) return;
    if (G<int>(0x0607ebcc).get() >= 1 && (edge & 0x200) == 0) return;
    const short type = G<short>(0x06063d9e);
    G<short>(0x06063f42) = (type == 0xe1 || type == 0xe2 || type == 4) ? short(0) : type;
    G<uint>(0x0607ebcc) = 0;
    f_06010b54();
    G<byte>(0x0607887f) = 10;
    if (G<uint>(0x06078868).get() < 10) f_060284ae(0xc, 0x7a2, 0x90, Ptr<char>(0x0605ace3));
}

// 0x06010b54: the mission's confirm sound: 0x0604483c[transmission 0x0607eab8], or with Start held (0x0607eae0)
// 0xab110aff (0x06078644 == 1) / 0xab110bff.
void f_06010b54() {
    if (G<uint>(0x0607eae0).get() == 0) f_0601d5f4(0, G<uint>(0x0604483c + G<uint>(0x0607eab8).get() * 4).get());
    else f_0601d5f4(0, G<int>(0x06078644).get() == 1 ? 0xab110aff : 0xab110bff);
}

// 0x06010bc4: the mission select's two cars (automatic and manual), turning (0x06078878 += 0x100). Arcade mode: the
// transmission texts (0x06011310), the slave's matrix stack 0x0608a52c up 0x30 and its identity (0x060270d0), the slave
// job 0x06010f04 posted (0x06063574, the write to 0x21000000) for the car at (0x38000, -0x10000, 0x6b333) (0x0607884c
// = 1 picks its model frame), the master's car at (-0x38000, -0x10000, 0x6b333) (0x06010d94); Saturn mode: the slide
// 0x06078894 / 0x06078898 by 0x0607889c, stopped at 0 by the side 0x060788a8, the texts (0x060111e2) and the cars at
// (0x06078898, -0xcccc, 0x63333) / (0x06078894, ...). Then the wait for the slave's done flag (bit 0x80 of 0xfffffe11),
// the flags cleared, 0x0603c000 and the slave's stack pointer down 0x30. The slave job runs where it is posted (decision
// 0001), as 0x0600bffc's.
void f_06010bc4() {
    std::uint32_t slave_x, master_x, y, z;
    if (G<byte>(0x06085ff4).get() == 0) {
        G<uint>(0x060788a0) = 1;
        G<short>(0x06078878) = short(G<short>(0x06078878).get() + 0x100);
        f_06011310();
        slave_x = 0x38000;
        master_x = 0xfffc8000;
        y = 0xffff0000;
        z = 0x6b333;
    } else {
        G<short>(0x06078878) = short(G<short>(0x06078878).get() + 0x100);
        G<int>(0x06078894) = G<int>(0x06078894).get() + G<int>(0x0607889c).get();
        G<int>(0x06078898) = G<int>(0x06078898).get() + G<int>(0x0607889c).get();
        const std::uint8_t side = G<byte>(0x060788a8);
        if (G<int>(0x0607889c).get() < 0) {
            if (side == 0 && G<int>(0x06078894).get() < 1) G<uint>(0x06078894) = 0, G<uint>(0x0607889c) = 0;
            else if (side == 1 && G<int>(0x06078898).get() < 1) G<uint>(0x06078898) = 0, G<uint>(0x0607889c) = 0;
        } else {
            if (side == 0 && G<int>(0x06078894).get() >= 0) G<uint>(0x06078894) = 0, G<uint>(0x0607889c) = 0;
            else if (side == 1 && G<int>(0x06078898).get() >= 0) G<uint>(0x06078898) = 0, G<uint>(0x0607889c) = 0;
        }
        f_060111e2();
        slave_x = G<uint>(0x06078898);
        master_x = G<uint>(0x06078894);
        y = 0xffff3334;
        z = 0x63333;
    }
    G<uint>(0x0608a52c) = G<uint>(0x0608a52c).get() + 0x30;
    f_060270d0();
    G<uint>(0x0607884c) = 1;
    G<uint>(0x06078850) = slave_x;
    G<uint>(0x06078854) = y;
    G<uint>(0x06078858) = z;
    G<uint>(0x06063574) = 0x06010f04;
    G<ushort>(0x21000000) = 0xffff;
    call(0x06010f04);  // the slave job, run where it is posted
    G<uint>(0x06063574) = 0;  // the slave's idle loop (0x06034f08) clears the job pointer after the job
    f_06010d94(0, master_x, y, z);
    G<byte>(0xfffffe11) = byte(G<byte>(0xfffffe11).get() & 0x0f);
    f_0603c000();
    G<uint>(0x0608a52c) = G<uint>(0x0608a52c).get() - 0x30;
}

// 0x06010d94: the master's car of the mission select (`frame` indexes the model frames 0x06089e44): unless 0x060788a0 is
// 10 or more, on a pushed matrix (0x06089edc + 0x30, identity, translated by (x, y, z), turned by 0x06078878) the body
// (lists 0x0606212c / 0x060621d8, polygons 0x060620d8 / 0x06062180 with the frame word), then three parts at the
// offsets 0x06044640.., 0x0604464c.., 0x06044670.. (z negated), each on its own pushed matrix, from the lists
// 0x06062130..0x06062138 / 0x060621dc..0x060621e4 and polygons 0x060620dc..0x060620e4 / 0x06062184..0x0606218c.
void f_06010d94(int frame, undefined4 x, undefined4 y, undefined4 z) {
    if (G<uint>(0x060788a0).get() >= 10) return;
    G<uint>(0x06089edc) = G<uint>(0x06089edc).get() + 0x30;
    f_06026e0c();
    f_06026e2e(x, y, z);
    f_06026ede(G<short>(0x06078878).get());
    wide::car_parts(true);  // (the modern renderer: a car's parts, decided by depth)
    f_06031d8c(Ptr<uint>(G<uint>(0x0606212c)), G<int>(0x060621d8));
    const std::uint32_t frame_word = 0x06089e44 + std::uint32_t(frame) * 2;
    f_06031a28(G<int>(0x060620d8), G<ushort>(frame_word), G<int>(0x06062180));
    static constexpr std::uint32_t kPart[3] = {0x06044640, 0x0604464c, 0x06044670};
    for (int i = 0; i < 3; ++i) {
        f_06026dbc();
        f_06026e2e(G<uint>(kPart[i]), G<uint>(kPart[i] + 4), uint(-G<int>(kPart[i] + 8).get()));
        f_06031d8c(Ptr<uint>(G<uint>(0x06062130 + i * 4)), G<int>(0x060621dc + i * 4));
        f_06031a28(G<int>(0x060620dc + i * 4), G<ushort>(frame_word), G<int>(0x06062184 + i * 4));
        G<uint>(0x06089edc) = G<uint>(0x06089edc).get() - (i == 2 ? 0x60 : 0x30);
    }
    wide::car_parts(false);
}

// 0x06010f04: the slave job of the mission select: 0x0603c000; unless 0x060788a4 is 10 or more, the slave's car as
// 0x06010d94 on the slave's matrix library (0x060270f2 translate by 0x06078850..0x06078858, 0x060271a2 turn, 0x06032158
// lists, 0x06031df4 polygons with the frame 0x06089e44[0x0607884c], 0x06027080 push, the stack 0x0608a52c down 0x30
// after each part); then the done signal to the master (the write to 0x21800000).
void f_06010f04() {
    const std::uint32_t frame = G<uint>(0x0607884c);
    f_0603c000();
    if (G<uint>(0x060788a4).get() < 10) {
        f_060270f2(G<uint>(0x06078850), G<uint>(0x06078854), G<uint>(0x06078858));
        f_060271a2(G<short>(0x06078878).get());
        wide::car_parts(true);
        f_06032158(Ptr<uint>(G<uint>(0x0606212c)), G<int>(0x060621d8));
        const std::uint32_t frame_word = 0x06089e44 + frame * 2;
        f_06031df4(G<int>(0x060620d8), G<ushort>(frame_word), G<int>(0x06062180));
        static constexpr std::uint32_t kPart[3] = {0x06044640, 0x0604464c, 0x06044670};
        for (int i = 0; i < 3; ++i) {
            f_06027080();
            f_060270f2(G<uint>(kPart[i]), G<uint>(kPart[i] + 4), uint(-G<int>(kPart[i] + 8).get()));
            f_06032158(Ptr<uint>(G<uint>(0x06062130 + i * 4)), G<int>(0x060621dc + i * 4));
            f_06031df4(G<int>(0x060620dc + i * 4), G<ushort>(frame_word), G<int>(0x06062184 + i * 4));
            G<uint>(0x0608a52c) = G<uint>(0x0608a52c).get() - 0x30;
        }
        wide::car_parts(false);
    }
    G<ushort>(0x21800000) = 0xffff;
}

// 0x06010994: copies colour data into the VDP1 block (pointer 0x06063f5c, page 0x06059ffc * 8). With the flag 0x06083255
// clear, 0xc0 bytes of the palette the table 0x0605d05c names (by 0x06078868) go to +0x40; otherwise 0x20 bytes of the
// table 0x0605d0ac (by 0x0607eab8) go to the slot (0x060448b5[course] + 0x0607886c) * 0x20. Then 0xc0 bytes of the
// palette the table 0x0605d05c names (by the byte 0x0607ed91) go to +0x100.
void f_06010994() {
    const std::uint32_t base = G<uint>(0x06059ffc) * 8 + G<uint>(0x06063f5c);
    if (G<byte>(0x06083255) == 0) {
        f_0602761e(int(base + 0x40), int(G<uint>(0x0605d05c + G<uint>(0x06078868) * 4)), 0xc0);
    } else {
        const std::uint32_t slot = G<byte>(0x060448b5 + G<uint>(0x0607ead8)) + std::uint32_t(G<ushort>(0x0607886c));
        f_0602761e(int(slot * 0x20 + base), int(G<uint>(0x0605d0ac + G<uint>(0x0607eab8) * 4)), 0x20);
    }
    f_0602761e(int(base + 0x100), int(G<uint>(0x0605d05c + G<byte>(0x0607ed91) * 4)), 0xc0);
}

// 0x06010a5c: 0xc0 bytes of the palette 0x0605d05c[`palette`] to the VDP1 block's page +0x100 (the player's car).
void f_06010a5c(int palette) {
    const std::uint32_t base = G<uint>(0x06059ffc) * 8 + G<uint>(0x06063f5c);
    f_0602761e(int(base + 0x100), int(G<uint>(0x0605d05c + std::uint32_t(palette) * 4)), 0xc0);
}

}  // namespace spe::game
