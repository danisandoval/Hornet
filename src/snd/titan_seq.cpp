// Titan's sequencer (SOUNDS.BIN 0x14AC-0x1696): the timer A tick walks the nine track records (track 0 and the pool),
// decodes each active track's MIDI-like events into 4-byte queue entries, and runs the fade (0x14EC). Ported from the
// 68000 disassembly. A track record (0x20 bytes): +0 flags (bit 7 active, bit 3 loops its list, bit 0 skip the delta
// after this event), +1 running status, +2 delay word, +4 the event pointer, +8 the list pointer, +0xF channel.
//
// Quirk kept: the fade step (0x14EC) writes three bytes of its entry but advances the queue count by four, as the
// 68000 does (its write pointer a1 and the count d84 are not the same count); the next track entry of the same tick
// then starts a byte early. Not corrected here: the 68000 does it.
#include "snd/titan.h"

#include "snd/titan_layout.h"

#include <tuple>
#include <vector>

namespace spe::snd {

using namespace titan_layout;

namespace {
constexpr std::uint32_t kFadeCount = kWork + 0xDAC;   // 0x0DAC: ticks until the next fade step
constexpr std::uint32_t kFadeLevel = kWork + 0xDAD;   // 0x0DAD: the fade's controller value (stepped by 4)
constexpr std::uint32_t kFadeMaster = kWork + 0xDAE;  // 0x0DAE: the master volume to restore at the fade's end
constexpr std::uint32_t kTrackRecords = kWork + 0x500;
constexpr std::uint32_t kQueueWrap = 0x400;  // bclr #10 on the queue write pointer (0x154E)

std::int8_t s8(std::uint8_t v) { return std::int8_t(v); }
}  // namespace

// 0x14AC: timer A. Reloads TIMA and acknowledges, then the sequencer tick (which does nothing while the queue is full).
void Titan::timer_a() {
    set_chip16(0x418, 0x00CE);
    set_chip16(0x422, 0x0040);
    seq_tick();
}

// 0x14BC-0x14E6: the queue-full check, the fade, then the nine track records from 0x2500 in steps of 0x20.
void Titan::seq_tick() {
    if (rd8(kQueueCount) == 0xFF) return;                     // 0x14BC: cmpi.b #$ff,d8c
    std::uint32_t q = kQueue + (rd16(kQueueWrite) & 0x3FF);   // 0x14C4: a1
    fade_step(q);                                             // 0x14D8: bsr 0x14EC (a2 = track 0)
    for (std::uint32_t t = kTrackRecords; t <= kTrackRecords + 0x100 && !hung_; t += 0x20) track_step(t, q);  // 0x14DC: 9 times
}

// 0x14EC: the fade. While the fade runs (0x0DAB non-zero) each count (0x0DAC) sends controller 0x10 on channel 14
// with the fade's level, stepped down by 4; at the end, controller 0x50 = 0x7E, track 0 stops, the fade stops and the
// master volume (0x0DA9) is restored from 0x0DAE.
void Titan::fade_step(std::uint32_t& q) {
    if (rd8(kFade) == 0) return;                                 // 0x14F0
    wr8(kFadeCount, std::uint8_t(rd8(kFadeCount) - 1));          // 0x14F2: subq.b #1,dac
    if (rd8(kFadeCount) != 0) return;                            // 0x14F6
    wr8(kFadeLevel, std::uint8_t(rd8(kFadeLevel) - 4));          // 0x14F8: subq.b #4,dad
    if (s8(rd8(kFadeLevel)) < 0) {                               // 0x14FC: bmi 0x1512: the end
        wr8(kTrackRecords, 0);                                   // 0x1512: clr.b 0(a2): track 0 stops
        wr8(kFade, 0);                                           // 0x1516
        wr8(q++, 0xBE);                                          // 0x151A-0x1526: controller 0x50 = 0x7E
        wr8(q++, 0x50);
        wr8(q++, 0x7E);
        wr8(kMasterScale, rd8(kFadeMaster));                     // 0x1526
    } else {
        wr8(q++, 0xBE);                                          // 0x14FE-0x1508: controller 0x10 = the level
        wr8(q++, 0x10);
        wr8(q++, rd8(kFadeLevel));
        wr8(kFadeCount, rd8(kFade));                             // 0x1506: dac = dab
    }
    wr16(kQueueWrite, std::uint16_t(rd16(kQueueWrite) + 4));     // 0x152C: addq.w #4,d84
    wr8(kQueueCount, std::uint8_t(rd8(kQueueCount) + 1));        // 0x1530
}

// 0x1536: one track's step. An active track has its delay counted down; at zero (or below) its events are read
// (0x1548-0x1648) up to one with a delay. `q` is the queue write pointer, shared by the tracks of the tick.
//
// The event loop leaves only through a delay (0x1640) or the track's stop. A looping list whose events never carry a
// delay (every one with the skip-delta bit, or zero deltas) runs it forever: OVERD's index 0x10 variant 0 (posted as
// AE1000FF) is such a list (0x35CA: event list 0x8000, then 0xFFFFFFF1 back to 0x35CA), and 0x8000 in that bank is
// sample data (EC ED F4 FB: a pitch bend with the skip-delta bit, then 0xFB, which ends the list). The 68000 then
// never leaves this level-2 interrupt (timer A, vector 0x68 -> 0x14AC; SCILV gives timers B and C level 1, so the
// mailbox take and the voice countdowns never run again, nor the main loop): the mailbox stays full, the queue ring
// is overwritten in a circle, 0x2DBE is never answered, and the chip plays on what it was given. That is the state
// modelled (hung_): found exactly, as the loop's state at a list's restart (the event pointer, the list pointer, the
// running status; nothing else the loop reads changes within a tick) repeating. The only post of byte1 0x10 found in
// the game's code (the music start, 0x06013B04) follows a load of MUSICD, MUSIC2D or MUSIC3D; the table-driven posts
// (local/notes/titan_spec.md 9.1) are not all resolved.
void Titan::track_step(std::uint32_t t, std::uint32_t& q) {
    if (!(rd8(t) & 0x80)) return;                                 // 0x1536: btst #7
    const std::int16_t delay = std::int16_t(rd16(t + 2) - 1);     // 0x1540: subq.w #1,2(a2)
    wr16(t + 2, std::uint16_t(delay));
    if (delay > 0) return;                                        // 0x1544: ble 0x1548
    std::uint32_t a3 = rd32(t + 4);                               // 0x1548
    std::vector<std::tuple<std::uint32_t, std::uint32_t, std::uint8_t>> restarts;  // the loop's state at each restart
    for (;;) {                                                    // 0x154C: the event loop
        q &= ~kQueueWrap;                                         // 0x154E: bclr #10 on the write pointer
        wr8(t, std::uint8_t(rd8(t) & ~0x01));                     // 0x1554: the skip-delta flag cleared
        std::uint8_t d1 = rd8(a3++);                              // 0x155A
        if (!(d1 & 0x80)) {                                       // 0x155C: not a status: the running status
            d1 = rd8(t + 1);                                      // 0x155E
            a3 -= 1;                                              // 0x1562
        }
        wr8(t + 1, d1);                                           // 0x1564: the running status
        bool end = false;
        switch ((d1 >> 3) & 0x0E) {                               // 0x1568-0x1584: the handler by status
        case 0x00: {  // 0x15B0: note off: the note (bit 7 skips the delta), velocity 127
            wr8(q++, d1);
            const std::uint8_t note = rd8(a3++);
            if (note & 0x80) wr8(t, std::uint8_t(rd8(t) | 0x01));
            wr8(q++, std::uint8_t(note & 0x7F));
            emit_entry(q, 127);
            break;
        }
        case 0x02:  // 0x15C6: note on, aftertouch, pitch bend: data 1 as it is, data 2 (bit 7 skips the delta)
        case 0x04:
        case 0x0C: {  // (0xEx, table entry 0x1582)
            wr8(q++, d1);
            wr8(q++, rd8(a3++));
            const std::uint8_t d2 = rd8(a3++);
            if (d2 & 0x80) wr8(t, std::uint8_t(rd8(t) | 0x01));
            emit_entry(q, std::uint8_t(d2 & 0x7F));
            break;
        }
        case 0x06: {  // 0x1586: controller; controller 0x10 takes the fade's level while a fade runs (0x1594)
            wr8(q++, d1);
            const std::uint8_t ctrl = rd8(a3++);
            wr8(q++, ctrl);
            std::uint8_t value = rd8(a3++);
            if (ctrl == 0x10 && rd8(kFade) != 0) value = rd8(kFadeLevel);
            if (value & 0x80) wr8(t, std::uint8_t(rd8(t) | 0x01));
            emit_entry(q, std::uint8_t(value & 0x7F));
            break;
        }
        case 0x08:    // 0x15CC: program change, channel pressure: one data byte, then zero
        case 0x0A: {  // (0xDx)
            wr8(q++, d1);
            const std::uint8_t data = rd8(a3++);
            if (data & 0x80) wr8(t, std::uint8_t(rd8(t) | 0x01));
            wr8(q++, std::uint8_t(data & 0x7F));
            emit_entry(q, 0);
            break;
        }
        case 0x0E:  // 0x15E2 (0xFx, table entry 0x1584): escape, sysex, meta, or the end of the track
            switch (d1) {
            case 0xF7: {  // 0x15F6: escape: skip a length
                const std::uint32_t n = rd8(a3++);
                a3 += n;
                break;
            }
            case 0xF0:  // 0x15FE: sysex: skip through 0xF7
                while (rd8(a3++) != 0xF7) {
                }
                break;
            case 0xFF: {  // 0x1606: meta: type 0x2F ends the track; other types skip their length
                if (rd8(a3++) == 0x2F) {
                    end = true;
                    break;
                }
                const std::uint32_t n = rd8(a3++);
                a3 += n;
                break;
            }
            default:  // 0x164A: any other status ends the track
                end = true;
                break;
            }
            break;
        default:
            break;
        }
        if (end) {
            if (!track_end(t, a3)) return;  // a loop continues at 0x154C (the event loop, a3 the new list)
            const auto state = std::make_tuple(a3, rd32(t + 8), rd8(t + 1));
            for (const auto& s : restarts)
                if (s == state) {
                    hung_ = true;  // the 68000 would run this loop forever (above)
                    return;
                }
            restarts.push_back(state);
            continue;
        }
        // 0x1622: the skip-delta flag runs the next event at once; a zero delta does too (0x162E)
        if (rd8(t) & 0x01) continue;
        const std::uint8_t b = rd8(a3++);
        if (b == 0) continue;
        std::uint32_t delta = b;
        if (delta & 0x80) {  // 0x1632: two bytes: ((b & 0x7F) << 7) | next
            delta = (delta & 0x7F) << 7;
            delta |= rd8(a3++);
        }
        wr16(t + 2, std::uint16_t(delta));                        // 0x1640
        wr32(t + 4, a3);                                          // 0x1644
        return;
    }
}

// 0x1614: the entry's last two bytes (its value, then a zero), and the queue count: four bytes, one entry.
void Titan::emit_entry(std::uint32_t& q, std::uint8_t value) {
    wr8(q++, value);
    wr8(q++, 0);
    wr16(kQueueWrite, std::uint16_t(rd16(kQueueWrite) + 4));
    wr8(kQueueCount, std::uint8_t(rd8(kQueueCount) + 1));
}

// 0x164A: the end of a track. A looping track (flag bit 3) reads the next pointer of its list at +8: 0xFFFFFFFF stops
// it; 0xFFFFFFF1 loops to the list's second pointer; 0xFFFFFFF2 stops every track (0x2500-0x25FF cleared); any other
// value is the next event list. Returns true when the track continues with `a3` (the event loop again).
bool Titan::track_end(std::uint32_t t, std::uint32_t& a3) {
    if (!(rd8(t) & 0x08)) {  // 0x1678: clr.b 0(a2)
        wr8(t, 0);
        return false;
    }
    std::uint32_t p = rd32(t + 8);  // 0x1656: the list pointer
    const std::uint32_t next = rd32(p);
    p += 4;
    if (next == 0xFFFFFFFFu) {  // 0x1658: stop
        wr8(t, 0);
        return false;
    }
    if (next == 0xFFFFFFF1u) {  // 0x167E: loop to the second entry of the list
        const std::uint32_t p2 = rd32(p);
        a3 = rd32(p2);
        wr32(t + 8, p2 + 4);
        return true;
    }
    if (next == 0xFFFFFFF2u) {  // 0x168A: every track stops
        for (std::uint32_t a = kTrackRecords; a < kTrackRecords + 0x100; a += 4) wr32(a, 0);
        return false;
    }
    a3 = next;  // 0x1670: the next list
    wr32(t + 8, p);
    return true;
}

}  // namespace spe::snd
