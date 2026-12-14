// 0x06005000-0x06005FFF.
#include <algorithm>
#include <cstdint>

#include "game/fine.h"
#include "game/functions.h"
#include "game/rate.h"

namespace spe::game {

// 0x0600511e: unpacks or copies a picture from `src` into VDP2 VRAM: the destination is `offset` into bank A
// (0x25e00000) or, when the low two bits of `flags` are set, bank B (0x25e20000). Flag 8: `src` is decompressed there
// (0x06028654); otherwise `size` bytes are copied (0x06027630, its destination first).
void f_0600511e(undefined4 src, int offset, undefined4 size, uint flags) {
    const uint dst = ((flags & 3) == 0 ? 0x25e00000u : 0x25e20000u) + uint(offset);
    if ((flags & 8) != 0) {
        f_06028654(Ptr<byte>(src), Ptr<byte>(dst));
        return;
    }
    f_06027630(int(dst), int(src), int(size));
}

// 0x06005174: clears the eight pad words at 0x06063d98 (both players).
void f_06005174() {
    for (std::uint32_t a = 0x06063d98; a <= 0x06063da6; a += 2) G<ushort>(a) = 0;
}

// 0x06005198: the pad read, called by the vblank-out handler every field. The peripheral library (0x06039808) gives
// the pad data record; its words are inverted into the pad words at 0x06063d98 (player 1: buttons, direction, extra
// button word, analog byte; player 2 from 0x06063da0). On the first field of a frame (0x06059f44 is 1) the words are
// stored, later fields add (or) the buttons pressed since. A pad type byte of 0x20 (no pad) clears them.
void f_06005198() {
    SatStack frame;
    Ptr<uint> out = frame.alloc<uint>(1);
    f_06039808(out);
    // At 60 (D0007, owner 2026-12-12: "cut the pad delay to 1 field"): the library hands back the record of the last
    // field's INTBACK and issues the next; a second read hands back the one just issued (this field's pads), so the
    // game sees a press a field sooner. Each record's presses-since stay right: the second read's INTBACK (this
    // field's pads again, no presses) is the one the next field's first read discards.
    if (sat::machine().rate.one_field && !sat::machine().rate.full_step) f_06039808(out);
    const std::uint32_t rec = out[0];
    auto word = [&](int i) -> std::uint32_t { return G<ushort>(rec + std::uint32_t(i) * 2); };
    const std::uint32_t w0 = ~word(0) & 0xffff;
    const std::uint32_t w4 = ~word(4) & 0xffff;
    const std::uint32_t w1 = ~word(1) & 0xffff;
    const std::uint32_t w9 = ~word(9) & 0xffff;
    const std::uint32_t w13 = ~word(13) & 0xffff;
    const std::uint32_t w10 = ~word(10) & 0xffff;
    G<ushort>(0x06063d9c) = w1;
    G<ushort>(0x06063da4) = w10;
    if (G<int>(0x06059f44) == 1) {
        G<ushort>(0x06063d9e) = G<byte>(rec + 16);
        G<ushort>(0x06063da6) = G<byte>(rec + 18 + 16);
        G<ushort>(0x06063d98) = w0;
        G<ushort>(0x06063d9a) = w4;
        G<ushort>(0x06063da0) = w9;
        G<ushort>(0x06063da2) = w13;
    } else {
        G<ushort>(0x06063d98) |= w0;
        G<ushort>(0x06063d9a) |= w4;
        G<ushort>(0x06063da0) |= w9;
        G<ushort>(0x06063da2) |= w13;
    }
    if (G<ushort>(0x06063d9e) == 0x20) {
        G<ushort>(0x06063d98) = 0;
        G<ushort>(0x06063d9a) = 0;
        G<ushort>(0x06063d9c) = 0;
        G<ushort>(0x06063da0) = 0;
        G<ushort>(0x06063da2) = 0;
        G<ushort>(0x06063da4) = 0;
    }
}

// 0x06005294: the view matrix for a camera at `from` looking at `to` (3 words each, x y z): the matrix stack's current
// matrix is reset, turned by the pitch (-the angle of the height difference over the ground distance, the distance
// being 0.9248 * the longer + 0.3828 * the shorter of the two ground differences) and the yaw (the angle of the
// ground difference), then translated by -from (0x06026e60 first mirrors the x axis when 0x06078663 is set); `from`
// is also copied (12 bytes) to 0x06063df8. out = (pitch, -yaw, 0).
namespace {
// The fine angles the last view (0x06005294) turned by, for its sky scroll (game/fine.h).
int g_fine_pitch = 0, g_fine_yaw = 0;
// The key camera's eye and target by exact turns (0x060055bc at 60, below), for the view that follows; null: none.
const int* g_fine_from = nullptr;
const int* g_fine_to = nullptr;
// The ground distance 0x06005294 measures: 0.9248 of the longer and 0.3828 of the shorter ground difference.
int ground_of(int dx, int dz) {
    if (dx < 0) dx = -dx;
    if (dz < 0) dz = -dz;
    if (dx > dz) return int(f_06027552(0xec83, dx)) + int(f_06027552(0x61f7, dz));
    return int(f_06027552(0xec83, dz)) + int(f_06027552(0x61f7, dx));
}
}  // namespace
void f_06005294(Ptr<int> from, Ptr<int> to, Ptr<int> out) {
    const int dx = G<int>(to.addr).get() - G<int>(from.addr).get();
    const int dy = G<int>(to.addr + 4).get() - G<int>(from.addr + 4).get();
    const int dz = G<int>(to.addr + 8).get() - G<int>(from.addr + 8).get();
    const int yaw = f_0602744c(dx, dz);
    const int pitch = f_0602744c(dy, ground_of(dx, dz));
    // (The enhanced picture's draw: the matrix turns by the exact angles, on the game's own ground measure, and at
    // 60 from the key camera's exactly turned points; the game's words keep its table's. game/fine.h.)
    int fine_yaw = yaw, fine_pitch = pitch;
    int eye[3] = {G<int>(from.addr).get(), G<int>(from.addr + 4).get(), G<int>(from.addr + 8).get()};
    if (fine::active()) {
        int fx = dx, fy = dy, fz = dz;
        if (g_fine_from != nullptr && g_fine_to != nullptr) {
            fx = g_fine_to[0] - g_fine_from[0], fy = g_fine_to[1] - g_fine_from[1], fz = g_fine_to[2] - g_fine_from[2];
            eye[0] = g_fine_from[0], eye[1] = g_fine_from[1], eye[2] = g_fine_from[2];
        }
        fine_yaw = fine::angle(fx, fz);
        fine_pitch = fine::angle(fy, ground_of(fx, fz));
    }
    g_fine_pitch = fine_pitch, g_fine_yaw = fine_yaw;
    if (G<byte>(0x06078663).get() != 0) f_06026e60(int(0xffff0000u), 0x10000, 0x10000);
    f_06026e94(-fine_pitch);
    f_06026ede(fine_yaw);
    f_06026e2e(uint(-eye[0]), uint(-eye[1]), uint(-eye[2]));
    f_06035168(12, 0x06063df8, from.addr);
    G<int>(out.addr) = pitch;
    G<int>(out.addr + 4) = -yaw;
    G<uint>(out.addr + 8) = 0;
}

// 0x060053ac: the view matrix for a camera at `pos` (x y z) turned by `angles` (yaw, pitch, roll) at `distance`
// (0x06089edc +0x2c): the matrix reset (0x06026e0c), mirrored (0x06026e60) with 0x06078663, turned by -yaw, -roll,
// -pitch and translated by -pos; the eye point 0x06063df8.. from pos and the two angles' 0x06027358 pairs
// (yaw: a, b; pitch: c, e): x + d*(b*c), y - d*a, z - d*(b*e).
void f_060053ac(Ptr<int> pos, Ptr<int> angles, uint distance) {
    fine::DrawScope draw;  // (exact turns in the enhanced picture: game/fine.h)
    SatStack frame;
    const Ptr<int> v = frame.alloc<int>(4);
    f_06026e0c();
    G<uint>(G<uint>(0x06089edc).get() + 0x2c) = distance;
    if (G<byte>(0x06078663).get() != 0) f_06026e60(int(0xffff0000u), 0x10000, 0x10000);
    f_06026e94(-angles[0].get());
    f_06026f2a(-angles[2].get());
    f_06026ede(-angles[1].get());
    f_06026e2e(uint(-pos[0].get()), uint(-pos[1].get()), uint(-pos[2].get()));
    // v[3], v[0] = the sin/cos pair of the yaw; v[1], v[2] that of the pitch (0x06027358's two outputs).
    f_06027358(angles[0].get(), Ptr<undefined4>(v.addr + 12), Ptr<undefined4>(v.addr));
    f_06027358(angles[1].get(), Ptr<undefined4>(v.addr + 4), Ptr<undefined4>(v.addr + 8));
    const int d = int(distance);
    G<int>(0x06063df8) = int(f_06027552(d, int(f_06027552(v[0].get(), v[1].get())))) + pos[0].get();
    G<int>(0x06063dfc) = pos[1].get() - int(f_06027552(d, v[3].get()));
    G<int>(0x06063e00) = pos[2].get() - int(f_06027552(d, int(f_06027552(v[0].get(), v[2].get()))));
}

// 0x060054ea: sets the camera's first word 0x06063e04 to `value` and clears 0x06063e08 (halfword), 0x06063f08 and
// 0x06063f04.
void f_060054ea(uint value) {
    G<uint>(0x06063e04) = value;
    G<ushort>(0x06063e08) = 0;
    G<uint>(0x06063f08) = 0;
    G<uint>(0x06063f04) = 0;
}

// 0x0600553c: sets up the matrix for the camera key's object byte `obj` (the byte at `cur`, -1 for none) unless it is the
// same as the previous key's `prev` (pass 0 for none): the identity, then, for an object (record of 0x268 bytes from
// 0x06078900): translated by its +0x10, +0x14, +0x18, turned by +0x20 (the vertical axis), +0x1c and +0x24.
void f_0600553c(Ptr<char> cur, Ptr<char> prev) {
    const int obj = G<char>(cur.addr).get();
    if (prev.addr != 0 && obj == G<char>(prev.addr).get()) return;
    f_06026e0c();
    if (obj == -1) return;
    const std::uint32_t o = 0x06078900 + std::uint32_t(obj) * 0x268;
    // (+0x14; at 60 a course-following car's frame stands on the drawn road, as the car is drawn: D0007 step 14)
    f_06026e2e(G<uint>(o + 0x10).get(), uint(rate::drawn_height(o)), G<uint>(o + 0x18).get());
    f_06026ede(rate::drawn_yaw(o));  // (+0x20; at 60 smooth through corners, D0007 step 12)
    f_06026e94(G<int>(o + 0x1c).get());
    f_06026f2a(G<int>(o + 0x24).get());
}

// 0x06005dd4: a time `value` (1/100 s) as the glyph string at 0x06063e14 (digits are the value + 1): [0] tens of
// minutes (11, a blank, when 0), [1] minutes, [2] 12 (the minute mark), [3] tens of seconds, [4] seconds, [5] 13 (the
// second mark), [6] tenths, [7] hundredths, [8] 0 (the end). The SH-2 uses its division unit (DVSR, DVDNT; remainder
// and quotient from 0xffffff18 / 0xffffff1c, signed) by 10, 10, 10, 6, 10, 10 in turn; the unit is not modelled here.
Ptr<undefined1> f_06005dd4(undefined4 param_1) {
    const std::uint32_t s = 0x06063e14;
    auto div = [](std::int32_t& v, std::int32_t by) {
        const std::int32_t r = v % by;
        v /= by;
        return std::uint8_t(r);
    };
    std::int32_t v = std::int32_t(param_1);
    G<byte>(s + 8) = 0;
    G<byte>(s + 7) = std::uint8_t(div(v, 10) + 1);
    G<byte>(s + 6) = std::uint8_t(div(v, 10) + 1);
    const std::uint8_t sec = div(v, 10);
    G<byte>(s + 5) = 13;
    G<byte>(s + 4) = std::uint8_t(sec + 1);
    G<byte>(s + 3) = std::uint8_t(div(v, 6) + 1);
    const std::uint8_t min = div(v, 10);
    G<byte>(s + 2) = 12;
    G<byte>(s + 1) = std::uint8_t(min + 1);
    const std::uint8_t tens = std::uint8_t(v % 10);
    G<byte>(s) = tens == 0 ? 11 : std::uint8_t(tens + 1);
    return Ptr<undefined1>(s);
}

// 0x060055bc: the camera (a table of 0x20-byte keys at the pointer 0x06063e04, each a halfword start time, with the
// pointer to the loop target at +4 in the key of start -1, and two points, the eye +8..+0x13 and the target at +0x14..;
// the key's object byte +2 / +3 selects an object frame, 0x0600553c): the time 0x06063e08 steps to the next key when it
// reaches that key's start, the eye and the target are the key points transformed to the world and blended by the
// 16.16 fraction of the time between the keys (0x0602755c); then t++, the view matrix 0x06005294 from the eye to the
// target into 0x06063eec.., and the BG scroll set to (-(+4 of it) * 0x400 - 0x600000 or +4 * 0x400 + 0x1a00000 when
// 0x06078663 is set, -(first) * 0x200 + 0x3a0000) on screen 4.
void f_060055bc() {
    std::uint32_t cur = G<uint>(0x06063e04);
    std::uint32_t next = cur + 32;
    // At 60 (D0007) the time reaching the next key's start moves to it on sub-step 2 (the tick's time itself, as the
    // original's); sub-steps 0 and 1 are still two and one thirds before it, in the key that ends there (else each key
    // change would take a whole tick in one field and hold the next two).
    const bool hold = rate::thirds() && rate::sub() != 2 && int(G<ushort>(0x06063e08).get()) == int(G<short>(next).get());
    if (!hold && int(G<ushort>(0x06063e08).get()) >= int(G<short>(next).get())) {
        if (G<short>(next).get() == -1) next = G<uint>(next + 4);
        cur = next;
        G<uint>(0x06063e04) = cur;
        next = cur + 32;
        if (G<short>(cur).get() == 0) G<ushort>(0x06063e08) = 0;
    }
    const int start = G<short>(cur).get();
    const int span = (int(G<short>(next).get()) - start) * 0x10000;
    // At 60 (D0007) the time counts ticks (it steps on the tick's last sub-step) and the keys blend a third of a
    // tick apart, sub-step 2 at the time itself (the original's tick: the objects' thirds end there too), 0 and 1
    // two and one thirds before it (in the key before, above; held at the start only after a reset or a loop), so
    // the camera moves every field.
    int part = (int(G<ushort>(0x06063e08).get()) - start) * 0x10000;
    if (rate::thirds()) part = std::max(part - (2 - rate::sub()) * 0x5555, 0);
    const int frac = f_0602755c(part, span);
    SatStack frame;
    const auto stack = frame.alloc<uint>(13);
    const std::uint32_t s = stack.addr;
    auto blend = [&](std::uint32_t dst) {
        for (std::uint32_t i = 0; i < 3; ++i) {
            const int a = G<int>(s + 40 + i * 4).get(), b = G<int>(s + 28 + i * 4).get();
            G<int>(dst + i * 4) = int(f_06027552(b - a, frac)) + a;
        }
    };
    f_0600553c(Ptr<char>(cur + 2), Ptr<char>(0));
    f_06026ffc(Ptr<uint>(cur + 8), Ptr<int>(s + 40));
    f_0600553c(Ptr<char>(next + 2), Ptr<char>(cur + 2));
    f_06026ffc(Ptr<uint>(next + 8), Ptr<int>(s + 28));
    blend(s + 16);
    f_0600553c(Ptr<char>(cur + 3), Ptr<char>(next + 2));
    f_06026ffc(Ptr<uint>(cur + 20), Ptr<int>(s + 40));
    f_0600553c(Ptr<char>(next + 3), Ptr<char>(cur + 3));
    f_06026ffc(Ptr<uint>(next + 20), Ptr<int>(s + 28));
    blend(s + 4);
    if (!rate::thirds() || rate::sub() == 2) G<ushort>(0x06063e08) = ushort(G<ushort>(0x06063e08).get() + 1);
    // (The view and its sky by exact angles in the enhanced picture; the key points above by the game's: game/fine.h.)
    fine::DrawScope draw;
    // At 60 (D0007 step 14) the view's own eye and target are the key points again by exact turns: the points above
    // sit on the objects' frames by the table's sines (16 angle units an entry), so an eye 20 units from a turning
    // car moved in steps of up to 0.03 units, and every car in the picture shook by them. The game's words (the eye
    // 0x06063df8.., the angles) keep the points above.
    int fine_eye[3], fine_target[3];
    g_fine_from = g_fine_to = nullptr;
    if (rate::thirds() && fine::active()) {
        // (The game's scratch words are left as the game left them: the picture's mode never shows in its RAM.)
        std::uint32_t kept[6];
        for (std::uint32_t i = 0; i < 6; ++i) kept[i] = G<uint>(s + 28 + i * 4).get();
        const auto blend_to = [&](int* dst) {
            for (std::uint32_t i = 0; i < 3; ++i) {
                const int a = G<int>(s + 40 + i * 4).get(), b = G<int>(s + 28 + i * 4).get();
                dst[i] = int(f_06027552(b - a, frac)) + a;
            }
        };
        f_0600553c(Ptr<char>(cur + 2), Ptr<char>(0));
        f_06026ffc(Ptr<uint>(cur + 8), Ptr<int>(s + 40));
        f_0600553c(Ptr<char>(next + 2), Ptr<char>(cur + 2));
        f_06026ffc(Ptr<uint>(next + 8), Ptr<int>(s + 28));
        blend_to(fine_eye);
        f_0600553c(Ptr<char>(cur + 3), Ptr<char>(next + 2));
        f_06026ffc(Ptr<uint>(cur + 20), Ptr<int>(s + 40));
        f_0600553c(Ptr<char>(next + 3), Ptr<char>(cur + 3));
        f_06026ffc(Ptr<uint>(next + 20), Ptr<int>(s + 28));
        blend_to(fine_target);
        for (std::uint32_t i = 0; i < 6; ++i) G<uint>(s + 28 + i * 4) = kept[i];
        g_fine_from = fine_eye, g_fine_to = fine_target;
    }
    f_06026e0c();
    f_06005294(Ptr<int>(s + 16), Ptr<int>(s + 4), Ptr<int>(0x06063eec));
    g_fine_from = g_fine_to = nullptr;
    // (The sky follows the angles the view turned by: the game's, or the fine ones in the enhanced picture.)
    const int yaw_word = fine::active() ? -g_fine_yaw : G<int>(0x06063ef0).get();
    const int pitch_word = fine::active() ? g_fine_pitch : G<int>(0x06063eec).get();
    int x;
    if (G<byte>(0x06078663).get() != 0) x = int(std::uint32_t(yaw_word) << 10) + 0x01a00000;
    else x = -int(std::uint32_t(yaw_word) << 10) + int(0xffa00000u);
    f_0603850c(4);
    f_0603853c(uint(x), uint(-int(std::uint32_t(pitch_word) << 9) + 0x003a0000), 0);
    f_06038520();
}

// 0x06005788: the race screen's fixed text (screen 8): the record 0x06063770 at 0x80; in Saturn mode (0x06085ff4) the
// rows 3..8 of the map (pointer 0x0606129c, from cell 12) moved up two rows and the text 0x0605acdf at 0x318; the
// record 0x06063778 on row 7 (Saturn mode 5), column 25, unless bit 0 of 0x0607eab8 is set; the lap count 0x06063f28
// (0x06028430 at 0x110, style 0, or 0xc from 10 on); the car count 0x0607ea98 at 0x14e (style 0x30) without
// 0x0607eae0; and with 0x06078644 at 0 the record 0x06063780 on row 6 (Saturn mode 4), column 22, bank 0x1000.
void f_06005788() {
    f_06028400(8, Ptr<short>(G<uint>(0x06063770)), 0x80, int(G<uint>(0x06063774).get()));
    const bool saturn = G<byte>(0x06085ff4).get() != 0;
    if (saturn) {
        const std::uint32_t map = G<uint>(0x0606129c);
        for (std::uint32_t src = 0x180, dst = 0x80; src < 0x480; src += 0x80, dst += 0x80)
            for (std::uint32_t k = 0; k < 21; ++k) G<ushort>(map + dst + 0x18 + k * 2) = G<ushort>(map + src + 0x18 + k * 2).get();
        f_060284ae(8, 0x318, 0x60, Ptr<char>(0x0605acdf));
    }
    if ((G<uint>(0x0607eab8).get() & 1) == 0)
        f_06028400(8, Ptr<short>(G<uint>(0x06063778)), ((saturn ? 5 : 7) * 0x40 + 0x19) * 2,
                   int(G<uint>(0x0606377c).get()));
    const std::uint32_t laps = G<uint>(0x06063f28);
    f_06028430(8, 0x110, laps < 10 ? 0 : 0xc, laps);
    if (G<uint>(0x0607eae0).get() == 0) f_06028430(8, 0x14e, 0x30, G<uint>(0x0607ea98).get());
    if (G<uint>(0x06078644).get() == 0)
        f_06028400(8, Ptr<short>(G<uint>(0x06063780)), ((G<byte>(0x06085ff4).get() != 0 ? 4 : 6) * 0x40 + 0x16) * 2,
                   int(G<uint>(0x06063784).get()) + 0x1000);
}

namespace {

// A time capped at 9'59"99 as its glyph string (0x06005dd4).
Ptr<char> time_text(int time) { return Ptr<char>(f_06005dd4(undefined4(time > 599999 ? 599999 : time)).addr); }

// Draws the text record at 0x06063750 + `offset` at `cell` of screen 8 with `bank` added to its word.
void hud_record(std::uint32_t offset, int cell, int bank) {
    const std::uint32_t rec = 0x06063750 + offset;
    f_06028400(8, Ptr<short>(G<uint>(rec)), cell, int(G<uint>(rec + 4).get()) + bank);
}

}  // namespace

// 0x060058fa: the race HUD: the lap times (0x06005c98), the extended-time flash (0x06005a22), the lap flash
// (0x06005928), the counters (0x06005ae8).
void f_060058fa() {
    f_06005c98();
    f_06005a22();
    f_06005928();
    f_06005ae8();
}

// 0x06005928: the lap flash: while 0x0607eac0 counts down (from lap 1 on, +0x21c, and before the goal 0x0607ebf4),
// on its bit-1 frames the "LAP" record 0x06063810 (the lap time +0x220, capped, equals the best +0x240) or 0x06063818
// at 0x5a4 (bank 0x7000) and the time at 0x61c (style 0x78); on the others both cleared (0x0605ace5 at 0x5a4, style
// 0x5000; 0x0605acdd at 0x61c).
void f_06005928() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    if (G<int>(0x0607eac0).get() <= 0) return;
    if (rate::full()) G<int>(0x0607eac0) = G<int>(0x0607eac0).get() - 1;  // (ticks at 60, D0007)
    if (G<uint>(obj + 0x21c).get() == 0 || G<uint>(0x0607ebf4).get() != 0) return;
    if ((G<uint>(0x0607eac0).get() & 2) != 0) {
        int time = G<int>(obj + 0x220);
        if (time > 599999) time = 599999;
        hud_record(time == G<int>(obj + 0x240).get() ? 0xc0 : 0xc8, 0x5a4, 0x7000);
        f_060284ae(8, 0x61c, 0x78, time_text(time));
        return;
    }
    f_060283e0(8, 0x5a4, 0x5000, Ptr<char>(0x0605ace5));
    f_060284ae(8, 0x61c, 0x90, Ptr<char>(0x0605acdd));
}

