// Question: does the port's Saturn behave as the game expects at the level ported code sees it: big-endian
// images, the cache-through mirror, typed Ptr/Ref arithmetic, the port stack, SCU DMA (direct and indirect), the
// BIOS vector/mask routines and calls through code addresses, and the field's picture phase (VDP2 latch and VDP1
// frame change at vblank-out, the VDP1 local coordinates and clips carried from list to list)?
#include <algorithm>

#include "check.h"
#include "game/port.h"
#include "sat/devices.h"
#include "sat/scu.h"
#include "sat/snapshot.h"

using namespace spe;
using namespace spe::game;

namespace {
std::uint32_t g_seen = 0;
std::uint32_t probe(std::uint32_t r4, std::uint32_t r5, std::uint32_t, std::uint32_t) {
    g_seen = r4 + r5;
    return 7;
}
// Interrupt handlers for the presentation-phase check: a frame change request and VDP2 writes.
std::uint32_t vblank_out_handler(std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t) {
    sat::machine().mem.w16(0x25d00002, 3);  // FBCR: manual change
    sat::machine().mem.vdp2_vram[0x100] = 0xa1;
    return 0;
}
std::uint32_t vblank_in_handler(std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t) {
    sat::machine().mem.vdp2_vram[0x100] = 0xb2;
    return 0;
}
}  // namespace

