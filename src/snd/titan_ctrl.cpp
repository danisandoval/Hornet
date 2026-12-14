// Titan's controllers and program change (SOUNDS.BIN 0x0C12-0x1214, 0x1216-0x123C): the controller table at 0x0C2C
// (81 entries, controllers 0x00-0x50), every handler in it, and the program change. Ported from the 68000
// disassembly. The handlers get the channel record (a0), the channel (d5) and the value (d0).
//
// The 68000 loops over 21 channel records where the record count is 20 (0x0C40-0x0D7F): the 21st record is the
// queue's words at 0x0D80-0x0D8F, ported as the 68000 does it.
// Controller 0x3A (0x0FE4) repoints wave records at a copy of their samples and asks for the copy through 0x0C24 =
// 0xFFFFFFFE, then waits at 0x049A for 0x0C24 to clear. Nothing in SOUNDS.BIN or the game clears 0x0C24, and the banks'
// hooks (0x3060) never run in mode 5, so on the Saturn the wait would not end. The port records the request and does
// not wait (the same departure as the one-shot path, titan_voice.cpp); nothing copies the samples.
#include "snd/titan.h"

#include "snd/driver.h"
#include "snd/titan_layout.h"

namespace spe::snd {

using namespace titan_layout;

namespace {
constexpr std::uint32_t kDspIndex = kWork + 0xDB1;    // 0x0DB1: the current DSP program
constexpr std::uint32_t kFadeLevelDAD = kWork + 0xDAD;  // 0x0DAD: the fade level
constexpr std::uint32_t kFadeCountDAC = kWork + 0xDAC;  // 0x0DAC: the fade count
constexpr std::uint32_t kFadeFlag = kWork + 0xDAB;      // 0x0DAB: the fade (non-zero while it runs)
constexpr std::uint32_t kFadeSavedDAE = kWork + 0xDAE;  // 0x0DAE: the master saved at the fade's start
constexpr std::uint32_t kChannelRecords = kChannels;    // 0x0C40

std::int8_t s8(std::uint8_t v) { return std::int8_t(v); }
}  // namespace

// 0x0DB6: the 5-bit pan from a controller value: values under 16 (after >> 2) mean -(v) - 1 & 0x1F; 16 and up mean v & 0xF.
std::uint8_t Titan::pan_from_value(std::uint8_t value) {
    std::uint8_t d0 = std::uint8_t(value >> 2);
    if (d0 >= 0x10) return std::uint8_t(d0 & 0x0F);
    d0 = std::uint8_t(0 - d0);
    d0 = std::uint8_t(d0 - 1);
    return std::uint8_t(d0 & 0x1F);
}

// 0x0C12: a controller. The value is the byte after the controller number; the table at 0x0C2C gives the handler.
void Titan::controller(std::uint32_t chan_rec, std::uint32_t channel, std::uint32_t a3) {
    const std::uint8_t ctrl = rd8(a3);
    const std::uint8_t value = rd8(a3 + 1);
    if (ctrl > 0x50) return;  // 0x0C1A: bgt 0x0CCE
    switch (ctrl) {
    case 0x01: ctrl_modulation(chan_rec, channel, value); return;   // 0x0CD0
    case 0x02: ctrl_breath(chan_rec, channel, value); return;       // 0x0CE0
    case 0x07: ctrl_volume(chan_rec, channel, value); return;       // 0x0D1C
    case 0x0A: ctrl_pan(chan_rec, channel, value); return;          // 0x0D7C
    case 0x10: ctrl_master(channel, value); return;                 // 0x0DE4
    case 0x1A: ctrl_fade(value); return;                            // 0x0E5E
    case 0x20: ctrl_bank(chan_rec, value); return;                  // 0x0E7C
    case 0x29: ctrl_bits_29(chan_rec, channel, value); return;      // 0x0EEA
    case 0x2A: ctrl_bits_2a(channel, value); return;                // 0x0F14
    case 0x2B: ctrl_bits_2b(channel, value); return;                // 0x0F36
    case 0x2C: ctrl_dsp(value); return;                             // 0x0F5C
    case 0x2D: pan_table(value); return;                            // 0x0F8E
    case 0x2E: ctrl_slot_level(channel, value); return;             // 0x0FD0
    case 0x2F: ctrl_slot_pan(channel, value); return;               // 0x0DCE
    case 0x3A: ctrl_wave_update(value); return;                     // 0x0FE4
    case 0x40: ctrl_hold(chan_rec, channel, value); return;         // 0x109C
    case 0x50: ctrl_reset(channel, value); return;                  // 0x1106
    default:   // every other controller is rts
        return;
    }
}

// 0x0CD0 / 0x0CE0 with 0x0CEA: the per-channel modulation or breath level, written into the slot's LFO byte (0x13)
// of the channel's voices in use, with the bits in d3 kept.
void Titan::ctrl_table(std::uint32_t channel, std::uint8_t d0, std::uint8_t d3, std::uint32_t table) {
    if (rd8(table + channel) == d0) return;  // 0x0CEA: cmp.b (a2,d5),d0; beq rts
    wr8(table + channel, d0);
    for (std::uint32_t i = 0; i < 32; ++i) {
        const std::uint32_t v = kVoices + 0x10 * i;
        if (rd8(v + 4) != channel || rd8(v + 2) == 0) continue;
        const std::uint32_t s = rd16(v);
        set_chip8(s + 0x13, std::uint8_t((chip8(s + 0x13) & d3) | d0));
    }
}

void Titan::ctrl_modulation(std::uint32_t, std::uint32_t channel, std::uint8_t value) {
    ctrl_table(channel, std::uint8_t((value << 1) & 0xE0), 0x1F, kPanTable);  // 0x0CD0-0x0CE0
}

void Titan::ctrl_breath(std::uint32_t, std::uint32_t channel, std::uint8_t value) {
    ctrl_table(channel, std::uint8_t(value >> 4), 0xF8, kExpression);  // 0x0CE0
}

// 0x0D1C: the channel's volume (channel +3 gain: 2 v, +1 if non-zero), and channel +0xA (the scaled level, by the
// master volume unless flag bit 0), then every voice of the channel gets its TL from its level and the new volume.
void Titan::ctrl_volume(std::uint32_t chan_rec, std::uint32_t channel, std::uint8_t value) {
    std::uint8_t d0 = std::uint8_t(value << 1);
    if (d0 != 0) d0 = std::uint8_t(d0 + 1);
    wr8(chan_rec + 3, d0);                                            // 0x0D22
    if (d0 != 0) {                                                    // 0x0D26
        std::uint16_t d2 = 0xFF;                                      // 0x0D28
        if (!(rd8(chan_rec) & 0x01)) d2 = rd8(kMasterScale);          // 0x0D2C-0x0D34
        const std::uint16_t prod = std::uint16_t(std::uint16_t(d0) * d2);  // 0x0D38: mulu.w
        d0 = std::uint8_t(prod >> 8);                                 // 0x0D3A: lsr.w #8
        if (d0 != 0) d0 = std::uint8_t(d0 + 1);                       // 0x0D3C-0x0D3E
    }
    wr8(chan_rec + 0x0A, d0);                                         // 0x0D40
    for (std::uint32_t i = 0; i < 32; ++i) {                          // 0x0D44
        const std::uint32_t v = kVoices + 0x10 * i;
        if (rd8(v + 4) != channel || rd8(v + 2) == 0) continue;
        const std::uint32_t s = rd16(v);
        const std::uint16_t prod = std::uint16_t(std::uint16_t(rd8(v + 8)) * std::uint16_t(d0));  // mulu.w d0,d6
        std::uint8_t tl;
        if (prod == 0) {
            tl = 0xFF;                                                // 0x0D6C
        } else {
            tl = std::uint8_t(std::uint8_t(~std::uint8_t(prod >> 8)) >> 1);  // 0x0D64-0x0D68
        }
        set_chip8(s + 0x0D, tl);                                      // 0x0D6E
    }
}

// 0x0D7C: the pan of the channel (channel +6 keeps its bits 5-7) and of its voices (slot byte 0x16). Mono: nothing.
void Titan::ctrl_pan(std::uint32_t chan_rec, std::uint32_t channel, std::uint8_t value) {
    if (rd8(kMono) != 0) return;                                      // 0x0D80
    const std::uint8_t d0 = std::uint8_t((rd8(chan_rec + 6) & 0xE0) | pan_from_value(value));  // 0x0D82-0x0D8E
    wr8(chan_rec + 6, d0);
    for (std::uint32_t i = 0; i < 32; ++i) {                          // 0x0D92
        const std::uint32_t v = kVoices + 0x10 * i;
        if (rd8(v + 4) != channel || rd8(v + 2) == 0) continue;
        set_chip8(rd16(v) + 0x16, d0);                                // 0x0DA8
    }
}

// 0x0DCE: the slot (the channel's own slot, 0x20 x channel) byte 0x17's pan (bits 0-4); the level bits are kept.
void Titan::ctrl_slot_pan(std::uint32_t channel, std::uint8_t value) {
    if (rd8(kMono) != 0) return;                                      // 0x0DD2
    const std::uint32_t r = 0x17 + 0x20 * channel;                    // 0x0DD4: lsl.w #5
    set_chip8(r, std::uint8_t(chip8(r) & 0xE0));                      // 0x0DD6
    set_chip8(r, std::uint8_t(chip8(r) | pan_from_value(value)));     // 0x0DDE
}

// 0x0DE4: the master volume (value x 2, +1 if non-zero) into 0x0DA9, then every channel record in use and not
// holding its own level (flag bit 0 clear) takes the master's scale for its volume (+0xA), and its voices their TL.
void Titan::ctrl_master(std::uint32_t, std::uint8_t value) {
    std::uint8_t d0 = std::uint8_t(value << 1);                       // 0x0DE4
    if (d0 != 0) d0 = std::uint8_t(d0 + 1);
    master_apply(d0);
}

// 0x0DEA: the master scale stored and applied (also the tail of controller 0x50 = 0x7E, which enters here).
void Titan::master_apply(std::uint8_t d0) {
    wr8(kMasterScale, d0);                                            // 0x0DEA
    for (std::uint32_t c = kChannelRecords; c < kChannelRecords + 20 * 0x10; c += 0x10) {  // 0x0DEE: 20 records
        if (rd8(c) == 0) continue;                                    // 0x0DF4
        if (rd8(c) & 0x01) continue;                                  // 0x0DFA
        std::uint8_t d1 = std::uint8_t((std::uint16_t(rd8(c + 3)) * std::uint16_t(d0)) >> 8);  // 0x0E02-0x0E0A
        if (d1 != 0) d1 = std::uint8_t(d1 + 1);                       // 0x0E0E
        wr8(c + 0x0A, d1);                                            // 0x0E10
        for (std::uint32_t i = 0; i < 32; ++i) {                      // 0x0E14: the channel's voices in use
            const std::uint32_t v = kVoices + 0x10 * i;
            if (rd8(v + 2) == 0) continue;
            if (rd8(c + 1) != rd8(v + 4)) continue;
            const std::uint16_t prod = std::uint16_t(std::uint16_t(rd8(v + 8)) * std::uint16_t(rd8(c + 0x0A)));
            const std::uint8_t hi = std::uint8_t(prod >> 8);          // 0x0E36-0x0E3E: lsr.w #8, then the zero test
            const std::uint8_t tl = hi == 0 ? 0xFF : std::uint8_t(std::uint8_t(~hi) >> 1);
            set_chip8(rd16(v) + 0x0D, tl);                            // 0x0E48
        }
    }
}

// 0x0E5E: the fade starts (0x0DAB = the value, the counter 0x0DAC = the value, the master saved in 0x0DAE and the
// fade level 0x0DAD = half of it) only if no fade runs.
void Titan::ctrl_fade(std::uint8_t value) {
    if (rd8(kFadeFlag) != 0) return;                                  // 0x0E62
    wr8(kFadeFlag, value);                                            // 0x0E64
    wr8(kFadeCountDAC, value);                                        // 0x0E68
    const std::uint8_t master = rd8(kMasterScale);                    // 0x0E6C
    wr8(kFadeSavedDAE, master);                                       // 0x0E70
    wr8(kFadeLevelDAD, std::uint8_t(master >> 1));                    // 0x0E74-0x0E7A
}

// 0x0E7C: the bank's channel setup for program `value`: the channel records not in use (bit 0 clear) are cleared;
// the records of the entry in the table at 0x300C are copied in from the start, and each gets its volume from the
// master (0x0DA9) and its gain. Entries are relative: the table's word at 0x300C is the count, then the offsets.
void Titan::ctrl_bank(std::uint32_t, std::uint8_t value) {
    std::uint32_t a1 = rd32(kBankChannels);
    if (std::int16_t(std::uint16_t(value)) > std::int16_t(rd16(a1))) return;  // 0x0E80: bgt 0x0EE8
    a1 += rd16(a1 + 2 + 2 * std::uint32_t(value));                    // 0x0E84-0x0E8A
    const std::uint32_t count = rd8(a1);                              // 0x0E8E: move.b (a1)+,d7
    a1 += 1;
    if (count == 0) return;                                           // 0x0E90
    for (std::uint32_t c = kChannelRecords; c <= kChannelRecords + 20 * 0x10; c += 0x10) {  // 0x0E98: 21 records
        if (!(rd8(c) & 0x01)) wr8(c, 0);                              // 0x0E9C-0x0E9E
    }
    std::uint32_t a3 = kChannelRecords;                               // 0x0EA8
    for (std::uint32_t i = 0; i < count * 0x10; ++i) wr8(a3++, rd8(a1++));  // 0x0EB2
    for (std::uint32_t c = kChannelRecords; c <= kChannelRecords + 20 * 0x10; c += 0x10) {  // 0x0EBA: count records
        if (c >= kChannelRecords + count * 0x10) break;
        std::uint16_t d1 = rd8(c + 3);
        std::uint16_t d2 = 0xFF;
        if (!(rd8(c) & 0x01)) d2 = rd8(kMasterScale);                // 0x0ECA-0x0ED0
        const std::uint16_t prod = std::uint16_t(d1 * d2);            // 0x0ED4: mulu.w d1,d2
        std::uint8_t hi = std::uint8_t(prod >> 8);                    // 0x0ED6: lsr.w #8
        if (hi != 0) hi = std::uint8_t(hi + 1);                       // 0x0EDA-0x0EDC
        wr8(c + 0x0A, hi);                                            // 0x0EDC
    }
}

// 0x0EEA (cc 0x29): the channel record's +0xD from the value: (value & 0xF) << 3 | (value & 0x70) >> 4, for records of
// this channel (21 records, as the 68000 loops).
void Titan::ctrl_bits_29(std::uint32_t, std::uint32_t channel, std::uint8_t value) {
    const std::uint8_t d0 = std::uint8_t(std::uint8_t((value & 0x0F) << 3) | std::uint8_t((value & 0x70) >> 4));  // 0x0EEA-0x0EF8
    for (std::uint32_t c = kChannelRecords; c <= kChannelRecords + 20 * 0x10; c += 0x10) {  // 0x0EFA: 21 records
        if (rd8(c + 1) == channel) wr8(c + 0x0D, d0);                 // 0x0F00-0x0F06
    }
}

// 0x0F14 (cc 0x2A): channel +0xC keeps bits 3-6 and takes value >> 4 (d0 shifts on for each matching record, as the
// 68000's lsr.b #4,d0 does in the loop).
void Titan::ctrl_bits_2a(std::uint32_t channel, std::uint8_t value) {
    std::uint8_t d0 = value;
    for (std::uint32_t c = kChannelRecords; c <= kChannelRecords + 20 * 0x10; c += 0x10) {  // 0x0F18: 21 records
        if (rd8(c + 1) != channel) continue;
        wr8(c + 0x0C, std::uint8_t(rd8(c + 0x0C) & 0x78));           // 0x0F20
        d0 = std::uint8_t(d0 >> 4);                                   // 0x0F26
        wr8(c + 0x0C, std::uint8_t(rd8(c + 0x0C) | d0));              // 0x0F28
    }
}

// 0x0F36 (cc 0x2B): channel +0xC keeps bits 0-2 and takes (value << 3) & 0x78 (d0 shifts on per matching record).
void Titan::ctrl_bits_2b(std::uint32_t channel, std::uint8_t value) {
    std::uint8_t d0 = value;
    for (std::uint32_t c = kChannelRecords; c <= kChannelRecords + 20 * 0x10; c += 0x10) {  // 0x0F3A: 21 records
        if (rd8(c + 1) != channel) continue;
        d0 = std::uint8_t(d0 << 3);                                   // 0x0F42
        d0 &= 0x78;                                                   // 0x0F46
        wr8(c + 0x0C, std::uint8_t(rd8(c + 0x0C) & 0x07));            // 0x0F48
        wr8(c + 0x0C, std::uint8_t(rd8(c + 0x0C) | d0));              // 0x0F4E
    }
}

// 0x0F5C (cc 0x2C): the DSP program of the bank's table at 0x3018 (entry `value`, 320 longs) into the chip's DSP
// (COEF at 0x700); value 0x7F clears them. Over the table's count the call does nothing.
void Titan::ctrl_dsp(std::uint8_t value) {
    if (value == 0x7F) {                                              // 0x0F64
        for (std::uint32_t i = 0; i < 320; ++i) set_chip32(0x700 + 4 * i, 0);  // 0x0F86
        return;
    }
    std::uint32_t a1 = rd32(kBankDsp);                                // 0x0F6A
    if (std::int16_t(std::uint16_t(value)) > std::int16_t(rd16(a1))) return;  // 0x0F6E-0x0F70
    wr8(kDspIndex, value);                                            // 0x0F72
    a1 += rd16(a1 + 2 + 2 * std::uint32_t(value));                    // 0x0F76-0x0F7C
    for (std::uint32_t i = 0; i < 320; ++i) {                         // 0x0F7E
        set_chip32(0x700 + 4 * i, rd32(a1));
        a1 += 4;
    }
}

// 0x0FD0 (cc 0x2E): the slot's (0x20 x channel) byte 0x17 keeps its pan (bits 0-4) and takes the level from the value.
void Titan::ctrl_slot_level(std::uint32_t channel, std::uint8_t value) {
    const std::uint32_t r = 0x17 + 0x20 * channel;                    // 0x0FD0: lsl.w #5
    set_chip8(r, std::uint8_t(chip8(r) & 0x1F));                      // 0x0FD2
    const std::uint8_t d0 = std::uint8_t((value << 1) & 0xE0);        // 0x0FD8-0x0FDA
    set_chip8(r, std::uint8_t(chip8(r) | d0));                        // 0x0FDE
}

// 0x0FE4 (cc 0x3A): the wave table update. First the records repointed by the last update (0x0DAA of them) take their
// saved first longs back (0x0E20 on), and their loop starts (+8) move by the difference. The 68000 restores the first
// records of the table with a non-zero first byte, in order, not the ones it changed (kept). Then, unless the value is
// 0x7F, the bank's list `value` (0x3020) names waves that are repointed one after another at 0x3034 on: each record's
// first long is saved, replaced by the new place with bit 31 set, its loop start moved with it, and the copy (source,
// length, destination at 0x0C30) requested through 0x0C24 (see the file comment: not waited on, nothing copies).
void Titan::ctrl_wave_update(std::uint8_t value) {
    const std::uint8_t swaps = rd8(kWaveSwaps);                       // 0x0FE8
    if (swaps != 0) {                                                 // 0x0FEC
        wr8(kWaveSwaps, 0);                                           // 0x0FEE
        std::uint32_t d2 = 0;                                         // 0x0FF2
        std::uint32_t a2 = rd32(kBankWave);                           // 0x0FF6
        for (std::uint32_t n = 0; n < swaps; ++n) {                   // 0x0FF4 subq.b #1 then dbf: `swaps` times
            // 0x0FFE: the next record with a non-zero first byte (bounded to sound RAM; the 68000 is not)
            for (std::uint32_t guard = 0; rd8(a2) == 0 && guard < kSoundRamSize / 0x10; ++guard) a2 += 0x10;
            const std::uint32_t d1 = rd32(kWaveSaved + d2);           // 0x1008
            std::uint32_t d3 = rd32(a2);                              // 0x100C
            wr32(a2, d1);                                             // 0x1010
            wr32(a2 + 8, rd32(a2 + 8) + d1);                          // 0x1014
            d3 &= 0x7FFFFFFFu;                                        // 0x1018: bclr #31
            wr32(a2 + 8, rd32(a2 + 8) - d3);                          // 0x101C
            d2 += 4;                                                  // 0x1020
            a2 += 0x10;                                               // 0x1022
        }
    }
    if (value == 0x7F) return;                                        // 0x102A
    std::uint32_t a1 = rd32(kBankWaveLists);                          // 0x1030
    if (std::int16_t(std::uint16_t(value)) > std::int16_t(rd16(a1))) return;  // 0x1034: bgt
    a1 += rd16(a1 + 2 + 2 * std::uint32_t(value));                    // 0x1038-0x103E
    const std::uint32_t count = rd16(a1) & 0x0F;                      // 0x1040-0x1042: dbf, count + 1 waves
    a1 += 2;
    std::uint32_t d0 = rd32(kBankWaveDest);                           // 0x1046
    const std::uint32_t a3 = rd32(kBankWave);                         // 0x104A
    std::uint32_t a2 = kWaveSaved;                                    // 0x104E
    for (std::uint32_t i = 0; i <= count; ++i) {
        const std::int16_t d1 = std::int16_t(std::uint16_t(rd16(a1) << 4));  // 0x1056-0x1058: lsl.w #4 (a word index)
        a1 += 2;
        const std::uint32_t rec = a3 + std::uint32_t(std::int32_t(d1));
        const std::uint32_t d2 = rd32(rec);                           // 0x105A
        wr32(a2, d2);                                                 // 0x105E
        a2 += 4;
        wr32(rec, d0);                                                // 0x1060
        wr8(rec, std::uint8_t(rd8(rec) | 0x80));                      // 0x1064: bset #7
        wr8(kWaveSwaps, std::uint8_t(rd8(kWaveSwaps) + 1));           // 0x106A
        wr32(rec + 8, rd32(rec + 8) - d2);                            // 0x106E
        wr32(rec + 8, rd32(rec + 8) + d0);                            // 0x1072
        const std::uint32_t d6 = rd32(rec + 4) & 0x7FFFFFFFu;         // 0x1076-0x107A
        wr32(kWaveCopy, d2);                                          // 0x107E: source
        wr32(kWaveCopy + 4, d6);                                      // 0x1080: length
        wr32(kWaveCopy + 8, d0);                                      // 0x1082: destination
        wr32(kHandshake, 0xFFFFFFFEu);                                // 0x1084: the request
        // 0x108C: bsr 0x049A, the wait for 0x0C24 to clear (not waited on; see the file comment)
        d0 += d6;                                                     // 0x1090
    }
}

// 0x109C (cc 0x40): the hold (sustain). Any value but the bank's byte 0x307B sets the channel's hold flag (bit 6:
// note offs then hold their voices, 0x0AD2). That value clears it and keys off every held voice of the channel
// (voice +2 bit 1) as a note off does (0x10C6-0x10F6 is 0x0AE2's body: key off, the countdown, flags 0 and 5; the
// hold bit itself stays set until the voice is released).
void Titan::ctrl_hold(std::uint32_t chan_rec, std::uint32_t channel, std::uint8_t value) {
    if (value != rd8(kBankHoldOff)) {                                 // 0x109C: cmp.b 0x307B,d0
        wr8(chan_rec, std::uint8_t(rd8(chan_rec) | 0x40));            // 0x10A2: bset #6
        return;
    }
    wr8(chan_rec, std::uint8_t(rd8(chan_rec) & ~0x40));               // 0x10AA: bclr #6
    for (std::uint32_t i = 0; i < 32; ++i) {                          // 0x10B0
        const std::uint32_t v = kVoices + 0x10 * i;
        if (rd8(v + 4) != std::uint8_t(channel)) continue;            // 0x10B6
        if (!(rd8(v + 2) & 0x02)) continue;                           // 0x10BE
        key_off(v);                                                   // 0x10C6-0x10F6
    }
}

// 0x1106 (cc 0x50): resets, by value. 0x7C: the channel's modulation, breath and bend cleared and its voices
// released. 0x7D: every voice of the first class (flag bit 3) released, its channel's tables cleared. 0x7E (the fade's
// end, 0x14EC): every second-class voice in use released, its channel's tables cleared, and the master volume applied
// again. 0x7F: the DSP cleared with its ring (0x70000-0x7FFFF), every voice released, the counts and the channel
// tables cleared, the DSP program loaded again. Other values: nothing.
void Titan::ctrl_reset(std::uint32_t channel, std::uint8_t value) {
    switch (value) {
    case 0x7C:                                                        // 0x11F2
        channel_tables_clear(channel);
        for (std::uint32_t i = 0; i < 32; ++i) {                      // 0x11F6
            const std::uint32_t v = kVoices + 0x10 * i;
            if (rd8(v + 2) == 0) continue;                            // 0x11FC
            if (rd8(v + 4) != std::uint8_t(channel)) continue;        // 0x1202
            release(v);                                               // 0x1208
        }
        return;
    case 0x7D:                                                        // 0x1184
        for (std::uint32_t i = 0; i < 32; ++i) {
            const std::uint32_t v = kVoices + 0x10 * i;
            if (!(rd8(v + 2) & 0x08)) continue;                       // 0x118A: btst #3
            channel_tables_clear(rd8(v + 4));                         // 0x1192-0x1198 (0xFF for a control voice)
            release(v);                                               // 0x119A
        }
        return;
    case 0x7E:                                                        // 0x11A8
        for (std::uint32_t i = 0; i < 32; ++i) {
            const std::uint32_t v = kVoices + 0x10 * i;
            if (rd8(v + 2) == 0) continue;                            // 0x11AE
            if (s8(rd8(v + 9)) < 0) continue;                         // 0x11B4: bmi
            channel_tables_clear(rd8(v + 4));                         // 0x11BA-0x11C0
            release(v);                                               // 0x11C2
        }
        master_apply(rd8(kMasterScale));                              // 0x11CE: bra 0x0DEA
        return;
    case 0x7F:                                                        // 0x1126
        ctrl_dsp(0x7F);                                               // 0x1128: the DSP program cleared
        for (std::uint32_t a = 0x70000; a < 0x80000; a += 4) wr32(a, 0xE7ECE7ECu);  // 0x112C-0x113C
        for (std::uint32_t i = 0; i < 32; ++i) {                      // 0x1140
            const std::uint32_t v = kVoices + 0x10 * i;
            if (rd8(v + 2) != 0) release(v);                          // 0x1146-0x114C
        }
        wr8(kSounding0, 0);                                           // 0x1158
        wr8(kSounding1, 0);                                           // 0x115E
        for (std::uint32_t a = kBendTable; a < kBendTable + 0x40; a += 4) wr32(a, 0);  // 0x1164-0x116C
        // 0x1170-0x1176: a delay loop (no state)
        ctrl_dsp(rd8(kDspIndex));                                     // 0x117A-0x117E
        return;
    default:                                                          // 0x1124
        return;
    }
}

// 0x11D6: a channel's modulation (0x0DE0) and breath (0x0DF0) bytes and its bend word (0x0DC0) cleared. The channel is
// a byte: 0xFF (a control voice's) reaches 0x2EDF, 0x2EEF and 0x2FBE, as on the 68000.
void Titan::channel_tables_clear(std::uint32_t channel) {
    const std::uint32_t d5 = channel & 0xFF;
    wr8(kPanTable + d5, 0);                                           // 0x11D6
    wr8(kExpression + d5, 0);                                         // 0x11DE
    wr16(kBendTable + 2 * d5, 0);                                     // 0x11E6-0x11EC
}

// 0x1216: program change. The instrument table at 0x3004 (relative, the program's entry): bit 1 of the channel flags
// is set when the entry's first byte is negative (the range instrument), clear otherwise; the program goes to +2.
void Titan::program_change(std::uint32_t chan_rec, std::uint32_t, std::uint32_t a3) {
    const std::uint8_t prog = rd8(a3);                                // 0x1216
    std::uint32_t a1 = rd32(kBankRelative);                           // 0x121A
    if (std::int16_t(std::uint16_t(prog)) > std::int16_t(rd16(a1))) return;  // 0x121E-0x1220
    a1 += rd16(a1 + 2 + 2 * std::uint32_t(prog));                     // 0x1222-0x1228
    if (s8(rd8(a1)) < 0) {                                            // 0x122A
        wr8(chan_rec, std::uint8_t(rd8(chan_rec) | 0x02));            // 0x122E: bset #1
    } else {
        wr8(chan_rec, std::uint8_t(rd8(chan_rec) & ~0x02));           // 0x1236: bclr #1
    }
    wr8(chan_rec + 2, prog);                                          // 0x123C
}

}  // namespace spe::snd
