// 0x06022000-0x06022FFF.
#include "game/functions.h"
#include "game/rate.h"

namespace spe::game {

namespace {

// A projected point (x, y longwords at +8 * i) of the screen clippers.
Ref<int> point_x(std::uint32_t p, std::uint32_t i) { return G<int>(p + 8 * i); }
Ref<int> point_y(std::uint32_t p, std::uint32_t i) { return G<int>(p + 8 * i + 4); }

// Within -405..405 in x and -405..305 in y.
bool in_box(std::uint32_t p, std::uint32_t i) {
    const std::int32_t x = point_x(p, i).get(), y = point_y(p, i).get();
    return x > -0x196 && x < 0x196 && y > -0x196 && y < 0x132;
}

// Pulls point i a quarter of the way towards point j: (3 * own + other) >> 2 (arithmetic), x then y; then in_box.
bool pull_point(std::uint32_t p, std::uint32_t i, std::uint32_t j) {
    auto pull = [](std::int32_t own, std::int32_t to) {
        return std::int32_t(std::uint32_t(own) * 3u + std::uint32_t(to)) >> 2;
    };
    point_x(p, i) = pull(point_x(p, i).get(), point_x(p, j).get());
    point_y(p, i) = pull(point_y(p, i).get(), point_y(p, j).get());
    return in_box(p, i);
}

// 0x06022140's ground probe: (x, 0x3e80000, z) at `vec`, the face under it into `face`; false (and the entry's x set
// to 0x4e200000, parked far away) when no face was found (y still 0x3e80000) or the face has flag 0x80.
bool scenery_ground(std::uint32_t e, Ptr<int> vec, Ptr<undefined2> face) {
    G<int>(vec.addr + 4) = 0x3e80000;
    f_06027ede(f_06006838(G<int>(vec.addr).get(), G<int>(vec.addr + 8).get()), vec, face);
    if (G<int>(vec.addr + 4).get() == 0x3e80000 ||
        (G<uint>(0x060a6000 + std::uint32_t(std::uint16_t(G<undefined2>(face.addr).get())) * 0x34).get() & 0x80) != 0) {
        G<int>(e) = 0x4e200000;
        return false;
    }
    return true;
}

// The height lift by kind: +0x100, then +0x13333 for kind 3 and +0xcccc for kind 4 (the listing adds them in turn at
// 0x0602229a-0x060222c8, 0x060225d6-0x060225fe and 0x060226de-0x06022708; the decompiler folds kind 3 into one
// +0x13433).
int lift(int y, std::uint32_t kind) {
    y += 0x100;
    if (kind == 3) y += 0x13333;
    if (kind == 4) y += 0xcccc;
    return y;
}

}  // namespace

// 0x06022140: the master's scenery objects that hop (birds and the like): for each of the *0x06089e24 entries (24
// bytes at 0x060897d0: x, y (0 = on the ground), z, step x, step z (16.16), angles z/y as words at +0x14/+0x16), with
// its kind at 0x060895a0 and state at 0x0608962c, an entry within 0x6a0000 of the camera object (*0x0607e944, x +0x10,
// z +0x18) in both axes is drawn. State 0 and further than its kind's distance (0x06050788; the larger axis plus a
// quarter of the smaller, unsigned): stands on the ground (or at its y when set). State 0 within that distance: starts
// a hop (state 1; speed from the object's +0xc scaled by 0x06089e08[kind] and its own +8 (> 70, > 30, else); heading
// from the object's +0x28 offset by +-0x1c0; a sound command) and goes on as state 1. State 1: while the step counter
// 0x060896b8 is below 40, moves by its step, takes its height from the path table (8-byte entries at 0x06089b18, or
// 0x06089c58 for kinds 3/4: height scaled by 0x06089744, two angle steps) and counts; at 40 it lands (state 0). An entry
// with no ground face (or a face with flag 0x80) is parked at x = 0x4e200000. Drawn with the kind's model (0x06089d98/
// 0x06089db4, 0x06089dd0/0x06089dec) through 0x06031d8c and 0x06031a28 with the flag word 0x06089e98.
// The position x, y, z and the face index are stack locals that survive the loop: a state other than 0/1 (never
// written by the game) would draw with the previous entry's values; here they start at 0.
void f_06022140() {
    const std::uint32_t obj = G<uint>(0x0607e944).get();
    SatStack frame;
    const auto face = frame.alloc<undefined2>(2);
    const auto vec = frame.alloc<int>(3);
    auto x = [&]() { return G<int>(vec.addr); };
    auto y = [&]() { return G<int>(vec.addr + 4); };
    auto z = [&]() { return G<int>(vec.addr + 8); };
    for (std::uint32_t i = 0; i < G<uint>(0x06089e24).get(); ++i) {
        const std::uint32_t e = 0x060897d0 + std::uint32_t(std::int32_t(std::int16_t(std::int16_t(i) * 0x18)));
        Ref<int> kind_ref = G<int>(0x060895a0 + 4 * i);
        Ref<int> state = G<int>(0x0608962c + 4 * i);
        Ref<uint> step = G<uint>(0x060896b8 + 4 * i);
        Ref<int> scale = G<int>(0x06089744 + 4 * i);
        std::int32_t dx = G<int>(e).get() - G<int>(obj + 0x10).get();
        if (dx < 0) dx = G<int>(obj + 0x10).get() - G<int>(e).get();
        std::int32_t dz = G<int>(e + 8).get() - G<int>(obj + 0x18).get();
        if (dz < 0) dz = G<int>(obj + 0x18).get() - G<int>(e + 8).get();
        if (dx >= 0x6a0000 || dz >= 0x6a0000) continue;
        bool hop = false;
        if (state.get() == 0) {
            const std::uint32_t dist = std::uint32_t(dz < dx ? dx + (dz >> 2) : (dx >> 2) + dz);
            if (G<uint>(0x06050788 + 4 * std::uint32_t(kind_ref.get())).get() < dist) {
                x() = G<int>(e).get();
                z() = G<int>(e + 8).get();
                if (G<int>(e + 4).get() == 0) {
                    if (!scenery_ground(e, vec, face)) continue;
                    y() = lift(y().get(), std::uint32_t(kind_ref.get()));
                } else {
                    y() = G<int>(e + 4).get();
                }
            } else {
                state = 1;
                G<int>(e + 4) = 0;
                const std::uint32_t kind = std::uint32_t(kind_ref.get());
                const int speed = int(f_06027552(G<int>(obj + 0xc).get(), G<int>(0x06089e08 + 4 * kind).get()));
                int scaled;
                const int pace = G<int>(obj + 8).get();
                if (pace > 70) {
                    scaled = int(f_06027552(speed, 0x14ccc));
                    scale = scaled;
                    step = (kind == 0 || kind == 3 || kind == 4) ? 0u : 4u;
                } else if (pace > 30) {
                    scaled = int(f_06027552(speed, 0x14ccc));
                    scale = int(f_06027552(G<int>(obj + 0xc).get(), 0x30000));
                    step = (kind == 3 || kind == 4) ? 14u : 4u;
                } else {
                    scaled = int(f_06027552(speed, 0x13333)) + 0x2000;
                    scale = 0x20000;
                    step = (kind == 3 || kind == 4) ? 14u : 22u;
                }
                const int angle = G<int>(obj + 0x28).get() + int(G<uint>(obj + 8).get() & 1) * 0x380 - 0x1c0;
                if (kind == 3 || kind == 4) scale = 0x18000;
                G<short>(e + 0x14) = 0;
                G<short>(e + 0x16) = short(G<int>(obj + 0x28).get());
                f_06027358(angle, P<undefined4>(e + 0xc), P<undefined4>(e + 0x10));
                G<int>(e + 0xc) = int(f_06027552(scaled, G<int>(e + 0xc).get()));
                G<int>(e + 0x10) = int(f_06027552(scaled, G<int>(e + 0x10).get()));
                f_0601d5f4(0, kind == 0 ? 0xae110bffu : 0xae110dffu);
                hop = true;
            }
        } else if (state.get() == 1) {
            hop = true;
        }
        if (hop) {
            const std::uint32_t kind = std::uint32_t(kind_ref.get());
            if (step.get() < 40) {
                const std::uint32_t path = (kind == 3 || kind == 4) ? 0x06089c58u : 0x06089b18u;
                // At 60 (D0007 step 10) the hop moves and turns by thirds, its height between the last row and this
                // one ((sub + 1) / 3 of the way: sub-step 2 at the row, the tick's own), and the row counts on the
                // tick's last sub-step.
                G<int>(e) = G<int>(e).get() - rate::third(G<int>(e + 0xc).get());
                G<int>(e + 8) = G<int>(e + 8).get() + rate::third(G<int>(e + 0x10).get());
                x() = G<int>(e).get();
                z() = G<int>(e + 8).get();
                if (!scenery_ground(e, vec, face)) {
                    step = 0;
                    state = 0;
                    continue;
                }
                const std::uint32_t row = path + step.get() * 8;
                int height = G<int>(row).get();
                if (rate::thirds() && step.get() > 0) {
                    const int was = G<int>(row - 8).get();
                    height = was + int((std::int64_t(height) - was) * (rate::sub() + 1) / 3);
                }
                y() = y().get() + int(f_06027552(scale.get(), height));
                y() = lift(y().get(), kind);
                G<short>(e + 0x14) = short(G<short>(e + 0x14).get() + rate::third(G<short>(row + 4).get()));
                G<short>(e + 0x16) = short(G<short>(e + 0x16).get() + rate::third(G<short>(row + 6).get()));
                if (rate::last()) step = step.get() + 1;
            } else {
                x() = G<int>(e).get();
                z() = G<int>(e + 8).get();
                if (!scenery_ground(e, vec, face)) {
                    step = 0;
                    state = 0;
                    continue;
                }
                y() = lift(y().get(), kind);
                step = 0;
                state = 0;
            }
        }
        f_06026dbc();
        f_06026e2e(uint(x().get()), uint(y().get()), uint(z().get()));
        f_06026ede(G<short>(e + 0x16).get());
        f_06026e94(G<short>(e + 0x14).get());
        const std::uint32_t kind = std::uint32_t(G<int>(0x060895a0 + 4 * i).get());
        f_06031d8c(Ptr<uint>(G<uint>(0x06089d98 + 4 * kind).get()), G<int>(0x06089db4 + 4 * kind).get());
        f_06031a28(G<int>(0x06089dd0 + 4 * kind).get(), G<ushort>(0x06089e98).get(),
                   G<int>(0x06089dec + 4 * kind).get());
        f_06026df8();
    }
}

// 0x06022820 (r4 = four projected points, r5 = their four range flags): the screen clipper of a polygon with two points
// out of range. In passes over the points 0-3, each one still out (a working copy of the flags) is pulled a quarter of
// the way towards its next neighbour when that one's flag is clear, else towards its previous one when that one's is
// clear (else it stays), and its copy flag clears once it is within -405..405 / -405..305. The passes repeat until no
// copy flag is left. r0 (a leftover) is not read by the writers; 0 is returned.
int f_06022820(Ptr<int> param_1, Ptr<short> param_2) {
    const std::uint32_t p = param_1.addr, f = param_2.addr;
    std::int16_t left[4];
    for (std::uint32_t i = 0; i < 4; ++i) left[i] = G<short>(f + 2 * i).get();
    do {
        for (std::uint32_t i = 0; i < 4; ++i) {
            if (G<short>(f + 2 * i).get() == 0 || left[i] == 0) continue;
            const std::uint32_t next = (i + 1) & 3, prev = (i + 3) & 3;
            if (G<short>(f + 2 * next).get() == 0) {
                if (pull_point(p, i, next)) left[i] = 0;
            } else if (G<short>(f + 2 * prev).get() == 0) {
                if (pull_point(p, i, prev)) left[i] = 0;
            } else if (in_box(p, i)) {
                left[i] = 0;
            }
        }
    } while (left[0] != 0 || left[1] != 0 || left[2] != 0 || left[3] != 0);
    return 0;
}

// 0x06022ae0 (r4 = four projected points, r5 = their four range flags): the screen clipper of a polygon with three
// points out of range. The point in range (the first clear flag of 0-2, else 3) is the anchor; in passes, each other
// point still out (a working copy of the flags) is pulled a quarter of the way towards it, in order 0-3, until it is
// within -405..405 / -405..305.
void f_06022ae0(Ptr<int> param_1, Ptr<short> param_2) {
    const std::uint32_t p = param_1.addr, f = param_2.addr;
    std::int16_t left[4];
    for (std::uint32_t i = 0; i < 4; ++i) left[i] = G<short>(f + 2 * i).get();
    std::uint32_t anchor = 4;
    for (std::uint32_t i = 0; i < 4; ++i) {
        if (G<short>(f + 2 * i).get() == 0) {
            anchor = i;
            break;
        }
    }
    do {
        if (anchor < 4) {
            for (std::uint32_t i = 0; i < 4; ++i) {
                if (i == anchor || left[i] == 0) continue;
                if (pull_point(p, i, anchor)) left[i] = 0;
            }
        }
    } while (left[0] != 0 || left[1] != 0 || left[2] != 0 || left[3] != 0);
}

}  // namespace spe::game
