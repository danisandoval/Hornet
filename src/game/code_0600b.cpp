// 0x0600b000-0x0600bfff.
#include "game/fine.h"
#include "game/functions.h"
#include "game/rate.h"
#include "game/wide.h"

namespace spe::game {

// 0x0600bffc: the frame's drawing pass. The horse's gait 0x06034708 (when 0x06083255 is set), the player's
// course-line display 0x0600d31c / 0x0600d336 (by 0x06078635, unless bit 0x02000000 of the mode word 0x0607ebc4 is
// set), 0x0602e610 in mode 0x00020000 (when 0x0607eae0 is 0); the slave's matrix stack pointer 0x0608a52c moves up
// 0x30 and the current matrix is copied there; the slave's share 0x06078664 is half the object count (0x0607ea98)
// when 0x06059f30 is 0, else the byte 0x0605a1dd. The slave job 0x0600c170 is posted (0x06063574, and the FRT input
// capture write 0x21000000), then the master draws its share (0x060058fa unless bits 0x02800008 of the mode word are
// set, 0x06006868, 0x0600b6a0, 0x0601bdec unless the mode is 0x02000000), waits for the slave's done flag (bit 0x80 of
// 0xfffffe11) and clears the flags. The slave's idle loop 0x06034f08 clears the job pointer when the job returns. The
// load counter 0x0605a1dd grows (up to the object count 0x0607ea98) when the master had to wait, else counts down to 1;
// the job runs where it is posted (decision 0001) and the port counts every field as a wait (below). 0x0603c000 ends it
// and the matrix stack pointer drops 0x30.
void f_0600bffc() {
    fine::DrawScope draw;  // (exact turns in the enhanced picture: game/fine.h)
    if (G<byte>(0x06083255).get() != 0) f_06034708(int(G<uint>(0x0607eb8c).get()));
    if ((G<uint>(0x0607ebc4).get() & 0x02000000) == 0) {
        if (G<byte>(0x06078635).get() == 0) f_0600d31c();
        else f_0600d336();
    }
    if (G<uint>(0x0607ebc4).get() == 0x00020000 && G<uint>(0x0607eae0).get() == 0) f_0602e610();
    const std::uint32_t top = G<uint>(0x0608a52c).get() + 0x30;
    G<uint>(0x0608a52c) = top;
    f_06027630(int(top), int(G<uint>(0x06089edc).get()), 0x30);
    wide::cars_frame();  // (the cars the game left out, drawn by the host: read only, game/wide.h)
    if (G<uint>(0x06059f30).get() == 0) G<ushort>(0x06078664) = ushort(int(G<uint>(0x0607ea98).get()) >> 1);
    else G<ushort>(0x06078664) = G<byte>(0x0605a1dd).get();
    G<uint>(0x06063574) = 0x0600c170;
    G<ushort>(0x21000000) = 0xffff;
    call(0x0600c170);  // the slave job, run where it is posted
    G<uint>(0x06063574) = 0;  // the slave's idle loop (0x06034f08) clears the job pointer after the job
    if ((G<uint>(0x0607ebc4).get() & 0x02800008) == 0) f_060058fa();
    f_06006868();
    f_0600b6a0();
    if (G<uint>(0x0607ebc4).get() != 0x02000000) f_0601bdec();
    // The SH-2 polls bit 0x80 of 0xfffffe11 and notes whether it had to wait. The inline slave has already finished,
    // so the port answers "the master waited" (decision 0001, amended 2026-12-11): the load counter climbs to the
    // object count and the master takes the objects, as the oracle's does in races and at the ending's start. Answering
    // "never waited" left every object to the slave, whose records then ran past its 1000 slots in scene 0x17 (B0003).
    const bool waited = true;
    G<byte>(0xfffffe11) = byte(G<byte>(0xfffffe11).get() & 0x0f);
    if (waited) {
        if (std::int32_t(G<byte>(0x0605a1dd).get()) < G<int>(0x0607ea98).get())
            G<byte>(0x0605a1dd) = byte(G<byte>(0x0605a1dd).get() + 1);
    } else if (G<byte>(0x0605a1dd).get() > 1) {
        G<byte>(0x0605a1dd) = byte(G<byte>(0x0605a1dd).get() - 1);
    }
    f_0603c000();
    G<uint>(0x0608a52c) = G<uint>(0x0608a52c).get() - 0x30;
}

namespace {

// The horse's model tables by course (0x0607ead8): the body / leg models (r13: 0x06063488, 0x060634a4, 0x060634c0)
// and their draw tables (r12: 0x06063434, 0x06063450, 0x0606346c). Other courses leave the registers as they were
// (never: the course is 0..2).
void horse_tables(std::uint32_t& models, std::uint32_t& draws) {
    switch (G<uint>(0x0607ead8).get()) {
    case 0: models = 0x06063488; draws = 0x06063434; break;
    case 1: models = 0x060634a4; draws = 0x06063450; break;
    case 2: models = 0x060634c0; draws = 0x0606346c; break;
    default: break;
    }
}

// The horse's model at the current matrix (the car record `obj`, the gait record `gait`): the body (entry 6 of
// both tables, 0x06063510 / 0x060634f4) at the frame word 0x06089e98, then moved by +0x1b4, turned by +0x1d0 and
// +0x1c8 + 0x06083258, the legs at the gait's step (+0xc: 0x060634f8 / 0x060634dc).
void horse_model(std::uint32_t obj, std::uint32_t gait, std::uint32_t models, std::uint32_t draws) {
    f_06032158(P<uint>(G<uint>(models + 24).get()), G<int>(0x06063510).get());
    f_06031df4(int(G<uint>(draws + 24).get()), G<ushort>(0x06089e98).get(), G<int>(0x060634f4).get());
    f_060270f2(0, G<uint>(obj + 0x1b4).get(), 0);
    f_060271ee(G<int>(obj + 0x1d0).get());
    f_06027158(G<int>(obj + 0x1c8).get() + G<int>(0x06083258).get());
    const std::uint32_t at = G<uint>(gait + 0xc).get() * 4;
    f_06032158(P<uint>(G<uint>(models + at).get()), G<int>(0x060634f8 + at).get());
    f_06031df4(int(G<uint>(draws + at).get()), G<ushort>(0x06089e98).get(), G<int>(0x060634dc + at).get());
}

// 0x0600b4d2 (tail-called by 0x0600b340 when 0x0607867c is set, cars 12 and up): the second horse. Its position
// 0x06078670 / 74 / 78 eases halfway (rounded toward 0) to the car's (+0x10 + 0x8000, +0x14, +0x18 - 0x8000) each
// frame; the matrix is pushed, moved there, turned as the car, scaled by half (0x06027124) and the horse drawn.
void second_horse() {
    const std::uint32_t gait = G<uint>(0x0607eb8c).get();
    const std::uint32_t obj = G<uint>(0x0607e944).get();
    G<uint>(0x0607e940) = obj;
    std::uint32_t models = 0, draws = 0;
    horse_tables(models, draws);
    const auto ease = [](std::uint32_t at, int target) {
        const int d = target - G<int>(at).get();
        G<int>(at) = G<int>(at).get() + ((d + (d < 0 ? 1 : 0)) >> 1);  // cmp/gt, addc, shar
    };
    ease(0x06078670, G<int>(obj + 0x10).get() + 0x8000);
    ease(0x06078674, G<int>(obj + 0x14).get());
    ease(0x06078678, G<int>(obj + 0x18).get() - 0x8000);
    f_06027080();
    f_060270f2(G<uint>(0x06078670).get(), G<uint>(0x06078674).get(), G<uint>(0x06078678).get());
    f_060271a2(G<int>(obj + 0x20).get());
    f_060271ee(G<int>(obj + 0x24).get());
    f_06027158(G<int>(obj + 0x1c).get());
    f_060271a2(G<int>(obj + 0x1d8).get() + G<int>(obj + 0x1cc).get());
    if (G<int>(0x06059f30).get() != 0) {
        f_06027124(0x8000, 0x8000, 0x8000);
        horse_model(obj, gait, models, draws);
    }
    G<uint>(0x0608a52c) = G<uint>(0x0608a52c).get() - 0x30;
}

}  // namespace

// 0x0600b340: the slave's player draw for a horse (0x06083255, Saturn mode's cars 10 and up; 0x0600afb2's twin): the
// matrix pushed, moved to the car (+0x10..+0x18), turned by +0x20, +0x24, +0x1c and +0x1d8 + +0x1cc; with 0x06059f30
// set the horse (horse_model) and its riders (0x0600a76c); the matrix popped; with 0x0607867c the second horse.
void f_0600b340() {
    const std::uint32_t gait = G<uint>(0x0607eb8c).get();
    const std::uint32_t obj = G<uint>(0x0607e944).get();
    G<uint>(0x0607e940) = obj;
    std::uint32_t models = 0, draws = 0;
    horse_tables(models, draws);
    f_06027080();
    f_060270f2(G<uint>(obj + 0x10).get(), G<uint>(obj + 0x14).get(), G<uint>(obj + 0x18).get());
    f_060271a2(G<int>(obj + 0x20).get());
    f_060271ee(G<int>(obj + 0x24).get());
    f_06027158(G<int>(obj + 0x1c).get());
    f_060271a2(G<int>(obj + 0x1d8).get() + G<int>(obj + 0x1cc).get());
    if (G<int>(0x06059f30).get() != 0) {
        horse_model(obj, gait, models, draws);
        f_0600a76c();
    }
    G<uint>(0x0608a52c) = G<uint>(0x0608a52c).get() - 0x30;
    if (G<byte>(0x0607867c).get() != 0) second_horse();
}

// 0x0600b6a0: the master's twin of 0x0600b914, for the objects 1 up to the slave's start 0x06078664 (a word, read
// sign-extended and compared unsigned), on the master's matrix library (0x06026dbc, 0x06026e2e, 0x06026ede,
// 0x06026f2a, 0x06026e94), lists 0x06031d8c / 0x06031a28, the pieces 0x0600aa98 and the master's stack pointer
// 0x06089edc (down 0x30 per object). The SH-2 returns a leftover r0; the caller ignores it.
void f_0600b6a0() {
    if (G<uint>(0x0607eae0).get() != 0) return;
    for (std::uint32_t i = 1; i < std::uint32_t(std::int32_t(G<short>(0x06078664).get())); ++i) {
        const std::uint32_t obj = 0x06078900u + i * 0x268u;
        if ((G<uint>(obj).get() & 0x00e00000) == 0) continue;

        f_06026dbc();
        // (+0x14; at 60 a course-following car stands on the drawn road, D0007 step 14)
        f_06026e2e(G<uint>(obj + 0x10).get(), uint(rate::drawn_height(obj)) + G<uint>(obj + 0x1b4).get(),
                   G<uint>(obj + 0x18).get());
        f_06026ede(0x8000 + rate::drawn_yaw(obj));  // (+0x20; at 60 smooth through corners, D0007 step 12)
        f_06026f2a(-G<int>(obj + 0x24).get());
        f_06026e94(-G<int>(obj + 0x1c).get());
        if (G<int>(obj + 0x1bc).get() + G<int>(obj + 0xb8).get() != 0) {
            f_06026ede(-G<int>(obj + 0x1d8).get() - G<int>(obj + 0x1cc).get());
            f_06026f2a(-G<int>(obj + 0x1d0).get());
            f_06026e94(-G<int>(obj + 0x1c8).get());
        }

        const std::uint32_t kind = G<byte>(0x06047fc4 + i).get();
        const std::uint32_t flag = G<ushort>(0x06089e44 + 2 * kind).get();
        const std::uint8_t flags = G<byte>(obj + 1).get();
        auto shadow = [&]() {
            if (G<int>(obj + 0x1bc).get() < 1) {
                wide::car_parts(false);  // (the shadow is not a solid car part, as Stratos's)
                f_06031d8c(P<uint>(G<uint>(0x06062154).get()), G<int>(0x06062200).get());
                f_06031a28(int(G<uint>(0x06062100).get()), G<ushort>(0x06089e48).get(), G<int>(0x060621a8).get());
                wide::car_parts(true);
            }
        };
        wide::car_begin(false, obj,
                        (flags & 0x60) == 0 && G<int>(0x06063e1c).get() + G<int>(0x06063e20).get() != 8);
        if ((flags & 0x40) == 0 && G<int>(0x06063e1c).get() + G<int>(0x06063e20).get() != 8) {
            if ((flags & 0x20) != 0) {
                f_06031d8c(P<uint>(G<uint>(0x0606215c).get()), G<int>(0x06062208).get());
                f_06031a28(int(G<uint>(0x06062108).get()), std::uint16_t(flag), G<int>(0x060621b0).get());
            } else if ((flags & 0x80) != 0) {
                shadow();
                f_0600aa98(int(obj), 1);
                f_06031d8c(P<uint>(G<uint>(0x06062144).get()), G<int>(0x060621f0).get());
                f_06031a28(int(G<uint>(0x060620f0).get()), std::uint16_t(flag), G<int>(0x06062198).get());
            }
        } else {
            shadow();
            f_06031d8c(P<uint>(G<uint>(0x06062158).get()), G<int>(0x06062204).get());
            f_06031a28(int(G<uint>(0x06062104).get()), std::uint16_t(flag), G<int>(0x060621ac).get());
        }
        wide::car_end();
        G<uint>(0x06089edc) = G<uint>(0x06089edc).get() - 0x30;
    }
}

// 0x0600b914: the object draws of the slave's share (unless 0x0607eae0 is set): for each object i from 0x06078664 up to
// the count 0x0607ea98 whose first word has flag 0x00e00000 (the object at 0x06078900 + 0x268 * i): the matrix is pushed
// and posed by the object (position +0x10, +0x14 + +0x1b4, +0x18; angles 0x8000 + +0x20, -(+0x24), -(+0x1c), and, when
// +0x1bc + +0xb8 is not 0, -(+0x1cc) - (+0x1d8), -(+0x1d0), -(+0x1c8)), its parts are listed by the flags of byte +1 (the
// part list of 0x0600ac44 for 0x80 with the flag, the vertex and polygon lists of the table entries 0x06062100-0x0606215c)
// with the flag index 0x06047fc4[i], and the stack pops by 0x30. The SH-2 returns the last list's r0 here; the caller
// ignores it.
void f_0600b914() {
    if (G<uint>(0x0607eae0).get() != 0) return;
    // The start is the word 0x06078664 (mov.w at 0x0600b93e: sign-extended), compared unsigned with the count.
    for (std::uint32_t i = std::uint32_t(std::int32_t(G<short>(0x06078664).get())); i < G<uint>(0x0607ea98).get(); ++i) {
        const std::uint32_t obj = 0x06078900u + i * 0x268u;
        if ((G<uint>(obj).get() & 0x00e00000) == 0) continue;

        f_06027080();
        // (+0x14; at 60 a course-following car stands on the drawn road, D0007 step 14)
        f_060270f2(G<uint>(obj + 0x10).get(), uint(rate::drawn_height(obj)) + G<uint>(obj + 0x1b4).get(),
                   G<uint>(obj + 0x18).get());
        f_060271a2(0x8000 + rate::drawn_yaw(obj));  // (+0x20; at 60 smooth through corners, D0007 step 12)
        f_060271ee(-G<int>(obj + 0x24).get());
        f_06027158(-G<int>(obj + 0x1c).get());
        if (G<int>(obj + 0x1bc).get() + G<int>(obj + 0xb8).get() != 0) {
            f_060271a2(-G<int>(obj + 0x1cc).get() - G<int>(obj + 0x1d8).get());
            f_060271ee(-G<int>(obj + 0x1d0).get());
            f_06027158(-G<int>(obj + 0x1c8).get());
        }

        const std::uint32_t kind = G<byte>(0x06047fc4 + i).get();
        const std::uint32_t flag = G<ushort>(0x06089e44 + 2 * kind).get();
        const std::uint8_t flags = G<byte>(obj + 1).get();
        // (read-only: best level of detail, game/wide.h; the near model is the 0x80 branch)
        wide::car_begin(true, obj,
                        (flags & 0x60) == 0 && G<int>(0x06063e1c).get() + G<int>(0x06063e20).get() != 8);
        if ((flags & 0x40) == 0 && G<int>(0x06063e1c).get() + G<int>(0x06063e20).get() != 8) {
            if ((flags & 0x20) == 0) {
                if ((flags & 0x80) != 0) {
                    if (G<int>(obj + 0x1bc).get() < 1) {
                        wide::car_parts(false);  // (the shadow)
                        f_06032158(P<uint>(G<uint>(0x06062154).get()), G<int>(0x06062200).get());
                        f_06031df4(int(G<uint>(0x06062100).get()), G<ushort>(0x06089e48).get(),
                                   G<int>(0x060621a8).get());
                        wide::car_parts(true);
                    }
                    f_0600ac44(int(obj), 1);
                    f_06032158(P<uint>(G<uint>(0x06062144).get()), G<int>(0x060621f0).get());
                    f_06031df4(int(G<uint>(0x060620f0).get()), std::uint16_t(flag), G<int>(0x06062198).get());
                }
            } else {
                f_06032158(P<uint>(G<uint>(0x0606215c).get()), G<int>(0x06062208).get());
                f_06031df4(int(G<uint>(0x06062108).get()), std::uint16_t(flag), G<int>(0x060621b0).get());
            }
        } else {
            if (G<int>(obj + 0x1bc).get() < 1) {
                wide::car_parts(false);  // (the shadow)
                f_06032158(P<uint>(G<uint>(0x06062154).get()), G<int>(0x06062200).get());
                f_06031df4(int(G<uint>(0x06062100).get()), G<ushort>(0x06089e48).get(), G<int>(0x060621a8).get());
                wide::car_parts(true);
            }
            f_06032158(P<uint>(G<uint>(0x06062158).get()), G<int>(0x06062204).get());
            f_06031df4(int(G<uint>(0x06062104).get()), std::uint16_t(flag), G<int>(0x060621ac).get());
        }
        wide::car_end();
        G<uint>(0x0608a52c) = G<uint>(0x0608a52c).get() - 0x30;
    }
}

namespace {

// 0x0600bb94's crash zoom by the spin counter +0x1bc: 41..48 pulls the distance 0x06063e24 in by 0x2c00, 9..16 out
// by 0x2c00; at 7 or 8 the crash camera starts (0x06063e1c = 2, 0x06059f30 = 1, screen 8 off by 0x06038bd4, distance
// 0x58000, 0x06063e34 = 0xf300, height 0x06063e28 = 0x6e0000, 0x06063e2c = 0x100000, 0x06063e30 = 0).
void crash_zoom(std::uint32_t obj) {
    const int spin = G<int>(obj + 0x1bc);
    if (spin > 48) return;
    if (spin > 40) {
        G<int>(0x06063e24) = G<int>(0x06063e24).get() - rate::third(0x2c00);  // (thirds at 60, D0007)
    } else if (spin > 16) {
    } else if (spin > 8) {
        G<int>(0x06063e24) = G<int>(0x06063e24).get() + rate::third(0x2c00);
    } else if (spin == 8 || spin == 7) {
        G<uint>(0x06063e1c) = 2;
        G<uint>(0x06059f30) = 1;
        f_06038bd4(8, 0);
        G<uint>(0x06063e24) = 0x58000;
        G<uint>(0x06063e34) = 0xf300;
        G<uint>(0x06063e28) = 0x6e0000;
        G<uint>(0x06063e2c) = 0x100000;
        G<uint>(0x06063e30) = 0;
    }
}

}  // namespace

// 0x0600bb94: the chase camera of the player (0x0607e944) by the view mode 0x06078654: 1 (without 0x0605a1c4) the
// yaw 0x06063ef0 follows +0x20 + +0x1d8 while 0x06063e20 <= 1, and the view buttons (0x0600c3a8); 4 the crash zoom
// (0x06063e20 = 2 when not spinning) with the yaw +0x20 - +0x244 and +0x244 easing to 0x8000 by 1/16; 6
// 0x06063e20 = 3; 7 the crash zoom and the view buttons. Then the scroll screen 4's offset (by the yaw, mirrored with
// 0x06078663) and the camera position 0x06063ef8.. = the car's +0x10/+0x14/+0x18 behind it by the yaw (0x06027358),
// with the replay offsets 0x06082a70 / 0x06082a78 when 0x06082a30 is set; otherwise also the shake (0x060064f2, or
// 0x06063f04 / 0x06063f08 = 0x6666 spinning), screen 8's offset by the pitch +0x1c and the road table 0x0605bdcc,
// 0x06020e74, 0x0600bf70, the lean 0x06078668 = -(sin(yaw - +0x20) >> 7) and the roll 0x06063ef4 averaged with +0x24
// times it.
void f_0600bb94() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    SatStack frame;
    const Ptr<int> sc = frame.alloc<int>(2);
    switch (G<byte>(0x06078654).get()) {
    case 1:
        if (G<uint>(0x0605a1c4).get() == 0) {
            if (G<uint>(0x06063e20).get() <= 1)
                G<int>(0x06063ef0) = G<int>(obj + 0x20).get() + G<int>(obj + 0x1d8).get();
            f_0600c3a8(G<ushort>(0x06063d9a));
        }
        break;
    case 4:
        if (G<int>(obj + 0x1bc).get() == 0)
            G<uint>(0x06063e20) = 2;
        else
            crash_zoom(obj);
        G<int>(0x06063ef0) = G<int>(obj + 0x20).get() - G<int>(obj + 0x244).get();
        if (rate::thirds())  // (the sixteenth easing by its cube root at 60, D0007)
            G<int>(obj + 0x244) = G<int>(obj + 0x244).get() + rate::ease(0x1000, 0x8000 - G<int>(obj + 0x244).get());
        else
            G<int>(obj + 0x244) = G<int>(obj + 0x244).get() + ((0x8000 - G<int>(obj + 0x244).get()) >> 4);
        break;
    case 6:
        G<uint>(0x06063e20) = 3;
        break;
    case 7:
        crash_zoom(obj);
        f_0600c3a8(G<ushort>(0x06063d9a));
        break;
    default:
        break;
    }
    const int yaw = G<int>(0x06063ef0);
    const int scroll = G<byte>(0x06078663).get() != 0 ? int(std::uint32_t(yaw) << 10) + 0x01a00000
                                                       : -int(std::uint32_t(yaw) << 10) - 0x00600000;
    if (G<uint>(0x06082a30).get() != 0) {
        f_0603850c(4);
        f_0603853c(uint(scroll), G<uint>(0x06063e28), 0);
        f_06038520();
        f_06027358(yaw, Ptr<undefined4>(sc.addr), Ptr<undefined4>(sc.addr + 4));
        G<int>(0x06063ef8) = G<int>(obj + 0x10).get() - sc[0].get() + G<int>(0x06082a70).get();
        G<int>(0x06063efc) = G<int>(obj + 0x14).get() + G<int>(0x06063e30).get();
        G<int>(0x06063f00) = G<int>(obj + 0x18).get() + sc[1].get() + G<int>(0x06082a78).get();
        return;
    }
    if (G<int>(obj + 0x1bc).get() == 0) {
        f_060064f2();
    } else {
        G<uint>(0x06063f04) = 0x6666;
        G<uint>(0x06063f08) = 0x6666;
    }
    f_0603850c(4);
    f_0603853c(uint(scroll), G<uint>(0x06063e28), 0);
    f_06038520();
    int pitch = int(G<uint>(obj + 0x1c).get() << 8);
    if (pitch < 0) pitch = int(std::uint32_t(pitch) << 1);
    f_0603850c(8);
    const std::uint32_t road = G<uint>(0x0605bdcc + (G<ushort>(0x06063f46).get() & 0xc) * 4);
    f_0603853c(0, (road << 9) + G<uint>(0x06063e2c).get() + std::uint32_t(pitch), 0);
    f_06038520();
    f_06020e74();
    f_06027358(G<int>(0x06063ef0), Ptr<undefined4>(sc.addr), Ptr<undefined4>(sc.addr + 4));
    G<int>(0x06063ef8) = G<int>(obj + 0x10).get() - sc[0].get();
    G<int>(0x06063efc) = G<int>(obj + 0x14).get() + G<int>(0x06063e30).get();
    G<int>(0x06063f00) = G<int>(obj + 0x18).get() + sc[1].get();
    f_0600bf70();
    const int s = f_06027344(G<int>(0x06063ef0).get() - G<int>(obj + 0x20).get());
    G<int>(0x06078668) = -(s >> 7);
    const int roll = int(f_06027552(G<int>(obj + 0x24).get(), s)), old_roll = G<int>(0x06063ef4);
    G<int>(0x06063ef4) = rate::thirds() ? old_roll + rate::ease(0x8000, roll - old_roll) : (roll + old_roll) >> 1;
}

// 0x0600bf70: the camera pitch 0x06063eec: the car's pitch +0x1c (low halfword) * 900 / 1024 plus the view's angle
// 0x06063e34, as a halfword; eased in (old * 800 + new * 0xe0) / 1024 once the view 0x06063e1c reached 0x06063e20.
void f_0600bf70() {
    const std::int16_t target = std::int16_t((int(std::int16_t(G<uint>(G<uint>(0x0607e944).get() + 0x1c).get())) * 900 >> 10) +
                                             int(std::int16_t(G<uint>(0x06063e34).get())));
    if (G<uint>(0x06063e1c).get() == G<uint>(0x06063e20).get() && rate::thirds()) {
        // (At 60, D0007: the 0xe0 / 1024 easing by its cube root.)
        const int old = std::int16_t(G<uint>(0x06063eec).get());
        G<int>(0x06063eec) = old + rate::ease(0x3800, int(target) - old);
    } else if (G<uint>(0x06063e1c).get() == G<uint>(0x06063e20).get())
        G<int>(0x06063eec) = (int(std::int16_t(G<uint>(0x06063eec).get())) * 800 + int(target) * 0xe0) >> 10;
    else
        G<int>(0x06063eec) = target;
}

}  // namespace spe::game
