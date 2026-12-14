// 0x0602b000-0x0602BFFF.
#include "game/functions.h"
#include "game/poly_writers.h"

namespace spe::game {

// 0x0602b328: the master's copy of 0x0602bdcc (course 2's first lists in the cell walk 0x06006868): matrix stack
// 0x06089edc, counter 0x060620d0; widened vertex 0x06094ab0, camera space 0x06094a30, near flags 0x06094a28, normal
// 0x06094a60, screen 0x06094a90, range flags 0x06094a20, the third vertex's widened y 0x06094ae0, key table 0x0602b9cc.
uint f_0602b328(int param_1, int param_2, ushort param_3, int param_4) {
    static constexpr poly::ClipWriter w{0x06094a30, 0x06094a28, 0x06094a60, 0x06094a90, 0x06094a20, 0x0602b9cc,
                                        0x06094ab0, 0x06094ae0, true,       false,      true,       0x06089edc,
                                        0x060620d0};
    return poly::run_clipped(w, std::uint32_t(param_1), std::uint32_t(param_2), std::uint8_t(param_3), param_4);
}

// 0x0602b9e0 (r4 = the records, r5 = the 6-byte vertex table, r6 = the flag, r7 = the count): the cached writer for
// course 2 (vertices are three shorts << 11, widened at 0x0602bda8; cache 0x06094ae4; screen 0x0602bd6c, depths
// 0x0602bd8c, normal 0x0602bd9c, key table 0x0602bdb8). The first vertex's camera y is kept at 0x0602bdb4 and lifts the
// key by 0xa0000 while 0x06063f54 is above it + 0x20000. Its leaves 0x0602bc7a (transform), 0x0602bcfc (projection)
// and 0x0602bd3c (cache probe, a jump through the continuation in r7 on a hit) are helpers (poly::run_cached).
uint f_0602b9e0(int param_1, undefined4 param_2, ushort param_3, int param_4) {
    static constexpr poly::CachedWriter w{0x06094ae4, 0x0602bd6c, 0x0602bd8c, 0x0602bd9c, 0x0602bdb8, 0x0602bda8,
                                          0x0602bdb4, true,       false,      true,       true};
    return poly::run_cached(w, std::uint32_t(param_1), param_2, std::uint8_t(param_3), param_4);
}

// 0x0602bdcc (r4 = the records, r5 = the 6-byte vertex table, r6 = the flag, r7 = the count): the clipping writer for
// course 2's rim (vertices widened at 0x06094f74; camera space 0x06094ef4, near flags 0x06094eec, normal 0x06094f24,
// screen 0x06094f54, range flags 0x06094ee4; key table 0x0602c470). The third vertex's widened y is kept at 0x06094fa4
// and lifts the key as 0x0602b9e0's does.
uint f_0602bdcc(int param_1, int param_2, ushort param_3, int param_4) {
    static constexpr poly::ClipWriter w{0x06094ef4, 0x06094eec, 0x06094f24, 0x06094f54, 0x06094ee4, 0x0602c470,
                                        0x06094f74, 0x06094fa4, true,       false,      true};
    return poly::run_clipped(w, std::uint32_t(param_1), std::uint32_t(param_2), std::uint8_t(param_3), param_4);
}

}  // namespace spe::game
