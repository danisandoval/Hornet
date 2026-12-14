// 0x0600A000-0x0600AFFF.
#include "game/functions.h"
#include "game/rate.h"
#include "game/wide.h"

namespace spe::game {

// 0x0600a026: boot set-up: 0x0602853e with 0, 4, 8 and 12, 0x06028560, then 0x06014884 with 0 for the scroll
// screens 4, 8, 0x10 and 0x20.
void f_0600a026() {
    f_0602853e(0);
    f_0602853e(4);
    f_0602853e(8);
    f_0602853e(0xc);
    f_06028560();
    f_06014884(4, 0, 0);
    f_06014884(8, 0, 0);
    f_06014884(0x10, 0, 0);
    f_06014884(0x20, 0, 0);
}

// 0x0600a084: the race's red flash: screen 0x10's colour offset (0x06014884) by the player's hit counter +0xbc
// (counter * 0x8000, negated with bit 0 of 0x0607ebc8), off once the counter is below 2.
void f_0600a084() {
    const int hits = G<int>(G<uint>(0x0607e944).get() + 0xbc);
    if (hits < 2) {
        f_06014884(0x10, 0, 0);
        return;
    }
    int level = int(std::uint32_t(hits) << 15);
    if ((G<uint>(0x0607ebc8).get() & 1) != 0) level = -level;
    f_06014884(0x10, level, 0);
}

// 0x0600a0c0: the selection screens' VDP1 reset: colour offset of screen 0x100 to 0, a frame waited, the VDP1 command
// table (0x06039250, pointer at 0x06063f5c) and a 0x160 x 0xe0 area (0x060393fc), the command count 0x0605a008 to 0
// and an end command (0x8000) at the table's start, then another frame.
void f_0600a0c0() {
    f_06038bd4(0x100, 0);
    f_06026ce0();
    G<uint>(0x06059f44) = 0;
    f_06039250(Ptr<int>(0x06063f5c));
    f_060393fc(0, 0, 0, 0x15f, 0xdf);
    G<uint>(0x0605a008) = 0;
    G<ushort>(G<uint>(0x06063f5c).get()) = 0x8000;
    f_06026ce0();
    G<uint>(0x06059f44) = 0;
}

// 0x0600a140: clears both VDP1 frame buffers: the first command word of VDP1 VRAM (0x25c00000) set to 0x80000000 (end
// of list), then twice: 0x40000 bytes from 0x25c80000 cleared, the draw-request word 0x0605a00c cleared, the frame
// wait (0x06026ce0) and 0x06059f44 cleared.
void f_0600a140() {
    G<uint>(0x25c00000) = 0x80000000;
    for (int pass = 0; pass < 2; ++pass) {
        for (std::uint32_t a = 0x25c80000; a < 0x25c80000 + 0x40000; a += 4) G<uint>(a) = 0;
        G<uint>(0x0605a00c) = 0;
        f_06026ce0();
        G<uint>(0x06059f44) = 0;
    }
}

// 0x0600a1b8: keeps the race's choices for the next one: with a ghost (0x06078635), or outside a replay
// (0x0607ed8c) with the difficulty 0x0605ad00 at 0, the bytes 0x0607ed90-92 take the low bytes of 0x06063f44 (a word),
// 0x06078868 and 0x0607eab8. Returns r0 as the SH-2 leaves it.
uint f_0600a1b8() {
    if (G<byte>(0x06078635).get() == 0) {
        const uint replay = G<ushort>(0x0607ed8c).get();
        if (replay != 0) return replay;
        const uint difficulty = G<uint>(0x0605ad00).get();
        if (difficulty != 0) return difficulty;
    }
    G<byte>(0x0607ed90) = byte(G<ushort>(0x06063f44).get());
    G<byte>(0x0607ed91) = byte(G<uint>(0x06078868).get());
    const byte course = byte(G<uint>(0x0607eab8).get());
    G<byte>(0x0607ed92) = course;
    return course;
}

// 0x0600a1f6: the demo's music cues from the frame counter 0x0607ebcc: 0x0605a016 is set to 3 at the counter values
// 0xc4 (course 0), 0x287 (course 1) or 0x1ae (course 2), and to 4 at 0xa8, 0x271 or 400.
void f_0600a1f6() {
    const int counter = G<int>(0x0607ebcc).get();
    const std::uint32_t course = G<uint>(0x0607ead8);
    if (course == 0) {
        if (counter == 0xc4) G<ushort>(0x0605a016) = 3;
        else if (counter == 0xa8) G<ushort>(0x0605a016) = 4;
    } else if (course == 1) {
        if (counter == 0x287) G<ushort>(0x0605a016) = 3;
        else if (counter == 0x271) G<ushort>(0x0605a016) = 4;
    } else if (counter == 0x1ae) {
        G<ushort>(0x0605a016) = 3;
    } else if (counter == 400) {
        G<ushort>(0x0605a016) = 4;
    }
}

// 0x0600a294: the ending's music cues from the counter 0x0607ebcc: course 1: 0x0605a016 = 3 at 0x371, 4 at 0x352;
// course 2: 3 at 0x3ab, 4 at 0x398, 3 at 0x36d, 4 at 0x336, 3 at 0x21a, 4 at 0x1b4. Returns the course (r0 is the
// course word loaded last: 1 on course 1).
int f_0600a294() {
    const int course = G<int>(0x0607ead8);
    const int t = G<int>(0x0607ebcc);
    if (course == 1) {
        if (t == 0x371) G<ushort>(0x0605a016) = 3;
        else if (t == 0x352) G<ushort>(0x0605a016) = 4;
        return 1;
    }
    if (course == 2) {
        if (t == 0x3ab) G<ushort>(0x0605a016) = 3;
        else if (t == 0x398) G<ushort>(0x0605a016) = 4;
        else if (t == 0x36d) G<ushort>(0x0605a016) = 3;
        else if (t == 0x336) G<ushort>(0x0605a016) = 4;
        else if (t == 0x21a) G<ushort>(0x0605a016) = 3;
        else if (t == 0x1b4) G<ushort>(0x0605a016) = 4;
    }
    return course;
}

// 0x0600a33c: the race view's sprite page 0x0605a016 by the camera view 0x06063e1c: 5, 6, 7, 8 for views 0-3.
void f_0600a33c() {
    switch (G<uint>(0x06063e1c).get()) {
    case 0: G<ushort>(0x0605a016) = 5; break;
    case 1: G<ushort>(0x0605a016) = 6; break;
    case 2: G<ushort>(0x0605a016) = 7; break;
    case 3: G<ushort>(0x0605a016) = 8; break;
    default: break;
    }
}

// 0x0600a392: the main loop's check before each scene. CD status 6 (tray open) goes to the BIOS (slot 0x26c); while
// 0x0607864a is 0 the CD's current status is read and its byte 6, when below 100, kept at 0x06078649; state 1 with
// CD status 1 calls 0x06012b58 and moves to state 2. A+B+C+Start (pad words 0x06063d98/0x06063d9a) resets: to the
// BIOS below scene 6, otherwise back to scene 0.
void f_0600a392() {
    const uint cd = f_06018eac() & 0xf;
    if (cd == 6) call(G<uint>(0x0600026c));
    const char state = G<char>(0x0607864a);
    if (state == 0) {
        SatStack frame;
        Ptr<byte> status = frame.alloc<byte>(12);
        f_060349c4(status);
        const byte b = status[6];
        if (b < 100) G<byte>(0x06078649) = b;
    } else if (state == 1 && cd == 1) {
        f_06012b58();
        G<char>(0x0607864a) = 2;
    }
    if ((G<ushort>(0x06063d9a).get() & 0x800) != 0 && (G<ushort>(0x06063d98).get() & 0x700) == 0x700) {
        f_06009ffc();
        if (G<uint>(0x0605ad10).get() < 6) {
            call(G<uint>(0x0600026c));
        } else {
            f_0600a1b8();
            if (G<uint>(0x0605ad10).get() == 0x17) f_06020bce();
            G<uint>(0x0605ad10) = 0;
        }
    }
}

// 0x0600a4ca: a course object's model, frame `frame`, on the current matrix: the polygons (0x06031d8c) from the
// course's pointer table (0x06063488, 0x060634a4, 0x060634c0 for courses 0-2) with the count at 0x060634f8, then the
// faces (0x06031a28) from 0x06063434, 0x06063450, 0x0606346c with the texture entry 0x06089e98 and the count at
// 0x060634dc. Other courses draw nothing. The SH-2's r0 is not used by its callers.
int f_0600a4ca(int frame) {
    const std::uint32_t course = G<uint>(0x0607ead8);
    std::uint32_t polys, faces;
    switch (course) {
    case 0: polys = 0x06063488; faces = 0x06063434; break;
    case 1: polys = 0x060634a4; faces = 0x06063450; break;
    case 2: polys = 0x060634c0; faces = 0x0606346c; break;
    default: return 0;
    }
    const std::uint32_t at = std::uint32_t(frame) * 4;
    f_06031d8c(Ptr<uint>(G<uint>(polys + at).get()), G<int>(0x060634f8 + at).get());
    f_06031a28(G<int>(faces + at).get(), G<ushort>(0x06089e98).get(), G<int>(0x060634dc + at).get());
    return 0;
}

// 0x0600a474: the pit crew's model part `part`: polygons from 0x06062874 (count 0x060628c8), faces from 0x06062820
// (count 0x0606291c) with the texture entry 0x06089e9e (a signed halfword).
void f_0600a474(int part) {
    const std::uint32_t at = std::uint32_t(part) * 4;
    f_06031d8c(Ptr<uint>(G<uint>(0x06062874 + at).get()), G<int>(0x060628c8 + at).get());
    f_06031a28(G<int>(0x06062820 + at).get(), ushort(G<short>(0x06089e9e).get()), G<int>(0x0606291c + at).get());
}

// 0x0600a4aa: the pit crew's wheel (tyre) model: polygons *0x06062130 (count *0x060621dc), faces *0x060620dc (count
// *0x06062184) with the texture entry 0x06089e44.
void f_0600a4aa() {
    f_06031d8c(Ptr<uint>(G<uint>(0x06062130).get()), G<int>(0x060621dc).get());
    f_06031a28(G<int>(0x060620dc).get(), ushort(G<short>(0x06089e44).get()), G<int>(0x06062184).get());
}

// 0x0600a5b2: the other course-object model, frame `frame`: polygons from 0x06063520 (count 0x06063538), faces from
// 0x06063514 (count 0x0606352c) with the texture entry 0x06089e98.
void f_0600a5b2(int frame) {
    const std::uint32_t at = std::uint32_t(frame) * 4;
    f_06031d8c(Ptr<uint>(G<uint>(0x06063520 + at).get()), G<int>(0x06063538 + at).get());
    f_06031a28(G<int>(0x06063514 + at).get(), G<ushort>(0x06089e98).get(), G<int>(0x0606352c + at).get());
}

// 0x0600a76c: the horse's two legs pairs (the gait record 0x0607eb8c: flag +1 and frame +0 for the front, +4 and +3
// for the back): each set flag draws, in a pushed matrix moved to the front point (0x06044640 + (-0x8000, -0x3333,
// -0xf0a3)) or the back one (0x06044670 x, y - 0x3333, -z - 0x24ccc) and scaled by half, the model entry 14 + frame
// (signed byte) of 0x0606212c / 0x060621d8 and 0x060620d8 / 0x06062180 at the frame word 0x06089e9c.
void f_0600a76c() {
    const std::uint32_t gait = G<uint>(0x0607eb8c).get();
    const auto part = [](std::uint32_t frame) {
        const std::uint32_t at = (frame + 14) * 4;
        f_06027124(0x8000, 0x8000, 0x8000);
        f_06032158(P<uint>(G<uint>(0x0606212c + at).get()), G<int>(0x060621d8 + at).get());
        f_06031df4(int(G<uint>(0x060620d8 + at).get()), G<ushort>(0x06089e9c).get(), G<int>(0x06062180 + at).get());
        G<uint>(0x0608a52c) = G<uint>(0x0608a52c).get() - 0x30;
    };
    if (G<sbyte>(gait + 1).get() != 0) {
        f_06027080();
        f_060270f2(G<uint>(0x06044640).get() - 0x8000, G<uint>(0x06044644).get() - 0x3333,
                   G<uint>(0x06044648).get() - 0xf0a3);
        part(std::uint32_t(std::int32_t(G<sbyte>(gait).get())));
    }
    if (G<sbyte>(gait + 4).get() != 0) {
        f_06027080();
        f_060270f2(G<uint>(0x06044670).get(), G<uint>(0x06044674).get() - 0x3333,
                   std::uint32_t(-G<int>(0x06044678).get() - 0x24ccc));
        part(std::uint32_t(std::int32_t(G<sbyte>(gait + 3).get())));
    }
}

// 0x0600a8bc: the road-scroll phase 0x06063f46 (halfword, 0..15) of the current car (0x0607e940): 0 when stopped
// (+0xc), else it steps by 1, 2 or 4 for speeds +8 below 100, below 200, above.
void f_0600a8bc() {
    const std::uint32_t obj = G<uint>(0x0607e940);
    if (G<uint>(obj + 0xc).get() == 0) {
        G<ushort>(0x06063f46) = 0;
        return;
    }
    const int speed = G<int>(obj + 8);
    const int step = speed < 100 ? 1 : speed < 200 ? 2 : 4;
    G<ushort>(0x06063f46) = ushort((G<ushort>(0x06063f46).get() + step) & 0xf);
}

// 0x0600a914: the car-to-car contacts (unless 0x0607eae0 is set): for every object i in 1..count-2 that has flag
// 0x00e00000 (of its first word) and each later object j whose section +0x1ec is within 20 and whose distance measure
// (|dx| + |dz|, the smaller of the two quartered, by +0x10 / +0x18) is under 0x4b333 while j's +0x1b4 is below
// 0x10000, 0x060316c4(i, j, distance). Then the same against object 0 (the player) for each object 1..count-1:
// 0x06030fc0(object 0, i, distance). The current object 0x0607e940 is i in the first part, object 0 in the second.
void f_0600a914() {
    if (G<uint>(0x0607eae0).get() != 0) return;
    // At 60 (D0007 step 9) the contacts run every sub-step, as the cars move: the pushes (the overlap, geometric) at
    // every sub-step that finds one; the speed shares and hits once a tick per pair (rate::pay_once_pair).
    const std::uint32_t count = G<uint>(0x0607ea98).get();
    auto distance = [](std::uint32_t p, std::uint32_t q) {
        int dx = G<int>(q + 0x10).get() - G<int>(p + 0x10).get();
        int dz = G<int>(q + 0x18).get() - G<int>(p + 0x18).get();
        if (dx < 0) dx = -dx;
        if (dz < 0) dz = -dz;
        if (dx > dz) dz >>= 2;
        else dx >>= 2;
        return dx + dz;
    };
    for (std::uint32_t i = 1; i < count - 1; ++i) {
        const std::uint32_t oi = 0x06078900 + i * 0x268;
        G<uint>(0x0607e940) = oi;
        if ((G<uint>(oi).get() & 0x00e00000) == 0) continue;
        for (std::uint32_t j = i + 1; j < count; ++j) {
            const std::uint32_t oj = 0x06078900 + j * 0x268;
            const int d = G<int>(oi + 0x1ec).get() - G<int>(oj + 0x1ec).get();
            if (d > 20 || d < -20) continue;
            const int dist = distance(oi, oj);
            if (dist >= 0x4b333) continue;
            if (G<int>(oj + 0x1b4).get() >= 0x10000) continue;
            f_060316c4(Ptr<uint>(oi), Ptr<uint>(oj), dist);
        }
    }
    const std::uint32_t o0 = 0x06078900;
    G<uint>(0x0607e940) = o0;
    for (std::uint32_t i = 1; i < count; ++i) {
        const std::uint32_t oi = 0x06078900 + i * 0x268;
        if ((G<uint>(oi).get() & 0x00e00000) == 0) continue;
        const int d = G<int>(o0 + 0x1ec).get() - G<int>(oi + 0x1ec).get();
        if (d > 20 || d < -20) continue;
        const int dist = distance(oi, o0);
        if (dist >= 0x4b333) continue;
        if (G<int>(oi + 0x1b4).get() >= 0x10000) continue;
        f_06030fc0(Ptr<uint>(o0), Ptr<uint>(oi), dist);
    }
}

// 0x0600afb2: the matrix work for the car in view (0x0607e940, a copy of the record at 0x0607e944): the stack is pushed,
// the car's position (+0x10..+0x18) is written to the matrix, and it is rotated by its angles (x: 0x8000 + +0x20,
// y: +0x1d8 + +0x1cc, z: -(+0x24)) and by its heading (0x06078668 - +0x1c plus the table 0x0605bdcc entry, or the reverse
// with bit 0x00800008 of the mode word 0x0607ebc4). With 0x06059f30 set, the car's part models are placed (matrices
// from +0x1b4, +0x1d0 and +0x1c8, the 0x06032158 and 0x06031df4 draws of the entry for byte 1 of the record). Last, the
// matrix stack pops and 0x0601c3e4 runs when the mode word has bit 0x20020000.
void f_0600afb2() {
    const std::uint32_t obj = G<uint>(0x0607e944).get();
    G<uint>(0x0607e940) = obj;
    f_06027080();
    // (+0x14; at 60 a course-following car stands on the drawn road, D0007 step 14)
    f_060270f2(G<uint>(obj + 0x10).get(), uint(rate::drawn_height(obj)), G<uint>(obj + 0x18).get());
    f_060271a2(0x8000 + rate::drawn_yaw(obj));  // (+0x20; at 60 smooth through corners, D0007 step 12)
    f_060271ee(-G<int>(obj + 0x24).get());
    const int table = G<int>(0x0605bdcc + 4u * G<ushort>(0x06063f46).get()).get();
    int heading;
    if ((G<uint>(0x0607ebc4).get() & 0x00800008u) == 0) heading = (G<int>(0x06078668).get() - G<int>(obj + 0x1c).get()) + table;
    else heading = table - G<int>(obj + 0x1c).get();
    f_06027158(heading);
    f_060271a2(G<int>(obj + 0x1d8).get() + G<int>(obj + 0x1cc).get());
    if (G<int>(0x06059f30).get() != 0) {
        f_06032158(P<uint>(G<uint>(0x0606213c).get()), G<int>(0x060621e8).get());
        f_06031df4(int(G<uint>(0x060620e8).get()), G<ushort>(0x06089e44).get(), G<int>(0x06062190).get());
        f_060270f2(0, G<uint>(obj + 0x1b4).get(), 0);
        f_060271ee(G<int>(obj + 0x1d0).get());
        f_06027158(G<int>(obj + 0x1c8).get());
        if ((G<byte>(0x06082a25).get() & 2) == 0) f_0600ac44(int(obj), 0);
        std::uint32_t idx = 0;
        int angle = G<int>(0x06083258).get();
        if ((G<byte>(obj + 1).get() & 1) != 0) {
            idx = 13;
            angle = G<sbyte>(0x06044740 + G<ushort>(0x06063f46).get()).get() + G<int>(0x06083258).get();
        }
        f_06027158(angle);
        f_06032158(P<uint>(G<uint>(0x0606212c + 4 * idx).get()), G<int>(0x060621d8 + 4 * idx).get());
        f_06031df4(int(G<uint>(0x060620d8 + 4 * idx).get()), G<ushort>(0x06089e44).get(),
                   G<int>(0x06062180 + 4 * idx).get());
    }
    if ((G<uint>(0x0607ebc4).get() & 0x20020000u) != 0) f_0601c3e4();
    G<uint>(0x0608a52c) = G<uint>(0x0608a52c).get() - 0x30;
}

namespace {

// One piece of 0x0600ac44 after its matrix is posed: the vertex block of table entry `kind` (0x0606212c, count 0x060621d8)
// is transformed, then its polygons are listed (0x060620d8 and 0x06062180 of `kind`, flag 0x06089e44 + 2 * `part`), and
// the matrix stack pops by 0x30.
void list_piece(std::uint32_t kind, std::uint32_t part) {
    // (The enhanced picture: a piece holding wheels is drawn round by the host, wide.h piece_begin.)
    wide::piece_begin(true, kind, std::uint8_t(G<ushort>(0x06089e44 + 2 * part).get()));
    f_06032158(P<uint>(G<uint>(0x0606212c + 4 * kind).get()), G<int>(0x060621d8 + 4 * kind).get());
    f_06031df4(int(G<uint>(0x060620d8 + 4 * kind).get()), G<ushort>(0x06089e44 + 2 * part).get(),
               G<int>(0x06062180 + 4 * kind).get());
    wide::piece_end();
    G<uint>(0x0608a52c) = G<uint>(0x0608a52c).get() - 0x30;
}

// The master's list_piece (0x0600aa98): 0x06031d8c / 0x06031a28 and the master's matrix stack pointer 0x06089edc.
void list_piece_master(std::uint32_t kind, std::uint32_t part) {
    wide::piece_begin(false, kind, std::uint8_t(G<ushort>(0x06089e44 + 2 * part).get()));
    f_06031d8c(P<uint>(G<uint>(0x0606212c + 4 * kind).get()), G<int>(0x060621d8 + 4 * kind).get());
    f_06031a28(int(G<uint>(0x060620d8 + 4 * kind).get()), G<ushort>(0x06089e44 + 2 * part).get(),
               G<int>(0x06062180 + 4 * kind).get());
    wide::piece_end();
    G<uint>(0x06089edc) = G<uint>(0x06089edc).get() - 0x30;
}

}  // namespace

// 0x0600aa98 (r4 = the object, r5 = the part index): the master's twin of 0x0600ac44, on the master's matrix library
// (0x06026dbc push, 0x06026e2e translate, 0x06026ede / 0x06026e94 turns).
void f_0600aa98(int param_1, int param_2) {
    const std::uint32_t t = 0x0605a1d5u + 4u * std::uint32_t(param_2);
    const std::uint32_t part = G<byte>(t + 3).get();
    const std::int32_t iVar3 = G<int>(param_1 + 0x48).get();
    const std::int32_t iVar4 = std::int32_t(std::uint32_t(G<int>(param_1 + 0x40).get()) << 1);

    f_06026dbc();
    f_06026e2e(G<uint>(0x06044640).get(), G<uint>(0x06044644).get(), 0u - G<uint>(0x06044648).get());
    f_06026ede(iVar4);
    f_06026e94(-iVar3);
    list_piece_master(G<byte>(t).get(), part);

    f_06026dbc();
    f_06026e2e(G<uint>(0x0604464c).get(), G<uint>(0x06044650).get(), 0u - G<uint>(0x06044654).get());
    f_06026ede(iVar4);
    f_06026e94(-iVar3);
    list_piece_master(G<byte>(t + 1).get(), part);

    const std::int32_t iVar3c = G<int>(param_1 + 0x50).get();
    f_06026dbc();
    f_06026e2e(G<uint>(0x06044670).get(), G<uint>(0x06044674).get(), 0u - G<uint>(0x06044678).get());
    f_06026e94(-iVar3c);
    list_piece_master(G<byte>(t + 2).get(), part);
}

// 0x0600ac44 (r4 = the object, r5 = the part index into the 4-byte table at 0x0605a1d5): three pieces of one object.
// Each is a pushed matrix posed by the object's values (0x060270f2 with the 0x06044640, 0x0604464c and 0x06044670 vectors,
// 0x060271a2 by +0x40 doubled and 0x06027158 by -(+0x48) for the first two, -(+0x50) for the third), then listed by
// list_piece with the table bytes 0, 1 and 2 of the entry.
void f_0600ac44(int param_1, int param_2) {
    const std::uint32_t t = 0x0605a1d5u + 4u * std::uint32_t(param_2);
    const std::uint32_t part = G<byte>(t + 3).get();
    const std::int32_t iVar3 = G<int>(param_1 + 0x48).get();
    const std::int32_t iVar4 = std::int32_t(std::uint32_t(G<int>(param_1 + 0x40).get()) << 1);

    f_06027080();
    f_060270f2(G<uint>(0x06044640).get(), G<uint>(0x06044644).get(), 0u - G<uint>(0x06044648).get());
    f_060271a2(iVar4);
    f_06027158(-iVar3);
    list_piece(G<byte>(t).get(), part);

    f_06027080();
    f_060270f2(G<uint>(0x0604464c).get(), G<uint>(0x06044650).get(), 0u - G<uint>(0x06044654).get());
    f_060271a2(iVar4);
    f_06027158(-iVar3);
    list_piece(G<byte>(t + 1).get(), part);

    const std::int32_t iVar3c = G<int>(param_1 + 0x50).get();
    f_06027080();
    f_060270f2(G<uint>(0x06044670).get(), G<uint>(0x06044674).get(), 0u - G<uint>(0x06044678).get());
    f_06027158(-iVar3c);
    list_piece(G<byte>(t + 2).get(), part);
}

}  // namespace spe::game