// 0x06005a22: the "EXTENDED TIME" flash while 0x0607eabc counts down: on odd counts the record 0x21 (0xb0 in Saturn
// mode 0x06085ff4) at 0x49c with the lap flash running (0x0607eac0), else 0x59c (bank 0x5000); on even counts both
// rows cleared (0x0605acdd).
void f_06005a22() {
    if (G<int>(0x0607eabc).get() < 1) return;
    if (rate::full()) G<int>(0x0607eabc) = G<int>(0x0607eabc).get() - 1;  // (ticks at 60, D0007)
    if ((G<uint>(0x0607eabc).get() & 1) != 0) {
        const std::uint32_t rec = (G<byte>(0x06085ff4).get() != 0 ? 0xb0u : 0x21u) * 8;
        hud_record(rec, G<uint>(0x0607eac0).get() != 0 ? 0x49c : 0x59c, 0x5000);
        return;
    }
    f_060284ae(8, 0x49c, 0x90, Ptr<char>(0x0605acdd));
    f_060284ae(8, 0x59c, 0x90, Ptr<char>(0x0605acdd));
}

// 0x06005ae8: the HUD counters (0x06028430 on screen 8): the lap +0x21c + 1 at 0x108 (style 12) while within the
// laps 0x06063f28; the speed +8 (km/h * 0x9f1a >> 16 as mph when 0x06078644 is 0) at 0x320 (0x220 Saturn mode, style
// 0x24); the position +0x224 + 1 at 0x142 (style 0x30) without 0x0607eae0; the gear (halfword +0xdc, +0xde with
// 0x0607eab8) + 1 at 0x336 (0x236, style 0x6c); outside Saturn mode the time 0x0607eaac / 20 (at most 999) at 0xa6
// (style 0x18), blinking from 120 down in mode 0x00020000 (the beep 0xae1114ff each blink; the period 0x06063e0c
// from 60 down by 3 to 8, the countdown 0x06063e10 = period / 8 + 1; blank 0x0605acf3 at 0xa6 on a beep frame).
void f_06005ae8() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    const bool saturn = G<byte>(0x06085ff4).get() != 0;
    const std::uint32_t lap = G<uint>(obj + 0x21c).get() + 1;
    if (lap <= G<uint>(0x06063f28).get()) f_06028430(8, 0x108, 0xc, lap);
    const std::uint32_t speed = G<uint>(0x06078644).get() == 0
                                    ? (G<uint>(obj + 8).get() * 0x9f1au) >> 16
                                    : G<uint>(obj + 8).get();
    f_06028430(8, saturn ? 0x220 : 0x320, 0x24, speed);
    if (G<uint>(0x0607eae0).get() == 0) f_06028430(8, 0x142, 0x30, G<uint>(obj + 0x224).get() + 1);
    const std::uint32_t gear = obj + (G<uint>(0x0607eab8).get() == 0 ? 0xdcu : 0xdeu);
    f_06028430(8, saturn ? 0x236 : 0x336, 0x6c, std::uint32_t(int(G<short>(gear).get()) + 1));
    if (G<byte>(0x06085ff4).get() != 0) return;
    bool show = true;
    if ((G<uint>(0x0607ebc4).get() & 0x00020000) != 0) {
        if (G<int>(0x0607eaac).get() == 120) {
            G<int>(0x06063e0c) = 60;
            G<int>(0x06063e10) = 8;
        }
        if (G<int>(0x0607eaac).get() < 120 && !rate::full()) {
            // At 60 (D0007) the countdown runs once a tick; a beep's blank lasts its whole tick.
            show = G<int>(0x06063e10).get() != (G<int>(0x06063e0c).get() >> 3) + 1;
        } else if (G<int>(0x0607eaac).get() < 120) {
            G<int>(0x06063e10) = G<int>(0x06063e10).get() - 1;
            if (G<int>(0x06063e10).get() == 0) {
                f_0601d5f4(0, 0xae1114ff);
                G<int>(0x06063e0c) = G<int>(0x06063e0c).get() - 3;
                if (G<int>(0x06063e0c).get() < 8) G<int>(0x06063e0c) = 8;
                G<int>(0x06063e10) = (G<int>(0x06063e0c).get() >> 3) + 1;
                show = false;
            }
        }
    }
    if (!show) {
        f_060284ae(8, 0xa6, 0x60, Ptr<char>(0x0605acf3));
        return;
    }
    int time = f_06034fe0(20, G<int>(0x0607eaac));
    if (time > 999) time = 999;
    f_06028430(8, 0xa6, 0x18, std::uint32_t(time));
}

