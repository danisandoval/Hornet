// The port's Saturn: the memory image, interrupt vectors set through the BIOS, the registry of ported code
// addresses (for calls through pointers) and the field clock. One instance, reached through machine().
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "sat/memory.h"
#include "snd/driver.h"

namespace spe::sat {

struct Snapshot;  // sat/snapshot.h
struct Vdp1Frame;  // sat/devices.h

// A ported function as seen through a code address: SH-2 arguments r4..r7 in, r0 out.
using Thunk = std::uint32_t (*)(std::uint32_t r4, std::uint32_t r5, std::uint32_t r6, std::uint32_t r7);

struct CodeEntry {
    Thunk fn = nullptr;
    const char* name = "";
};

class Machine {
public:
    Machine();

    Memory mem;

    // Interrupt vectors installed through the BIOS (index = SH-2 vector number, value = code address).
    std::array<std::uint32_t, 0x80> vectors{};
    std::uint32_t scu_mask = 0xFFFFFFFF;

    // Code addresses the port can call indirectly: ported functions (registered at start-up) and native stand-ins
    // for BIOS routines.
    std::map<std::uint32_t, CodeEntry> code;
    void register_code(std::uint32_t address, Thunk fn, const char* name);
    std::uint32_t call(std::uint32_t address, std::uint32_t r4, std::uint32_t r5, std::uint32_t r6, std::uint32_t r7);

    // Fields (vblanks) since the game's entry point ran. One field = vblank-out handler, VDP1 frame change and the
    // display latch (below), vblank-in handler, then the host hook (present, input, frame limit).
    std::uint64_t field = 0;
    void vblank();
    // Wait for the next vblank-out only. On the Saturn vblank-out comes at the end of the vertical blank, a few
    // lines after vblank-in, so a wait for it right after a vblank-in wait ends in the same field. vblank() then
    // runs only the vblank-in half of that field.
    void vblank_out();
    bool vblank_out_done = false;  // the vblank-out half of the current field has run (vblank_out())
    std::function<void(Machine&)> on_field;
    // Draws a VDP1 list into its framebuffer's kept pixels as the VDP1 device starts it (sat/devices.h, Vdp1Frame;
    // set by the host that shows pictures, app/presenter.h attach_rasterizer). Here rather than on the device, which
    // map_default_devices replaces.
    std::function<void(Vdp1Frame&)> vdp1_rasterize;

    // The VDP2 state the current field's picture shows (decision 0002, "Presentation phase"): registers, VRAM and
    // colour RAM as they were at this field's vblank-out, the start of its active display, when the VDP1 frame
    // change also takes place. Game writes after it (the rest of the field's game work, the vblank-in handler) show
    // in the next field's picture. Latched in vblank_out() after its DMA and handler; not in snapshots, since
    // every field's vblank-out latches it again before the host hook draws.
    struct Vdp2Display {
        std::vector<std::uint8_t> regs, vram, cram;
    } display;

    // Standard pads on the two control ports, as the SMPC reports them, active high: bits 15..8 = Right Left Down
    // Up Start A C B, bits 7..3 = R X Y Z L. The host (or an input script) sets them before each field. Both
    // ports have a pad, as on the oracle.
    std::array<std::uint16_t, 2> pad{};
    std::array<bool, 2> pad_connected{true, true};
    // A 3D (analog) pad in analog mode on a port: the SMPC reports id 0x16 with six data bytes, the buttons, then the
    // stick X and Y (rest 0x80) and the triggers R and L (rest 0) in axes. Its digital R / L bits follow the triggers
    // with hysteresis (set at 0x8e, cleared at 0x55; oracle ramp3), kept in trigger_bits; pad's own R / L bits are
    // not used then. Off, the port has a standard pad (a 3D pad in digital mode reports the same).
    struct AnalogPad {
        bool on = false;
        std::array<std::uint8_t, 4> axes{0x80, 0x80, 0, 0};  // X, Y, R, L
        std::uint16_t trigger_bits = 0;                     // pad layout: 0x80 R, 0x08 L
    };
    std::array<AnalogPad, 2> analog{};

    // The CD drive as the CD block reports it (src/game/lib_cdc.cpp). Seeks complete at once; while playing, the
    // frame address (FAD) advances 75 sectors a second, as the oracle's status record does, through the play
    // range, then repeats it or pauses. The host plays the CD-DA under the FAD (spe play).
    struct CdDrive {
        struct Track {
            std::uint32_t start = 0, end = 0;  // FAD of INDEX 01 and one past the track's last sector
        };
        std::array<Track, 100> toc{};  // by track number; filled from the disc at boot
        std::uint8_t state = 1;        // 1 pause, 3 play (CD block status codes)
        std::uint8_t track = 1, index = 1;
        std::uint8_t repeat = 0;       // play mode: repeats left (0x0F = forever)
        std::uint32_t fad = 150;
        std::uint32_t play_start = 150, play_end = 150;  // FAD range of the current play request
        std::uint32_t sector_phase = 0;  // 75 sectors per 60000/1001 fields: 75 * 1001 per 60000
        std::uint8_t track_at(std::uint32_t f) const {
            for (std::size_t n = toc.size(); n-- > 1;)
                if (toc[n].end != 0 && f >= toc[n].start && f < toc[n].end) return std::uint8_t(n);
            return track;
        }
        void advance_field() {
            if (state != 3) return;
            sector_phase += 75 * 1001;
            fad += sector_phase / 60000;
            sector_phase %= 60000;
            if (fad >= play_end) {
                if (repeat == 0) {
                    fad = play_end;
                    state = 1;
                } else {
                    if (repeat != 0x0f) --repeat;
                    fad = play_start;
                }
            }
            track = track_at(fad);
        }
    } cd;

