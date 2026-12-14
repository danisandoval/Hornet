// Titan's control records (SOUNDS.BIN 0x1698-0x190E): the commands with byte1 0x70 and up. The game posts them as
// 0xA07000FF + (n << 8) (types 1, 2, 3, 5: channels 0-3, the parameter n in byte2; the race's engine sounds). Ported
// from the 68000 disassembly.
//
// A control record R (16 bytes at *0x3054 + 16 x (byte0 & 0xF), in the bank: GAMED has four, the other banks none):
// +0 the voices it owns (bit k for the group's entry k), +1 its group (the table at *0x3050), +2 the pan, +3 the
// slot's input byte (0x15), +4 a byte from the group header, +7 the last parameter, +8.. the voice number of each
// entry. A group: a word count (entries - 1), a header word (bytes copied to +3 and +4 by 0x74), then 12-byte entries:
// +0 the wave index, +2 the low and +3 the high parameter, +4 a pointer to a TL byte per parameter, +8 a pointer to a
// pitch word per parameter. A parameter inside an entry's range keeps its voice sounding at that TL and pitch; outside
// it, the voice is keyed off. The voices are class 1 (priority bit 7) on channel 0xFF (no channel event reaches them).
//
// Departure (as the note path, titan_voice.cpp): a pick with no free voice skips the entry; the 68000 would go on with
// a4 left past the voice ring.
#include "snd/titan.h"

#include "snd/titan_layout.h"

