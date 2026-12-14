// 0x0603E000-0x0603EFFF (VDP2 library).
#include "game/functions.h"

namespace spe::game {

// 0x0603edc4 (VDP2 library): updates the window control bytes at `ctl` for the screens named in `mask`: each screen's
// byte is ORed with `set` when the screen's bit is in `screens`, else ANDed with `clear`. Bits 4 or 2 select byte 1,
// 8 or 0x80 byte 0, 0x10 byte 3, 0x20 byte 2, 1 byte 5, 0x100 byte 4, 0x10000 byte 7, 0x20000 byte 6. Returns r0 as
// the SH-2 leaves it: the last of bytes 1, 3, 2, 5, 4, 7, 6 changed (its old value sign-extended, ORed with `set` or
// ANDed with `clear`), else `clear` sign-extended (byte 0 does not pass through r0). No caller reads it.
uint f_0603edc4(uint param_1, uint param_2, Ptr<byte> param_3, byte param_4, byte param_5) {
    const std::uint32_t ctl = param_3.addr;
    uint r0 = uint(std::int32_t(std::int8_t(param_5)));
    auto update = [&](std::uint32_t select, std::uint32_t offset, bool through_r0) {
        if ((param_2 & select) == 0) return;
        const uint old = uint(std::int32_t(std::int8_t(G<byte>(ctl + offset).get())));
        const uint v = (param_1 & select) != 0 ? (old | std::uint8_t(param_4)) : (old & std::uint8_t(param_5));
        G<byte>(ctl + offset) = std::uint8_t(v);
        if (through_r0) r0 = v;
    };
    update(4 | 2, 1, true);
    update(8 | 0x80, 0, false);
    update(0x10, 3, true);
    update(0x20, 2, true);
    update(1, 5, true);
    update(0x100, 4, true);
    update(0x10000, 7, true);
    update(0x20000, 6, true);
    return r0;
}

}  // namespace spe::game
