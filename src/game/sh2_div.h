// The SH-2 divide step (DIV0S/DIV0U/DIV1) and the carry-chain steps the library's 32-bit divide routines use
// (0x06034ffc signed, 0x06035f44 unsigned), reproduced bit for bit.
#pragma once

#include <cstdint>

namespace spe::game {

struct Sh2Div {
    bool M = false, Q = false, T = false;

    void div0u() { M = Q = T = false; }
    // DIV0S Rm,Rn
    void div0s(std::uint32_t rn, std::uint32_t rm) {
        Q = (rn >> 31) != 0;
        M = (rm >> 31) != 0;
        T = Q != M;
    }
    // DIV1 Rm,Rn: returns the new Rn.
    std::uint32_t div1(std::uint32_t rn, std::uint32_t rm) {
        const bool old_q = Q;
        Q = (rn >> 31) != 0;
        rn = (rn << 1) | (T ? 1u : 0u);
        const std::uint32_t tmp0 = rn;
        bool tmp1;
        if (!old_q) {
            if (!M) {
                rn -= rm;
                tmp1 = rn > tmp0;
                Q = !Q ? tmp1 : !tmp1;
            } else {
                rn += rm;
                tmp1 = rn < tmp0;
                Q = !Q ? !tmp1 : tmp1;
            }
        } else {
            if (!M) {
                rn += rm;
                tmp1 = rn < tmp0;
                Q = !Q ? tmp1 : !tmp1;
            } else {
                rn -= rm;
                tmp1 = rn > tmp0;
                Q = !Q ? !tmp1 : tmp1;
            }
        }
        T = (Q == M);
        return rn;
    }
    // ROTCL Rn
    std::uint32_t rotcl(std::uint32_t rn) {
        const bool carry = (rn >> 31) != 0;
        rn = (rn << 1) | (T ? 1u : 0u);
        T = carry;
        return rn;
    }
    // SUBC Rm,Rn
    std::uint32_t subc(std::uint32_t rn, std::uint32_t rm) {
        const std::uint32_t tmp1 = rn - rm;
        const std::uint32_t tmp0 = rn;
        rn = tmp1 - (T ? 1u : 0u);
        T = (tmp0 < tmp1) || (tmp1 < rn);
        return rn;
    }
    // ADDC Rm,Rn
    std::uint32_t addc(std::uint32_t rn, std::uint32_t rm) {
        const std::uint32_t tmp1 = rn + rm;
        const std::uint32_t tmp0 = rn;
        rn = tmp1 + (T ? 1u : 0u);
        T = (tmp0 > tmp1) || (tmp1 > rn);
        return rn;
    }
};

}  // namespace spe::game