    // The sound driver on sound RAM (src/snd), switched by SMPC SNDON/SNDOFF. Each field it takes pending commands
    // and runs for the field's samples (44100 * 1001 / 60000 a field); the host plays what it renders.
    snd::Driver sound{mem.sound_ram.data()};
    std::uint64_t sound_phase = 0;

    // Top of the port's stack for addressed locals (src/game/port.h SatStack).
    std::uint32_t port_sp = kPortStackBase + kPortStackSize;

    // The game's logic rate (D0007; the helpers are in src/game/rate.h). Host side, never in game RAM. `tick` and
    // `full_step` are the host's choice; `one_field` and `sub` are the running state (in snapshots).
    struct Rate {
        std::uint8_t tick = 30;  // 30 or 60: taken when a one-player race scene starts, never mid-race
        bool full_step = false;  // debug (D0007 check 2): the one-field loop with every helper the identity
        bool one_field = false;  // the race scene's one-field loop runs (tick 60 or the full step)
        std::uint8_t sub = 0;    // the sub-step of the next step: 0 (where bookkeeping runs), then 1, 2 (Hornet: thirds)
        // The race record's sub-steps 1 and 2 (Hornet 0x0602fda4, 0x060302c6): the game keeps a byte pair a tick
        // (0x0607ed90 + index); per index / 2: the tick's pair as recorded (the check), then sub-step 1's and 2's
        // pairs, and bit 0 / 1 of [6] when they are set.
        std::vector<std::array<std::uint8_t, 8>> sub_record;
        std::array<std::uint8_t, 8> replay_sub{};  // the replaying car's entry for this tick (taken on sub-step 0)
        std::uint32_t record_slot = 0, replay_slot = 0;  // this tick's record index of the recording / replaying car
        std::array<std::uint64_t, 40> paid{};  // per car slot, the contacts paid this tick (game::rate::pay_once)
        // The main loop's passes (a host count for the test tools; the game's own 0x0607ebc8 counts ticks at 60).
        std::uint32_t passes = 0;
        std::int32_t spin_target = 0, spin_diff = 0;  // the player's spin-out yaw +0x1d8: the tick's sample, its step
        std::uint16_t effect_edge = 0;  // the pad edges of sub-steps 1 and 2 for the effects' tick (Hornet 0x0601712c)
        int dspeed = 0;  // this step's change of the player's speed (Hornet 0x0602d814 to the move; not saved)
        // The pose moves of the objects stepped in whole ticks (Hornet: the other cars, game::rate::Follow), spread
        // over the tick's three steps: per object slot the tick's change of the pose words.
        std::array<std::array<std::int32_t, 8>, 40> follow{};
        // The same for the race end's effect sprites (Hornet 0x0601712c): per sprite record the tick's change of its
        // eight corner words.
        std::array<std::array<std::int16_t, 8>, 12> sprite_follow{};
        // The chase camera's view zoom (Hornet 0x060064f2) in thirds: the tick's step chosen on sub-step 0 (the band
        // 0x06063e1c names, then the steps of the distance 0x06063e24, the angle 0x06063e34, the height 0x06063e28,
        // the low view's 0x06063e30 and the sky's 0x06063e2c), its parts applied (0 to 3) and the distance after
        // the last one (another writer of the distance drops the rest).
        std::array<std::int32_t, 6> zoom{};
        std::uint8_t zoom_done = 3;
        std::int32_t zoom_at = 0;
        // The host's new choice of tick (the settings menu; 0 = none), taken when a scene outside a race starts (so a
        // race runs at one rate from its intro to its end; not saved).
        std::uint8_t next_tick = 0;
        bool whole = false;    // within game::rate::WholeTicks (a scope inside a step; not saved)
    } rate;

    // Run control: the runner stops at this field (0 = never) by throwing StopRun out of vblank().
    std::uint64_t stop_at_field = 0;
    struct StopRun {};

    // The scene loop whose frame wait is running (its scene address, 0 = none). A snapshot taken there (at the end
    // of a field in which the wait ends) is resumed by re-entering that loop (sat/snapshot.h, game/game.cpp).
    std::uint32_t frame_point = 0;
    // While sat::fatal_throws is set: the snapshot to go on from after a fatal error (null: end the run).
    std::function<std::shared_ptr<const Snapshot>(const std::string& message)> on_fatal;
    // Called after a snapshot was loaded, before the game goes on: the host sets the pads for the next field.
    std::function<void(Machine&)> on_restore;

    // Set by the trace mode: one line per call through a code address.
    bool trace_calls = false;

    // The last calls through code addresses (for crash reports), oldest first.
    std::string recent_calls() const;

private:
    std::array<std::uint32_t, 32> recent_{};
    std::size_t recent_pos_ = 0;
};

Machine& machine();

}  // namespace spe::sat
