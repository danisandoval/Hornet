// 0x0602a000-0x0602AFFF.
#include <algorithm>
#include <array>
#include <map>

#include "game/fixed.h"
#include "game/functions.h"
#include "game/poly_writers.h"
#include "game/wide.h"

namespace spe::game {

namespace poly {

namespace {

struct V3 {
    std::int32_t x, y, z;
};

// The matrix on a stack (the slave's pointer 0x0608a52c, the master's 0x06089edc): three 12-byte rows, the translation
// at +0x24.
std::uint32_t matrix(std::uint32_t pointer) { return G<uint>(pointer).get(); }

// mac.l over a row: the middle 32 bits of the 64-bit sum (the MAC wraps at 64 bits with S = 0).
std::int32_t row_dot(std::uint32_t m, std::uint32_t row, const V3& v) {
    std::uint64_t sum = 0;
    sum += std::uint64_t(std::int64_t(v.x) * G<int>(m + 12 * row).get());
    sum += std::uint64_t(std::int64_t(v.y) * G<int>(m + 12 * row + 4).get());
    sum += std::uint64_t(std::int64_t(v.z) * G<int>(m + 12 * row + 8).get());
    return sh2::mid(std::int64_t(sum));
}

std::int32_t dot3(const V3& a, const V3& b) {
    std::uint64_t sum = 0;
    sum += std::uint64_t(std::int64_t(a.x) * b.x);
    sum += std::uint64_t(std::int64_t(a.y) * b.y);
    sum += std::uint64_t(std::int64_t(a.z) * b.z);
    return sh2::mid(std::int64_t(sum));
}

V3 load3(std::uint32_t a) { return {G<int>(a).get(), G<int>(a + 4).get(), G<int>(a + 8).get()}; }
void store3(std::uint32_t a, const V3& v) {
    G<int>(a) = v.x;
    G<int>(a + 4) = v.y;
    G<int>(a + 8) = v.z;
}

// A vertex by index: 12-byte vertices are three longwords; 6-byte ones are three shorts shifted up 11 bits, widened into
// the scratch buffer first (the transform reads them from there).
V3 fetch(bool short_vertices, std::uint32_t scratch, std::uint32_t vertices, std::int32_t index) {
    if (!short_vertices) return load3(vertices + std::uint32_t(index) * 12u);
    const std::uint32_t a = vertices + std::uint32_t(index) * 6u;
    const V3 v{std::int32_t(std::uint32_t(std::int32_t(G<short>(a).get())) << 11),
               std::int32_t(std::uint32_t(std::int32_t(G<short>(a + 2).get())) << 11),
               std::int32_t(std::uint32_t(std::int32_t(G<short>(a + 4).get())) << 11)};
    store3(scratch, v);
    return v;
}

// The same vertex without the scratch store (the widescreen capture's reads only).
V3 fetch_read(bool short_vertices, std::uint32_t vertices, std::int32_t index) {
    if (!short_vertices) return load3(vertices + std::uint32_t(index) * 12u);
    const std::uint32_t a = vertices + std::uint32_t(index) * 6u;
    return {std::int32_t(std::uint32_t(std::int32_t(G<short>(a).get())) << 11),
            std::int32_t(std::uint32_t(std::int32_t(G<short>(a + 2).get())) << 11),
            std::int32_t(std::uint32_t(std::int32_t(G<short>(a + 4).get())) << 11)};
}

// The back-face test of a record: its normal rotated by the matrix (no translation) is stored at `normal`; the record
// is kept when the dot product of the first vertex in camera space with it is positive.
bool front_facing(std::uint32_t m, std::uint32_t rec, std::uint32_t normal, const V3& v0) {
    const V3 n0 = load3(rec);
    const V3 n{row_dot(m, 0, n0), row_dot(m, 1, n0), row_dot(m, 2, n0)};
    store3(normal, n);
    return dot3(v0, n) > 0;
}

// The perspective divide on the division unit: q = (0xa0 << 32) / z, then x * q and -y * q (high words).
void project(const V3& c, std::int32_t& sx, std::int32_t& sy) {
    const std::int32_t q = sh2::div64(std::int64_t(0xa0) << 32, c.z);
    sx = sh2::mul_high(c.x, q);
    sy = sh2::mul_high(std::int32_t(0u - std::uint32_t(c.y)), q);
}

// The sort key by mode (the writers' jump tables): 0 the four depths' sum shifted right by two (logical), 1 the
// least, 2 the greatest, 3 the greatest + 0x10000, 4 the greatest + 0xb8000. Entries 5-7 of every table are the bytes
// of the next function (not code), so they stop the run.
std::uint32_t mode_key(std::uint32_t table, unsigned mode, const std::int32_t (&d)[4]) {
    const std::int32_t lo = std::min(std::min(d[0], d[1]), std::min(d[2], d[3]));
    const std::int32_t hi = std::max(std::max(d[0], d[1]), std::max(d[2], d[3]));
    switch (mode) {
    case 0: return (std::uint32_t(d[0]) + std::uint32_t(d[1]) + std::uint32_t(d[3]) + std::uint32_t(d[2])) >> 2;
    case 1: return std::uint32_t(lo);
    case 2: return std::uint32_t(hi);
    case 3: return std::uint32_t(hi) + 0x00010000u;
    case 4: return std::uint32_t(hi) + 0x000b8000u;
    default: unported(table + 4 * mode);
    }
}

// The record's output: the eight screen words at +8..+22, the record's +14 word at +6, the mode word's bits 4-7 at +4,
// the flag at +5; the key's -key >> 12 at 0x0606a4f8[counter]; the counter advances.
void emit(std::uint32_t counter_addr, std::uint32_t out, std::uint32_t rec, const std::int32_t (&xy)[8],
          std::uint8_t flag, std::uint32_t key) {
    for (std::uint32_t i = 0; i < 8; ++i) G<ushort>(out + 8 + 2 * i) = std::uint16_t(xy[i]);
    G<ushort>(out + 6) = G<ushort>(rec + 14).get();
    G<byte>(out + 4) = std::uint8_t((G<ushort>(rec + 12).get() >> 4) & 0xf);
    G<byte>(out + 5) = flag;
    const std::uint32_t counter = G<uint>(counter_addr).get();
    G<ushort>(0x0606a4f8 + 2 * counter) = std::uint16_t((0u - key) >> 12);
    G<uint>(counter_addr) = counter + 1;
}

// The screen clip of the four projected points (all four beyond one edge drops the record): left -176, right 176,
// top -127, bottom 81. The cached writers' right test ends with a `bt` to the reject (as 0x06031df4's): x0..x2 at or
// past 176 with x3 short of it drops, all four past it does not. The clipping writers test the right edge properly.
bool on_screen(const std::int32_t (&xy)[8], bool right_clip_literal) {
    const std::int32_t x0 = xy[0], y0 = xy[1], x1 = xy[2], y1 = xy[3];
    const std::int32_t x2 = xy[4], y2 = xy[5], x3 = xy[6], y3 = xy[7];
    if (x0 < -176 && x1 < -176 && x2 < -176 && x3 < -176) return false;
    if (right_clip_literal) {
        if (!(176 > x0) && !(176 > x1) && !(176 > x2) && 176 > x3) return false;
    } else {
        if (!(176 > x0) && !(176 > x1) && !(176 > x2) && !(176 > x3)) return false;
    }
    if (y0 < -127 && y1 < -127 && y2 < -127 && y3 < -127) return false;
    if (!(81 > y0) && !(81 > y1) && !(81 > y2) && !(81 > y3)) return false;
    return true;
}

bool skipped_0x97(std::uint32_t rec) {
    return G<short>(0x0605be36).get() != 0 && G<short>(rec + 14).get() == 0x97;
}

// One record of a cached writer (0x0602abb8 / 0x0602b9e0 and their leaves). False: the record is dropped.
// The modern capture's mirror of a cached writer's 64-entry point cache (game/wide.h): the camera point of each entry
// the projection leaf fills, read where the game's probe hits (the game's entry keeps only the projected point).
std::array<V3, 64>& camera_mirror(std::uint32_t cache) {
    static std::map<std::uint32_t, std::array<V3, 64>> mirrors;
    return mirrors[cache];
}

void corner(wide::Corners& cn, std::uint32_t k, const V3& c) {
    cn.c[k][0] = c.x;
    cn.c[k][1] = c.y;
    cn.c[k][2] = c.z;
}

// A record the writer's range check dropped (issue #2: a point past x ±400 or its y limits, so the record is gone
// before the screen test; the wide sides then show the sky where it was): with the modern capture and the wide sides,
// the corners not reached yet are transformed here (reads only) and the four points projected, so the caller can keep
// it as a side record when it lies wholly off the 4:3 screen. `cn` holds corners 0..`from`. False when a corner is at
// or behind the near depth (the writer would have dropped it there).
bool range_rescue(const CachedWriter& w, std::uint32_t rec, std::uint32_t vertices, std::int32_t near, std::uint32_t m,
                  std::uint32_t from, wide::Corners& cn, std::int32_t (&xy)[8], std::int32_t (&d)[4]) {
    for (std::uint32_t k = from + 1; k < 4; ++k) {
        const std::int32_t tag = G<short>(rec + 16 + 2 * k).get();
        const V3 v = fetch_read(w.short_vertices, vertices, tag);
        const V3 c{row_dot(m, 0, v) + G<int>(m + 0x24).get(), row_dot(m, 1, v) + G<int>(m + 0x28).get(),
                   row_dot(m, 2, v) + G<int>(m + 0x2c).get()};
        if (c.z <= near) return false;
        corner(cn, k, c);
    }
    for (std::uint32_t k = 0; k < 4; ++k) {
        const V3 c{cn.c[k][0], cn.c[k][1], cn.c[k][2]};
        if (c.z <= near) return false;
        project(c, xy[2 * k], xy[2 * k + 1]);
        d[k] = c.z;
    }
    return !on_screen(xy, false);
}

bool cached_record(const CachedWriter& w, std::uint32_t rec, std::uint32_t vertices, std::int32_t near,
                   std::int32_t (&xy)[8], bool& screen_drop, wide::Corners& cn, bool& range_drop,
                   std::int32_t (&range_d)[4]) {
    screen_drop = false;
    range_drop = false;
    cn.near_depth = near;
    const bool modern = wide::modern();
    std::array<V3, 64>* mirror = modern ? &camera_mirror(w.cache) : nullptr;
    if (w.skip_0x97 && skipped_0x97(rec)) return false;
    const std::uint32_t m = matrix(w.matrix_ptr);
    std::uint32_t screen = w.screen, depth = w.depth;

    // The transform leaf (0x0602ae24 / 0x0602bc7a): depth first; at or behind the near depth drops the record.
    auto transform = [&](std::int32_t addr_index, V3& c) {
        const V3 v = fetch(w.short_vertices, w.scratch, vertices, addr_index);
        c.z = row_dot(m, 2, v) + G<int>(m + 0x2c).get();
        if (c.z <= near) return false;
        c.x = row_dot(m, 0, v) + G<int>(m + 0x24).get();
        c.y = row_dot(m, 1, v) + G<int>(m + 0x28).get();
        return true;
    };
    // The cache probe (0x0602aebe / 0x0602bd3c): a hit copies the projected point and depth and skips the vertex.
    auto cache_hit = [&](std::int32_t tag, std::uint32_t k) {
        const std::uint32_t e = w.cache + (std::uint32_t(tag) & 0x3f) * 16;
        const std::int32_t stored = G<int>(e).get();
        if (stored < 0 || stored != tag) return false;
        if (mirror && k > 0) corner(cn, k, (*mirror)[std::uint32_t(tag) & 0x3f]);
        G<int>(screen) = G<int>(e + 4).get();
        G<int>(screen + 4) = G<int>(e + 8).get();
        screen += 8;
        G<int>(depth) = G<int>(e + 12).get();
        depth += 4;
        return true;
    };
    // The projection leaf (0x0602ae84 / 0x0602bcfc): stores the point, range checks it (x within -400..400, y within
    // -400..200) and fills the cache entry of a point in range.
    auto project_store = [&](std::int32_t tag, const V3& c) {
        G<int>(depth) = c.z;
        depth += 4;
        std::int32_t sx, sy;
        project(c, sx, sy);
        G<int>(screen) = sx;
        G<int>(screen + 4) = sy;
        screen += 8;
        if (sx > 400 || sx < -400 || sy < -400 || sy > 200) return false;
        const std::uint32_t e = w.cache + (std::uint32_t(tag) & 0x3f) * 16;
        if (mirror) (*mirror)[std::uint32_t(tag) & 0x3f] = c;
        G<int>(e) = tag;
        G<int>(e + 4) = sx;
        G<int>(e + 8) = sy;
        G<int>(e + 12) = c.z;
        return true;
    };

    // The first vertex is always transformed (for the near test and the back-face test), then probed.
    const std::int32_t tag0 = G<short>(rec + 16).get();
    const std::int32_t addr0 = w.short_vertices ? std::int32_t(G<ushort>(rec + 16).get()) : tag0;
    V3 c0;
    if (!transform(addr0, c0)) return false;
    corner(cn, 0, c0);
    store3(w.depth, c0);
    if (w.y0_store != 0) G<int>(w.y0_store) = c0.y;
    if ((G<ushort>(rec + 12).get() & 8) == 0 && !front_facing(m, rec, w.normal, c0)) return false;
    const bool rescue = modern && wide::margin() != 0;
    if (!cache_hit(tag0, 0) && !project_store(tag0, c0)) {
        range_drop = rescue && range_rescue(w, rec, vertices, near, m, 0, cn, xy, range_d);
        return false;
    }
    for (std::uint32_t k = 1; k < 4; ++k) {
        const std::int32_t tag = G<short>(rec + 16 + 2 * k).get();
        if (cache_hit(tag, k)) continue;
        V3 c;
        if (!transform(tag, c)) return false;
        corner(cn, k, c);
        if (!project_store(tag, c)) {
            range_drop = rescue && range_rescue(w, rec, vertices, near, m, k, cn, xy, range_d);
            return false;
        }
    }
    for (std::uint32_t i = 0; i < 8; ++i) xy[i] = G<int>(w.screen + 4 * i).get();
    if (on_screen(xy, w.right_clip_literal)) return true;
    screen_drop = true;
    return false;
}

// The widescreen capture (game/wide.h): a record a writer dropped at the screen's edges, with its key as the writer
// would have computed it (modes 5-7 are not code: never kept). Reads only.
void side(std::uint32_t counter_addr, std::uint32_t rec, const std::int32_t (&xy)[8], std::uint8_t flag,
          std::uint32_t key_table, const std::int32_t (&d)[4], bool lift, const wide::Corners& cn, bool range) {
    const std::uint16_t mode = G<ushort>(rec + 12).get();
    if ((mode & 7u) > 4) return;
    std::uint32_t key = mode_key(key_table, mode & 7u, d);
    if (lift) key += 0x000a0000u;
    wide::dropped(counter_addr == 0x060620d4, G<uint>(counter_addr).get(), xy, mode, G<ushort>(rec + 14).get(), flag,
                  key, cn, range);
}

// The modern capture (game/wide.h): the corners of the record about to be written at the counter.
void kept_corners(std::uint32_t counter_addr, const wide::Corners& cn) {
    if (wide::modern()) wide::kept(counter_addr == 0x060620d4, G<uint>(counter_addr).get(), cn);
}

// One record of a clipping writer (0x0602a214 / 0x0602bdcc). False: the record is dropped.
bool clipped_record(const ClipWriter& w, std::uint32_t rec, std::uint32_t vertices, std::int32_t near,
                    std::int32_t (&xy)[8], std::uint32_t& out_addr, bool& screen_drop, wide::Corners& cn,
                    bool& range_drop) {
    screen_drop = false;
    range_drop = false;
    cn.near_depth = near;
    if (w.skip_0x97 && skipped_0x97(rec)) return false;
    for (std::uint32_t k = 0; k < 4; ++k) {
        const std::int32_t index = std::int32_t(G<ushort>(rec + 16 + 2 * k).get());
        const V3 v = fetch(w.short_vertices, w.scratch, vertices, index);
        if (k == 2 && w.y2_store != 0) G<int>(w.y2_store) = v.y;
        const std::uint32_t m = matrix(w.matrix_ptr);
        const V3 c{row_dot(m, 0, v) + G<int>(m + 0x24).get(), row_dot(m, 1, v) + G<int>(m + 0x28).get(),
                   row_dot(m, 2, v) + G<int>(m + 0x2c).get()};
        store3(w.camera + 12 * k, c);
        corner(cn, k, c);  // (the whole polygon, before the near clippers move its corners: the modern capture's)
        G<ushort>(w.near_flags + 2 * k) = std::uint16_t(near >= c.z ? 1 : 0);
        if (k == 0 && (G<ushort>(rec + 12).get() & 8) == 0 && !front_facing(m, rec, w.normal, c)) return false;
    }
    std::uint32_t behind = 0;
    for (std::uint32_t k = 0; k < 4; ++k) behind += G<ushort>(w.near_flags + 2 * k).get();
    behind &= 0xffff;
    if (behind == 4) return false;
    // The near clippers by the count of vertices behind the near depth (tables 0x0602a800 / 0x0602c450).
    if (behind == 1) f_060276cc(Ptr<int>(w.camera), Ptr<short>(w.near_flags));
    else if (behind == 2) f_060279b0(Ptr<int>(w.camera), Ptr<short>(w.near_flags));
    else if (behind == 3) f_06029740(Ptr<int>(w.camera), Ptr<short>(w.near_flags));
    // The output record's address is taken here, before the screen clippers (the whole counter, mul.l).
    out_addr = 0x0608ac20u + 24u * G<uint>(w.counter).get();

    for (std::uint32_t k = 0; k < 4; ++k) {
        std::int32_t sx, sy;
        project(load3(w.camera + 12 * k), sx, sy);
        G<int>(w.screen + 8 * k) = sx;
        G<int>(w.screen + 8 * k + 4) = sy;
        // Out of range: x beyond -400..400 or y beyond -400..300.
        G<ushort>(w.range_flags + 2 * k) = std::uint16_t((sx > 400 || sx < -400 || sy > 300 || sy < -400) ? 1 : 0);
    }
    for (std::uint32_t i = 0; i < 8; ++i) xy[i] = G<int>(w.screen + 4 * i).get();
    if (!on_screen(xy, false)) {
        // (the widescreen capture keeps it when every point is in range: the screen clippers never ran on it; with a
        // point out of range only the modern renderer keeps it, by its corners: issue #2)
        std::uint32_t out_of_range = 0;
        for (std::uint32_t k = 0; k < 4; ++k) out_of_range += G<ushort>(w.range_flags + 2 * k).get();
        screen_drop = out_of_range == 0;
        range_drop = !screen_drop && wide::modern();
        return false;
    }
    std::uint32_t outside = 0;
    for (std::uint32_t k = 0; k < 4; ++k) outside += G<ushort>(w.range_flags + 2 * k).get();
    outside &= 0xffff;
    if (outside == 4) return false;
    // The screen clippers by the count of points out of range (tables 0x0602a810 / 0x0602c460).
    if (outside == 1) f_06007e08(Ptr<int>(w.screen), Ptr<short>(w.range_flags));
    else if (outside == 2) f_06022820(Ptr<int>(w.screen), Ptr<short>(w.range_flags));
    else if (outside == 3) f_06022ae0(Ptr<int>(w.screen), Ptr<short>(w.range_flags));
    for (std::uint32_t i = 0; i < 8; ++i) xy[i] = G<int>(w.screen + 4 * i).get();
    return true;
}

}  // namespace

// The walk shared by the cached writers: the cache is emptied (64 tags set to -1), then the records from the last down.
// The output record's address uses the counter's low 16 bits (mulu.w).
std::uint32_t run_cached(const CachedWriter& w, std::uint32_t records, std::uint32_t vertices, std::uint8_t flag,
                         std::int32_t count) {
    for (std::uint32_t i = 0; i < 64; ++i) G<int>(w.cache + 16 * i) = -1;
    const std::int32_t near = G<int>(0x06063f08).get();
    std::uint32_t rec = records + 24u * std::uint32_t(count);
    std::uint32_t left = std::uint32_t(count);  // dt r7
    do {
        rec -= 24;
        std::int32_t xy[8];
        bool screen_drop = false, range_drop = false;
        std::int32_t range_d[4] = {};
        wide::Corners cn;
        const bool kept = cached_record(w, rec, vertices, near, xy, screen_drop, cn, range_drop, range_d);
        if (kept || ((screen_drop || range_drop) && wide::margin() != 0)) {
            // (a range drop's depths are the host's: the writer stopped storing them at the point out of range)
            const std::int32_t d[4] = {
                range_drop ? range_d[0] : G<int>(w.depth).get(), range_drop ? range_d[1] : G<int>(w.depth + 4).get(),
                range_drop ? range_d[2] : G<int>(w.depth + 8).get(), range_drop ? range_d[3] : G<int>(w.depth + 12).get()};
            const bool lift =
                w.key_lift && G<int>(0x06063f54).get() > std::int32_t(G<uint>(w.y0_store).get() + 0x20000u);
            if (!kept) {
                side(w.counter, rec, xy, flag, w.key_table, d, lift, cn, range_drop);
                continue;
            }
            kept_corners(w.counter, cn);
            const std::uint32_t counter = G<uint>(w.counter).get();
            const std::uint32_t out = 0x0608ac20u + 24u * (counter & 0xffffu);
            std::uint32_t key = mode_key(w.key_table, G<ushort>(rec + 12).get() & 7u, d);
            if (lift) key += 0x000a0000u;
            emit(w.counter, out, rec, xy, flag, key);
        }
    } while (--left != 0);
    return G<uint>(w.counter).get();
}

// The walk shared by the clipping writers (no cache).
std::uint32_t run_clipped(const ClipWriter& w, std::uint32_t records, std::uint32_t vertices, std::uint8_t flag,
                          std::int32_t count) {
    const std::int32_t near = G<int>(0x06063f08).get();
    std::uint32_t rec = records + 24u * std::uint32_t(count);
    std::uint32_t left = std::uint32_t(count);
    do {
        rec -= 24;
        std::int32_t xy[8];
        std::uint32_t out = 0;
        bool screen_drop = false, range_drop = false;
        wide::Corners cn;
        const bool kept = clipped_record(w, rec, vertices, near, xy, out, screen_drop, cn, range_drop);
        if (kept || ((screen_drop || range_drop) && wide::margin() != 0)) {
            const std::int32_t d[4] = {G<int>(w.camera + 8).get(), G<int>(w.camera + 20).get(),
                                       G<int>(w.camera + 32).get(), G<int>(w.camera + 44).get()};
            const bool lift =
                w.key_lift && G<int>(0x06063f54).get() > std::int32_t(G<uint>(w.y2_store).get() + 0x20000u);
            if (!kept) {
                side(w.counter, rec, xy, flag, w.key_table, d, lift, cn, range_drop);
                continue;
            }
            kept_corners(w.counter, cn);
            std::uint32_t key = mode_key(w.key_table, G<ushort>(rec + 12).get() & 7u, d);
            if (lift) key += 0x000a0000u;
            emit(w.counter, out, rec, xy, flag, key);
        }
    } while (--left != 0);
    return G<uint>(w.counter).get();
}

}  // namespace poly

// 0x0602a214 (r4 = the records, r5 = the 12-byte vertex table, r6 = the flag, r7 = the count): the clipping writer for
// the cell window's rim (camera space at 0x0608a7a0, near flags 0x0608a798, normal 0x0608a7d0, screen 0x0608a800, range
// flags 0x0608a790; key table 0x0602a820). Drops the 0x97 records while 0x0605be36 is set. The SH-2 leaves in r0 the
// new counter after an emitted last record and a leftover value after a dropped one; the port returns the counter
// (the walks pass it up to the slave job 0x0600c170, whose result nothing reads). The same holds for the other three.
uint f_0602a214(int param_1, int param_2, ushort param_3, int param_4) {
    static constexpr poly::ClipWriter w{0x0608a7a0, 0x0608a798, 0x0608a7d0, 0x0608a800, 0x0608a790, 0x0602a820,
                                        0,          0,          false,      true,       false};
    return poly::run_clipped(w, std::uint32_t(param_1), std::uint32_t(param_2), std::uint8_t(param_3), param_4);
}

// 0x0602a834: the master's copy of 0x0602abb8 (the cell walk 0x06006868's second lists): the master's matrix stack
// 0x06089edc and counter 0x060620d0; cache 0x0608a820, screen 0x0602ab68, depths 0x0602ab88, normal 0x0602ab98, key
// table 0x0602aba4. Its leaves 0x0602aaa0, 0x0602ab00 and 0x0602ab3a are helpers.
uint f_0602a834(int param_1, undefined4 param_2, ushort param_3, int param_4) {
    static constexpr poly::CachedWriter w{0x0608a820, 0x0602ab68, 0x0602ab88, 0x0602ab98, 0x0602aba4, 0,
                                          0,          false,      true,       false,      true,       0x06089edc,
                                          0x060620d0};
    return poly::run_cached(w, std::uint32_t(param_1), param_2, std::uint8_t(param_3), param_4);
}

// 0x0602af3c: the master's copy of 0x0602b9e0 (course 2's second lists): matrix stack 0x06089edc, counter 0x060620d0;
// cache 0x06094620, screen 0x0602b2c8, depths 0x0602b2e8, normal 0x0602b2f8, widened vertex 0x0602b304, the first
// vertex's camera y 0x0602b310, key table 0x0602b314. Its leaves 0x0602b1d6, 0x0602b258 and 0x0602b298 are helpers.
uint f_0602af3c(int param_1, undefined4 param_2, ushort param_3, int param_4) {
    static constexpr poly::CachedWriter w{0x06094620, 0x0602b2c8, 0x0602b2e8, 0x0602b2f8, 0x0602b314, 0x0602b304,
                                          0x0602b310, true,       false,      true,       true,       0x06089edc,
                                          0x060620d0};
    return poly::run_cached(w, std::uint32_t(param_1), param_2, std::uint8_t(param_3), param_4);
}

// 0x0602abb8 (r4 = the records, r5 = the 12-byte vertex table, r6 = the flag, r7 = the count): the cached writer (cache
// 0x06094220; screen 0x0602aeec, depths 0x0602af0c, normal 0x0602af1c, key table 0x0602af28, all in the program's own
// page). Its leaves 0x0602ae24 (transform), 0x0602ae84 (projection) and 0x0602aebe (cache probe) branch straight to the
// record's reject or past the vertex, so they are helpers here. Drops the 0x97 records while 0x0605be36 is set.
uint f_0602abb8(int param_1, undefined4 param_2, ushort param_3, int param_4) {
    static constexpr poly::CachedWriter w{0x06094220, 0x0602aeec, 0x0602af0c, 0x0602af1c, 0x0602af28, 0,
                                          0,          false,      true,       false,      true};
    return poly::run_cached(w, std::uint32_t(param_1), param_2, std::uint8_t(param_3), param_4);
}

}  // namespace spe::game
