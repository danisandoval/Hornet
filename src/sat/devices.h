// The I/O devices of the port's Saturn (register files, with behaviour where the game needs it).
#pragma once

#include <cstdint>
#include <vector>

#include "gfx/vdp1_state.h"  // (header-only: spe_sat does not link the renderer)
#include "sat/memory.h"

namespace spe::sat {

void map_default_devices(Memory& mem);

// VDP1 registers and its frame timing. The VDP1 itself is drawn by the host's renderer (decision 0002) from a
// snapshot of VDP1 VRAM taken when the hardware would start drawing: at a PTMR write of 1 (draw now), and at a
// frame change while PTMR is 2 (draw at each frame change). A frame change is requested by writing FBCR with
// FCM and FCT set (manual change) and happens at the next vblank-out, after its handler (Machine::vblank_out; the
// race requests it from that handler and the oracle shows the new buffer in that field): the buffer drawn last
// becomes the one shown. With FCM clear (automatic change) the frame changes at every vblank-out.
//
// Erase (kit fix 2026-12-10; VDP1 manual, FBCR and TVMR): a buffer is erased only when the hardware erases it, and
// otherwise keeps its pixels under the next list drawn into it. At a vblank-out, with FCM clear (one-cycle mode) or
// after an FBCR write with FCM set and FCT clear (manual erase), the buffer on display in the field that starts is
// erased behind the beam: it shows this field and is erased from the next vblank-out on (before it becomes the draw
// buffer). A manual change (FCM and FCT set) erases nothing unless TVMR's VBE bit is set (then the shown buffer is
// erased in the vblank, before the change). A request (change, erase) holds until the next vblank-out; both in one
// field (FBCR 2 then 3) erase the shown buffer and change to it, as the kit did (Sega Rally's 60 Hz selects do so).
// Oracle-checked: Daytona's pattern (FBCR 3 only after boot; its framebuffers equal the oracle's word for word).
// Modelled from the manual only: manual erase, one-cycle entry, VBE. Sega Rally's pattern (FBCR 2 one field, 3 the
// next; FBCR 0 in the menus) erases before every list as before. Daytona clears the sky itself with a colour-0
// polygon and both buffers through the CPU's window on the draw buffer (0x25C80000) at each course init; the window
// shows the draw buffer's pixels and the CPU's writes there become the buffer's (with a rasterizer).
// One VDP1 framebuffer: the last list drawn into it and, with a rasterizer, its pixels.
struct Vdp1Frame {
    std::vector<std::uint8_t> vram;  // VDP1 VRAM as it was when the last list started (empty: none drawn)
    std::uint16_t erase_word = 0;    // EWDR when the buffer was last erased (power-on: 0)
    gfx::Vdp1State start;            // the local coordinates and clips the list starts from
    bool erased = true;  // erased since its last list (power-on: erased); without pixels the list still shows
    // The list was drawn over the pixels of the lists before it (no erase between): `pixels` before the draw.
    bool kept = false;
    // The buffer's words (gfx::kVdp1FbWidth x kVdp1FbHeight), with a rasterizer (Machine::vdp1_rasterize): the
    // device erases them, takes the CPU's writes to the draw buffer (0x25C80000) into them, and the rasterizer draws
    // each list over them; empty without one (the list is then drawn from erase_word). Every list must be drawn, in
    // order, for them to be right.
    std::vector<std::uint16_t> pixels;
    // With a rasterizer that keeps it (app::attach_rasterizer's keep_under; the enhanced picture, Hornet D0005):
    // `pixels` as they were before the last list was drawn over them (empty: the list started from an erase). The
    // scaled picture draws the list at scale over these, so the dots older lists left show (B0004).
    std::vector<std::uint16_t> under;
    std::uint64_t revision = 0;  // changes at every draw into the buffer and every erase of it (a cache key)
};

class Vdp1Device final : public Device {
public:
    explicit Vdp1Device(Memory& mem) : Device("VDP1 regs", 0x18), mem_(mem) {}
    void write(std::uint32_t offset, int size, std::uint32_t value) override;
    // Start of a field's display (after the vblank-out handler): carries out a requested frame change and erase.
    void vblank();

    using Frame = Vdp1Frame;
    const Frame& shown() const { return shown_; }  // the framebuffer the VDP2 displays
    const Frame& drawn() const { return drawn_; }  // the framebuffer being drawn
    // The local coordinates and clips the last drawn list ended with: the next list starts from them (kit fix
    // 2026-12-10: the VDP1 keeps them across lists, gfx/vdp1_state.h).
    const gfx::Vdp1State& carried() const { return carried_; }
    std::uint64_t changes = 0;

    // Everything above, for snapshots (sat/snapshot.h).
    struct State {
        Frame shown, drawn;
        bool change_requested = false, erase_requested = false, erase_shown = false;
        std::uint64_t changes = 0, revision = 0;
        gfx::Vdp1State carried;
    };
    State state() const {
        return {shown_, drawn_, change_requested_, erase_requested_, erase_shown_, changes, revision_, carried_};
    }
    void set_state(const State& s) {
        shown_ = s.shown, drawn_ = s.drawn, change_requested_ = s.change_requested;
        erase_requested_ = s.erase_requested, erase_shown_ = s.erase_shown;
        changes = s.changes, revision_ = s.revision, carried_ = s.carried;
    }

private:
    void draw();
    void erase(Frame& f);
    void cpu_writes_in();  // the CPU's writes to the draw buffer's window into its pixels
    void window_out();     // the draw buffer's pixels into the CPU's window (mem.vdp1_fb)
    Memory& mem_;
    Frame shown_, drawn_;
    gfx::Vdp1State carried_;
    bool change_requested_ = false;  // FBCR written with FCM and FCT set since the last vblank-out
    bool erase_requested_ = false;   // FBCR written with FCM set, FCT clear since the last vblank-out
    bool erase_shown_ = false;    // the shown buffer is being erased on display: erased at the next vblank-out
    std::uint64_t revision_ = 0;
    static constexpr std::uint32_t kTvmr = 0x00, kFbcr = 0x02, kPtmr = 0x04, kEwdr = 0x06;
};

}  // namespace spe::sat
