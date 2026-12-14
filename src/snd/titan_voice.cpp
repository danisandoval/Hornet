// Titan's channel events and note path (SOUNDS.BIN 0x0550-0x0BA0, 0x0AA2-0x0B1A, 0x03D8-0x049A): the channel event
// dispatch, note on (key map or range instrument, wave record, voice allocation and stealing, the voice's register
// writes, key on), note off (hold or release), voice release, and the pitch. Ported from the 68000 disassembly.
// Register names in the comments follow the 68000: a0 = the channel record, a4 = the voice record (16 bytes at
// 0x2600 + 16 n), a2 = the instrument or wave record, d5 = the channel number from the queue entry, d3 = the note.
//
// Open, kept as the 68000 leaves them (titan_spec.md 13.4 and 13.5; the owner's call):
// - 0x049A waits while 0x0C24 is non-zero, and the one-shot path then waits for 0x0C28 to be set. Nothing in the
//   driver or the game writes either word, so the 68000 would spin here. The port does not wait: it stores the words
//   as the 68000 does and carries on.
// - A pick with no free voice (0x0A3C-0x0A44) returns from the note at once. The 68000 would return into the key-on
//   with a4 past the voice ring (a quirk not reproduced).
#include "snd/titan.h"

#include "snd/titan_layout.h"

