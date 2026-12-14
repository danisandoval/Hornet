// 0x0603D000-0x0603DFFF (VDP2 library: colour fade shadow blocks).
#include "game/functions.h"

namespace spe::game {

namespace {

// One shadow block of halfwords at `base`, changed field by field; every store marks the block as changed in the
// dirty word 0x060a4d58 (0x06034f78 with value 1 and the block's one-bit field).
struct Block {
    uint base;
    uint field;
    void mark() const { f_06034f78(1, field, 0x060a4d58); }
    // Halfword i = (halfword i & keep) | set, then the mark.
    void rmw(uint i, uint keep, uint set = 0) const {
        G<ushort>(base + 2 * i) = ushort((G<ushort>(base + 2 * i).get() & keep) | set);
        mark();
    }
    void put(uint i, uint value) const {
        G<ushort>(base + 2 * i) = ushort(value);
        mark();
    }
};

}  // namespace

// 0x0603d2cc: clears the colour offset nibbles of the block at 0x060a4d28 (four halfwords, the low and the second
// nibble of each).
void f_0603d2cc() {
    const Block b{0x060a4d28, 0x0101};
    b.mark();
    for (uint i = 0; i < 4; ++i) {
        b.rmw(i, 0xfff0);
        b.rmw(i, 0xf0ff);
    }
}

// 0x0603d3a8: the block at 0x060a4d30: halfword 0 = 0x0203 (low byte 3, high byte 2), halfword 1 = 1, halfword 2 = 4.
void f_0603d3a8() {
    const Block b{0x060a4d30, 0x0201};
    b.mark();
    b.rmw(0, 0xff00, 3);
    b.rmw(0, 0x00ff, 0x200);
    b.rmw(1, 0xff00, 1);
    b.rmw(1, 0x00ff);
    b.put(2, 4);
}

// 0x0603d438: clears the bytes of the block at 0x060a4d36 (low then high byte of halfwords 0-3; the last step
// clears the low byte of halfword 2 again, as the SH-2 code does).
void f_0603d438() {
    const Block b{0x060a4d36, 0x0301};
    b.mark();
    b.rmw(0, 0xff00);
    b.rmw(0, 0x00ff);
    b.rmw(1, 0xff00);
    b.rmw(1, 0x00ff);
    b.rmw(2, 0xff00);
    b.rmw(2, 0x00ff);
    b.rmw(3, 0xff00);
    b.rmw(2, 0x00ff);
}

// 0x0603d514: the block at 0x060a4d3e: bytes of halfwords 0, 1 and 3 cleared, halfword 2 = 0.
void f_0603d514() {
    const Block b{0x060a4d3e, 0x0401};
    b.mark();
    b.rmw(0, 0xff00);
    b.rmw(0, 0x00ff);
    b.rmw(1, 0xff00);
    b.rmw(1, 0x00ff);
    b.put(2, 0);
    b.rmw(3, 0xff00);
    b.rmw(3, 0x00ff);
}

// 0x0603d5d0: the block at 0x060a4d46: the low seven bits of halfwords 0 and 1 cleared one by one, halfwords 2-7 = 0.
void f_0603d5d0() {
    const Block b{0x060a4d46, 0x0501};
    b.mark();
    for (uint i = 0; i < 2; ++i) {
        for (uint bit = 0; bit < 7; ++bit) b.rmw(i, ~(1u << bit) & 0xffff);
    }
    for (uint i = 2; i < 8; ++i) b.put(i, 0);
}

}  // namespace spe::game
