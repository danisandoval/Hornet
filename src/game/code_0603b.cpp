// 0x0603B000-0x0603BFFF (SDK library range).
#include "game/functions.h"

namespace spe::game {

// 0x0603bf7c: SH-2 cache purge and set-up through CCR (0xfffffe92): disables the cache, clears every way's tags
// (writes to the 0x60000000 address array), sets the two-way mode bit from `two_way`, then enables it again. The port
// has no SH-2 cache: nothing to do.
void f_0603bf7c(byte two_way) {}

}  // namespace spe::game