// 0x06005c98: the lap times panel (screen 8, rows 5..12): at the goal flash (0x0607eac0 = 40) the last eight laps'
// times 0x0607ebf8[lap] (capped; style 0x54 for the best +0x240, else 0x48) at column 3 and their numbers at column
// 1 (style 0x3c); otherwise while racing (+0x21c below the laps 0x06063f28) the running lap time 0x0607ebd0 * 5 -
// +0x22c on the lap's row (at most row 7 + 5) with its number.
void f_06005c98() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    std::uint32_t lap = G<uint>(0x06063f28).get() - 1;
    if (G<uint>(obj + 0x21c).get() < lap) lap = G<uint>(obj + 0x21c);
    if (G<uint>(0x0607eac0).get() == 40) {
        const int best = G<int>(obj + 0x240);
        int j = int(lap) - 7;
        if (j < 0) j = 0;
        for (int row = 0; j <= int(lap); ++j, ++row) {
            int time = G<int>(0x0607ebf8 + std::uint32_t(j) * 4);
            if (time > 599999) time = 599999;
            const Ptr<char> text = time_text(time);
            const int cell = (row + 5) * 0x40;
            f_060284ae(8, (cell + 3) * 2, time == best ? 0x54 : 0x48, text);
            f_06028430(8, (cell + 1) * 2, 0x3c, std::uint32_t(j + 1));
        }
        return;
    }
    if (G<uint>(obj + 0x21c).get() == G<uint>(0x06063f28).get()) return;
    const int row = int(lap) >= 7 ? 7 : int(lap);
    const Ptr<char> text = time_text(G<int>(0x0607ebd0).get() * 5 - G<int>(obj + 0x22c).get());
    const int cell = (row + 5) * 0x40;
    f_060284ae(8, (cell + 3) * 2, 0x48, text);
    f_06028430(8, (cell + 1) * 2, 0x3c, lap + 1);
}

