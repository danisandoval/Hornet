// 0x06028000-0x06028FFF.
#include "game/functions.h"

namespace spe::game {

// 0x060282c0: as 0x06028306 with blanks (0x20) for the unused places and the sign: `value` as decimal digit values
// (0-9, by the division unit) ending at +11 of the buffer 0x060620c4, the sign ('-' or the blank) before the first
// digit, a 0 at +11. Returns the buffer.
Ptr<undefined4> f_060282c0(int value) {
    constexpr std::uint32_t kBuf = 0x060620c4;
    G<uint>(kBuf) = 0x20202020;
    G<uint>(kBuf + 4) = 0x20202020;
    G<uint>(kBuf + 8) = 0x20202020;
    G<byte>(kBuf + 11) = 0;
    std::uint8_t sign = 0x20;
    if (value < 0) {
        value = int(0u - std::uint32_t(value));
        sign = 0x2d;
    }
    std::uint32_t i = 10;
    while (value != 0) {
        const int rem = value % 10;
        --i;
        G<byte>(kBuf + 2 + i) = byte(rem);
        value /= 10;
        if (i == 0) break;
    }
    G<byte>(kBuf + i) = sign;
    return Ptr<undefined4>(kBuf);
}

// 0x0602834a: the last four places of `value` (0x060282c0: +8 to +11 of the buffer) as words, each plus `add`, at
// `offset` into the map of `table_offset` (0x06028614). Returns r0 = 8 (the SH-2's index after the loop).
undefined4 f_0602834a(int table_offset, int offset, short add, undefined4 value) {
    const std::uint32_t dst = G<uint>(G<uint>(0x06028614 + uint(table_offset)).get()).get() + uint(offset);
    const std::uint32_t text = f_060282c0(int(value)).addr + 8;
    for (std::uint32_t i = 0; i <= 6; i += 2)
        G<ushort>(dst + i) = ushort(std::int8_t(G<byte>(text + i / 2).get()) + add);
    return 8;
}

// 0x06028306: `value` as decimal digits in the buffer 0x060620c4 (12 bytes: 11 of 10, the blank, then 0): the digits
// (by the division unit, 10 at most) end at +11, the sign (45 '-' for a negative value, else the blank) two bytes
// before the first digit. Returns the buffer.
uint f_06028306(int value) {
    constexpr std::uint32_t kBuf = 0x060620c4;
    G<uint>(kBuf) = 0x0a0a0a0a;
    G<uint>(kBuf + 4) = 0x0a0a0a0a;
    G<uint>(kBuf + 8) = 0x0a0a0a0a;
    G<byte>(kBuf + 11) = 0;
    std::uint8_t sign = 10;
    if (value < 0) {
        value = int(0u - std::uint32_t(value));
        sign = 45;
    }
    std::uint32_t i = 10;
    while (value != 0) {
        const int rem = value % 10;
        --i;
        G<byte>(kBuf + 2 + i) = byte(rem);
        value /= 10;
        if (i == 0) break;
    }
    G<byte>(kBuf + i) = sign;
    return kBuf;
}

// 0x06028430: `value` (0x06028306) drawn with a tile font into a 64-wide map (`table_offset` and `offset` as
// 0x06028400): the font record at 0x06063690 + `rec` gives the glyphs (word +0), the value added to each tile
// (halfword +4), the glyph width in tiles (byte +6), its rows (+7), the tiles per glyph (+8), the digits drawn (+9, the
// last ones of the buffer) and the map's skip after each row (halfword +10).
void f_06028430(int table_offset, int offset, int rec, undefined4 value) {
    std::uint32_t dst = G<uint>(G<uint>(0x06028614 + uint(table_offset)).get()).get() + uint(offset);
    const std::uint32_t buf = f_06028306(int(value));
    const std::uint32_t r = 0x06063690 + uint(rec);
    std::uint32_t glyphs = G<uint>(r);
    const short add = G<short>(r + 4);
    const std::int32_t width = std::int8_t(G<byte>(r + 6).get());
    std::int32_t rows = std::int8_t(G<byte>(r + 7).get());
    const std::uint16_t stride = std::uint16_t(std::int8_t(G<byte>(r + 8).get()));
    const std::int32_t count = std::int8_t(G<byte>(r + 9).get());
    const std::int32_t skip = G<short>(r + 10).get();
    const std::uint32_t first = buf + std::uint32_t(12 - count);
    do {
        std::uint32_t text = first;
        std::int32_t chars = count;
        do {
            const std::uint16_t c = std::uint16_t(std::int8_t(G<byte>(text++).get()));
            std::uint32_t src = glyphs + std::uint32_t(c) * stride;
            std::int32_t n = width;
            do {
                G<ushort>(dst) = ushort(G<short>(src).get() + add);
                src += 2;
                dst += 2;
            } while (--n != 0);
        } while (--chars != 0);
        glyphs += std::uint32_t(width * 2);
        dst += std::uint32_t(skip);
    } while (--rows != 0);
}

// 0x060283e0: writes the 0-terminated string `text` as map halfwords (each character plus `add`) to a 64-wide map: `table_offset`
// selects the destination in the pointer table at 0x06028614 (as 0x06028400), `offset` is the byte offset into the
// map. Returns the table's address (r0).
Ptr<Ptr<undefined>> f_060283e0(int table_offset, int offset, short add, Ptr<char> text) {
    uint dst = G<uint>(G<uint>(0x06028614 + uint(table_offset)).get()).get() + uint(offset);
    for (uint i = 0;; ++i) {
        const int c = G<char>(text.addr + i).get();
        if (c == 0) break;
        G<ushort>(dst) = ushort(c + add);
        dst += 2;
    }
    return Ptr<Ptr<undefined>>(0x06028614);
}

// 0x06028400: copies a block of halfwords from r5 into a 64-halfword-wide map. r4 selects a destination in the
// pointer table at 0x06028614 (a byte offset into the table); the entry points at the cell holding the map base,
// to which r6 is added. The block starts with its width and height (halfwords); every source halfword has r7 added
// before it is stored, and the destination moves on 128 bytes per row. Returns the last value stored (r0).
int f_06028400(int table_offset, Ptr<short> src, int offset, int add) {
    uint dst = G<uint>(G<uint>(0x06028614 + uint(table_offset)).get()).get() + uint(offset);
    const int width = (*src++).get();
    int rows = (*src++).get();
    const int row_skip = 128 - 2 * width;
    int value = 0;
    do {
        int n = width;
        do {
            value = int((*src++).get()) + add;
            G<ushort>(dst) = ushort(value);
            dst += 2;
        } while (--n != 0);
        dst += uint(row_skip);
    } while (--rows != 0);
    return value;
}

// 0x060284ae: draws the string `text` with a tile font into a 64-wide map (as 0x06028400: `table_offset` selects the
// map, `offset` is added): the font record at 0x06063690 + `rec` gives the glyph data (word +0), the value added to
// each tile (halfword +4), the glyph width in tiles (byte +6), its rows (byte +7), the bytes per glyph (+8) and the
// first character code (+9). Row by row every character's tile row is copied; the destination moves on the rest of
// the 128-byte map row after each. Assumes a non-empty string.
void f_060284ae(int table_offset, int offset, int rec, Ptr<char> text) {
    uint dst = G<uint>(G<uint>(0x06028614 + uint(table_offset)).get()).get() + uint(offset);
    const uint r = 0x06063690 + uint(rec);
    uint glyphs = G<uint>(r).get();
    const int add = G<short>(r + 4).get();
    const int width = G<char>(r + 6).get();
    int rows = G<char>(r + 7).get();
    const uint stride = uint(G<char>(r + 8).get()) & 0xffffu;
    const int first = G<char>(r + 9).get();
    uint len = 0;
    while (G<char>(text.addr + len).get() != 0) ++len;
    if (len == 0) return;
    const int skip = (64 - int(len) * width) * 2;
    do {
        for (uint c = 0; c < len; ++c) {
            const uint code = uint(int(G<char>(text.addr + c).get()) - first) & 0xffffu;
            uint src = glyphs + stride * code;
            for (int k = 0; k < width; ++k, src += 2, dst += 2) G<ushort>(dst) = ushort(G<short>(src).get() + add);
        }
        glyphs += uint(width) * 2;
        dst += uint(skip);
    } while (--rows != 0);
}

// 0x0602853e: fills 0x800 words, from the base held in a cell of the table at 0x0602862c, with the value from the
// table at 0x06028644 (r4 is the byte offset into both tables). Returns the address after the fill.
Ptr<undefined4> f_0602853e(int table_offset) {
    const uint fill = G<uint>(0x06028644 + uint(table_offset)).get();
    uint p = G<uint>(G<uint>(0x0602862c + uint(table_offset)).get()).get();
    for (int i = 0; i < 0x800; ++i, p += 4) G<uint>(p) = fill;
    return Ptr<undefined4>(p);
}

// 0x06028560: fills 0x380 words at 0x060612c4 with 0x00200020. Returns the address after the fill.
Ptr<undefined4> f_06028560() {
    uint p = 0x060612c4;
    for (int i = 0; i < 0x380; ++i, p += 4) G<uint>(p) = 0x00200020;
    return Ptr<undefined4>(p);
}

// 0x06028654: unpacks the game's LZ-compressed data (an 8-flag byte, then literals or two-byte references into a
// 4 KiB ring buffer at 0x0602872c; a reference of 0 ends it) from r4 to r5.
void f_06028654(Ptr<byte> src, Ptr<byte> dst) {
    uint pos = 0;
    uint flags = 0;
    for (;;) {
        flags >>= 1;
        if ((flags & 0x100) == 0) flags = uint((*src++).get()) | 0xff00;
        if ((flags & 1) != 0) {
            const byte b = *src++;
            *dst++ = b;
            G<byte>(0x0602872c + pos) = b;
            pos = (pos + 1) & 0xfff;
            continue;
        }
        const uint lo = *src++;
        const uint hi = *src++;
        if ((lo | hi) == 0) return;
        const uint from = (((hi | 0xf0) << 8) | lo) + pos;
        const uint count = ((hi & 0xf0) >> 4) + 3;
        for (uint i = 0; i < count; ++i) {
            const byte b = G<byte>(0x0602872c + ((from + i) & 0xfff));
            *dst++ = b;
            G<byte>(0x0602872c + pos) = b;
            pos = (pos + 1) & 0xfff;
        }
    }
}

namespace {

// The four vertex longwords of a 24-byte polygon record (+8..+0x17) into a VDP1 command's CMDXA..CMDYD (+0xc..+0x1b).
void copy_vertices(std::uint32_t rec, std::uint32_t cmd) {
    for (std::uint32_t k = 0; k < 4; ++k) G<uint>(cmd + 0xc + 4 * k) = G<uint>(rec + 8 + 4 * k).get();
}

}  // namespace

// 0x060280c4 (r4 = a 24-byte polygon record, r5 = a VDP1 command): a polygon command: CMDCTRL 0x0004, CMDPMOD 0x14c0
// (the words at 0x060280f4), CMDCOLR the record's word +6, the four vertices.
void f_060280c4(int param_1, Ptr<undefined2> param_2) {
    const std::uint32_t rec = std::uint32_t(param_1), cmd = param_2.addr;
    G<ushort>(cmd) = 0x0004;
    G<ushort>(cmd + 4) = 0x14c0;
    G<ushort>(cmd + 6) = G<ushort>(rec + 6).get();
    copy_vertices(rec, cmd);
}

// 0x060280f8 (r4 = a 24-byte polygon record, r5 = a VDP1 command): a textured (distorted sprite) command. The texture
// number is the word at 0x060684ec + 2 * (record word +6 + 0x40 * record byte +5); its 8-byte entry at 0x06063f64 gives
// CMDSRCA (+0, low word of the longword), CMDSIZE (+4) and the colour offset (+6, added to the longword 0x06059ffc for
// CMDCOLR). CMDCTRL is the low word of the longword at 0x06028178 + (record byte +4 & 0xc) (flip bits), CMDPMOD the word
// at 0x06028174 + 2 * (byte +4 & 1).
void f_060280f8(int param_1, Ptr<undefined2> param_2) {
    const std::uint32_t rec = std::uint32_t(param_1), cmd = param_2.addr;
    const std::int32_t slot = G<short>(rec + 6).get() + std::int32_t(std::uint32_t(G<byte>(rec + 5).get()) << 8 >> 2);
    const std::uint32_t tex = G<ushort>(0x060684ec + std::uint32_t(slot) * 2).get();
    const std::uint32_t entry = 0x06063f64 + tex * 8;
    const std::uint32_t mode = std::uint32_t(std::int32_t(G<sbyte>(rec + 4).get()));
    G<ushort>(cmd) = ushort(G<uint>(0x06028178 + (mode & 0xc)).get());
    G<ushort>(cmd + 4) = G<ushort>(0x06028174 + (mode & 1) * 2).get();
    G<ushort>(cmd + 6) = ushort(G<uint>(0x06059ffc).get() + std::uint32_t(std::int32_t(G<short>(entry + 6).get())));
    G<ushort>(cmd + 8) = ushort(G<uint>(entry).get());
    G<ushort>(cmd + 0xa) = G<ushort>(entry + 4).get();
    copy_vertices(rec, cmd);
}

// 0x060281b8 (r4 = a 24-byte polygon record, r5 = a VDP1 command, r6 = the colour): a polygon command: CMDCTRL 0x0004,
// CMDPMOD 0x05c0 (the words at 0x060281e4), CMDCOLR r6, the four vertices.
void f_060281b8(int param_1, Ptr<undefined2> param_2, undefined2 param_3) {
    const std::uint32_t rec = std::uint32_t(param_1), cmd = param_2.addr;
    G<ushort>(cmd) = 0x0004;
    G<ushort>(cmd + 4) = 0x05c0;
    G<ushort>(cmd + 6) = param_3;
    copy_vertices(rec, cmd);
}

}  // namespace spe::game