namespace spe::snd {

using namespace titan_layout;

namespace {
std::int8_t s8(std::uint8_t v) { return std::int8_t(v); }
bool owned(std::uint8_t mask, std::uint32_t k) { return (mask >> (k & 7)) & 1; }  // btst d6,(a0): bit mod 8
}  // namespace

// 0x1698: the bank's control records (none when the group pointer 0x3050 is negative); the record from byte0's
// channel nibble (d5), the handler from byte1 & 7 (the bra table at 0x16B6). `a3` is byte1's address.
void Titan::control(std::uint32_t a3) {
    if (rd32(kBankGroups) & 0x80000000u) return;                     // 0x1698: tst.l 0x3050; bmi rts
    const std::uint32_t r = rd32(kBankControls) + 16 * (rd8(a3 - 1) & 0x0F);  // 0x169E-0x16A8
    const std::uint8_t b1 = rd8(a3);
    a3 += 1;                                                          // byte2
    switch (b1 & 7) {                                                 // 0x16AA-0x16B4
    case 0: control_param(r, a3); return;                             // 0x16D4
    case 1: control_pan(r, rd8(a3)); return;                          // 0x1864
    case 2: control_bits(r, std::uint8_t(rd8(a3) >> 4), 0x78); return;  // 0x189A
    case 3: control_bits(r, std::uint8_t((rd8(a3) & 0x0F) << 3), 0x07); return;  // 0x18D6
    case 4: control_group(r, rd8(a3)); return;                        // 0x18E4
    default: return;                                                  // 0x16CA-0x16D2: rts
    }
}

// 0x16D4 (0x70): the parameter P = byte2. Zero keys off every voice of the record (0x1842); the same P again does
// nothing; any other P walks the group's entries (0x16FC): below the entry's low bound (unsigned) or above its high
// bound (signed) its voice is keyed off; inside, the voice takes the entry's TL and pitch for P, and is started first
// when the record does not own one yet.
void Titan::control_param(std::uint32_t r, std::uint32_t a3) {
    const std::uint8_t g = rd8(r + 1);                                // 0x16D4
    std::uint32_t a2 = rd32(kBankGroups);                             // 0x16D8
    if (std::int16_t(g) > std::int16_t(rd16(a2))) return;             // 0x16DC: bgt rts
    const std::uint16_t g4 = std::uint16_t(g << 2);                   // 0x16E0: lsl.w #2
    a2 = rd32(a2 + 2 + g4);                                           // 0x16E2
    const std::uint8_t p = rd8(a3);                                   // 0x16E6: move.b (a3)+,d0 (the word keeps g4's high byte)
    const std::uint16_t d0 = std::uint16_t((g4 & 0xFF00) | p);
    if (p == 0) {                                                     // 0x16E8: beq 0x1842
        control_release_all(r, a2);
        return;
    }
    if (p == rd8(r + 7)) return;                                      // 0x16EC
    wr8(r + 7, p);                                                    // 0x16F2
    std::uint16_t d7 = rd16(a2);                                      // 0x16F6: the count (dbf: count + 1 entries)
    a2 += 4;                                                          // 0x16F6-0x16F8: the count and the header word
    for (std::uint32_t k = 0;; ++k) {                                 // 0x16FA: d6 = 0
        if (p < rd8(a2 + 2)) {                                        // 0x16FC: bcc (unsigned)
            if (owned(rd8(r), k)) control_release(r, k);              // 0x1702-0x170A
        } else if (s8(p) > s8(rd8(a2 + 3))) {                         // 0x170E: bgt (signed)
            if (owned(rd8(r), k)) control_release(r, k);              // 0x1804-0x180A
        } else if (owned(rd8(r), k)) {                                // 0x1716
            const std::uint32_t v = kVoices + 16 * (rd8(r + 8 + k) & 0x1F);  // 0x171C-0x172A
            control_level(rd16(v), a2, d0);                           // 0x172E-0x1744
        } else {
            control_start(r, a2, k, d0);                              // 0x174A
        }
        a2 += 12;                                                     // 0x180C
        if (d7-- == 0) break;                                         // 0x1812: dbf d7
    }
}

// 0x172E-0x1744 and 0x179E-0x17B4: the slot's TL (byte 0x0D) and pitch (word 0x10) for the parameter, from the
// entry's tables (indexed by d0's word, the pitch by twice it).
void Titan::control_level(std::uint32_t slot, std::uint32_t entry, std::uint16_t d0) {
    set_chip8(slot + 0x0D, rd8(rd32(entry + 4) + d0));
    const std::int16_t i2 = std::int16_t(std::uint16_t(d0 << 1));    // lsl.w #1 (a word index)
    set_chip16(slot + 0x10, rd16(rd32(entry + 8) + std::uint32_t(std::int32_t(i2))));
}

// 0x174A: a voice started for entry k (when class 1 is under the bank's limit, 0x307C). A voice from the pick (0x0A16:
// d96 = 0x80, so any voice may be stolen); it is owned by the record, keyed off, given its TL and pitch, no FM, the LFO
// word 0x71B4, the record's input byte (+3) and pan (+2, direct level 2), the wave's EG and its sample (0x087E, rate
// 0x0100), and keyed on.
void Titan::control_start(std::uint32_t r, std::uint32_t entry, std::uint32_t k, std::uint16_t d0) {
    if (s8(rd8(kBankMaxVoices)) <= s8(rd8(kSounding1))) return;       // 0x174A-0x1752: ble
    wr8(kD96, 0x80);                                                  // 0x1756
    std::uint32_t v = 0;
    if (!pick(v)) return;                                             // 0x1760: bsr 0x0A16 (see the file comment)
    wr8(v + 2, 0x08);                                                 // 0x1768
    const std::uint32_t s = rd16(v);                                  // 0x176E: d4
    set_chip8(s + 0x00, 0x10);                                        // 0x1772: key off
    wr8(r + 8 + k, std::uint8_t(s >> 5));                             // 0x1778-0x177C: the voice number
    wr8(r, std::uint8_t(rd8(r) | (1u << (k & 7))));                   // 0x1780: bset d6
    wr8(v + 5, std::uint8_t(k));                                      // 0x1784
    wr8(v + 4, 0xFF);                                                 // 0x1788
    wr8(v + 9, std::uint8_t(rd8(kSounding1) | 0x80));                 // 0x178E-0x1794
    wr8(kSounding1, std::uint8_t(rd8(kSounding1) + 1));               // 0x179A
    control_level(s, entry, d0);                                      // 0x179E-0x17B4
    set_chip8(s + 0x0C, 0);                                           // 0x17B6
    set_chip16(s + 0x0E, 0);                                          // 0x17BA
    set_chip16(s + 0x12, 0x71B4);                                     // 0x17BE
    set_chip8(s + 0x15, rd8(r + 3));                                  // 0x17C4
    set_chip8(s + 0x16, std::uint8_t((rd8(r + 2) & 0x1F) | 0x40));    // 0x17CA-0x17D6
    const std::uint32_t wave = rd32(kBankWave) + ((rd16(entry) & 0x3FFu) << 4);  // 0x17DA-0x17EE
    set_chip32(s + 0x08, rd32(wave + 0x0C));                          // 0x17F0: EG
    wave_start(v, wave, 0x0100);                                      // 0x17F6-0x17FA: bsr 0x087E
}

// 0x1818: entry k's voice keyed off, armed for release at the next timer C tick (flag bit 0, countdown 1), and no
// longer owned.
void Titan::control_release(std::uint32_t r, std::uint32_t k) {
    const std::uint32_t slot = (rd8(r + 8 + k) & 0x1Fu) << 5;         // 0x1818-0x1820
    set_chip8(slot + 0x00, 0x10);                                     // 0x1822
    const std::uint32_t v = kVoices + (slot >> 1);                    // 0x1828-0x182C
    wr8(v + 2, std::uint8_t(rd8(v + 2) | 0x01));                      // 0x182E
    wr32(v + 0x0C, 1);                                                // 0x1834
    wr8(r, std::uint8_t(rd8(r) & ~(1u << (k & 7))));                  // 0x183C: bclr d6
}

// 0x1842 (P = 0): if a parameter was set, it is forgotten and every owned voice of the group's entries keyed off.
void Titan::control_release_all(std::uint32_t r, std::uint32_t group) {
    if (rd8(r + 7) == 0) return;                                      // 0x1842
    wr8(r + 7, 0);                                                    // 0x1848
    std::uint16_t d7 = rd16(group);                                   // 0x184C
    for (std::uint32_t k = 0;; ++k) {                                 // 0x1852
        if (owned(rd8(r), k)) control_release(r, k);                  // 0x1854-0x185A
        if (d7-- == 0) break;                                         // 0x185E: dbf
    }
}

// 0x1864 (0x71): the record's pan (+2) from byte2 (0x0DB6), and the owned voices' slot byte 0x16 = pan | 0x40.
void Titan::control_pan(std::uint32_t r, std::uint8_t value) {
    std::uint8_t d0 = pan_from_value(value);                          // 0x1866
    wr8(r + 2, d0);                                                   // 0x186A
    d0 = std::uint8_t(d0 | 0x40);                                     // 0x186E
    for (std::uint32_t k = 0; k < 8; ++k) {                           // 0x1872-0x1894
        if (!owned(rd8(r), k)) continue;
        set_chip8(rd16(kVoices + 16 * (rd8(r + 8 + k) & 0x1F)) + 0x16, d0);  // 0x187C-0x188E
    }
}

// 0x18A2 (0x72: byte2 >> 4 into the bits outside 0x78; 0x73: (byte2 & 0xF) << 3 into the bits outside 0x07): the
// record's input byte (+3), written to the owned voices' slot byte 0x15.
void Titan::control_bits(std::uint32_t r, std::uint8_t d0, std::uint8_t keep) {
    const std::uint8_t d1 = std::uint8_t((rd8(r + 3) & keep) | d0);   // 0x18A2-0x18A8
    wr8(r + 3, d1);                                                   // 0x18AA
    for (std::uint32_t k = 0; k < 8; ++k) {                           // 0x18AE-0x18D0
        if (!owned(rd8(r), k)) continue;
        set_chip8(rd16(kVoices + 16 * (rd8(r + 8 + k) & 0x1F)) + 0x15, d1);  // 0x18B8-0x18CA
    }
}

// 0x18E4 (0x74): a record that owns no voice takes group byte2 (if the table has it): +1 the group, +2 cleared, +3
// and +4 from the group's header word.
void Titan::control_group(std::uint32_t r, std::uint8_t value) {
    if (rd8(r) != 0) return;                                          // 0x18E4
    std::uint32_t a2 = rd32(kBankGroups);                             // 0x18EE
    if (std::int16_t(value) > std::int16_t(rd16(a2))) return;         // 0x18F2: bgt
    wr8(r + 1, value);                                                // 0x18F6
    wr8(r + 2, 0);                                                    // 0x18FA
    a2 = rd32(a2 + 2 + 4 * std::uint32_t(value));                     // 0x18FE-0x1900
    wr8(r + 3, rd8(a2 + 2));                                          // 0x1904-0x1906
    wr8(r + 4, rd8(a2 + 3));                                          // 0x190A
}

}  // namespace spe::snd
