#include "sat/machine.h"

#include <cstdio>

#include "sat/devices.h"
#include "sat/scu.h"

namespace spe::sat {

namespace {
// SH-2 vector numbers the Saturn BIOS maps SCU interrupts to.
constexpr int kVecVblankIn = 0x40;
constexpr int kVecVblankOut = 0x41;
}  // namespace

Machine& machine() {
    static Machine m;
    return m;
}

Machine::Machine() = default;

void Machine::register_code(std::uint32_t address, Thunk fn, const char* name) { code[address] = {fn, name}; }

std::uint32_t Machine::call(std::uint32_t address, std::uint32_t r4, std::uint32_t r5, std::uint32_t r6,
                            std::uint32_t r7) {
    const auto it = code.find(address);
    if (it == code.end() || !it->second.fn) {
        char buf[96];
        std::snprintf(buf, sizeof buf, "call to unported code at 0x%08X (field %llu)", address,
                      static_cast<unsigned long long>(field));
        fatal(buf);
    }
    recent_[recent_pos_++ % recent_.size()] = address;
    if (trace_calls)
        std::fprintf(stderr, "[%llu] call %08X %s(%X, %X, %X, %X)\n", static_cast<unsigned long long>(field), address,
                     it->second.name, r4, r5, r6, r7);
    return it->second.fn(r4, r5, r6, r7);
}

std::string Machine::recent_calls() const {
    std::string s;
    const std::size_t n = recent_pos_ < recent_.size() ? recent_pos_ : recent_.size();
    for (std::size_t i = 0; i < n; ++i) {
        const std::uint32_t a = recent_[(recent_pos_ - n + i) % recent_.size()];
        char buf[64];
        const auto it = code.find(a);
        std::snprintf(buf, sizeof buf, " %08X%s%s", a, it != code.end() ? ":" : "", it != code.end() ? it->second.name : "");
        s += buf;
    }
    return s;
}

void Machine::vblank_out() {
    // The vblank-in half of the last field has run already: wait for the next one first.
    if (vblank_out_done) vblank();
    // DMA transfers armed for the event start first; masked interrupts are not delivered (SCU IMS bit 0 =
    // vblank-in, bit 1 = vblank-out).
    if (auto* scu = dynamic_cast<ScuDevice*>(mem.device_at(0x05FE0000))) scu->start_factor(1);
    if (vectors[kVecVblankOut] && !(scu_mask & 2)) call(vectors[kVecVblankOut], 0, 0, 0, 0);
    // The display starts (decision 0002, "Presentation phase"): a VDP1 frame change requested by now, the
    // vblank-out handler's FBCR write included, shows in this field's picture, over the VDP2 state as of now.
    if (auto* vdp1 = dynamic_cast<Vdp1Device*>(mem.device_at(0x05D00000))) vdp1->vblank();
    display.regs = mem.device_at(0x05F80000)->regs();
    display.vram = mem.vdp2_vram;
    display.cram = mem.vdp2_cram;
    vblank_out_done = true;
}

void Machine::vblank() {
    if (!vblank_out_done) vblank_out();
    vblank_out_done = false;
    auto* scu = dynamic_cast<ScuDevice*>(mem.device_at(0x05FE0000));
    if (scu) scu->start_factor(0);
    if (vectors[kVecVblankIn] && !(scu_mask & 1)) call(vectors[kVecVblankIn], 0, 0, 0, 0);
    ++field;
    cd.advance_field();
    sound.service();
    sound_phase += std::uint64_t(snd::kRate) * 1001;
    sound.advance(std::uint32_t(sound_phase / 60000));
    sound_phase %= 60000;
    if (on_field) on_field(*this);
    if (stop_at_field && field >= stop_at_field) throw StopRun{};
}

}  // namespace spe::sat
