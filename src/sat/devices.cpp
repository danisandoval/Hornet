#include "sat/devices.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include "sat/machine.h"
#include "sat/scu.h"

namespace spe::sat {

namespace {

// SMPC: a command written to COMREG completes at once (decision 0001: devices finish immediately). The busy flag
// SF clears, OREG31 echoes the command and SR says no more data; nothing else is modelled here (the peripheral
// library is native, src/game/lib_per.cpp; the slave SH-2 switches have no effect). SNDON / SNDOFF start and stop
// the native sound driver.
class SmpcDevice final : public Device {
public:
    SmpcDevice() : Device("SMPC", 0x80) {}
    void write(std::uint32_t offset, int size, std::uint32_t value) override {
        Device::write(offset, size, value);
        if (offset + std::uint32_t(size) - 1 == kComreg) {
            const std::uint8_t command = std::uint8_t(value);
            set_reg(kOreg31, 1, command);
            set_reg(kSr, 1, 0x40);
            set_reg(kSf, 1, 0);
            if (command == kSndOn) machine().sound.start();
            if (command == kSndOff) machine().sound.stop();
            ++commands;
        }
    }
    std::uint64_t commands = 0;

private:
    static constexpr std::uint32_t kComreg = 0x1f, kOreg31 = 0x5f, kSr = 0x61, kSf = 0x63;
    static constexpr std::uint8_t kSndOn = 0x06, kSndOff = 0x07;
};

}  // namespace

void Vdp1Device::write(std::uint32_t offset, int size, std::uint32_t value) {
    Device::write(offset, size, value);
    const std::uint32_t last = offset + std::uint32_t(size) - 1;
    // SPE_TRACE_VDP1 set: every register write on stderr with its field (the frame change and erase requests).
    static const bool trace = std::getenv("SPE_TRACE_VDP1") != nullptr;
    if (trace)
        std::fprintf(stderr, "[%llu] vdp1 %02X = %X%s\n", static_cast<unsigned long long>(machine().field), offset,
                     value, std::getenv("SPE_TRACE_VDP1_CALLS") ? machine().recent_calls().c_str() : "");
    if (offset <= kFbcr + 1 && last >= kFbcr) {
        const std::uint32_t fbcr = reg(kFbcr, 2) & 3;
        if (fbcr == 3) change_requested_ = true;
        if (fbcr == 2) erase_requested_ = true;
    }
    if (offset <= kPtmr + 1 && last >= kPtmr && (reg(kPtmr, 2) & 3) == 1) draw();
}

void Vdp1Device::vblank() {
    cpu_writes_in();
    // The buffer that was erased on display during the last field is erased now (kit fix 2026-12-10, devices.h).
    if (erase_shown_) erase(shown_), erase_shown_ = false;
    // FBCR's FCM bit clear: one-cycle mode, a frame change and an erase at every field (the menus run so;
    // 0x06005502). FCM set: what the FBCR writes since the last vblank-out asked (FCT set a change, clear an erase).
    const bool one_cycle = (reg(kFbcr, 2) & 2) == 0;
    const bool change = one_cycle || change_requested_, erase_request = erase_requested_ && !one_cycle;
    change_requested_ = erase_requested_ = false;
    // TVMR.VBE: erased in the vblank, before a change; a change and an erase asked in one field: the same.
    if ((reg(kTvmr, 2) & 8) || (change && erase_request)) erase(shown_);
    if (change) {
        ++changes;
        std::swap(shown_, drawn_);
        window_out();
        if ((reg(kPtmr, 2) & 3) == 2) draw();
    }
    if (one_cycle || (erase_request && !change)) erase_shown_ = true;
}

// The CPU's window on the draw buffer (0x25C80000, mem.vdp1_fb, big-endian words) holds the draw buffer's pixels
// (window_out); words the CPU changed there since are the buffer's now (Daytona clears both buffers so, 0x0600a140).
// Only with a rasterizer: without one the frames keep no pixels.
void Vdp1Device::cpu_writes_in() {
    if (!machine().vdp1_rasterize) return;
    const std::size_t kWords = mem_.vdp1_fb.size() / 2;  // 512 x 256 words (gfx::kVdp1FbWidth x kVdp1FbHeight)
    const std::uint8_t* w = mem_.vdp1_fb.data();
    auto& px = drawn_.pixels;
    const bool all = px.size() != kWords;
    if (all) px.resize(kWords);
    bool changed = all;
    for (std::size_t i = 0; i < kWords; ++i) {
        const std::uint16_t v = std::uint16_t(w[2 * i] << 8 | w[2 * i + 1]);
        if (all || px[i] != v) px[i] = v, changed = true;
    }
    if (changed) drawn_.revision = ++revision_;
}

void Vdp1Device::window_out() {
    const std::size_t kWords = mem_.vdp1_fb.size() / 2;
    if (!machine().vdp1_rasterize) return;
    if (drawn_.pixels.size() != kWords) drawn_.pixels.assign(kWords, drawn_.erase_word);  // (none kept yet)
    std::uint8_t* w = mem_.vdp1_fb.data();
    for (std::size_t i = 0; i < kWords; ++i)
        w[2 * i] = std::uint8_t(drawn_.pixels[i] >> 8), w[2 * i + 1] = std::uint8_t(drawn_.pixels[i]);
}

void Vdp1Device::erase(Frame& f) {
    f.erased = true;  // (its list stays: without pixels the picture is the kit's, the list drawn from erase_word)
    f.kept = false;
    f.erase_word = std::uint16_t(reg(kEwdr, 2));
    if (!f.pixels.empty()) std::fill(f.pixels.begin(), f.pixels.end(), f.erase_word);
    f.revision = ++revision_;
}

void Vdp1Device::draw() {
    cpu_writes_in();
    // Over the pixels of the list before when the buffer was not erased since (kit fix 2026-12-10, devices.h).
    drawn_.kept = !drawn_.erased;
    drawn_.erased = false;
    drawn_.vram = mem_.vdp1_vram;
    // Kit fix (2026-12-10): the list draws from the state the previous list left, and leaves its own for the next.
    drawn_.start = carried_;
    carried_ = gfx::vdp1_end_state(drawn_.vram.data(), carried_);
    drawn_.revision = ++revision_;
    if (machine().vdp1_rasterize) machine().vdp1_rasterize(drawn_);
    window_out();
}

void map_default_devices(Memory& mem) {
    // Register files of the hardware the game touches (docs/decisions/0001). Behaviour is added where the game
    // needs it; until then a register reads back what was written.
    mem.map_device(0x00100000, std::make_unique<SmpcDevice>());
    mem.map_device(0x01000000, std::make_unique<Device>("MINIT", 4));
    mem.map_device(0x01800000, std::make_unique<Device>("SINIT", 4));
    mem.map_device(0x05890000, std::make_unique<Device>("CD block", 0x40));
    mem.map_device(0x05898000, std::make_unique<Device>("CD data", 4));
    mem.map_device(0x05B00000, std::make_unique<Device>("SCSP", 0x1000));
    mem.map_device(0x05D00000, std::make_unique<Vdp1Device>(mem));
    mem.map_device(0x05F80000, std::make_unique<Device>("VDP2 regs", 0x120));
    mem.map_device(0x05FE0000, std::make_unique<ScuDevice>(mem));
    mem.map_device(0xFFFFFE00, std::make_unique<Device>("SH-2 on-chip", 0x200));
}

}  // namespace spe::sat
