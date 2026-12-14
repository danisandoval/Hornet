// 0x06006000-0x06006FFF.
#include "game/functions.h"
#include "game/rate.h"
#include "game/wide.h"

namespace spe::game {

// 0x060061c8: places the four wheel-position vectors (0x06063e9c, 0x06063eb0, 0x06063ed8, 0x06063ec4) for the current
// object: a new matrix on the stack set to the identity and turned by the object's heading +0x30, each wheel offset
// (the tables at 0x0604464c, 0x06044640, 0x06044658, 0x06044664) transformed by it, then the object's position
// (+0x10, +0x18 added to x and z, +0x14 as y) added; the matrix stack pointer 0x06089edc is dropped by 0x30.
void f_060061c8() {
    const std::uint32_t obj = G<uint>(0x0607e940);
    const int x = G<int>(obj + 0x10).get(), y = G<int>(obj + 0x14).get(), z = G<int>(obj + 0x18).get();
    f_06026dbc();
    f_06026e0c();
    f_06026ede(G<int>(obj + 0x30).get());
    f_06026ffc(Ptr<uint>(0x0604464c), Ptr<int>(0x06063e9c));
    f_06026ffc(Ptr<uint>(0x06044640), Ptr<int>(0x06063eb0));
    f_06026ffc(Ptr<uint>(0x06044658), Ptr<int>(0x06063ed8));
    f_06026ffc(Ptr<uint>(0x06044664), Ptr<int>(0x06063ec4));
    for (const std::uint32_t v : {0x06063e9cu, 0x06063eb0u, 0x06063ed8u, 0x06063ec4u}) {
        G<int>(v) = G<int>(v).get() + x;
        G<int>(v + 4) = y;
        G<int>(v + 8) = G<int>(v + 8).get() + z;
    }
    G<int>(0x06089edc) = G<int>(0x06089edc).get() - 0x30;
}

// 0x0600629c: sets up the race objects (records of 0x268 bytes from 0x06078900; 0x0607e940 / 0x0607e944 are the
// object pointers). Without the flag 0x06078635, 0x0607ea98 objects are initialised (0x0600e1d4, index at +4); with it
// the object at 0x06078b68 (and the settings bytes 0x0607ed90..92 in it) and then the object 0 are. Then the
// object's fields (+0x74, +0x90 = 0x38; +0x9c, +0x9e, +0x7c from 0x0607eab8, 0x06063f42, 0x06078868; +0xdc / +0xde
// 3 on course 0, else 0), the camera/scroll words at 0x06063e20..0x06063f14, and a tail call to 0x060067c8.
void f_0600629c() {
    constexpr std::uint32_t kObjects = 0x06078900, kObjectSize = 0x268, kCurrent = 0x0607e944, kBase = 0x0607e940;
    G<ushort>(0x0605df4e) = 0;
    G<ushort>(0x0605df50) = 0;
    G<ushort>(0x0605df52) = 0;
    G<ushort>(0x0605df54) = 0;
    const bool course0 = G<uint>(0x0607ead8) == 0;
    if (G<byte>(0x06078635) == 0) {
        for (int i = 0; i < G<int>(0x0607ea98); ++i) {
            const std::uint32_t obj = kObjects + std::uint32_t(i) * kObjectSize;
            G<uint>(kBase) = obj;
            G<uint>(obj + 4) = std::uint32_t(i);
            f_0600e1d4();
        }
    } else {
        const std::uint32_t obj = kObjects + kObjectSize;
        G<uint>(kBase) = obj;
        G<uint>(kCurrent) = obj;
        G<uint>(obj + 4) = 0;
        f_0600e1d4();
        G<uint>(obj + 0x74) = 0x38;
        G<uint>(obj + 0x90) = 0x38;
        G<ushort>(obj + 0x9e) = G<byte>(0x0607ed90);
        G<ushort>(obj + 0x7c) = G<byte>(0x0607ed91);
        G<ushort>(obj + 0x9c) = G<byte>(0x0607ed92);
        G<ushort>(obj + 0xdc) = course0 ? 3 : 0;
        G<ushort>(obj + 0xde) = course0 ? 3 : 0;
        G<uint>(kBase) = kObjects;
        G<uint>(kCurrent) = kObjects;
        G<uint>(kObjects + 4) = 0;
        f_0600e1d4();
    }
    const std::uint32_t obj = G<uint>(kCurrent);
    G<uint>(obj + 0x74) = 0x38;
    G<uint>(obj + 0x90) = 0x38;
    G<ushort>(obj + 0x9c) = ushort(G<uint>(0x0607eab8));
    G<ushort>(obj + 0x9e) = G<ushort>(0x06063f42).get();
    G<ushort>(obj + 0x7c) = ushort(G<uint>(0x06078868));
    f_0600d280();
    f_0602e5e4();
    G<uint>(0x0607ead0) = (G<int>(0x0607ebc0) == 0xe && course0) ? 1 : 0;
    const std::uint32_t cur = G<uint>(kCurrent);
    G<uint>(0x06063ef0) = G<uint>(cur + 0x20).get();
    G<uint>(0x06063ef4) = 0;
    G<uint>(0x06063f10) = 0;
    G<uint>(0x06063e78) = 0;
    G<uint>(0x06063e8c) = 0;
    G<uint>(0x06063e64) = 0;
    G<uint>(0x06063e50) = 0;
    G<uint>(0x06063f14) = 0xfea00000;
    G<ushort>(cur + 0xdc) = course0 ? 3 : 0;
    G<ushort>(cur + 0xde) = course0 ? 3 : 0;
    G<uint>(0x060620d0) = 0;
    G<uint>(0x06063e1c) = 2;
    G<uint>(0x06059f30) = 1;
    f_06038bd4(8, 0);
    G<uint>(0x06063e24) = 0x00058000;
    G<uint>(0x06063e34) = 0x0000f300;
    G<uint>(0x06063e28) = 0x006e0000;
    G<uint>(0x06063e2c) = 0x00100000;
    G<uint>(0x06063e30) = 0;
    G<uint>(0x06063eec) = 0x0000f300;
    G<uint>(0x06063e20) = 2;
    f_060067c8();
}

namespace {

// The words one step of 0x060064f2's view zoom moves: the distance, the angle, the height, the low view's and the
// sky's (Machine::Rate::zoom[1..5]).
constexpr std::uint32_t kZoomWords[5] = {0x06063e24, 0x06063e34, 0x06063e28, 0x06063e30, 0x06063e2c};

// Applies part k (0 to 2) of the tick's zoom step; the step itself when steps are not thirds.
void zoom_part(const std::array<std::int32_t, 6>& step, int k) {
    for (int i = 0; i < 5; ++i)
        if (step[i + 1] != 0)
            G<int>(kZoomWords[i]) = G<int>(kZoomWords[i]).get() +
                                    (rate::thirds() ? rate::third_of(step[i + 1], k) : step[i + 1]);
}

// 0x060064f2's choice of step from the distance d and its target t: the band it is in (0x06063e1c) and the deltas,
// or none (at the target the view 0x06063e1c = 0x06063e20; in at 0 or below 0x06063e1c = 0; out at 0x178000 or
// beyond 0x06063e1c = 4).
bool zoom_choose(int d, int t, int sky, std::array<std::int32_t, 6>& step) {
    if (d == t) {
        G<uint>(0x06063e1c) = G<uint>(0x06063e20).get();
        return false;
    }
    if (t < d) {
        if (d > 0x78000)
            step = {4, -0x10000, 0x240, -0x3c000, 0, 0};
        else if (d > 0x58000)
            step = {3, -0x4000, 0x80, -0x1c000, 0, 0};
        else if (d > 0x8000)
            step = {2, -0xa000, 0x40, -0x10000, 0x2000, 0};
        else if (d > 0)
            step = {1, -0x1000, 0x160, -0x58000, 0, -sky};
        else {
            G<uint>(0x06063e1c) = 0;
            return false;
        }
    } else {
        if (d < 0x8000)
            step = {0, 0x1000, -0x160, 0x58000, 0, sky};
        else if (d < 0x58000)
            step = {1, 0xa000, -0x40, 0x10000, -0x2000, 0};
        else if (d < 0x78000)
            step = {2, 0x4000, -0x80, 0x1c000, 0, 0};
        else if (d < 0x178000)
            step = {3, 0x10000, -0x240, 0x3c000, 0, 0};
        else {
            G<uint>(0x06063e1c) = 4;
            return false;
        }
    }
    G<uint>(0x06063e1c) = std::uint32_t(step[0]);
    return true;
}

// One call's zoom. At the original rate the step chosen is taken whole. At 60 (D0007) the step is chosen on sub-step
// 0 as the 20 Hz tick's and spread over its three steps by thirds (Machine::Rate::zoom), so the tick's end lands on
// the original's values and bands; a step another writer cut short (the distance not where its last part left it)
// is dropped, and one whose later parts no call took (a spin, the pit camera) is finished on the next sub-step 0.
void zoom(int d, int t, int sky) {
    std::array<std::int32_t, 6> step{};
    if (!rate::thirds()) {
        if (zoom_choose(d, t, sky, step)) zoom_part(step, 0);
        return;
    }
    sat::Machine::Rate& r = rate::state();
    const bool intact = r.zoom_done < 3 && G<int>(0x06063e24).get() == r.zoom_at;
    if (rate::sub() == 0) {
        if (intact)
            for (int k = r.zoom_done; k < 3; ++k) zoom_part(r.zoom, k);
        r.zoom_done = 3;
        if (!zoom_choose(G<int>(0x06063e24), t, sky, step)) return;
        r.zoom = step;
    } else {
        if (!intact || r.zoom_done != rate::sub()) return;
        G<uint>(0x06063e1c) = std::uint32_t(r.zoom[0]);
    }
    zoom_part(r.zoom, rate::sub());
    r.zoom_done = std::uint8_t(rate::sub() + 1);
    r.zoom_at = G<int>(0x06063e24);
}

}  // namespace

// 0x060064f2: the chase camera's view zoom: the target distance 0x06063f4c = 0x060446b8[view 0x06063e20]; screen 8
// (the sky) off (0x06038bd4 8, 0) beyond distance 0x8000 or in view mode 4, else 5. At the target the view 0x06063e1c
// = 0x06063e20; otherwise the distance steps toward it by the band it is in (0x10000 / 0x4000 / 0xa000 / 0x1000,
// with the angle 0x06063e34, height 0x06063e28, the low view's 0x06063e30 and the sky's 0x06063e2c, the last by
// 0xd0000 more with 0xa0000 in Saturn mode 0x06083255) and 0x06063e1c names the band. Then the shake 0x06063f04 /
// 0x06063f08 = distance * 0x1999 (16.16), and 0x06059f30 = 0 for views 0 and 1 (1 only with 0x06063e20 <= 1), else 1.
void f_060064f2() {
    const std::uint32_t target = G<uint>(0x060446b8 + G<uint>(0x06063e20).get() * 4);
    G<uint>(0x06063f4c) = target;
    if (G<int>(0x06063e24).get() > 0x8000 || G<byte>(0x06078654).get() == 4)
        f_06038bd4(8, 0);
    else
        f_06038bd4(8, 5);
    zoom(G<int>(0x06063e24), int(G<uint>(0x06063f4c).get()), G<byte>(0x06083255).get() != 0 ? 0x170000 : 0xd0000);
    G<uint>(0x06063f04) = f_06027552(G<int>(0x06063e24).get(), 0x1999);
    G<uint>(0x06063f08) = f_06027552(G<int>(0x06063e24).get(), 0x1999);
    const std::uint32_t view = G<uint>(0x06063e1c);
    G<uint>(0x06059f30) = (view == 0 || (view == 1 && G<uint>(0x06063e20).get() <= 1)) ? 0u : 1u;
}

// 0x060067c8: applies the pad mapping for the device byte at 0x0605d240 (0x06026590) and sets the two words
// 0x06063f48 / 0x06063f4a to 0x4000 / 0x8000, or swapped when the byte 0x06078663 is set. Returns that byte.
int f_060067c8() {
    f_06026590(G<char>(0x0605d240), short(f_0601a5f8()));
    const bool swapped = G<char>(0x06078663) != 0;
    G<ushort>(0x06063f48) = swapped ? 0x8000 : 0x4000;
    G<ushort>(0x06063f4a) = swapped ? 0x4000 : 0x8000;
    return G<char>(0x06078663);
}

// 0x06006838: the map cell of a position: ((0x03ffffff - z) >> 21) * 64 + ((x + 0x04000000) >> 21), unsigned.
int f_06006838(int x, int z) {
    return int(((0x03ffffffu - std::uint32_t(z)) >> 21) * 0x40 + ((std::uint32_t(x) + 0x04000000u) >> 21));
}

// 0x06006f3c: the vblank-in handler (SCU vector 0x40). Counts fields, ends the frame per the VDP1 frame-change mode
// at 0x060635b4 (0: at once; 2 and 3: arm the vblank-out swap; otherwise every 0x060635bc fields), then, unless
// 0x0605a00c blocks it, runs the transfers and calls requested in the bit set 0x0605b6d8 and clears it.
void f_06006f3c() {
    G<int>(0x0607864c) += 1;
    G<int>(0x06059f54) = 1;
    if (G<ushort>(0x0605a00c).get() == 0) {
        G<uint>(0x06063f58) = 0;
        const ushort mode = G<ushort>(0x060635b4);
        if (mode == 2) {
            if (G<int>(0x060635c4).get() != 0) {
                f_060389a6();
                G<uint>(0x06063f58) = 2;
            }
        } else if (mode == 3) {
            if (G<int>(0x060635c4).get() != 0) {
                G<ushort>(0x25d00000) = ushort(G<ushort>(0x060a4c90).get() | 8);
                G<ushort>(0x25d00002) = ushort(G<ushort>(0x060a4c92).get() | 3);
                f_060389a6();
                G<uint>(0x06063f58) = 3;
            }
        } else if (mode == 0) {
            f_060389a6();
            G<int>(0x060635c4) = 0;
        } else {
            G<int>(0x060635c0) += 1;
            if (G<int>(0x060635b8).get() == 1 && G<int>(0x060635bc).get() - 1 <= G<int>(0x060635c0).get())
                G<ushort>(0x25d00002) = ushort(G<ushort>(0x060a4c92).get() | 2);
            if (G<int>(0x060635bc).get() <= G<int>(0x060635c0).get()) {
                const bool waiting = G<int>(0x060635c4).get() != 0;
                if (waiting) f_060389a6();
                G<uint>(0x06063f58) = waiting ? 1 : 0;
                G<int>(0x060635c0) = 0;
            }
        }
        G<uint>(0x06059f34) = 0x0606b178 + (G<uint>(0x06059f3c).get() >> 2) * 0x50 + (G<uint>(0x06059f38).get() >> 1);
        // The word is read again before each test (a call may add requests).
        auto req = G<uint>(0x0605b6d8);
        if (req & 0x20000000) f_0602766c(G<uint>(0x06063f60), G<uint>(0x06059f34), 0x640);
        if (req & 0x4) f_0602766c(G<uint>(0x060612b4), G<uint>(0x0606129c), 0xe00);
        if (req & 0x10) f_06014884(0x04, G<uint>(0x0605b6fc), G<uint>(0x0605b700));
        if (req & 0x20) f_06014884(0x08, G<uint>(0x0605b704), G<uint>(0x0605b708));
        if (req & 0x40) f_06014884(0x10, G<uint>(0x0605b70c), G<uint>(0x0605b710));
        if (req & 0x80) f_06014884(0x20, G<uint>(0x0605b714), G<uint>(0x0605b718));
        if (req & 0x10000) f_06014868(0x04, G<uint>(0x0605b6dc), G<uint>(0x0605b6e0));
        if (req & 0x20000) f_06014868(0x08, G<uint>(0x0605b6e4), G<uint>(0x0605b6e8));
        if (req & 0x40000) f_06014868(0x10, G<uint>(0x0605b6ec), G<uint>(0x0605b6f0));
        if (req & 0x80000) f_06014868(0x20, G<uint>(0x0605b6f4), G<uint>(0x0605b6f8));
        if (req & 0x80000000) f_060149e0();
        if (req & 0x40000000) f_060149cc();
        if (req & 0x100000) f_060148a2();
        if (req & 0x4000000) f_06020c3c();
        if (req & 0x8000000) f_06033354();
        G<uint>(0x0605b6d8) = 0;
    }
    G<int>(0x06059f54) = 2;
}

// 0x06006868: the master's share of the course draw. The view height 0x06063f54 takes +20 of the object 0x0607e944 (the
// writers' key lift tests it). The 3 x 3 cells around the view cell (its column and row from 0x06063df8 and 0x06063e00
// shifted down 21 bits; the window loses its side at column or row 0 and 63) give two record lists each, by the course's
// tables as 0x06006cdc reads them, drawn by the master's writers: 0x06029bf4 / 0x0602b328 (course 2) for the first and
// 0x0602a834 / 0x0602af3c (course 2) for the second, with the counts as they are (no clamp) and the word 0x06089e96 as
// the flag. Then, unless bits 0x30000000 of the mode word 0x0607ebc4 are set, the course's own pass (0x06017814,
// 0x06017cec, 0x06018166 for courses 0-2) and 0x06022140 (a tail call).
void f_06006868() {
    G<int>(0x06063f54) = G<int>(G<uint>(0x0607e944).get() + 20).get();
    const std::uint32_t k = G<uint>(0x0607ead8).get();
    const std::uint32_t verts1 = G<uint>(0x06062248 + 8 * k).get();
    const std::uint32_t verts2 = G<uint>(0x06062248 + 8 * k + 4).get();
    const std::uint32_t tbl = 0x06062260 + 16 * k;
    const std::uint32_t counts1 = G<uint>(tbl).get(), offs1 = G<uint>(tbl + 4).get();
    const std::uint32_t counts2 = G<uint>(tbl + 8).get(), offs2 = G<uint>(tbl + 12).get();
    const std::uint32_t col = (G<uint>(0x06063df8).get() + 0x04000000u) >> 21;
    const std::uint32_t row = (0x03ffffffu - G<uint>(0x06063e00).get()) >> 21;
    const std::int32_t base = std::int32_t(row * 64 + col);

    std::int32_t row_begin = -64, row_end = 64, col_begin = -1, col_end = 1;
    if (row == 63) row_end = 0;
    else if (row == 0) row_begin = 0;
    if (col == 63) col_end = 0;
    else if (col == 0) col_begin = 0;

    for (std::int32_t r = row_begin; r <= row_end; r += 64) {
        for (std::int32_t c = col_begin; c <= col_end; ++c) {
            const std::uint32_t cell = std::uint32_t(r + c + base);
            wide::cell_drawn(cell);  // (read-only: the full draw distance's, game/wide.h)
            const std::int16_t n1 = G<short>(counts1 + cell * 2).get();
            const std::int16_t n2 = G<short>(counts2 + cell * 2).get();
            if (n1 > 0) {
                const std::uint32_t list = G<uint>(0x06062230 + 8 * G<uint>(0x0607ead8).get()).get() +
                                           G<uint>(offs1 + cell * 4).get();
                if (G<uint>(0x0607ead8).get() == 2)
                    f_0602b328(std::int32_t(list), std::int32_t(verts1), G<ushort>(0x06089e96).get(), n1);
                else
                    f_06029bf4(std::int32_t(list), std::int32_t(verts1), G<ushort>(0x06089e96).get(), n1);
            }
            if (n2 > 0) {
                const std::uint32_t list = G<uint>(0x06062230 + 8 * G<uint>(0x0607ead8).get() + 4).get() +
                                           G<uint>(offs2 + cell * 4).get();
                if (G<uint>(0x0607ead8).get() == 2)
                    f_0602af3c(std::int32_t(list), verts2, G<ushort>(0x06089e96).get(), n2);
                else
                    f_0602a834(std::int32_t(list), verts2, G<ushort>(0x06089e96).get(), n2);
            }
        }
    }
    if ((G<uint>(0x0607ebc4).get() & 0x30000000u) != 0) return;
    switch (G<uint>(0x0607ead8).get()) {
    case 0: f_06017814(); break;
    case 1: f_06017cec(); break;
    case 2: f_06018166(); break;
    default: break;
    }
    f_06022140();
}

// 0x06006cdc: the track-cell walk for the course 0x0607ead8: the 11 x 11 cells around the view cell (its column and row from
// 0x06063df8 and 0x06063e00 shifted down 21 bits, the window clipped to the 0x3b-cell grid). Each cell's list index (a short
// at 0x002f0000 + the cell's offset + the 0x0f2 row step of the 0x0000ffff counter bits) gives two record lists, by the
// tables at 0x06062230 (the course's list pointers) and 0x06062260 (16 bytes per course), drawn by 0x0602b9e0 (course 2) or
// 0x0602abb8 with the count limited to 0x640 - 0x060620d4. The result is the last list's return value (the slave job 0x0600c170 returns it; nothing reads it).
// The flag passed to the writers is the word 0x06089e96 (mov.w, extu.w); the writers keep its low byte.
// The index's row step is 0xf2 bytes for each of the 16 values of bits 12-15 of (0x06063ef0 + 0x800); the 0x06006dac
// halfword is added as a signed offset.
int f_06006cdc() {
    wide::course_view();  // (read-only: the full draw distance's camera, game/wide.h)
    const std::uint32_t uVar10 = G<uint>(0x06063ef0).get() + 0x800;
    const std::uint32_t k = G<uint>(0x0607ead8).get();
    const std::uint32_t puVar8 = G<uint>(0x06062248 + 8 * k).get();
    const std::uint32_t puVar5 = G<uint>(0x06062248 + 8 * k + 4).get();
    const std::int32_t iVar2 = G<short>(0x06006dac).get();
    const std::uint32_t tbl = 0x06062260 + 16 * k;
    const std::int32_t iVar3 = G<int>(tbl).get();
    const std::int32_t iVar9 = G<int>(tbl + 4).get();
    const std::int32_t iVar6 = G<int>(tbl + 8).get();
    const std::int32_t iVar4 = G<int>(tbl + 12).get();
    const std::uint32_t uVar11 = (G<uint>(0x06063df8).get() + 0x4000000u) >> 21;
    const std::uint32_t uVar14 = (0x3ffffffu - G<uint>(0x06063e00).get()) >> 21;
    const std::int32_t iVar7 = std::int32_t(uVar14 * 0x40 + uVar11);

    std::uint32_t outer_begin = 0, outer_end = 0xb, inner_begin = 0, inner_end = 0xb;
    if (uVar14 < 0x3b) {
        if (uVar14 < 5) outer_begin = 5 - uVar14;
    } else {
        outer_end = 0x45 - uVar14;
    }
    if (uVar11 < 0x3b) {
        if (uVar11 < 5) inner_begin = 5 - uVar11;
    } else {
        inner_end = 0x45 - uVar11;
    }
    // The clamp of a cell's count to the records left in the list (0x640 - the running counter, as a short).
    auto clamp_count = [](std::int16_t n) {
        const std::int32_t counter = G<int>(0x060620d4).get();
        if (std::uint32_t(n + counter) > 0x63f) n = std::int16_t(0x640 - std::int16_t(counter));
        return n;
    };

    std::int32_t last = 0;  // r13: the last cell's index, or the last list's result
    for (; outer_begin < outer_end; ++outer_begin) {
        for (std::uint32_t c = inner_begin; c < inner_end; ++c) {
            last = std::int32_t((outer_begin * 0xb + c) * 2);
            const std::int16_t s1 = G<short>(0x002f0000u + std::uint32_t(last + iVar2) +
                                             ((uVar10 & 0xffffu) >> 12) * 0xf2u).get();
            if (s1 == 0) continue;
            const std::int32_t cell = (s1 + iVar7) * 2;
            std::int16_t sVar16 = G<short>(std::uint32_t(iVar3 + cell)).get();
            const std::int16_t sVar15 = G<short>(std::uint32_t(cell + iVar6)).get();
            // (Reported drawn unless the list's budget cuts its records: the host draws a cut cell whole.)
            const bool cut = (sVar16 > 0 && clamp_count(sVar16) != sVar16) ||
                             (sVar15 > 0 && std::uint32_t(std::max<int>(sVar16, 0) + sVar15 + G<int>(0x060620d4).get()) > 0x63f);
            if (!cut) wide::cell_drawn(std::uint32_t(s1 + iVar7));
            if (sVar16 > 0) {
                sVar16 = clamp_count(sVar16);
                const std::uint32_t list = G<uint>(0x06062230 + 8 * k).get() +
                                           G<uint>(std::uint32_t(iVar9 + (s1 + iVar7) * 4)).get();
                if (G<uint>(0x0607ead8).get() == 2)
                    last = std::int32_t(f_0602b9e0(std::int32_t(list), puVar8,
                                                   G<ushort>(0x06089e96).get(), sVar16));
                else
                    last = std::int32_t(f_0602abb8(std::int32_t(list), puVar8,
                                                   G<ushort>(0x06089e96).get(), sVar16));
            }
            if (sVar15 > 0) {
                const std::int16_t n = clamp_count(sVar15);
                const std::uint32_t list = G<uint>(0x06062230 + 8 * k + 4).get() +
                                           G<uint>(std::uint32_t(iVar4 + (s1 + iVar7) * 4)).get();
                if (G<uint>(0x0607ead8).get() == 2)
                    last = std::int32_t(f_0602b9e0(std::int32_t(list), puVar5,
                                                   G<ushort>(0x06089e96).get(), n));
                else
                    last = std::int32_t(f_0602abb8(std::int32_t(list), puVar5,
                                                   G<ushort>(0x06089e96).get(), n));
            }
        }
    }
    return last;
}

// 0x06006a9c: the rim of the same cell window as 0x06006cdc (cells with the column or row at -2, 2, or the window's
// -0x80 and 0x80 steps, one cell per 0x40 of the 64-cell rows): each cell's two lists are drawn as 0x06006cdc does, by
// 0x0602bdcc / 0x0602a214 for the first list and 0x0602b9e0 / 0x0602abb8 for the second (course 2 or not). The result is
// the last list's return value (the slave job 0x0600c170 returns it; nothing reads it).
int f_06006a9c() {
    wide::course_view();  // (read-only: the full draw distance's camera, game/wide.h)
    const std::uint32_t k = G<uint>(0x0607ead8).get();
    const std::uint32_t puVar6 = G<uint>(0x06062248 + 8 * k).get();
    const std::uint32_t puVar3 = G<uint>(0x06062248 + 8 * k + 4).get();
    const std::uint32_t tbl = 0x06062260 + 16 * k;
    const std::int32_t iVar1 = G<int>(tbl).get();
    const std::int32_t iVar7 = G<int>(tbl + 4).get();
    const std::int32_t iVar4 = G<int>(tbl + 8).get();
    const std::int32_t iVar2 = G<int>(tbl + 12).get();
    const std::uint32_t uVar8 = (G<uint>(0x06063df8).get() + 0x4000000u) >> 21;
    const std::uint32_t uVar10 = (0x3ffffffu - G<uint>(0x06063e00).get()) >> 21;

    std::int32_t iVar11 = -2, iStack_24 = -2, iStack_40 = 2, iStack_28 = 2;
    if (uVar10 < 0x3e) {
        if (uVar10 < 2) iVar11 = std::int32_t(0u - uVar10);
    } else {
        iStack_40 = std::int32_t(0x3fu - uVar10);
    }
    if (uVar8 < 0x3e) {
        if (uVar8 < 2) iStack_24 = std::int32_t(0u - uVar8);
    } else {
        iStack_28 = std::int32_t(0x3fu - uVar8);
    }

    std::int32_t iVar9 = 0;
    for (iVar11 = iVar11 * 64; iVar11 < iStack_40 * 64; iVar11 += 0x40) {
        for (std::int32_t iVar13 = iStack_24; iVar13 < iStack_28; ++iVar13) {
            // The rim test: the cell's row/column on the 0x80 steps, or at the -2 and 2 lines (iVar9 takes the value of
            // iVar13 on the way, as the SH-2 comparison does).
            iVar9 = iVar11;
            bool rim;
            if (iVar11 == -0x80 || iVar11 == 0x80) {
                rim = true;
            } else {
                iVar9 = iVar13;
                rim = iVar13 == -2 || iVar13 == 2;
            }
            if (!rim) continue;

            const std::int32_t iVar5 = std::int32_t(std::uint32_t(iVar11) + std::uint32_t(iVar13) + uVar10 * 0x40u + uVar8);
            std::int16_t sVar14 = G<short>(std::uint32_t(iVar1 + iVar5 * 2)).get();
            std::int16_t sVar12 = G<short>(std::uint32_t(iVar5 * 2 + iVar4)).get();
            if (std::uint32_t(std::max<int>(sVar14, 0) + std::max<int>(sVar12, 0) + G<int>(0x060620d4).get()) <= 0x63f)
                wide::cell_drawn(std::uint32_t(iVar5));  // (not when the budget cuts it: the host draws it whole)
            if (sVar14 > 0) {
                const std::int32_t counter = G<int>(0x060620d4).get();
                if (std::uint32_t(sVar14 + counter) > 0x63f) sVar14 = std::int16_t(0x640 - std::int16_t(counter));
                const std::uint32_t list = G<uint>(0x06062230 + 8 * k).get() +
                                           G<uint>(std::uint32_t(iVar7 + iVar5 * 4)).get();
                if (G<uint>(0x0607ead8).get() == 2)
                    iVar9 = std::int32_t(f_0602bdcc(std::int32_t(list), std::int32_t(puVar6),
                                                    G<ushort>(0x06089e96).get(), sVar14));
                else
                    iVar9 = std::int32_t(f_0602a214(std::int32_t(list), std::int32_t(puVar6),
                                                    G<ushort>(0x06089e96).get(), sVar14));
            }
            if (sVar12 > 0) {
                const std::int32_t counter = G<int>(0x060620d4).get();
                if (std::uint32_t(sVar12 + counter) > 0x63f) sVar12 = std::int16_t(0x640 - std::int16_t(counter));
                const std::uint32_t list = G<uint>(0x06062230 + 8 * k + 4).get() +
                                           G<uint>(std::uint32_t(iVar2 + iVar5 * 4)).get();
                if (G<uint>(0x0607ead8).get() == 2)
                    iVar9 = std::int32_t(f_0602b9e0(std::int32_t(list), puVar3, G<ushort>(0x06089e96).get(), sVar12));
                else
                    iVar9 = std::int32_t(f_0602abb8(std::int32_t(list), puVar3,
                                                    G<ushort>(0x06089e96).get(), sVar12));
            }
        }
    }
    return iVar9;
}

}  // namespace spe::game
