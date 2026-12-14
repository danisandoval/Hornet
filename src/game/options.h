// The options screen's shared pieces (scenes 8 / 9; code_06019.cpp, code_0601a.cpp): the SH-2 repeats them in each
// row's function; the port keeps one copy.
//
// Rows (cursor 0x06085ff0): 0 game mode (0x0605ad00), 1 difficulty (0x0605ad0c), 2 enemy level (0x0605ad04),
// 3 sound mode (0x0605d241), 4 music test (0x0605d248), 5 sound test (0x0605d24c), 6 key assign, 7 exit; their
// handlers are the table 0x0605d260. Labels: the strings 0x0605d294 [row] at the cells 0x06049afc [row] (column,
// line bytes). 0x0605d242 is the blink counter, 0x0605d243 the hold-repeat counter (both count up every frame in
// 0x06019a48).
#pragma once

#include <cstdint>

#include "game/functions.h"

namespace spe::game::options {

// The cell offset of an options row label: (line * 0x40 + column) * 2 from the bytes at 0x06049afc + 2 * row.
inline int cell(std::uint32_t row) {
    const std::uint32_t at = 0x06049afc + row * 2;
    return (int(G<byte>(at + 1).get()) * 0x40 + int(G<byte>(at).get())) * 2;
}

// 0x06019bc8, 0x06019db8, 0x06019fb2: an options row's choices (`count` text records, record numbers the halfwords
// at `recs`, cells the byte pairs at `cells`) on table 0xc. On the cursor's row (`row`) the chosen one (`value`, a
// longword) blinks between banks 6 and 7 on 0x0605d242 (below 8: 6; above 16 the counter restarts) and the others are
// bank 3; on other rows the chosen one is bank 6 and the others bank 5.
inline void choices(int row, std::uint32_t value, std::uint32_t count, std::uint32_t recs, std::uint32_t cells) {
    const bool cursor = G<sbyte>(0x06085ff0).get() == row;
    for (std::uint32_t i = 0; i < count; ++i) {
        int bank;
        if (i == G<uint>(value).get()) {
            if (!cursor) {
                bank = 6;
            } else if (G<byte>(0x0605d242).get() < 8) {
                bank = 6;
            } else {
                bank = 7;
                if (G<byte>(0x0605d242).get() > 16) G<byte>(0x0605d242) = 0;
            }
        } else {
            bank = cursor ? 3 : 5;
        }
        const std::uint32_t rec = 0x06063750 + std::uint32_t(G<ushort>(recs + i * 2).get()) * 8;
        const std::uint32_t at = cells + i * 2;
        const int offset = (int(G<byte>(at + 1).get()) * 0x40 + int(G<byte>(at).get())) * 2;
        f_06028400(0xc, Ptr<short>(G<uint>(rec)), offset, bank * 0x1000 + int(G<uint>(rec + 4).get()));
    }
}

// The left / right input of the options rows 0x06019d14, 0x06019ef0, 0x0601a0f0, 0x0601a80c (longword `value`) and
// 0x0601a940 (a byte): the pad edges right (0x8000) / left (0x4000) step it and clear the repeat counter 0x0605d243;
// else, held right / left (0x06063d98) step it when the counter has reached `repeat`.
template <class T>
void step(std::uint32_t value, int repeat) {
    const std::uint16_t edge = G<ushort>(0x06063d9a), held = G<ushort>(0x06063d98);
    int by = 0;
    if ((edge & 0x8000) != 0) by = 1;
    else if ((edge & 0x4000) != 0) by = -1;
    else if ((held & 0x8000) != 0) by = G<sbyte>(0x0605d243).get() == repeat ? 1 : 0;
    else if ((held & 0x4000) != 0) by = G<sbyte>(0x0605d243).get() == repeat ? -1 : 0;
    if (by == 0) return;
    G<T>(value) = T(G<T>(value).get() + by);
    G<sbyte>(0x0605d243) = 0;
}

}  // namespace spe::game::options
