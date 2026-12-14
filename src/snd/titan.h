// Daytona USA's own sound driver ("Ver1.00|94/10/25|Titan", SOUNDS.BIN), reimplemented natively from its 68000 code
// (docs/decisions/0003-titan-sound-driver.md; 68000 addresses in the comments). It works on the sound RAM image as
// the 68000 does: its work area at 0x2000 (A6), the bank at 0x3000, the sound chip's registers through the kit's
// model (A5 = 0x100000 on the 68000). Files: titan.cpp (reset, timers, queue, commands), titan_voice.cpp (channel
// events, note path, release, pitch), titan_seq.cpp (the sequencer), titan_ctrl.cpp (controllers, program change),
// titan_control.cpp (the control records: commands 0x70 and up, the engine voices).
#pragma once

#include <cstdint>

#include "snd/scsp.h"

namespace spe::snd {

class Titan {
public:
    // The sound RAM and the chip it works on; set by the owner before each call (the owner is copied by snapshots).
    void bind(std::uint8_t* ram, Scsp* chip) { ram_ = ram, chip_ = chip; }

    // 0x0120: the reset entry, up to the main loop (the chip and work area set up, "OK" at 0x2DBC).
    void reset();

    // The 68000 running alongside the SH-2, as far as the game can see it: timer B's mailbox take (0x037C path B),
    // the main loop's queue dispatch (0x04DC, until the queue is empty) and its bank-swap park (0x018A-0x01CA).
    // Called each field and from the game's waits on the mailbox and on 0x2DBE.
    void service();

    // One output sample of the driver's time: the three timers count down and their handlers run (0x037C timer B and
    // C, 0x14AC timer A). Called per sample by Driver::advance.
    void sample();

    bool parked() const { return parked_; }
    // The 68000 is stuck in timer A's handler for good (a track list that loops without a delay, titan_seq.cpp
    // track_step): nothing of the driver runs again until the next reset; the chip plays on.
    bool hung() const { return hung_; }

private:
    std::uint8_t rd8(std::uint32_t a) const;
    std::uint16_t rd16(std::uint32_t a) const;
    std::uint32_t rd32(std::uint32_t a) const;
    void wr8(std::uint32_t a, std::uint8_t v);
    void wr16(std::uint32_t a, std::uint16_t v);
    void wr32(std::uint32_t a, std::uint32_t v);
    // A sound chip register (the 68000's A5-relative address).
    std::uint8_t chip8(std::uint32_t r) const { return chip_->read8(r); }
    void set_chip8(std::uint32_t r, std::uint8_t v) { chip_->write8(r, v); }
    void set_chip16(std::uint32_t r, std::uint16_t v) { chip_->write16(r, v); }
    void set_chip32(std::uint32_t r, std::uint32_t v) { chip_->write32(r, v); }

    // Reset (titan.cpp).
    void dsp_load();             // 0x0220
    void slots_init();           // 0x01CC
    void work_clear();           // 0x0268
    void channels_load();        // 0x028C
    void voices_init();          // 0x02EC
    void sends_init();           // 0x0242
    void control_clear();        // 0x13F8
    void track_start(std::uint32_t track, std::uint32_t pointer);  // 0x146C
    void main_loop_check();      // 0x018A-0x01CA
    void pan_table(std::uint32_t index);  // 0x0F8E

    // Queue and commands (titan.cpp).
    void take_mailbox();         // 0x037C, timer B path
    bool dispatch();             // 0x04DC: one queue entry; false when the queue is empty
    void command(std::uint32_t entry);  // 0x1242

    // Timers (titan.cpp): the handlers and their periods (SCSP timer word: reload low byte, prescale bits 8-10).
    void timer_a();              // 0x14AC: the sequencer tick
    void timer_b();              // 0x037C path B: the mailbox
    void timer_c();              // 0x037C path A: the voice countdown (0x03D8 release at zero)
    std::uint32_t period(std::uint16_t word) const;

    // Channel events and the note path (titan_voice.cpp).
    void channel_event(std::uint32_t chan_rec, std::uint32_t channel, std::uint32_t a3);  // 0x0550
    void note_on(std::uint32_t chan_rec, std::uint32_t channel, std::uint32_t a3);        // 0x057E
    void note_off(std::uint32_t chan_rec, std::uint32_t channel, std::uint8_t note);      // 0x0AA6
    void polyphony(std::uint32_t chan_rec, std::uint32_t channel, std::uint32_t a2);      // 0x0612
    void allocate_and_key(std::uint32_t chan_rec, std::uint32_t channel, std::uint32_t a2);  // 0x0704
    void key_on(std::uint32_t chan_rec, std::uint32_t channel, std::uint32_t v, std::uint32_t a2);  // 0x0708
    void wave_start(std::uint32_t v, std::uint32_t wave, std::uint16_t rate);             // 0x087E-0x09EE
    void hold_or_release(std::uint32_t chan_rec, std::uint32_t v);                        // 0x0AD2
    void key_off(std::uint32_t v);                                                        // 0x0AE2
    void release(std::uint32_t v);                                                        // 0x03D8
    bool pick(std::uint32_t& v);                                                          // 0x0A00
    std::uint32_t steal();                                                                // 0x0A52
    bool wave_select(std::uint32_t index);                                                // 0x06E2
    void pan_write(std::uint32_t slot, std::uint8_t value);                               // 0x09F0
    void pitch(std::uint32_t v, std::uint32_t chan_rec, std::uint16_t bend, std::uint8_t note,
               std::uint16_t& index, std::uint16_t& octave);                              // 0x0BA0
    void pitch_bend(std::uint32_t chan_rec, std::uint32_t channel, std::uint32_t a3);     // 0x0B1A
    static std::uint16_t divide16(std::uint32_t dividend, std::uint16_t divisor);