// 0x06005ecc: the player's (0x0607e944) ground contact: a matrix pushed (0x06026dbc), reset and turned by the heading
// +0x20 plus 0x06063f10; the four wheel points (0x0604464c, 0x06044640, 0x06044658, 0x06044664 into 0x06063e4c,
// 0x06063e60, 0x06063e88, 0x06063e74) and the four probes (0x06044688, 0x0604467c, 0x06044694, 0x060446a0 into
// 0x06063e9c, 0x06063eb0, 0x06063ed8, 0x06063ec4, x and z only) are turned and moved to the car; each wheel is dropped
// onto the road (0x06006838's cell, 0x06027ede; its face kept at +14); the car's height +0x14 is the wheels' mean and
// the nose point 0x060446ac is dropped too; the pitch +0x1c is the angle of the nose rise (the nose height minus the
// rear wheels' mean, over 0xd6666), or of the front wheels' mean over 0x2cccc when the nose did not move or on course
// 1 past +0x1ec 0xdb; the roll +0x24 is the angle of the left/right means over 0x11998. The matrix is popped.
void f_06005ecc() {
    SatStack frame;
    const std::uint32_t obj = G<uint>(0x0607e944);
    const int x = G<int>(obj + 0x10), y = G<int>(obj + 0x14), z = G<int>(obj + 0x18);
    f_06026dbc();
    f_06026e0c();
    f_06026ede(G<int>(obj + 0x20).get() + G<int>(0x06063f10).get());
    f_06026ffc(Ptr<uint>(0x0604464c), Ptr<int>(0x06063e4c));
    f_06026ffc(Ptr<uint>(0x06044640), Ptr<int>(0x06063e60));
    f_06026ffc(Ptr<uint>(0x06044658), Ptr<int>(0x06063e88));
    f_06026ffc(Ptr<uint>(0x06044664), Ptr<int>(0x06063e74));
    f_06026ffc(Ptr<uint>(0x06044688), Ptr<int>(0x06063e9c));
    f_06026ffc(Ptr<uint>(0x0604467c), Ptr<int>(0x06063eb0));
    f_06026ffc(Ptr<uint>(0x06044694), Ptr<int>(0x06063ed8));
    f_06026ffc(Ptr<uint>(0x060446a0), Ptr<int>(0x06063ec4));
    constexpr std::uint32_t kWheels[4] = {0x06063e4c, 0x06063e60, 0x06063e88, 0x06063e74};
    constexpr std::uint32_t kProbes[4] = {0x06063e9c, 0x06063eb0, 0x06063ed8, 0x06063ec4};
    for (const std::uint32_t w : kWheels) {
        G<int>(w) = G<int>(w).get() + x;
        G<int>(w + 4) = G<int>(w + 4).get() + y;
        G<int>(w + 8) = G<int>(w + 8).get() + z;
    }
    for (const std::uint32_t p : kProbes) {
        G<int>(p) = G<int>(p).get() + x;
        G<int>(p + 8) = G<int>(p + 8).get() + z;
    }
    for (const std::uint32_t w : kWheels) {
        f_06027ede(f_06006838(G<int>(w), G<int>(w + 8)), Ptr<int>(w), Ptr<undefined2>(w + 14));
    }
    const int fl = G<int>(0x06063e50), fr = G<int>(0x06063e64), rl = G<int>(0x06063e78), rr = G<int>(0x06063e8c);
    const int mean = (fr + fl + rr + rl) >> 2;
    G<int>(obj + 0x14) = mean;
    const Ptr<int> nose = frame.alloc<int>(3);
    const Ptr<undefined2> face = frame.alloc<undefined2>(2);
    f_06026ffc(Ptr<uint>(0x060446ac), nose);
    nose[0] = nose[0].get() + x;
    nose[1] = nose[1].get() + mean;
    nose[2] = nose[2].get() + z;
    f_06027ede(f_06006838(nose[0].get(), nose[2].get()), nose, face);
    int rise;
    int run;
    if (mean == nose[1].get() || (G<uint>(0x0607ead8).get() == 1 && G<int>(obj + 0x1ec).get() >= 0xdc)) {
        rise = int(f_06027552(0x8000, fl + fr));
        run = 0x0002cccc;
    } else {
        rise = nose[1].get();
        run = 0x000d6666;
    }
    const int rear = int(f_06027552(0x8000, rl + rr));
    const int left = int(f_06027552(0x8000, rl + fl));
    const int right = int(f_06027552(0x8000, rr + fr));
    G<int>(obj + 0x1c) = f_0602744c(rise - rear, run);
    G<int>(obj + 0x24) = f_0602744c(left - right, 0x00011998);
    G<uint>(0x06089edc) = G<uint>(0x06089edc).get() - 0x30;
}

}  // namespace spe::game
