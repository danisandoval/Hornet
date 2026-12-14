// 0x06029000-0x06029FFF.
#include "game/fixed.h"
#include "game/functions.h"
#include "game/poly_writers.h"

namespace spe::game {

// 0x06029740 (r4 = four camera-space vertices of 12 bytes, r5 = their four near flags): the near clipper of a polygon
// with three vertices at or behind the near depth 0x06063f08. The vertex in front (the first of 0-2 whose flag was 0 at
// entry, else 3) is the anchor; in passes, every other vertex whose flag (in place, in the caller's array) is still set
// is pulled towards it, in order 0-3: each coordinate becomes 0.9 of its own plus 0.1 of the anchor's (16.16 products
// by 0xe666 and 0x1999, middle words), the depth then gains 4, and its flag clears once the depth is beyond the near
// depth. The passes repeat until the four flags sum to 0 (the caller's flags are left cleared).
void f_06029740(Ptr<int> param_1, Ptr<short> param_2) {
    const std::uint32_t v = param_1.addr, flags = param_2.addr;
    const std::int32_t near = G<int>(0x06063f08).get();
    std::uint32_t anchor = 3;
    for (std::uint32_t k = 0; k < 3; ++k) {
        if (G<short>(flags + 2 * k).get() == 0) {
            anchor = k;
            break;
        }
    }
    const std::uint32_t b = v + 12 * anchor;
    for (;;) {
        for (std::uint32_t i = 0; i < 4; ++i) {
            if (i == anchor || G<short>(flags + 2 * i).get() == 0) continue;
            const std::uint32_t a = v + 12 * i;
            G<int>(a) = sh2::fixmul(G<int>(a).get(), 0xe666) + sh2::fixmul(G<int>(b).get(), 0x1999);
            G<int>(a + 4) = sh2::fixmul(G<int>(a + 4).get(), 0xe666) + sh2::fixmul(G<int>(b + 4).get(), 0x1999);
            const std::int32_t z = sh2::fixmul(G<int>(a + 8).get(), 0xe666) + sh2::fixmul(G<int>(b + 8).get(), 0x1999) + 4;
            G<int>(a + 8) = z;
            if (z > near) G<short>(flags + 2 * i) = 0;
        }
        const std::int32_t sum = G<short>(flags).get() + G<short>(flags + 2).get() + G<short>(flags + 4).get() +
                                 G<short>(flags + 6).get();
        if (sum == 0) return;
    }
}

// 0x06029bf4: the master's copy of 0x0602a214 (the first lists of the cell walk 0x06006868): matrix stack 0x06089edc,
// counter 0x060620d0; camera space 0x0608a70c, near flags 0x0608a704, normal 0x0608a73c, screen 0x0608a76c, range flags
// 0x0608a6fc, key table 0x0602a200 (near and screen clipper tables 0x0602a1e0 / 0x0602a1f0 name the same clippers as
// the slave's). Drops the 0x97 records while 0x0605be36 is set.
uint f_06029bf4(int param_1, int param_2, ushort param_3, int param_4) {
    static constexpr poly::ClipWriter w{0x0608a70c, 0x0608a704, 0x0608a73c, 0x0608a76c, 0x0608a6fc, 0x0602a200,
                                        0,          0,          false,      true,       false,      0x06089edc,
                                        0x060620d0};
    return poly::run_clipped(w, std::uint32_t(param_1), std::uint32_t(param_2), std::uint8_t(param_3), param_4);
}

}  // namespace spe::game