    // Controllers and program change (titan_ctrl.cpp).
    void controller(std::uint32_t chan_rec, std::uint32_t channel, std::uint32_t a3);     // 0x0C12
    void program_change(std::uint32_t chan_rec, std::uint32_t channel, std::uint32_t a3); // 0x1216
    void ctrl_table(std::uint32_t channel, std::uint8_t d0, std::uint8_t d3, std::uint32_t table);  // 0x0CEA
    void ctrl_modulation(std::uint32_t chan_rec, std::uint32_t channel, std::uint8_t value);  // 0x0CD0
    void ctrl_breath(std::uint32_t chan_rec, std::uint32_t channel, std::uint8_t value);      // 0x0CE0
    void ctrl_volume(std::uint32_t chan_rec, std::uint32_t channel, std::uint8_t value);      // 0x0D1C
    void ctrl_pan(std::uint32_t chan_rec, std::uint32_t channel, std::uint8_t value);         // 0x0D7C
    void ctrl_slot_pan(std::uint32_t channel, std::uint8_t value);                            // 0x0DCE
    void ctrl_master(std::uint32_t channel, std::uint8_t value);                              // 0x0DE4
    void master_apply(std::uint8_t d0);                                                       // 0x0DEA
    void ctrl_fade(std::uint8_t value);                                                       // 0x0E5E
    void ctrl_bank(std::uint32_t chan_rec, std::uint8_t value);                               // 0x0E7C
    void ctrl_bits_29(std::uint32_t chan_rec, std::uint32_t channel, std::uint8_t value);    // 0x0EEA
    void ctrl_bits_2a(std::uint32_t channel, std::uint8_t value);                             // 0x0F14
    void ctrl_bits_2b(std::uint32_t channel, std::uint8_t value);                             // 0x0F36
    void ctrl_dsp(std::uint8_t value);                                                        // 0x0F5C
    void ctrl_slot_level(std::uint32_t channel, std::uint8_t value);                          // 0x0FD0
    static std::uint8_t pan_from_value(std::uint8_t value);                                   // 0x0DB6
    void ctrl_wave_update(std::uint8_t value);                                                // 0x0FE4
    void ctrl_hold(std::uint32_t chan_rec, std::uint32_t channel, std::uint8_t value);        // 0x109C
    void ctrl_reset(std::uint32_t channel, std::uint8_t value);                               // 0x1106
    void channel_tables_clear(std::uint32_t channel);                                         // 0x11D6

    // The control records: commands with byte1 0x70 and up (titan_control.cpp).
    void control(std::uint32_t a3);                                                           // 0x1698
    void control_param(std::uint32_t r, std::uint32_t a3);                                    // 0x16D4
    void control_start(std::uint32_t r, std::uint32_t entry, std::uint32_t k, std::uint16_t d0);  // 0x174A
    void control_level(std::uint32_t slot, std::uint32_t entry, std::uint16_t d0);           // 0x172E / 0x179E
    void control_release(std::uint32_t r, std::uint32_t k);                                   // 0x1818
    void control_release_all(std::uint32_t r, std::uint32_t group);                           // 0x1842
    void control_pan(std::uint32_t r, std::uint8_t value);                                    // 0x1864
    void control_bits(std::uint32_t r, std::uint8_t d0, std::uint8_t keep);                   // 0x18A2
    void control_group(std::uint32_t r, std::uint8_t value);                                  // 0x18E4

    // Sequencer (titan_seq.cpp).
    void seq_tick();                                                  // 0x14BC-0x14E6
    void fade_step(std::uint32_t& q);                                 // 0x14EC
    void track_step(std::uint32_t t, std::uint32_t& q);               // 0x1536
    bool track_end(std::uint32_t t, std::uint32_t& a3);               // 0x164A
    void emit_entry(std::uint32_t& q, std::uint8_t value);            // 0x1614

    std::uint8_t* ram_ = nullptr;
    Scsp* chip_ = nullptr;
    bool parked_ = false;
    bool hung_ = false;
    std::uint32_t timer_count_[3] = {0, 0, 0};  // samples until each timer's next tick (A, B, C)
    bool timers_started_ = false;
};

}  // namespace spe::snd
