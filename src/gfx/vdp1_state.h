// The VDP1's drawing state that outlives a command list (kit fix, 2026-12-10, found by Hornet's scene-3 comparison):
// the local coordinates (command 10) and the system and user clip rectangles (commands 9 and 8) are internal
// registers of the VDP1. A list that sets none of them draws with the values the previous list ended with (Daytona
// USA sets them once, in an early list, and its race lists rely on them). Header-only and dependency-free, so the
// machine's VDP1 device (src/sat) can carry it without linking the renderer.
// A list that sets its state itself (Sega Rally: every list) draws the same from any start state.
#pragma once

#include <cstdint>

namespace spe::gfx {

struct Vdp1State {
    // The defaults are the walker's old per-list start (the kit before this fix): local (0,0), both clips the whole
    // 512 x 256 framebuffer.
    std::int32_t local_x = 0, local_y = 0;
    std::int32_t sys_clip_x = 511, sys_clip_y = 255;   // the system clip's lower right (its upper left is 0,0)
    std::int32_t user_clip[4] = {0, 0, 511, 255};      // inclusive rectangle x0 y0 x1 y1
    bool operator==(const Vdp1State&) const = default;
};

// The state after the list in `vram` (big-endian VDP1 VRAM image, 512 KiB) drawn from `start`: only the control
// commands are read, with the walker's own traversal (gfx::walk_vdp1_list: skip, jump, call, return, the same guard).
inline Vdp1State vdp1_end_state(const std::uint8_t* vram, Vdp1State s, int max_commands = 20000) {
    const auto be16 = [vram](std::uint32_t a) {
        a &= 0x7fffe;
        return std::uint16_t(vram[a] << 8 | vram[a + 1]);
    };
    const auto coord = [](std::uint16_t v) { return int(std::int16_t(std::uint16_t(v << 3))) >> 3; };
    std::uint32_t addr = 0, return_addr = 0;
    bool have_return = false;
    for (int n = 0; n < max_commands; ++n) {
        const std::uint16_t ctrl = be16(addr);
        if (ctrl & 0x8000) break;
        if (!(ctrl & 0x4000)) {
            switch (ctrl & 0xf) {
                case 8:
                    s.user_clip[0] = coord(be16(addr + 12)), s.user_clip[1] = coord(be16(addr + 14));
                    s.user_clip[2] = coord(be16(addr + 20)), s.user_clip[3] = coord(be16(addr + 22));
                    break;
                case 9: s.sys_clip_x = coord(be16(addr + 20)), s.sys_clip_y = coord(be16(addr + 22)); break;
                case 10: s.local_x = coord(be16(addr + 12)), s.local_y = coord(be16(addr + 14)); break;
                default: break;
            }
        }
        const std::uint16_t link = be16(addr + 2);
        switch ((ctrl >> 12) & 3) {
            case 0: addr += 0x20; break;
            case 1: addr = std::uint32_t(link) * 8; break;
            case 2:
                return_addr = addr + 0x20;
                have_return = true;
                addr = std::uint32_t(link) * 8;
                break;
            case 3:
                addr = have_return ? return_addr : addr + 0x20;
                have_return = false;
                break;
        }
        addr &= 0x7ffe0;
    }
    return s;
}

}  // namespace spe::gfx
