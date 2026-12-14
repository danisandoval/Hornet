// The polygon writers of the slave draw job (0x0602abb8, 0x0602a214, 0x0602b9e0, 0x0602bdcc) and of the master's share
// (0x0602a834, 0x06029bf4, 0x0602af3c, 0x0602b328): eight copies of one pipeline that differ in their vertex format,
// their scratch buffers, the matrix stack and output counter they use, and a few tests. Each walks a list of 24-byte records from
// the last down: the record's normal at +0, +4, +8, the mode word at +12 (bits 0-2 the sort-key mode, bit 3 no
// back-face test, bits 4-7 the output's +4 byte), a word at +14, four vertex indexes at +16..+22. A record that
// survives becomes a 24-byte output record at 0x0608ac20 + 24 * the counter 0x060620d4, its sort key goes to
// 0x0606a4f8[counter], and the counter advances. The SH-2 code keeps its scratch in the image (some of it inside the
// program's own pages), so the port writes the same buffers in the same order.
#pragma once

#include <cstdint>

namespace spe::game::poly {

// A writer with the 64-entry transformed-vertex cache (16 bytes per entry: index or -1, projected x, y, depth), no
// near-plane clipping: a vertex at or behind the near depth 0x06063f08 drops the record.
struct CachedWriter {
    std::uint32_t cache;          // the 64 entries
    std::uint32_t screen;         // 4 x (x, y) projected
    std::uint32_t depth;          // 4 depths (the first vertex's camera x, y, z first)
    std::uint32_t normal;         // the rotated normal
    std::uint32_t key_table;      // the sort-key jump table (modes 0-4 are code)
    std::uint32_t scratch;        // short vertices: the widened vertex (0 for 12-byte vertices)
    std::uint32_t y0_store;       // where the first vertex's camera y is kept (0: not kept)
    bool short_vertices;          // 6-byte vertices (three shorts << 11) instead of 12-byte ones
    bool skip_0x97;               // drop records whose +14 word is 0x97 while the word 0x0605be36 is set
    bool key_lift;                // add 0xa0000 to the key while 0x06063f54 > the kept y + 0x20000
    bool right_clip_literal;      // the right screen edge test as the listing has it (see code_0602a.cpp)
    std::uint32_t matrix_ptr = 0x0608a52c;  // the matrix stack pointer: the slave's; the master's is 0x06089edc
    std::uint32_t counter = 0x060620d4;     // the output counter: the slave's; the master's is 0x060620d0
};

// A writer that clips: near flags per vertex, the near clippers 0x060276cc / 0x060279b0 / 0x06029740 by the count of
// vertices behind the near depth, projection, range flags, the screen clippers 0x06007e08 / 0x06022820 / 0x06022ae0 by
// the count of points out of range.
struct ClipWriter {
    std::uint32_t camera;         // 4 x (x, y, z) camera space
    std::uint32_t near_flags;     // 4 words
    std::uint32_t normal;         // the rotated normal
    std::uint32_t screen;         // 4 x (x, y) projected
    std::uint32_t range_flags;    // 4 words
    std::uint32_t key_table;      // the sort-key jump table
    std::uint32_t scratch;        // short vertices: the widened vertex (0 for 12-byte vertices)
    std::uint32_t y2_store;       // short vertices: the third vertex's widened y is kept here (0: not kept)
    bool short_vertices;
    bool skip_0x97;
    bool key_lift;                // as CachedWriter, against the y kept at y2_store
    std::uint32_t matrix_ptr = 0x0608a52c;
    std::uint32_t counter = 0x060620d4;
};

// The vertex transform of 0x06032158 (slave) and 0x06031d8c (master): `count` 12-byte vertices from `in` through the
// matrix at `m` (rows, then translation at +0x24) into `out`.
void transform_vertices(std::uint32_t m, std::uint32_t in, std::uint32_t out, int count);

std::uint32_t run_cached(const CachedWriter& w, std::uint32_t records, std::uint32_t vertices, std::uint8_t flag,
                         std::int32_t count);
std::uint32_t run_clipped(const ClipWriter& w, std::uint32_t records, std::uint32_t vertices, std::uint8_t flag,
                          std::int32_t count);

}  // namespace spe::game::poly