namespace spe::snd {

using namespace titan_layout;

namespace {
// Signed byte reads and compares, as the 68000's bge/bpl/bmi/blt see them.
std::int8_t s8(std::uint8_t v) { return std::int8_t(v); }
}  // namespace

// 0x0550: the handler by byte0 bits 4-6 (the table at 0x0560: 0x80 note off, 0x90 note on, 0xB0 controller, 0xC0
// program change, 0xE0 pitch bend; 0xA0 and 0xD0 are rts). The index is byte0 >> 2 & 0x1C, as the 68000 computes it.
void Titan::channel_event(std::uint32_t chan_rec, std::uint32_t channel, std::uint32_t a3) {
    switch ((rd8(kLastEvent) >> 2) & 0x1C) {
    case 0x00:  // 0x0AA2: note off (byte1 is the note)
        note_off(chan_rec, channel, rd8(a3));
        return;
    case 0x04:  // 0x057E: note on
        note_on(chan_rec, channel, a3);
        return;
    case 0x0C:  // 0x0C12: controllers
        controller(chan_rec, channel, a3);
        return;
    case 0x10:  // 0x1216: program change
        program_change(chan_rec, channel, a3);
        return;
    case 0x18:  // 0x0B1A: pitch bend
        pitch_bend(chan_rec, channel, a3);
        return;
    default:  // 0x08, 0x14, 0x1C: rts
        return;
    }
}

// 0x0AA2 / 0x0AA6: every voice in use (flags & 0x72 == 0x40), with this channel and note, goes to hold or release.
void Titan::note_off(std::uint32_t chan_rec, std::uint32_t channel, std::uint8_t note) {
    for (std::uint32_t i = 0; i < 32; ++i) {
        const std::uint32_t v = kVoices + 0x10 * i;
        if ((rd8(v + 2) & 0x72) != 0x40) continue;
        if (rd8(v + 3) != note || rd8(v + 4) != channel) continue;
        hold_or_release(chan_rec, v);
    }
}

// 0x0AD2: a note off on a channel with flag bit 6 holds the voice (bit 1, released later); otherwise it is keyed off.
void Titan::hold_or_release(std::uint32_t chan_rec, std::uint32_t v) {
    if (rd8(chan_rec) & 0x40) {
        wr8(v + 2, std::uint8_t(rd8(v + 2) | 0x02));
        return;
    }
    key_off(v);
}

// 0x0AE2: the voice keyed off, its flags 0 and 5 set, and the countdown (+0x0E) set from the record's +0x0C: 1 when
// +0x0C is zero, else the smaller of +0x0C and the countdown already running.
void Titan::key_off(std::uint32_t v) {
    set_chip8(rd16(v), 0x10);
    wr8(v + 2, std::uint8_t(rd8(v + 2) | 0x01));
    wr8(v + 2, std::uint8_t(rd8(v + 2) | 0x20));
    const std::uint16_t d0 = rd16(v + 0x0C);
    if (d0 == 0) {
        wr32(v + 0x0C, 1);
        return;
    }
    if (rd16(v + 0x0E) != 0 && d0 >= rd16(v + 0x0E)) return;
    wr16(v + 0x0E, d0);
}

// 0x03D8: a voice released: keyed off, its flags, countdown, priority and group cleared, the counts and the other
// voices' priorities adjusted; with flag bit 2 (a one-shot block) the block's bit in the voice mask is freed too.
void Titan::release(std::uint32_t v) {
    const std::uint32_t s = rd16(v);
    set_chip8(s + 0x0B, 0x1F);
    set_chip8(s + 0x00, 0x10);
    const std::uint8_t flags = rd8(v + 2);
    if (flags & 0x04) {
        wr16(kWork + 0xC00, 0);                  // 0x03F0: lea 0xC00 (A6), clr.w (a3)
        wr32(kHandshake, v - 0x5000);            // 0x03FA: c24 = voice - 0x5000
        // 0x049A: the 68000 waits here while c24 is non-zero (open; see the file comment). Not waited on.
        const std::uint32_t sh = rd8(v + 6) & 63;  // lsl.l d2,d6: a count of 32 or more shifts the bit out
        const std::uint32_t m = sh < 32 ? (1u << sh) : 0u;
        wr32(kVoiceMask, rd32(kVoiceMask) & ~m);
    }
    const std::uint8_t p = rd8(v + 9);  // 0x0418: the old priority (d2)
    wr8(v + 2, 0);
    wr32(v + 0x0C, 0);
    wr8(v + 0x0B, 0);
    wr8(v + 7, 0);
    if (s8(p) >= 0) {  // 0x0430: a class 0 voice
        wr8(v + 9, 0);
        std::int8_t da0 = std::int8_t(std::int8_t(rd8(kSounding0)) - 1);  // subq.b, clamped at zero (bpl)
        wr8(kSounding0, da0 < 0 ? 0 : std::uint8_t(da0));
        if (flags & 0x04) wr8(kCount2, std::uint8_t(rd8(kCount2) - 1));  // 0x0448
        for (std::uint32_t i = 0; i < 32; ++i) {  // 0x044C: the voices younger than this one age down
            const std::uint32_t a = kVoices + 0x10 * i + 9;
            if (s8(rd8(a)) < 0) continue;
            if (p >= rd8(a)) continue;
            wr8(a, std::uint8_t(rd8(a) - 1));
        }
    } else {  // 0x0466: a class 1 voice (priority bit 7)
        wr8(v + 9, 0);
        std::int8_t da1 = std::int8_t(std::int8_t(rd8(kSounding1)) - 1);
        wr8(kSounding1, da1 < 0 ? 0 : std::uint8_t(da1));
        if (flags & 0x04) wr8(kCount3, std::uint8_t(rd8(kCount3) - 1));  // 0x047C
        for (std::uint32_t i = 0; i < 32; ++i) {  // 0x0480
            const std::uint32_t a = kVoices + 0x10 * i + 9;
            if (s8(rd8(a)) >= 0) continue;
            if (p >= rd8(a)) continue;
            wr8(a, std::uint8_t(rd8(a) - 1));
        }
    }
}

// 0x0A00: a free voice from the round-robin ring (0xDA4), or a steal (0x0A52). Returns false when the note is aborted.
bool Titan::pick(std::uint32_t& v) {
    if (rd8(kD96) == 0) {  // 0x0A04: tst.b d96; bne 0x0A16
        const std::uint8_t d0 = std::uint8_t(rd8(kCount3) + rd8(kCount2));  // 0x0A06
        if (s8(d0) >= s8(rd8(kBankVoiceShift))) {                          // bge 0x0A52
            v = steal();
            return true;
        }
    }
    const std::uint8_t busy = std::uint8_t(rd8(kSounding0) + rd8(kSounding1));  // 0x0A16
    if (busy == 0x20) {  // beq 0x0A52
        v = steal();
        return true;
    }
    std::uint32_t a4 = rd32(kRoundRobin);  // 0x0A24
    for (int i = 0; i < 32; ++i) {
        if (a4 == kVoicesEnd) a4 = kVoices;  // 0x0A2A
        if (rd8(a4 + 2) == 0) {              // 0x0A36: a free voice
            wr32(kRoundRobin, a4 + 0x10);    // 0x0A46
            v = a4;
            return true;
        }
        a4 += 0x10;
    }
    return false;  // 0x0A44: no free voice (open, see the file comment)
}

// 0x0A52: the steal. A voice of the lowest priority among those allowed (flag bit 2 with no wave, or any with the
// mode's wave flag), or the one of bit 5 with the highest priority value, is released; it is the voice the note takes.
std::uint32_t Titan::steal() {
    std::uint32_t a1 = kVoices;
    std::uint32_t a3 = 0;
    std::uint8_t d1 = 32;
    std::uint8_t d6 = 32;
    for (std::uint32_t i = 0; i < 32; ++i) {
        const std::uint32_t v = kVoices + 0x10 * i;
        if (rd8(kD96) == 0 && !(rd8(v + 2) & 0x04)) continue;  // 0x0A5E-0x0A6A
        // 0x0A6C: the lowest priority (+9) so far: d1 starts at 32 and keeps the smaller
        if (!(d1 < rd8(v + 9))) {
            d1 = rd8(v + 9);
            a1 = v;
        }
        // 0x0A78: among voices with flag bit 5, the one with the lowest priority (d6 keeps the smaller)
        if (rd8(v + 2) & 0x20) {
            if (!(d6 < rd8(v + 9))) {
                d6 = rd8(v + 9);
                a3 = v;
            }
        }
    }
    const std::uint32_t v = d6 != 32 ? a3 : a1;  // 0x0A94
    release(v);
    return v;
}

// 0x0704 (after the pick, and from 0x0A52's keep): the voice is keyed for the note. Writes the instrument's fields,
// the channel's pan and volume, the pitch and the wave's envelope, sample address, loop and countdown, then key on.
void Titan::key_on(std::uint32_t chan_rec, std::uint32_t channel, std::uint32_t v, std::uint32_t a2) {
    const std::uint32_t s = rd16(v);  // 0x0708: the voice's slot offset (d4)
    set_chip8(s + 0x00, 0x10);        // 0x070E: key off first (the chip's KYONEX with KYONB clear)

    std::uint8_t d2;  // the note byte for the pitch and the rate (0x75E or 0x792)
    if (rd8(chan_rec) & 0x02) {  // 0x0714: btst #1 (0x071E): the instrument's own fields
        wr8(v + 0x0B, rd8(a2 + 6));
        wr8(v + 7, rd8(a2 + 7));
        wr8(v + 0x0A, rd8(a2 + 3));
        std::uint8_t d0 = rd8(a2 + 4);
        if (s8(d0) < 0) d0 = rd8(chan_rec + 6);  // 0x0734: bpl skips the channel's pan when the instrument's is positive
        pan_write(s, d0);                         // 0x073A (0x09F0)
        d0 = rd8(chan_rec + 0x0D);                // 0x073E
        if (d0 != 0) {
            wr8(chan_rec + 0x0D, 0);              // 0x0744
        } else {
            d0 = rd8(chan_rec + 0x0C);            // 0x074A
            if ((d0 & 7) == 0) d0 = rd8(a2 + 5);  // 0x0756
        }
        set_chip8(s + 0x15, d0);                  // 0x075A
        d2 = rd8(a2 + 2);                         // 0x075E
        wr8(v + 2, std::uint8_t(rd8(v + 2) | 0x10));  // 0x0762: bset #4
        if (rd8(chan_rec) & 0x01) {               // 0x0768: btst #0: the first class (0x0770)
            wr8(v + 9, std::uint8_t(rd8(kSounding1) | 0x80));
            wr8(kSounding1, std::uint8_t(rd8(kSounding1) + 1));
            wr8(v + 2, std::uint8_t(rd8(v + 2) | 0x08));
            if (rd8(kD96) == 0) wr8(kCount3, std::uint8_t(rd8(kCount3) + 1));  // 0x0786
        } else {
            wr8(v + 9, rd8(kSounding0));           // 0x07AE: the second class
            wr8(kSounding0, std::uint8_t(rd8(kSounding0) + 1));
            if (rd8(kD96) == 0) wr8(kCount2, std::uint8_t(rd8(kCount2) + 1));
        }
    } else {  // 0x0792: the channel's own fields
        d2 = rd8(kPanValue);
        wr8(v + 0x0B, 0);
        wr8(v + 0x0A, rd8(a2 + 2));
        pan_write(s, rd8(chan_rec + 6));
        set_chip8(s + 0x15, rd8(chan_rec + 0x0C));
        wr8(v + 9, rd8(kSounding0));  // 0x07AE
        wr8(kSounding0, std::uint8_t(rd8(kSounding0) + 1));
        if (rd8(kD96) == 0) wr8(kCount2, std::uint8_t(rd8(kCount2) + 1));
    }

    // 0x07C2: the note, the rate byte, the channel
    wr8(v + 3, rd8(kNote));
    wr8(v + 5, d2);
    wr8(v + 4, rd8(chan_rec + 1));

    // 0x07CE: the level (velocity table) and the TL from the channel volume times the level (0x07DE-0x07F0)
    const std::uint8_t level = rd8(kVelocityLevel);
    wr8(v + 8, level);
    const std::uint16_t prod = std::uint16_t(std::uint16_t(rd8(chan_rec + 0x0A)) * std::uint16_t(level)) >> 8;
    const std::uint8_t tl = prod == 0 ? 0xFF : std::uint8_t(std::uint8_t(~std::uint8_t(prod)) >> 1);
    set_chip8(s + 0x0D, tl);

    // 0x07F4: the pitch from the channel's bend (dc0 + 2 channel), and the rate from the level table
    const std::uint16_t bend = rd16(kBendTable + 2 * channel);
    std::uint16_t idx = 0, d6 = 0;
    pitch(v, chan_rec, bend, d2, idx, d6);
    const std::int32_t shift = std::int32_t(std::int16_t(d6)) * 32 >> 16;  // 0x0802: the octave step (-1, 0, +1)
    const std::int16_t d0 = std::int16_t(std::int32_t((d2 & 0xF0) >> 4) + shift);
    std::uint16_t rate;
    if (d0 != 0 && std::uint16_t(d0) < 8) {  // 0x0814-0x0818: octaves 1-7 take the fixed rate
        rate = 0x0EBA;
    } else {  // 0x081A: the level table, shifted by the octave
        std::uint16_t t = rd16(kTableLevel + std::uint32_t(std::int32_t(std::int16_t(idx))));  // 0x0820: (a1,d0.w)
        const std::uint8_t sh = std::uint8_t(0x10 - d0) & 0x0F;  // 0x0824-0x082A
        rate = std::uint16_t(t >> sh);
    }

    // 0x0836: TL high byte clear, FM clear, and the LFO word from the per-channel tables and the channel's word
    set_chip8(s + 0x0C, 0);
    set_chip16(s + 0x0E, 0);
    const std::uint32_t ch = rd8(v + 4);
    const std::uint16_t lfo = std::uint16_t(rd8(kPanTable + ch) | rd16(chan_rec + 8)) | rd8(kExpression + ch);
    set_chip16(s + 0x12, lfo);

    // 0x085E: the wave record: EG pair, the countdown rate (0x950), and the start
    const std::uint32_t wave = rd32(kWaveRecord);
    set_chip32(s + 0x08, rd32(wave + 0x0C));
    const std::uint32_t d5b = (rd8(wave + 0x0F) & 0x1F) << 1;
    wr16(v + 0x0C, rd16(kTableRateEg + d5b));  // 0x0868: the countdown's start (+0x0C) from the rate table
    wave_start(v, wave, rate);
}

// 0x087E-0x09EE: the voice's sample from the wave record (a2) at the rate (d2), then key on. Entered from the key-on
// above and from the control records' voice start (0x17FA, rate 0x0100).
void Titan::wave_start(std::uint32_t v, std::uint32_t wave, std::uint16_t rate) {
    const std::uint32_t s = rd16(v);  // d4
    const std::uint32_t w0 = rd32(wave);  // 0x087E: d7

    if (s8(rd8(wave)) < 0) {  // 0x0882: bit 31 set: the looped tone (0x0990)
        const std::uint32_t sa = w0 & 0x7FFFF;
        const std::int32_t d5 = std::int32_t(rd32(wave + 4)) - 1;  // 0x0996-0x099C
        if (d5 >= 0) {  // 0x09C0: a sample with a length: one-shot (LPCTL 0), LEA = length
            set_chip32(s + 0x00, sa | 0x10100000u);
            const std::uint32_t lea = std::uint32_t(d5) & 0xFFFF;
            set_chip32(s + 0x04, lea);
            const std::uint16_t dv = std::uint16_t(rate >> 2);
            wr16(v + 0x0E, divide16(lea, dv));
            wr8(v + 2, std::uint8_t(rd8(v + 2) | 0x01));
        } else {  // 0x099E: loop (LPCTL 1), LSA from the loop start, LEA = length - 1
            set_chip32(s + 0x00, sa | 0x10300000u);
            set_chip16(s + 0x06, std::uint16_t(d5));
            set_chip16(s + 0x04, std::uint16_t(rd32(wave + 8) - sa));
            wr8(v + 2, std::uint8_t(rd8(v + 2) & ~0x10));
        }
    } else {  // 0x0886: bit 31 clear: a one-shot tone in a free 8 KB block at the top of sound RAM (0x6E000 down)
        std::uint32_t blk = 0x6E000;
        std::uint32_t d1 = rd32(kVoiceMask);
        std::uint32_t d3 = 0x80000000u;
        int found = -1;
        for (int i = 0; i < 32; ++i) {
            const bool carry = (d1 & 0x80000000u) != 0;
            d1 <<= 1;
            if (!carry) {
                found = i;
                break;
            }
            blk -= 0x2000;
            d3 >>= 1;
        }
        if (found < 0) return;  // 0x08A8: no free block (the note is dropped)
        wr32(kVoiceMask, rd32(kVoiceMask) | d3);
        wr8(v + 6, std::uint8_t(31 - found));
        set_chip32(s + 0x04, 0x1FFF);  // LSA 0, LEA 0x1FFF
        const std::uint32_t c00 = kWork + 0xC00;
        wr32(c00 + 4, w0);
        wr32(c00 + 8, blk);
        wr32(c00 + 0x10, blk);
        set_chip32(s + 0x00, blk | 0x10300000u);
        wr16(c00 + 0x1C, std::uint16_t(rate << 1));
        wr16(c00 + 0x1E, std::uint16_t((rate << 1) + 0x0EBA));
        const std::uint32_t raw = rd32(wave + 4);
        std::uint32_t len = raw & 0x7FFFFFFF;  // 0x08E6: bclr #31 (Z from the old bit 31)
        if (raw & 0x80000000u) {  // 0x08EE: bit 31 set: a loop from the wave's loop start (c00 +0x14, +0x18)
            std::uint32_t lp = rd32(wave + 8);
            wr32(c00 + 0x14, lp);
            lp -= w0;
            const std::uint32_t l2 = len - lp;
            wr32(c00 + 0x18, l2);
            wr8(c00 + 0, std::uint8_t(rd8(c00) | 0x01));
            wr8(v + 2, std::uint8_t(rd8(v + 2) & ~0x10));
        } else {  // 0x0910: bit 31 clear: a one-shot, released when the countdown (length - 1) / (rate >> 2) ends
            const std::uint16_t dv = std::uint16_t(rate >> 2);
            wr16(v + 0x0E, divide16(len - 1, dv));
            wr8(v + 2, std::uint8_t(rd8(v + 2) | 0x01));
        }
        wr32(c00 + 0x0C, len);            // 0x0922
        wr8(v + 2, std::uint8_t(rd8(v + 2) | 0x04));  // 0x0926: bset #2
        wr8(c00, std::uint8_t(rd8(c00) | 0x80));      // 0x092C: bset #7
        wr32(kHandshake, v - 0x5000);  // 0x0934: c24 (the 0x049A wait and the 0x0C28 handshake are open)
        wr16(kHandshake2, 0);          // 0x0948: clr.w c28
    }
    wr8(v + 2, std::uint8_t(rd8(v + 2) | 0x40));  // 0x09E2: bset #6 (the countdown gate)
    set_chip8(s + 0x00, std::uint8_t(chip8(s + 0x00) | 0x18));  // 0x09E8: ori.b #$18: KYONB and KYONEX
}

// 0x0704 (bsr 0x0A00, then the key-on): the voice from pick, then key_on. An abort returns from the note.
void Titan::allocate_and_key(std::uint32_t chan_rec, std::uint32_t channel, std::uint32_t a2) {
    std::uint32_t v = 0;
    if (!pick(v)) return;
    key_on(chan_rec, channel, v, a2);
}

// 0x057E: note on. A zero velocity is a note off (0x0AA6). The velocity level (0x3028 table through the channel's
// index), the instrument (0x3004 table by program): a negative first byte is a range instrument (8-byte entries after
// a 4-byte header with the note range), else a transposed key map (6-byte entries, 0x06AA).
void Titan::note_on(std::uint32_t chan_rec, std::uint32_t channel, std::uint32_t a3) {
    const std::uint8_t note = rd8(a3);       // 0x0580: d3 = note
    wr8(kNote, note);                        // 0x0582
    const std::uint8_t vel = rd8(a3 + 1);    // 0x058A: d0 = velocity
    if (vel == 0) {                          // 0x058C: beq 0x0AA6
        note_off(chan_rec, channel, note);
        return;
    }
    const std::uint32_t vt = rd32(kBankVelocity);  // 0x0590
    const std::uint32_t vtab = vt + rd16(vt + 2 + rd8(chan_rec + 0x0E));
    wr8(kVelocityLevel, rd8(vtab + vel));    // 0x059E: d8d

    const std::uint32_t kt = rd32(kBankRelative);  // 0x05A8: the instrument table by program
    std::uint32_t a2 = kt + rd16(kt + 2 + 2 * rd8(chan_rec + 2));

    if (s8(rd8(a2)) >= 0) {  // 0x05B4: bpl 0x06AA: the transposed key map
        std::uint8_t n = std::uint8_t(note + rd8(chan_rec + 4));  // 0x06AA: add.b 4(a0),d3
        if (s8(n) < 0) return;                                    // 0x06AE
        bool found = false;
        for (int i = 0; i < 128; ++i) {                           // 0x06B4: 128 entries of 6 bytes
            if (n <= rd8(a2)) {                                   // bls: unsigned
                found = true;
                break;
            }
            a2 += 6;
        }
        if (!found) return;                                       // 0x06A0
        n = std::uint8_t(n + rd8(a2 + 3)) & 0x7F;                 // 0x06C6
        wr8(kPanValue, rd8(kTableKeyScale + n));                  // 0x06D4: d8e from the 0x1910 table
        if (!wave_select(rd16(a2 + 4))) return;                   // 0x06DA: wave from the entry's word 4
        allocate_and_key(chan_rec, channel, a2);                  // 0x0704
        return;
    }

    // 0x05BA: the range instrument. Entry: word 0 (unused here), low note, high note, then 8-byte instruments.
    const std::uint8_t lo = rd8(a2 + 2);
    const std::uint8_t hi = rd8(a2 + 3);
    if (s8(note) < s8(lo) || s8(note) >= s8(hi)) return;          // 0x05C0-0x05C8 (signed)
    a2 = a2 + 4 + 8 * std::uint32_t(std::uint8_t(note - lo));     // 0x05CC-0x05D0
    if (s8(rd8(a2)) < 0) return;                                  // 0x05D2: bmi on word 0
    if (!wave_select(rd16(a2))) return;                           // 0x05DA: the wave index (word 0)

    // 0x05DE: a group of voices shares this instrument: the group's voice on this channel is released and keyed.
    const std::uint8_t group = rd8(a2 + 7);
    if (group != 0) {
        for (std::uint32_t i = 0; i < 32; ++i) {                  // 0x05E6
            const std::uint32_t v = kVoices + 0x10 * i;
            if (rd8(v + 4) == channel && rd8(v + 7) == group) {
                release(v);                                       // 0x05F8
                key_on(chan_rec, channel, v, a2);                 // 0x0708
                return;
            }
        }
    }
    // 0x0608: a channel without flag bit 0 allocates as usual; with it, the polyphony checks (0x0612).
    if (!(rd8(chan_rec) & 0x01)) {
        allocate_and_key(chan_rec, channel, a2);
        return;
    }
    polyphony(chan_rec, channel, a2);
}

// 0x0612-0x06A4: the class limits. With no wave flag (d96 zero) and the class counts under the limits, the note
// allocates; else the voice of the class is searched for (0x063E) and stolen when the instrument's threshold allows.
void Titan::polyphony(std::uint32_t chan_rec, std::uint32_t channel, std::uint32_t a2) {
    std::uint8_t d3 = rd8(kD96);                                  // 0x0612
    bool search = false;
    if (d3 == 0) {                                                // 0x0616
        const std::uint8_t d0 = rd8(kCount3);                     // 0x0618
        if (s8(d0) >= s8(rd8(kBankClassLimit))) {                 // 0x0620: bge 0x063E: straight to the search
            search = true;
        } else {
            const std::uint8_t sum = std::uint8_t(d0 + rd8(kCount2));  // 0x0622
            if (s8(sum) >= s8(rd8(kBankVoiceShift))) {            // 0x062A: bge 0x0A52: the steal (it releases), note dropped
                steal();
                return;
            }
            d3 = 0x80;                                            // 0x062E
        }
    }
    // 0x0632: the class's limit against the count
    if (!search && s8(rd8(kBankMaxVoices)) > s8(rd8(kSounding1))) {  // 0x0632: cmp.b da1,d0 with d0 = 0x307C
        allocate_and_key(chan_rec, channel, a2);                  // 0x063A: bgt 0x0704
        return;
    }
    // 0x063E: the search for the voice to steal
    std::uint32_t a1 = kVoices;
    std::uint8_t d0 = 0;
    std::uint8_t d1 = std::uint8_t(rd8(kBankMaxVoices) | 0x80);  // 0x0644
    std::uint8_t d2 = rd8(kBankMaxVoices);                        // 0x0644
    if (d3 == 0) d2 = rd8(kBankClassLimit);                       // 0x0650
    for (std::uint32_t i = 0; i < 32; ++i) {
        const std::uint32_t v = kVoices + 0x10 * i;
        if (!(s8(rd8(v + 9)) < 0)) continue;                      // 0x0658: bpl: only priority with bit 7
        if (d3 == 0 && !(rd8(v + 2) & 0x04)) continue;            // 0x065E
        // 0x066A: compare the candidate's +0xB (the level) with d0
        if (s8(d0) > s8(rd8(v + 0x0B))) {                         // bgt 0x068A
        } else if (d0 == rd8(v + 0x0B)) {                         // 0x067E
            if (!(s8(d1) < s8(rd8(v + 9)))) {                     // blt 0x068A
                d1 = rd8(v + 9);
                a1 = v;
            }
        } else {
            d0 = rd8(v + 0x0B);
            d1 = rd8(v + 9);
            a1 = v;
        }
        d2 = std::uint8_t(d2 - 1);                                // 0x068A: subq.b #1,d2
        if (d2 != 0) continue;
        // 0x068E: the instrument's threshold (+6) against d0
        if (d0 < rd8(a2 + 6)) return;                             // bcs 0x09EE: abort
        release(a1);                                              // 0x06A4 then 0x05F8: release and key
        key_on(chan_rec, channel, a1, a2);
        return;
    }
}

// 0x06E2: the wave record (16 bytes at 0x3000 + 16 index) of the current sound. Its first byte becomes d96. A zero
// first byte with the voice-shift count zero aborts the note (the 68000 pops its return address here).
bool Titan::wave_select(std::uint32_t index) {
    const std::uint32_t d1 = (index & 0x3FF) << 4;
    const std::uint32_t wave = rd32(kBankWave) + d1;
    wr32(kWaveRecord, wave);
    wr8(kD96, rd8(wave));
    if (rd8(kD96) != 0) return true;
    return rd8(kBankVoiceShift) != 0;
}

// 0x09F0: the pan byte (slot byte 0x16) from d0; with the mono flag, only its bits 5-7 (the level) are kept.
void Titan::pan_write(std::uint32_t slot, std::uint8_t value) {
    if (rd8(kMono) != 0) value &= 0xE0;
    set_chip8(slot + 0x16, value);
}

// 0x0BA0: the pitch word of the voice (slot byte 0x10) from the bend word and the note (its octave in the high
// nibble, its semitone in the low). Returns the pitch index (d5, into 0x1B10 and 0x1990) and the octave step (d6).
void Titan::pitch(std::uint32_t v, std::uint32_t chan_rec, std::uint16_t bend, std::uint8_t note,
                  std::uint16_t& index, std::uint16_t& octave) {
    std::uint16_t d4 = std::uint16_t((bend >> 8) & 0xFF);  // 0x0BA2: the bend's high byte
    std::uint8_t lo = std::uint8_t(bend & 0xFF);            // 0x0BA8
    std::uint8_t d3 = std::uint8_t(rd8(v + 0x0A) + rd8(chan_rec + 5));  // 0x0BAC-0x0BB0
    d3 = std::uint8_t(d3 + lo);                                             // 0x0BB4
    const std::int32_t t3 = std::int32_t(std::int8_t(d3)) * 2;              // 0x0BB6-0x0BBA
    std::uint8_t d0 = std::uint8_t((note & 0x0F) + std::uint8_t(d4));        // 0x0BBC-0x0BC2: byte add
    const std::int32_t semis = std::int8_t(d0);                             // 0x0BC4
    std::int32_t d0v = semis * 32 + t3;                                     // 0x0BCA-0x0BCC
    std::uint16_t d6 = 0;
    if (d0v < 0) {                                                          // 0x0BCE: bpl 0x0BDA
        d0v += 0x180;                                                       // 0x0BD0
        d6 = 0xF800;                                                        // 0x0BD4
    } else if (d0v >= 0x180) {                                              // 0x0BDA-0x0BE0
        d0v -= 0x180;                                                       // 0x0BE2
        d6 = 0x0800;                                                        // 0x0BE6
    }
    index = std::uint16_t(d0v);                                             // 0x0BEA
    octave = d6;                                                            // 0x0BEC
    // 0x0BF4: word at 0x1B10 + d0, the index sign-extended (a large down-bend reads below the table, as the 68000 does)
    const std::uint16_t d3p = rd16(kTablePitch + std::uint32_t(std::int32_t(std::int16_t(index))));
    std::uint16_t out = std::uint16_t((note & 0xF0) << 7);                  // 0x0BF8-0x0BFE
    out = std::uint16_t(out + d6 + d3p);                                    // 0x0C00-0x0C02
    out &= 0x7BFF;                                                          // 0x0C04
    set_chip16(rd16(v) + 0x10, out);                                        // 0x0C0C: the slot's pitch word
}

// 0x0B1A: pitch bend (byte1 the low 7 bits, byte2 the high). The 14-bit value is taken down to 9 bits, signed by bit 8
// (a zero negative becomes -1), scaled by the channel's bend range (channel +7), and kept per channel (0x0DC0) and as
// the current bend (0x0D94). Every voice of the channel in use is re-pitched (0x0B98).
void Titan::pitch_bend(std::uint32_t chan_rec, std::uint32_t channel, std::uint32_t a3) {
    std::uint16_t d2 = rd8(a3);                                  // 0x1B1E
    const std::uint16_t msb = rd8(a3 + 1);                       // 0x1B20
    d2 = std::uint16_t(d2 | (msb << 7));                         // 0x1B22
    d2 = std::uint16_t(d2 >> 5);                                 // 0x1B26
    const std::uint16_t d1 = d2 & 0x100;                         // 0x1B2A
    std::uint8_t lo = std::uint8_t(d2);
    if (d1 == 0) {                                               // 0x1B30: the lower half is negative
        lo = std::uint8_t(0 - lo);
        if (lo == 0) lo = 0xFF;
    }
    const std::uint8_t scale = rd8(chan_rec + 7);                // 0x1B38
    if (scale == 0) return;                                      // 0x1B3C: beq 0x0B96 (rts)
    std::uint16_t d0 = std::uint16_t(std::uint16_t(scale) * std::uint16_t(lo)) >> 8;  // 0x1B40-0x1B46
    std::uint8_t hi = std::uint8_t(d0);                          // 0x1B48
    std::uint8_t hi_nib = std::uint8_t((std::uint8_t(d0) & 0xF0) >> 4);  // 0x1B4A-0x1B4E
    if (d1 == 0) hi_nib = std::uint8_t(0 - hi_nib);              // 0x1B54
    const std::uint16_t top = std::uint16_t(hi_nib) << 8;        // 0x1B56
    std::uint8_t low = std::uint8_t(hi & 0x0F);                  // 0x1B58
    if (d1 == 0) low = std::uint8_t(0 - low);                    // 0x1B60
    const std::uint16_t bend = std::uint16_t(top | low);         // 0x1B62
    wr16(kBend, bend);                                           // 0x1B64: d94
    const std::uint32_t ch2 = std::uint8_t(channel * 2);         // 0x1B68-0x1B6E: byte shift
    wr16(kBendTable + ch2, bend);                                // 0x1B70: dc0 + 2 channel
    for (std::uint32_t i = 0; i < 32; ++i) {                     // 0x1B7A: the voices of this channel
        const std::uint32_t v = kVoices + 0x10 * i;
        if (rd8(v + 4) != channel || rd8(v + 2) == 0) continue;
        // 0x0B98: re-pitch from the current bend (d94) and the voice's note (+5)
        std::uint16_t idx = 0, oct = 0;
        pitch(v, chan_rec, rd16(kBend), rd8(v + 5), idx, oct);
    }
}

// 0x03D8 divides the 32-bit dividend by the 16-bit divisor (divu.w): the quotient when it fits 16 bits; else (and for
// a zero divisor) the dividend's low word stays, as the 68000 leaves the register.
std::uint16_t Titan::divide16(std::uint32_t dividend, std::uint16_t divisor) {
    if (divisor == 0) return std::uint16_t(dividend);
    const std::uint32_t q = dividend / divisor;
    return q > 0xFFFF ? std::uint16_t(dividend) : std::uint16_t(q);
}

}  // namespace spe::snd
