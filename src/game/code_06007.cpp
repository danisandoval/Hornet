// 0x06007000-0x06007FFF.
#include "game/functions.h"
#include "game/game.h"
#include "game/rate.h"
#include "game/wide.h"

namespace spe::game {

namespace {

// The body 0x06007658 and 0x06007790 share (they differ in where the four values come from).
void register_entry(ushort index, ushort size, ushort value, std::uint32_t source) {
    if (index == 10) G<uint>(0x06063f60) = G<uint>(0x0606a4ec) * 8 + G<uint>(0x06063f5c);
    const std::uint32_t height = (size >> 8) & 0x3f;
    const std::uint32_t width = size & 0xff;
    const std::uint32_t n = G<uint>(0x0606a4f4);
    G<ushort>(0x060684ec + std::uint32_t(index) * 2) = ushort(n);
    G<uint>(0x06063f64 + n * 8) = G<uint>(0x0606a4ec).get();
    if (index == 13 || index == 14 || index == 15) {
        const ushort quotient = ushort(f_06034fe0(3, int(width)));
        G<ushort>(0x06063f68 + n * 8) = ushort(quotient | (size & 0x3f00));
        G<uint>(0x0606a4f0) = G<uint>(0x0606a4ec).get();
    } else {
        G<ushort>(0x06063f68 + n * 8) = size;
    }
    G<ushort>(0x06063f6a + n * 8) = value;
    f_06028654(Ptr<byte>(source), Ptr<byte>(G<uint>(0x0606a4ec) * 8 + G<uint>(0x06063f5c)));
    G<uint>(0x0606a4f4) = n + 1;
    G<uint>(0x0606a4ec) += (height * width) >> 1;
}

}  // namespace

// 0x06007268: the vblank-out handler (SCU vector 0x41). Counts the fields of the current frame; once the scene's
// minimum field count (the byte at 0x06059f58 + scene) is reached and the vblank-in handler armed the swap
// (0x06063f58), changes the VDP1 frame (FBCR | 3) and clears the frame flag, which ends the frame wait.
void f_06007268() {
    G<int>(0x06059f44) += 1;
    G<int>(0x06059f54) = 3;
    f_06005198();
    // (At 60 a 20 Hz scene's frame ends after one field: the host's rate, game/rate.h; never in game RAM.)
    const int fields = rate::one_field() ? 1 : G<byte>(0x06059f58 + G<uint>(0x0605ad10).get()).get();
    if (G<int>(0x06059f44).get() >= fields && G<int>(0x06063f58).get() != 0) {
        G<ushort>(0x25d00002) = ushort(G<ushort>(0x060a4c92).get() | 3);
        G<int>(0x060635c4) = 0;
        G<int>(0x06063f58) = 0;
        rate::end_step();
    }
    G<int>(0x06059f54) = 4;
}

// 0x0600736c: race screen set-up (called when a course loads): the library state at 0x0606a4ec/f4 set, the screen
// block 0x06039250 gives (pointer at 0x06063f5c), a 0x160 x 0xe0 area (0x060393fc), then data copied into that block:
// 0x3c0 bytes from 0x002a0000 at the entry for the page (0x06059ffc * 8), 0x80 more from 0x06059f78 at +0x300 when bit
// 0 of 0x0607eab8 is set, and 0x60 bytes from 0x0605a018 at its start with 0x8000 after them; then 0x0602382c runs
// and the compressed data at 0x002a3457 is unpacked to 0x0606b178.
void f_0600736c() {
    G<uint>(0x0606a4f4) = 0;
    G<uint>(0x0606a4ec) = 0x2468;
    f_06039250(Ptr<int>(0x06063f5c));
    f_0603931c(0, 2, 0);
    f_060393fc(0, 0, 0, 0x15f, 0xdf);
    f_06038e54(0xffff);
    f_06012e00();
    const std::uint32_t list = G<uint>(0x06063f5c);
    const std::uint32_t entry = list + G<uint>(0x06059ffc) * 8;
    f_0602761e(int(entry), 0x002a0000, 0x3c0);
    if ((G<uint>(0x0607eab8) & 1) != 0) f_0602761e(int(entry + 0x300), 0x06059f78, 0x80);
    f_0602766c(list, 0x0605a018, 0x60);
    G<uint>(0x0605a008) = 3;
    G<ushort>(list + 0x60) = 0x8000;
    f_0602382c();
    f_06028654(Ptr<byte>(0x002a3457), Ptr<byte>(0x0606b178));
    f_06026ce0();
}

// 0x06007540: registers entry `index` as a copy of entry `source`'s slot (the tables at 0x06063f64: address, size
// word) with the third word `value`; the entry counts at 0x0606a4f4 and the index table at 0x060684ec follow.
void f_06007540(uint index, uint source, undefined2 value) {
    const std::uint32_t n = G<uint>(0x0606a4f4);
    const std::uint32_t from = G<ushort>(0x060684ec + (source & 0xffff) * 2);
    G<ushort>(0x060684ec + (index & 0xffff) * 2) = ushort(n);
    G<uint>(0x06063f64 + n * 8) = G<uint>(0x06063f64 + from * 8).get();
    G<ushort>(0x06063f68 + n * 8) = G<ushort>(0x06063f68 + from * 8).get();
    G<ushort>(0x06063f6a + n * 8) = value;
    G<uint>(0x0606a4f4) = n + 1;
}

// 0x06007590: registers entry `rec[0]` as a copy of entry `rec[1]`'s slot (as 0x06007540), with the third word
// `rec[2]` (plus 4 * `shift` when the source entry is 13 or above).
void f_06007590(Ptr<ushort> rec, short shift) {
    const std::uint32_t n = G<uint>(0x0606a4f4);
    const std::uint32_t from = G<ushort>(0x060684ec + std::uint32_t(rec[1].get()) * 2);
    G<ushort>(0x060684ec + std::uint32_t(rec[0].get()) * 2) = ushort(n);
    G<uint>(0x06063f64 + n * 8) = G<uint>(0x06063f64 + from * 8).get();
    G<ushort>(0x06063f68 + n * 8) = G<ushort>(0x06063f68 + from * 8).get();
    const ushort third = rec[1] < 0xd ? rec[2].get() : ushort(rec[2] + shift * 4);
    G<ushort>(0x06063f6a + n * 8) = third;
    G<uint>(0x0606a4f4) = n + 1;
}

// 0x06007658: registers entry `index` in the lists: the slot offset 0x0606a4ec (in 8-byte units of the VDP1 block at
// 0x06063f5c) goes to the entry table at 0x06063f64 with the size word `size` (height << 8 | width: 0x3f00 / 0xff
// masks) and `value`; the index table 0x060684ec maps the index to the entry. Entry 10 also records its address in
// 0x06063f60; entries 13 to 15 get their width divided by 3 into the size word (0x06034fe0) and record the slot in
// 0x0606a4f0. The data at `source` is unpacked (0x06028654) to the slot, and the offset advances by the area / 2.
void f_06007658(ushort index, ushort size, undefined2 value, undefined4 source) {
    register_entry(index, size, value, source);
}

// 0x06007790: 0x06007658 with the values from a 12-byte record: index, size word, third word (+ 4 * `shift`), and the
// source address at +8 plus `base`.
void f_06007790(Ptr<ushort> rec, short shift, int base) {
    register_entry(rec[0], rec[1], ushort(rec[2] + shift * 4), G<uint>(rec.addr + 8) + std::uint32_t(base));
}

// 0x060078dc: the end of the frame's drawing. The slave's polygon records (from index 600: 0x0608e460 and its sort keys
// 0x0606a9a8; the slave's count is 0x060620d4 - 600) are appended to the master's (0x0608ac20 and the keys 0x0606a4f8,
// count 0x060620d0) when the master's count is below 600 (unsigned; the copies move at least one word / halfword even
// for no records); the keys are radix sorted into an index list (0x0602c494). The first command (the frame's
// set-up, 0x0605a018 + 32 * the word 0x0605a016) goes to the VDP1 command table (*0x06063f5c) by SCU DMA; the commands
// are built at 0x0606bdfc (0x06007bcc, the pointer 0x060785fc, the count 0x0605a008 counting the first); after the wait
// for the VDP1 (0x060394c2; 0x0605a00c set meanwhile) they go behind it by DMA and an end command (0x8000) closes the
// table. 0x0605b6d8 gets 0x20000004 (and 0x08000000 when 0x0607eae0 is 0); 0x06026ce0 resets the master's matrix
// stack; the counts are cleared, the slave's count set to 600 again, and 0x06059f44 moves to 0x0606bdf8.
void f_060078dc() {
    const std::uint32_t master_count = G<uint>(0x060620d0).get();  // (the widescreen capture's, wide::seal)
    G<uint>(0x060620d4) = G<uint>(0x060620d4).get() - 600;
    if (G<uint>(0x060620d0).get() < 600) {
        const std::uint32_t d0 = G<uint>(0x060620d0).get(), d4 = G<uint>(0x060620d4).get();
        f_06027630(int(0x0608ac20 + std::uint32_t(std::uint16_t((d0 & 0xffff) * 0x18))), 0x0608e460, int(d4 * 0x18));
        f_0602761e(int(0x0606a4f8 + d0 * 2), 0x0606a9a8, int(d4 * 2));
    }
    G<uint>(0x060620d0) = G<uint>(0x060620d0).get() + G<uint>(0x060620d4).get();
    G<uint>(0x060620d4) = 600;
    f_0602c494(G<uint>(0x060620d0).get(), P<ushort>(0x0606a4f8));
    f_0602766c(G<uint>(0x06063f5c).get(),
               0x0605a018 + std::uint32_t(std::int32_t(G<short>(0x0605a016).get()) * 0x20), 0x20);
    G<uint>(0x060785fc) = 0x0606bdfc;
    G<uint>(0x0605a008) = G<uint>(0x0605a008).get() + 1;
    f_06007bcc();
    wide::seal(master_count);  // (read-only; the widescreen and modern capture, game/wide.h)
    G<uint>(0x0605a00c) = 1;
    f_060394c2();
    f_0602766c(G<uint>(0x06063f5c).get() + 0x20, 0x0606bdfc, (G<uint>(0x0605a008).get() - 1) * 0x20);
    G<ushort>(G<uint>(0x0605a008).get() * 0x20 + G<uint>(0x06063f5c).get()) = 0x8000;
    G<uint>(0x0605b6d8) = G<uint>(0x0605b6d8).get() | 0x20000004;
    if (G<uint>(0x0607eae0).get() == 0) G<uint>(0x0605b6d8) = G<uint>(0x0605b6d8).get() | 0x08000000;
    G<uint>(0x0605a00c) = 0;
    // The frame point (sat/snapshot.h): these 20 Hz handlers end with this call (the attract race 3, the race intro
    // 0xf, the race 0x11, the goal 0x15, the ending 0x17, the race end 0x19), so a snapshot taken during this wait
    // goes on with the wait's rest, this function's tail and the main loop (game.cpp). The pit stop 0x1d has work
    // after the call, the pause 0x13 another frame end.
    const std::uint32_t handler = G<uint>(0x0607ebc0).get();
    if (handler == 3 || handler == 0xf || handler == 0x11 || handler == 0x15 || handler == 0x17 || handler == 0x19)
        sat::machine().frame_point = 0x060078dc;
    f_06026ce0();
    frame_end_tail();
}

// 0x060078dc's work after its frame wait.
void frame_end_tail() {
    sat::machine().frame_point = 0;
    G<uint>(0x060620d0) = 0;
    G<uint>(0x0605a008) = 0;
    G<uint>(0x0606bdf8) = G<uint>(0x06059f44).get();
    G<uint>(0x06059f44) = 0;
}

// 0x06007a50: the speedometer needle, a polygon (record 0x06078604, colour 0xa3ff) appended to the command list:
// its angle is 0x7000 + the camera object's speed (+0xe4, at most 0x2134) x 0xd1b7 (16.16); with s and c from
// 0x06027358, its four corners are (-0x97 s, 0x97 c), (2 c - 0x90 s, 2 s + 0x90 c), (-0x89 s, 0x89 c),
// (-2 c - 0x90 s, -2 s + 0x90 c) (16.16, high words by 0x0602754c), offset by (8, 0x34), or (8, 0x24) when the byte
// 0x06085ff4 is set.
void f_06007a50() {
    std::int32_t speed = G<int>(G<uint>(0x0607e944).get() + 0xe4).get();
    if (speed > 0x2134) speed = 0x2134;
    const int angle = int(f_06027552(speed, 0xd1b7)) + 0x7000;
    const short dy = G<byte>(0x06085ff4).get() == 0 ? 0x34 : 0x24;
    SatStack frame;
    const auto sc = frame.alloc<undefined4>(2);
    f_06027358(angle, sc, sc + 1);
    const int a = int(sc[0].get()), b = int(sc[1].get());
    auto mul = [](int x, int y) { return int(f_06027552(x, y)); };
    auto hi = [](int v) { return short(f_0602754c(undefined4(v))); };
    const std::uint32_t rec = 0x06078604;
    G<short>(rec + 8) = short(hi(-mul(0x970000, a)) + 8);
    G<short>(rec + 10) = short(hi(mul(0x970000, b)) + dy);
    G<short>(rec + 12) = short(hi(mul(0x20000, b) - mul(0x900000, a)) + 8);
    G<short>(rec + 14) = short(hi(mul(0x20000, a) + mul(0x900000, b)) + dy);
    G<short>(rec + 16) = short(hi(-mul(0x890000, a)) + 8);
    G<short>(rec + 18) = short(hi(mul(0x890000, b)) + dy);
    G<short>(rec + 20) = short(hi(mul(int(0xfffe0000), b) - mul(0x900000, a)) + 8);
    G<short>(rec + 22) = short(hi(mul(int(0xfffe0000), a) + mul(0x900000, b)) + dy);
    G<ushort>(rec + 6) = 0xa3ff;
    f_060280c4(int(rec), P<undefined2>(G<uint>(0x060785fc).get()));
    G<uint>(0x0605a008) = G<uint>(0x0605a008).get() + 1;
    G<uint>(0x060785fc) = G<uint>(0x060785fc).get() + 0x20;
}

// 0x06007bcc: builds the VDP1 commands of the sorted polygon list: 0x06078620 = 0, 0x0607861c = bit 3 of the word
// 0x06063da0; for each index in 0x0606a4f8 (count 0x060620d0, read back from 0x06078620 = 0 at the start), the 24-byte
// record at 0x0608ac20 is written at the command pointer 0x060785fc (+0x20 each) as a plain polygon of colour 0x8000
// (0x060281b8) when its word +6 is 9, else as a textured command (0x060280f8). The count 0x0605a008 grows by the
// number; in the modes 0x20228000 of 0x0607ebc4 the HUD (0x060333d8) and the speedometer needle (0x06007a50) follow;
// then the queued records (0x06011dc0) and the scene 0x15/0x19 extras (0x060171ac, a tail call).
void f_06007bcc() {
    G<uint>(0x06078620) = 0;
    G<uint>(0x0607861c) = (G<ushort>(0x06063da0).get() & 8) != 0 ? 1u : 0u;
    for (std::uint32_t i = G<uint>(0x06078620).get(); i < G<uint>(0x060620d0).get(); ++i) {
        const std::uint32_t idx = G<ushort>(0x0606a4f8 + i * 2).get();
        const std::uint32_t rec = 0x0608ac20 + std::uint32_t(std::uint16_t(idx * 0x18));
        const auto cmd = P<undefined2>(G<uint>(0x060785fc).get());
        if (G<ushort>(rec + 6).get() == 9) f_060281b8(int(rec), cmd, 0x8000);
        else f_060280f8(int(rec), cmd);
        G<uint>(0x060785fc) = G<uint>(0x060785fc).get() + 0x20;
    }
    G<uint>(0x0605a008) = G<uint>(0x0605a008).get() + G<uint>(0x060620d0).get();
    if ((G<uint>(0x0607ebc4).get() & 0x20228000) != 0) {
        f_060333d8(0, 0, 0, 0);
        f_06007a50();
    }
    f_06011dc0();
    f_060171ac();
}

// 0x06007e08 (r4 = four projected points, x and y longwords, r5 = their four range flags): the screen clipper of a
// polygon with one point out of range. Each point is marked inside when x is within -167..167 and y within -126..80;
// if the out-of-range point's two neighbours are marked alike, the one with the lesser y of the pair is marked inside
// (the previous one on a tie) and the other not. The point is then pulled a quarter of the way towards its next neighbour (or the previous one when
// only that one is marked), (3 * own + neighbour) >> 2 (arithmetic), until it is within -405..405 in x and -405..305 in
// y. The result (a mark) is not read by the writers.
ushort f_06007e08(Ptr<int> param_1, Ptr<short> param_2) {
    const std::uint32_t p = param_1.addr, f = param_2.addr;
    auto px = [&](std::uint32_t i) { return G<int>(p + 8 * i); };
    auto py = [&](std::uint32_t i) { return G<int>(p + 8 * i + 4); };
    ushort in[4];
    for (std::uint32_t i = 0; i < 4; ++i) {
        const std::int32_t x = px(i).get(), y = py(i).get();
        in[i] = (x > -0xa8 && x < 0xa8 && y > -0x7f && y < 0x51) ? 1 : 0;
    }
    // The out-of-range point (the first flagged of 0-2, else 3) and its neighbours.
    std::uint32_t o = 3;
    for (std::uint32_t i = 0; i < 3; ++i) {
        if (G<ushort>(f + 2 * i).get() != 0) {
            o = i;
            break;
        }
    }
    const std::uint32_t next = (o + 1) & 3, prev = (o + 3) & 3;
    if (in[next] == in[prev]) {
        // The neighbour with the lesser y (screen y grows downwards) is the one marked; a tie marks prev.
        const bool next_marked = py(next).get() < py(prev).get();
        in[next] = next_marked ? 1 : 0;
        in[prev] = next_marked ? 0 : 1;
    }
    auto pull = [](std::int32_t own, std::int32_t to) {
        return std::int32_t(std::uint32_t(own) * 3u + std::uint32_t(to)) >> 2;
    };
    ushort result;
    for (;;) {
        result = in[prev];
        if (in[next] != 0) {
            px(o) = pull(px(o).get(), px(next).get());
            py(o) = pull(py(o).get(), py(next).get());
            result = in[next];
        } else if (in[prev] != 0) {
            px(o) = pull(px(o).get(), px(prev).get());
            py(o) = pull(py(o).get(), py(prev).get());
        }
        const std::int32_t x = px(o).get(), y = py(o).get();
        if (x >= -0x195 && x <= 0x195 && y >= -0x195 && y <= 0x131) return result;
    }
}

}  // namespace spe::game
