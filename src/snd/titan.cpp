// Titan's reset, timers, mailbox, queue dispatch, system commands and bank-swap park (SOUNDS.BIN 0x0120-0x0550,
// 0x0F8E-0x0FCE, 0x1242-0x14AC, 0x037C, 0x04DC). The channel events, the note path and the sequencer are in
// titan_voice.cpp, titan_ctrl.cpp and titan_seq.cpp.
#include "snd/titan.h"

#include "snd/driver.h"
#include "snd/titan_layout.h"

namespace spe::snd {

using namespace titan_layout;

namespace {
// The SCSP timer and interrupt registers (SCIPD bits: 6 timer A, 7 timer B, 8 timer C; SCIEB enables them).
constexpr std::uint32_t kSciEnable = 0x41E;  // SCIEB
constexpr std::uint32_t kTimerAReg = 0x418;
constexpr std::uint32_t kTimerBReg = 0x41A;
constexpr std::uint32_t kTimerCReg = 0x41C;
constexpr std::uint32_t kSciAck = 0x422;  // SCIRE
constexpr std::uint16_t kEnableA = 0x0040;
constexpr std::uint16_t kEnableB = 0x0080;
constexpr std::uint16_t kEnableC = 0x0100;
}  // namespace

std::uint8_t Titan::rd8(std::uint32_t a) const { return ram_[a & (kSoundRamSize - 1)]; }
std::uint16_t Titan::rd16(std::uint32_t a) const { return std::uint16_t(rd8(a) << 8 | rd8(a + 1)); }
std::uint32_t Titan::rd32(std::uint32_t a) const { return std::uint32_t(rd16(a)) << 16 | rd16(a + 2); }
void Titan::wr8(std::uint32_t a, std::uint8_t v) { ram_[a & (kSoundRamSize - 1)] = v; }
void Titan::wr16(std::uint32_t a, std::uint16_t v) { wr8(a, std::uint8_t(v >> 8)), wr8(a + 1, std::uint8_t(v)); }
void Titan::wr32(std::uint32_t a, std::uint32_t v) { wr16(a, std::uint16_t(v >> 16)), wr16(a + 2, std::uint16_t(v)); }

void Titan::reset() {
    parked_ = false;
    hung_ = false;
    chip_->write16(0x400, 0x0300);
    dsp_load();
    slots_init();
    work_clear();
    channels_load();
    voices_init();
    sends_init();
    // 0x036E: the bank's start hook (0x3064) is "none" (negative) in every bank.
    chip_->write8(0x401, 0x0f);
    wr16(kOk, 0x4F4B);
    // The timers start from their words (the first period counts from the reset's values).
    timer_count_[0] = period(chip_->read16(kTimerAReg));
    timer_count_[1] = period(chip_->read16(kTimerBReg));
    timer_count_[2] = period(chip_->read16(kTimerCReg));
}

// 0x0220: DSP ring size, and the bank's DSP program (320 longs) into the chip's COEF/MADRS/MPRO.
void Titan::dsp_load() {
    chip_->write16(0x402, 0x0138);
    const std::uint32_t table = rd32(kBankDsp);
    const std::uint32_t src = table + rd16(table + 2);
    for (std::uint32_t i = 0; i < 320; ++i) chip_->write32(0x700 + 4 * i, rd32(src + 4 * i));
}

// 0x01CC: every slot released and silent (TL 0xFF, RR 0x1F/byte 0x0B 0xFF), keyed off; then the timers and the
// interrupt enables and levels from the driver's table.
void Titan::slots_init() {
    for (std::uint32_t s = 0; s < 32; ++s) {
        set_chip8(s * 0x20 + 0x0B, 0xff);
        set_chip8(s * 0x20 + 0x0D, 0xff);
        set_chip8(s * 0x20 + 0x00, 0x10);
    }
    for (std::uint32_t i = 0; i < 10; ++i) chip_->write16(0x418 + 2 * i, rd16(kTimerTable + 2 * i));
}

// 0x0268: clear the work area (0x2000-0x2EFF); in mode 2 also 0x7000-0x7FFF.
void Titan::work_clear() {
    for (std::uint32_t a = kWork; a < kWork + 0xF00; a += 4) wr32(a, 0);
    if (rd8(kBankMode) == 2)
        for (std::uint32_t a = 0x7000; a < 0x8000; a += 4) wr32(a, 0);
}

// 0x028C: the channel records from the bank: the first list from the start of the block, the second from its end.
void Titan::channels_load() {
    for (std::uint32_t a = kChannels; a < kChannels + 0x140; a += 2) wr16(a, 0);
    wr32(kRoundRobin, kVoices);
    const std::uint32_t t1 = rd32(kBankChannels);
    const std::uint32_t list1 = t1 + rd16(t1 + 2);
    const std::uint32_t n1 = rd8(list1) * 0x10u;
    for (std::uint32_t i = 0; i < n1; ++i) wr8(kChannels + i, rd8(list1 + 1 + i));
    const std::uint32_t list2 = rd32(kBankChannels2);
    const std::uint32_t n2 = rd8(list2) * 0x10u;
    for (std::uint32_t i = 0; i < n2; ++i) wr8(kChannels + 0x140 - n2 + i, rd8(list2 + 1 + i));
    wr8(kMasterScale, 0xff);
}

// 0x02EC: each voice record's slot offset; the voice-use mask.
void Titan::voices_init() {
    for (std::uint32_t i = 0; i < 32; ++i) wr16(kVoices + 0x10 * i, std::uint16_t(i * 0x20));
    wr32(kVoiceMask, 0xffffffffu >> (rd8(kBankVoiceShift) & 0x3f));
}

// 0x0242: no effect sends on slots 0-15; with mode bit 2, the CD-DA inputs (slots 16, 17) send to the effects.
void Titan::sends_init() {
    for (std::uint32_t s = 0; s < 16; ++s) set_chip8(s * 0x20 + 0x17, 0);
    if (rd8(kBankMode) & 4) {
        set_chip8(16 * 0x20 + 0x17, 0x5f);
        set_chip8(17 * 0x20 + 0x17, 0x4f);
    }
}

// The period in samples of a timer word: 2^prescale (bits 8-10) times (256 - reload) (the low byte).
std::uint32_t Titan::period(std::uint16_t word) const {
    return (1u << ((word >> 8) & 7)) * (256u - (word & 0xFF));
}

// One output sample of the driver's time. The timers count down; when one reaches zero and its interrupt is enabled
// (SCIEB) and not masked (the driver parks with interrupts masked), its handler runs and the timer reloads from its
// word, which the handler may have written. The main loop runs after the interrupts (service()).
void Titan::sample() {
    if (hung_) return;  // inside timer A's handler for good: no interrupt of level 2 or below, no main loop
    const std::uint16_t enable[3] = {kEnableA, kEnableB, kEnableC};
    bool fired = false;
    for (int i = 0; i < 3; ++i) {
        const std::uint32_t reg = kTimerAReg + 2 * std::uint32_t(i);
        if (timer_count_[i] == 0) timer_count_[i] = period(chip_->read16(reg));  // not started yet
        if (--timer_count_[i] != 0) continue;
        if (!parked_ && (chip_->read16(kSciEnable) & enable[i]) != 0) {
            fired = true;
            if (i == 0) timer_a();
            else if (i == 1) timer_b();
            else timer_c();
        }
        timer_count_[i] = period(chip_->read16(reg));  // the reload: the handler may have written the word
    }
    if (fired) service();
}

// 0x037C path B (timer B, level 1): reload TIMB 0x00CE, acknowledge, then the mailbox take.
void Titan::timer_b() {
    set_chip16(kTimerBReg, 0x00CE);
    set_chip16(kSciAck, kEnableB);
    take_mailbox();
}

// 0x037C path A (timer C): reload TIMC 0x03C6 and acknowledge; each voice with flags bit 6 and bit 0 counts its
// countdown (+0x0E) down, and at zero is released (0x03D8).
void Titan::timer_c() {
    set_chip16(kTimerCReg, 0x03C6);
    set_chip16(kSciAck, kEnableC);
    for (std::uint32_t i = 0; i < 32; ++i) {  // 0x04AE: the voice records
        const std::uint32_t v = kVoices + 0x10 * i;
        if (!(rd8(v + 2) & 0x40) || !(rd8(v + 2) & 0x01)) continue;
        const std::uint16_t left = std::uint16_t(rd16(v + 0x0E) - 1);
        wr16(v + 0x0E, left);
        if (left == 0) release(v);
    }
}

// The 68000 running alongside the SH-2, as far as the game can see it. Called after each sample's interrupts and from
// the game's waits on the mailbox and on 0x2DBE.
void Titan::service() {
    if (hung_) return;
    if (parked_) {
        main_loop_check();
        return;
    }
    take_mailbox();
    // 0x0182-0x018E: one queue entry per pass of the main loop, 0x2DBE tested after each (0x035E, the mode-4 hook,
    // does nothing: every bank is mode 5). Entries behind a park request stay queued until the driver runs again.
    for (;;) {
        const bool took = dispatch();
        main_loop_check();
        if (!took || parked_) return;
    }
}

// 0x037C path B (the mailbox part): a command in the mailbox (top nibble 0xA, low byte non-zero) moves into the queue.
void Titan::take_mailbox() {
    const std::uint32_t v = rd32(kMailbox);
    if ((v & 0xff) == 0 || (v & 0xf0000000u) != 0xa0000000u) return;
    wr32(kMailbox, 0);
    const std::uint16_t w = rd16(kQueueWrite);
    wr32(kQueue + (w & 0x3ff), v);
    wr16(kQueueWrite, std::uint16_t(w + 4));
    wr8(kQueueCount, std::uint8_t(rd8(kQueueCount) + 1));
}

// 0x04DC: take one queue entry. Commands (0xA?) go to 0x1242; a channel event (0x80-0xEF) goes to every channel
// record in use with its channel (0x0550, interrupts masked around each call on the 68000).
bool Titan::dispatch() {
    const std::uint8_t count = rd8(kQueueCount);
    if (count == 0) return false;
    if (count >= rd8(kHighWater)) wr8(kHighWater, count);
    wr8(kQueueCount, std::uint8_t(count - 1));
    const std::uint16_t r = rd16(kQueueRead);
    const std::uint32_t entry = kQueue + (r & 0x3ff);
    wr16(kQueueRead, std::uint16_t(r + 4));
    const std::uint8_t b0 = rd8(entry);
    wr8(kLastEvent, b0);
    if ((b0 & 0xf0) == 0xa0) {
        command(entry + 1);
        return true;
    }
    const std::uint32_t channel = b0 & 0x0F;
    for (std::uint32_t i = 0; i < 20; ++i) {  // 0x0522: the 20 channel records
        const std::uint32_t c = kChannels + 0x10 * i;
        if (rd8(c + 1) != channel || rd8(c) == 0) continue;
        channel_event(c, channel, entry + 1);
    }
    return true;
}

// 0x1242: a command. byte1 < 0x70 selects an entry of the bank's index table (0x301C) and byte2 a variant of it
// (a2 = the variant's data); byte1 0-15 are system commands, 0x10-0x6F start a sound; 0x70 and up go to the control
// records (0x1698, titan_control.cpp).
void Titan::command(std::uint32_t a3) {
    const std::uint32_t b1 = rd8(a3);
    if (b1 >= 0x70) return control(a3);  // 0x124C: bcc 0x1698
    const std::uint32_t index = rd32(kBankIndex);
    if (b1 > rd16(index)) return;
    const std::uint32_t entry = index + rd16(index + 2 + 2 * b1);
    const std::uint32_t b2 = rd8(a3 + 1);
    if (b1 >= 0x10 && b2 > rd16(entry)) return;
    std::uint32_t a2 = index + rd16(entry + 2 + 2 * b2);
    if (b1 < 0x10) {
        // 0x1378: the system table at 0x1382; only byte1 0 and 6 have handlers.
        if (b1 == 6) return pan_table(b2);  // 0x13A4
        if (b1 != 0 || b2 > 7) return;
        switch (b2) {
        case 5:  // 0x13CA: request the bank-swap park, then as 1
            wr16(kSwap, 0x8000);
            [[fallthrough]];
        case 1:  // 0x13D0: no control records, every track cleared, track 0 starts at a2
            control_clear();
            for (std::uint32_t a = kTracks; a < kTracks + 0x100; a += 4) wr32(a, 0);
            return track_start(kTracks, a2);
        case 2:  // 0x13DA: track 0 cleared and started as a sequence (0x12E8)
            for (std::uint32_t a = kTracks; a < kTracks + 0x20; a += 4) wr32(a, 0);
            wr8(kFade, 0);
            wr32(kTracks + 4, rd32(a2));
            wr32(kTracks + 8, a2 + 4);
            wr16(kTracks + 2, 1);
            wr8(kTracks, std::uint8_t(rd8(kTracks) | 0x88));
            return;
        case 3:  // 0x13E6: no control records, tracks 1-7 cleared, track 0 starts at a2
            control_clear();
            for (std::uint32_t a = kTracks + 0x20; a < kTracks + 0x100; a += 4) wr32(a, 0);
            return track_start(kTracks, a2);
        case 4:  // 0x1444: pause toggle (the fade held, every slot's word-0 bit 8 set), then track 0 at a2
            if (rd8(kPause) == 0) {
                wr8(kFadeSaved, rd8(kFade));
                wr8(kFade, 0);
                for (std::uint32_t s = 0; s < 32; ++s) set_chip8(s * 0x20, std::uint8_t(chip8(s * 0x20) | 1));
                wr8(kPause, 0x10);
            } else {
                wr8(kPause, 0);
                wr8(kFade, rd8(kFadeSaved));
                for (std::uint32_t s = 0; s < 32; ++s) set_chip8(s * 0x20, std::uint8_t(chip8(s * 0x20) & 0x1e));
            }
            return track_start(kTracks, a2);
        case 6:  // 0x1410: stereo, the last pan table again
            wr8(kMono, 0);
            return pan_table(rd8(kPanIndex));
        case 7:  // 0x141E: mono: no pan on slots 0-17, the CD-DA inputs centred at level 3
            for (std::uint32_t s = 0; s < 18; ++s) set_chip8(s * 0x20 + 0x17, std::uint8_t(chip8(s * 0x20 + 0x17) & 0xe0));
            wr8(kMono, 1);
            set_chip8(16 * 0x20 + 0x17, 0x60);
            set_chip8(17 * 0x20 + 0x17, 0x60);
            return;
        default:  // 0: no handler
            return;
        }
    }
    // 0x1282: a sound. The variant's first byte: negative, a pool track (bit 4: the one already on that channel);
    // zero, track 0 as a sequence; positive, nothing.
    const std::uint8_t head = rd8(a2++);
    if (head & 0x80) {
        const std::uint8_t ch = head & 0x0f;
        std::uint32_t t = 0;
        if (head & 0x10)
            for (std::uint32_t i = 0; i < 7; ++i)
                if (rd8(kTracks + 0x20 + 0x20 * i + 0x0f) == ch) {
                    t = kTracks + 0x20 + 0x20 * i;
                    break;
                }
        if (t == 0) {
            for (std::uint32_t i = 0; i < 7; ++i)
                if (!(rd8(kTracks + 0x20 + 0x20 * i) & 0x80)) {
                    t = kTracks + 0x20 + 0x20 * i;
                    break;
                }
            if (t == 0) return;  // every pool track busy
        }
        for (std::uint32_t a = t; a < t + 0x20; a += 4) wr32(a, 0);
        wr8(t + 0x0f, ch);
        wr32(t + 4, a2);
        wr16(t + 2, 1);
        wr8(t, std::uint8_t(rd8(t) | 0x80));
        return;
    }
    if (head != 0) return;
    // 0x1292: track 0. A variant whose flag byte is 0 in mode bit 1 (one-shot sample streaming, 0x12A0) does not
    // occur: every bank is mode 5.
    for (std::uint32_t a = kTracks; a < kTracks + 0x20; a += 4) wr32(a, 0);
    a2 += 3;
    wr8(kFade, 0);
    wr32(kTracks + 4, rd32(a2));
    wr32(kTracks + 8, a2 + 4);
    wr16(kTracks + 2, 1);
    wr8(kTracks, std::uint8_t(rd8(kTracks) | 0x88));
}

// 0x0F8E: pan/effect-send table `index` (0x3014) into byte 0x17 of slots 0-17; mono keeps only the levels and
// centres the CD-DA inputs at level 3.
void Titan::pan_table(std::uint32_t index) {
    const std::uint32_t table = rd32(kBankPans);
    if (std::int32_t(index) > std::int16_t(rd16(table))) return;
    wr8(kPanIndex, std::uint8_t(index));
    const std::uint32_t src = table + rd16(table + 2 + 2 * index);
    const bool mono = rd8(kMono) != 0;
    for (std::uint32_t s = 0; s < 18; ++s) {
        std::uint8_t v = rd8(src + s);
        if (mono) v &= 0xe0;
        set_chip8(s * 0x20 + 0x17, v);
    }
    if (mono) {
        set_chip8(16 * 0x20 + 0x17, 0x60);
        set_chip8(17 * 0x20 + 0x17, 0x60);
    }
}

// 0x13F8: the 8 control records' voice masks cleared (banks with control records only).
void Titan::control_clear() {
    if (rd32(kBankGroups) & 0x80000000u) return;
    const std::uint32_t r = rd32(kBankControls);
    for (std::uint32_t i = 0; i < 8; ++i) wr8(r + 0x10 * i, 0);
}

// 0x146C: a track record cleared and started at `pointer`, its first event after one tick.
void Titan::track_start(std::uint32_t track, std::uint32_t pointer) {
    for (std::uint32_t a = track; a < track + 0x20; a += 4) wr32(a, 0);
    wr32(track + 4, pointer);
    wr16(track + 2, 1);
    wr8(track, std::uint8_t(rd8(track) | 0x80));
}

// 0x018A-0x01CA: while 0x2DBE is 0 the main loop runs. Once the game (0x13CA) sets it, the loop waits until no
// voice of either class sounds, clears both counts, answers 0xFFFF and parks with interrupts masked. When the game
// writes 0 again (the new bank loaded), the driver takes the new bank's DSP program, pan table 0 and channel
// records, and runs again.
void Titan::main_loop_check() {
    if (!parked_) {
        if (rd16(kSwap) == 0) return;
        const std::int8_t sounding = std::int8_t(rd8(kSounding0) + rd8(kSounding1));
        if (sounding > 0) return;
        wr8(kSounding0, 0);
        wr8(kSounding1, 0);
        wr16(kSwap, 0xffff);
        parked_ = true;
        return;
    }
    if (rd16(kSwap) != 0) return;
    dsp_load();
    pan_table(0);
    channels_load();
    parked_ = false;
}

}  // namespace spe::snd