int main() {
    auto& m = sat::machine();
    sat::map_default_devices(m.mem);

    // Big-endian image and the 0x2xxxxxxx cache-through mirror.
    m.mem.w32(0x06001000, 0x11223344);
    CHECK_EQ(m.mem.wram_h[0x1000], std::uint8_t(0x11));
    CHECK_EQ(m.mem.r16(0x26001002), std::uint16_t(0x3344));
    CHECK_EQ(m.mem.r8(0x06001003), std::uint8_t(0x44));

    // Ref/Ptr: typed access, pointer arithmetic scaled by the element size, signed loads.
    G<short>(0x06002000) = -2;
    CHECK_EQ(int(G<short>(0x06002000)), -2);
    CHECK_EQ(int(G<std::uint8_t>(0x06002000)), 0xff);
    Ptr<int> p(0x06003000u);
    p[2] = 5;
    CHECK_EQ(m.mem.r32(0x06003008), 5u);
    CHECK_EQ((p + 3).addr, 0x0600300cu);
    G<char>(0x06003010) += 3;
    CHECK_EQ(int(G<char>(0x06003010)), 3);
    G<Ptr<short>>(0x06003020) = P<short>(0x06004000);
    CHECK_EQ(G<Ptr<short>>(0x06003020).get().addr, 0x06004000u);

    // The port stack lives outside the compared images and is released with its frame.
    const std::uint32_t sp = m.port_sp;
    {
        SatStack frame;
        Ptr<int> local = frame.alloc<int>(2);
        local[1] = 9;
        CHECK(local.addr >= sat::kPortStackBase && local.addr < sat::kPortStackBase + sat::kPortStackSize);
        CHECK_EQ(int(local[1]), 9);
    }
    CHECK_EQ(m.port_sp, sp);

    // SCU DMA level 0, direct: 16 bytes from WRAM-H to VDP1 VRAM (B bus, 16-bit units, write add 2).
    for (std::uint32_t i = 0; i < 16; ++i) m.mem.w8(0x06005000 + i, std::uint8_t(i + 1));
    m.mem.w32(0x25fe0000, 0x06005000);  // D0R
    m.mem.w32(0x25fe0004, 0x25c00100);  // D0W
    m.mem.w32(0x25fe0008, 16);          // D0C
    m.mem.w32(0x25fe000c, 0x101);       // D0AD: read add, write add 2
    m.mem.w32(0x25fe0014, 7);           // D0MD: direct, start factor GO
    m.mem.w32(0x25fe0010, 0x101);       // enable + go
    CHECK_EQ(m.mem.r32(0x25c00100), 0x01020304u);
    CHECK_EQ(m.mem.r32(0x25c0010c), 0x0d0e0f10u);
    CHECK_EQ(m.mem.r32(0x25fe007c), 0u);

    // Indirect: one table entry (count, write, read | end flag) at 0x06006000.
    m.mem.w32(0x06006000, 8);
    m.mem.w32(0x06006004, 0x25e00000);
    m.mem.w32(0x06006008, 0x86005000);
    m.mem.w32(0x25fe0004, 0x06006000);
    m.mem.w32(0x25fe0014, 0x01000007);
    m.mem.w32(0x25fe0010, 0x101);
    CHECK_EQ(m.mem.r32(0x25e00004), 0x05060708u);

    // Calls through code addresses reach registered code with r4..r7.
    // VDP1 frame timing: with PTMR = 2 a requested frame change (FBCR = 3) happens at the next vblank, shows what
    // was drawn and starts drawing from the VRAM of that moment; PTMR = 1 draws at once.
    {
        auto* vdp1 = dynamic_cast<sat::Vdp1Device*>(m.mem.device_at(0x05D00000));
        CHECK(vdp1 != nullptr);
        m.mem.w16(0x25d00004, 2);   // PTMR: draw at frame change
        m.mem.w16(0x25d00006, 0x8000);  // EWDR
        m.mem.vdp1_vram[0] = 0x11;
        m.mem.w16(0x25d00002, 3);   // FBCR: manual change
        CHECK(vdp1->shown().vram.empty());
        vdp1->vblank();             // change: drawing starts with VRAM byte 0x11
        CHECK_EQ(vdp1->drawn().vram[0], std::uint8_t(0x11));
        CHECK(!vdp1->drawn().kept);  // (never drawn before: the power-on buffer)
        m.mem.vdp1_vram[0] = 0x22;
        vdp1->vblank();             // no change requested: nothing moves
        CHECK(vdp1->shown().vram.empty());
        m.mem.w16(0x25d00002, 3);
        vdp1->vblank();             // the 0x11 list is shown, the 0x22 one drawn
        CHECK_EQ(vdp1->shown().vram[0], std::uint8_t(0x11));
        CHECK_EQ(vdp1->drawn().vram[0], std::uint8_t(0x22));
        m.mem.vdp1_vram[0] = 0x33;
        m.mem.w16(0x25d00004, 1);   // PTMR = 1: draw now
        CHECK_EQ(vdp1->drawn().vram[0], std::uint8_t(0x33));
        m.mem.w16(0x25d00004, 0);
    }

    // The VDP1 keeps local coordinates and clips from list to list (kit fix 2026-12-10, gfx/vdp1_state.h): a list
    // draws from the state the last drawn list ended with; snapshots carry it.
    {
        auto* vdp1 = dynamic_cast<sat::Vdp1Device*>(m.mem.device_at(0x05D00000));
        std::vector<std::uint8_t>& v = m.mem.vdp1_vram;
        const std::vector<std::uint8_t> kept(v.begin(), v.begin() + 0x100);
        const auto put = [&v](std::size_t at, std::initializer_list<std::uint16_t> words) {
            for (std::uint16_t w : words) v[at] = std::uint8_t(w >> 8), v[at + 1] = std::uint8_t(w), at += 2;
        };
        const auto draw_now = [&m] {
            m.mem.w16(0x25d00004, 1);
            m.mem.w16(0x25d00004, 0);
        };
        const gfx::Vdp1State before = vdp1->carried();
        put(0x00, {0x0009, 0, 0, 0, 0, 0, 0, 0, 0, 0, 351, 215});  // system clip
        put(0x20, {0x0008, 0, 0, 0, 0, 0, 0, 8, 0, 0, 351, 215});  // user clip
        put(0x40, {0x000a, 0, 0, 0, 0, 0, 176, 135});              // local coordinates
        put(0x60, {0x8000});
        draw_now();
        gfx::Vdp1State set;
        set.local_x = 176, set.local_y = 135, set.sys_clip_x = 351, set.sys_clip_y = 215;
        set.user_clip[1] = 8, set.user_clip[2] = 351, set.user_clip[3] = 215;
        CHECK(vdp1->drawn().start == before);
        CHECK(vdp1->carried() == set);
        put(0x00, {0x8000});  // a list without control commands
        draw_now();
        CHECK(vdp1->drawn().start == set);
        CHECK(vdp1->carried() == set);
        m.rate.motion.cars[1].x.advance(-1);
        m.rate.motion.channels[42].advance(1);
        m.rate.motion.cars[1].impact(2);
        const sat::Snapshot snap = sat::save_snapshot(m);
        m.rate.motion = {};
        put(0x00, {0x000a, 0, 0, 0, 0, 0, 10, 20});  // local (10,20)
        put(0x20, {0x8000});
        draw_now();
        CHECK(vdp1->carried().local_x == 10 && vdp1->drawn().start == set);
        sat::load_snapshot(m, snap);
        CHECK_EQ(m.rate.motion.cars[1].x.carry, -1);
        CHECK_EQ(m.rate.motion.channels[42].carry, 1);
        CHECK(!m.rate.motion.cars[1].impact(2));
        CHECK(vdp1->carried() == set);
        CHECK(vdp1->drawn().start == set);
        std::copy(kept.begin(), kept.end(), v.begin());
    }

    m.register_code(0x06007000, &probe, "probe");
    CHECK_EQ((*Ptr<code>(0x06007000u))(3, 4), 7u);
    CHECK_EQ(g_seen, 7u);

    // Presentation phase (D0002): a field's picture is the VDP2 state at its vblank-out over the VDP1 buffer shown
    // from then; a frame change requested in the vblank-out handler shows in the same field, and the vblank-in
    // handler's VDP2 writes show from the next field.
    {
        auto* vdp1 = dynamic_cast<sat::Vdp1Device*>(m.mem.device_at(0x05D00000));
        m.register_code(0x06007100, &vblank_out_handler, "vblank-out");
        m.register_code(0x06007200, &vblank_in_handler, "vblank-in");
        m.vectors[0x41] = 0x06007100;
        m.vectors[0x40] = 0x06007200;
        const std::uint32_t mask = m.scu_mask;
        m.scu_mask = ~3u;
        m.mem.vdp1_vram[0] = 0x44;
        m.mem.w16(0x25d00004, 1);  // PTMR = 1: the 0x44 list drawn now; shown is still 0x11
        m.mem.w16(0x25d00004, 0);
        CHECK_EQ(vdp1->shown().vram[0], std::uint8_t(0x11));
        m.vblank();
        CHECK_EQ(vdp1->shown().vram[0], std::uint8_t(0x44));
        CHECK_EQ(m.display.vram.size(), m.mem.vdp2_vram.size());
        CHECK_EQ(m.display.vram[0x100], std::uint8_t(0xa1));
        CHECK_EQ(m.mem.vdp2_vram[0x100], std::uint8_t(0xb2));
        CHECK_EQ(m.display.regs.size(), m.mem.device_at(0x05F80000)->regs().size());
        m.vectors[0x41] = m.vectors[0x40] = 0;
        m.scu_mask = mask;
    }

    // VDP1 erase (kit fix 2026-12-10, sat/devices.h): a buffer keeps its pixels under the next list unless the VDP1
    // erases it. A stand-in rasterizer marks pixel (VRAM byte 0 & 7) with that byte, over the kept pixels when the
    // frame says so. (Bytes with bit 7 set: the list is an end command.)
    {
        auto* vdp1 = dynamic_cast<sat::Vdp1Device*>(m.mem.device_at(0x05D00000));
        std::uint8_t& list = m.mem.vdp1_vram[0];
        const std::uint8_t kept_byte = list;
        m.vdp1_rasterize = [](sat::Vdp1Frame& f) {
            if (f.pixels.size() != 512 * 256) f.pixels.assign(512 * 256, f.erase_word);
            f.pixels[f.vram[0] & 7] = f.vram[0];
        };
        const auto field = [&](std::uint16_t fbcr, std::uint8_t next) {
            list = next;
            m.mem.w16(0x25d00002, fbcr);
            vdp1->vblank();
        };
        m.mem.w16(0x25d00000, 0);       // TVMR: VBE clear
        m.mem.w16(0x25d00004, 2);       // PTMR: draw at frame change
        m.mem.w16(0x25d00006, 0x8000);  // EWDR
        // Daytona: FBCR 3 alone changes frames and erases nothing; a list draws over the one two changes before.
        field(3, 0x81);
        field(3, 0x82);
        field(3, 0x83);
        CHECK(vdp1->drawn().kept);
        CHECK_EQ(vdp1->drawn().pixels[1], std::uint16_t(0x81));
        CHECK_EQ(vdp1->drawn().pixels[3], std::uint16_t(0x83));
        CHECK_EQ(vdp1->shown().vram[0], std::uint8_t(0x82));
        // Sega Rally: FBCR 2 erases the buffer on display (it still shows this field), FBCR 3 then changes to it.
        field(2, 0x84);
        CHECK_EQ(vdp1->shown().vram[0], std::uint8_t(0x82));
        CHECK(vdp1->state().erase_shown);
        {
            const sat::Snapshot snap = sat::save_snapshot(m);
            field(3, 0x84);
            sat::load_snapshot(m, snap);
            CHECK(vdp1->state().erase_shown);  // (snapshots carry the pending erase)
        }
        field(3, 0x84);
        CHECK(!vdp1->drawn().kept);
        CHECK_EQ(vdp1->drawn().erase_word, std::uint16_t(0x8000));
        CHECK_EQ(vdp1->drawn().pixels[2], std::uint16_t(0x8000));
        CHECK_EQ(vdp1->drawn().pixels[4], std::uint16_t(0x84));
        // FBCR 2 then 3 before the same vblank-out (Sega Rally's 60 Hz selects): both requests hold, the shown
        // buffer is erased and becomes the draw buffer.
        list = 0x85;
        m.mem.w16(0x25d00002, 2);
        m.mem.w16(0x25d00002, 3);
        vdp1->vblank();
        CHECK(!vdp1->drawn().kept);
        CHECK_EQ(vdp1->drawn().pixels[1], std::uint16_t(0x8000));
        CHECK_EQ(vdp1->drawn().pixels[5], std::uint16_t(0x85));
        // One-cycle mode (FBCR 0, the menus): from its second field on, every list starts from the erase word.
        field(0, 0x86);
        field(0, 0x87);
        CHECK(!vdp1->drawn().kept);
        CHECK_EQ(vdp1->drawn().pixels[4], std::uint16_t(0x8000));
        CHECK_EQ(vdp1->drawn().pixels[7], std::uint16_t(0x87));
        field(0, 0x81);
        CHECK(!vdp1->drawn().kept);
        CHECK_EQ(vdp1->drawn().pixels[6], std::uint16_t(0x8000));
        // TVMR.VBE with a manual change: the shown buffer is erased in the vblank, before it becomes the draw buffer.
        field(3, 0x82);  // (one-cycle mode's last erase on display)
        field(3, 0x83);
        CHECK(vdp1->drawn().kept);
        m.mem.w16(0x25d00000, 8);
        field(3, 0x84);
        CHECK(!vdp1->drawn().kept);
        CHECK_EQ(vdp1->drawn().pixels[2], std::uint16_t(0x8000));
        m.mem.w16(0x25d00000, 0);
        // The CPU's window (0x25C80000) on the draw buffer: its writes become the buffer's pixels (Daytona's scene
        // init clears both buffers so); after a change it shows the new draw buffer.
        m.mem.w16(0x25c80000 + 2 * 5, 0x1234);
        field(3, 0x85);
        CHECK_EQ(vdp1->shown().pixels[5], std::uint16_t(0x1234));
        CHECK_EQ(vdp1->shown().pixels[4], std::uint16_t(0x84));
        CHECK_EQ(m.mem.r16(0x25c80000 + 2 * 1), std::uint16_t(0x81));
        CHECK_EQ(m.mem.r16(0x25c80000 + 2 * 5), std::uint16_t(0x85));
        // A manual erase with no change after it: the shown buffer is erased from the next field on; its list stays
        // (without a rasterizer the kit's picture, the list from the erase word).
        field(2, 0x86);
        vdp1->vblank();
        CHECK(vdp1->shown().erased);
        CHECK_EQ(vdp1->shown().vram[0], std::uint8_t(0x84));
        CHECK_EQ(vdp1->shown().pixels[4], std::uint16_t(0x8000));
        m.mem.w16(0x25d00004, 0);
        m.vdp1_rasterize = nullptr;
        list = kept_byte;
    }
    return spe::test::result();
}
