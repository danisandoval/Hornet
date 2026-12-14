// 0x0601f000-0x0601ffff: the save memory check's driver and its messages.
#include "game/functions.h"
#include "game/rate.h"

namespace spe::game {

// 0x0601f40c: writes the save to the device chosen for the current kind (if there is one): the game's tables are
// packed (0x0601efc4) and written (0x0601e810); a failed write gives result 0xc.
void f_0601f40c() {
    const std::uint32_t kind = G<byte>(0x060877d8);
    if (G<byte>(0x060877dd + kind) == 0) return;
    f_0601efc4();
    if (f_0601e810(G<byte>(0x060877d9 + kind), int(0x0604a57c + kind * 12), G<uint>(0x0605e098)) != 0) {
        G<byte>(0x0605e05c) = 0xc;
        f_0601f8bc();
    }
}

// 0x0601f4b4: the clock as the date record SetDate takes, at `out` (6 bytes), from the SMPC time the pointer at
// 0x060a4c98 names (BCD bytes 1..6): [0] the year since 1980 (bytes 5, 6), [1] and [5] the low and high digit of
// byte 4, [2..4] bytes 3, 2 and 1 as numbers.
void f_0601f4b4(Ptr<char> out) {
    const std::uint32_t t = G<uint>(0x060a4c98);
    G<uint>(0x060877e4) = t;
    auto b = [&](std::uint32_t i) -> std::uint32_t { return G<byte>(t + i); };
    auto bcd = [](std::uint32_t v) { return (v >> 4) * 10 + (v & 0xf); };
    out[0] = char(bcd(b(5)) + (b(6) >> 4) * 1000 + (b(6) & 0xf) * 100 - 1980);
    out[1] = char(b(4) & 0xf);
    out[5] = char(b(4) >> 4);
    out[2] = char(bcd(b(3)));
    out[3] = char(bcd(b(2)));
    out[4] = char(bcd(b(1)));
}

// 0x0601f784: the ghost (save kind course + 1) for a race with 0x06078635 set: the kind selected (0x0601f87a), the
// library opened (0x0601e2b4) and the save looked for (0x0601eaa0); with none found, and unless 0x0605e0a1 is set for
// this course (0x0605e0a0), the course's default ghost (0x1900, 0x2328 or 0x2710 bytes from 0x002f8000) is copied to
// 0x0607ed90. The buffer's bytes from the kind's end (0x0604a5c0[kind]) up to 0x2710 are filled with the pairs
// 0x40, 0x80, and 0x0605e0a1 is cleared.
void f_0601f784() {
    if (G<byte>(0x06078635).get() == 0) return;
    f_0601f87a(char(G<uint>(0x0607ead8).get() + 1));
    f_0601e2b4();
    if ((f_0601eaa0() & 0xff) == 0 &&
        (G<byte>(0x0605e0a1).get() == 0 || G<byte>(0x0605e0a0).get() != G<uint>(0x0607ead8).get())) {
        const std::uint32_t course = G<uint>(0x0607ead8);
        if (course == 0) f_06027630(0x0607ed90, 0x002f8000, 0x1900);
        else if (course == 1) f_06027630(0x0607ed90, 0x002f8000, 0x2328);
        else if (course == 2) f_06027630(0x0607ed90, 0x002f8000, 0x2710);
    }
    for (std::uint32_t i = G<uint>(0x0604a5c0 + std::uint32_t(G<byte>(0x060877d8).get()) * 4); i < 0x2710; i += 2) {
        G<byte>(0x0607ed90 + i) = 0x40;
        G<byte>(0x0607ed90 + i + 1) = 0x80;
    }
    G<byte>(0x0605e0a1) = 0;
}

// 0x0601f5e0: saves after a race: the save buffer read (kind 0: 0x0601e2b4, 0x0601eb70, 0x0601f40c); with 0x06078635
// set and a race time 0x060786a4 better (unsigned) than the stored one (bytes 0x0607ed94-97, copied to 0x060877f0;
// 0 counts as none) the ghost save is written: 0x0605e0a1 = 1, 0x0605e0a0 = the course, the time into 0x0607ed94-97,
// the unused ghost bytes from 0x0607ed88 to 0x2710 filled with 0x40, 0x80 pairs, kind course + 1, the name (the
// pointer 0x06086000, else 0x06085ffc, else "DAY") into 0x0605e06c + 11 * kind + 7..9, the buffer built (0x0601e2b4)
// and written (0x0601eb1c). Returns r0 (0 or the stored time when nothing is written).
uint f_0601f5e0() {
    f_0601f87a(0);
    f_0601e2b4();
    f_0601eb70();
    f_0601f40c();
    if (G<byte>(0x06078635).get() == 0) return 0;
    for (std::uint32_t i = 0; i < 4; ++i) G<byte>(0x060877f0 + i) = G<byte>(0x0607ed94 + i).get();
    const std::uint32_t stored = G<uint>(0x060877f0);
    if (G<uint>(0x060786a4).get() >= stored && stored != 0) return stored;
    G<byte>(0x0605e0a1) = 1;
    G<byte>(0x0605e0a0) = byte(G<uint>(0x0607ead8).get());
    for (std::uint32_t i = 0; i < 4; ++i) G<byte>(0x0607ed94 + i) = G<byte>(0x060786a4 + i).get();
    for (std::uint32_t i = G<uint>(0x0607ed88); i < 0x2710; i += 2) {
        G<byte>(0x0607ed90 + i) = 0x40;
        G<byte>(0x0607ed90 + i + 1) = 0x80;
    }
    f_0601f87a(char((G<uint>(0x0607ead8).get() + 1) & 0xff));
    std::uint32_t name = 0;
    if (G<uint>(0x06085ffc).get() != 0) name = G<uint>(0x06085ffc);
    if (G<uint>(0x06086000).get() != 0) name = G<uint>(0x06086000);
    const auto slot = [](std::uint32_t n) {
        const std::int32_t row = std::int8_t(std::int8_t(G<byte>(0x060877d8).get()) * 11);
        return 0x0605e06c + std::uint32_t(row) + n;
    };
    if (name == 0) {
        G<byte>(slot(7)) = 'D';
        G<byte>(slot(8)) = 'A';
        G<byte>(slot(9)) = 'Y';
    } else {
        G<byte>(slot(7)) = G<byte>(name).get();
        G<byte>(slot(8)) = G<byte>(name + 1).get();
        G<byte>(slot(9)) = G<byte>(name + 2).get();
    }
    f_0601e2b4();
    f_0601eb1c();
    return 0;
}

// 0x0601f87a: selects the save kind (0 or 1): the kind byte, the buffer pointer (0x060a0fa8 for 0, 0x0607ed90 for
// 1) and the kind-1 flag.
void f_0601f87a(char kind) {
    G<byte>(0x060877d8) = std::uint8_t(kind);
    if (std::uint8_t(kind) == 0) {
        G<uint>(0x0605e098) = 0x060a0fa8;
        G<byte>(0x06087080) = 0;
    } else {
        G<uint>(0x0605e098) = 0x0607ed90;
        G<byte>(0x06087080) = 1;
    }
}

// 0x0601f8bc: does nothing (a hook the failure results pass through).
void f_0601f8bc() {}

// 0x0601f8c0: scene 0x1e's save: the result 0x0605e05c cleared, the save (0x0601f5e0); on success 1, on a failure the
// message screen (display off, 0x0601f9cc, display on) and 0.
undefined4 f_0601f8c0() {
    G<byte>(0x0605e05c) = 0;
    f_0601f5e0();
    if (G<byte>(0x0605e05c).get() == 0) return 1;
    f_060149e0();
    f_0601f9cc();
    f_060149cc();
    return 0;
}

// 0x0601f900: scene 0x1f, the save failure's message: at start (0x800 of the pad word 0x06063d9a) the VDP2 word
// 0x25e7fffe = 0x4210 (0x06036e90, one word from the stack) and 1; otherwise a message frame (0x0601fd20) and 0.
undefined4 f_0601f900() {
    if ((G<ushort>(0x06063d9a).get() & 0x800) != 0) {
        SatStack frame;
        const Ptr<ushort> w = frame.alloc<ushort>(2);
        G<ushort>(w.addr) = 0x4210;
        f_06036e90(0x25e7fffe, 1, w.addr);
        return 1;
    }
    f_0601fd20();
    return 0;
}

// 0x0601f9cc: the save failure's message screen on screen 12 (cleared, 0x0602853e / 0x06028560) for the result
// 0x0605e05c (4 no room, 8 unreadable, 0xc not written). With 0x06078644 = 1 the pictured messages (0x0600511e,
// colours 0x0604894c, the records 0x06063a10 at 0, 0x06063a18 at 0x380, 0x06063a20 at 0x400); otherwise the text
// lines (colours 0x0605cd9c; strings by the pointers 0x0605e0a4.., font record 0x90) with the frame pieces 0x06063ce8
// and the record 0x06063ce0. Then the colour offsets of five screens 0, screen 0x20's 7, and the back colour word
// 0x25e7fffe = 0x7c00 (0x06036e90, one word from the stack).
void f_0601f9cc() {
    SatStack frame;
    const Ptr<ushort> back = frame.alloc<ushort>(2);
    G<ushort>(back.addr) = 0x7c00;
    f_0602853e(0xc);
    f_06028560();
    const std::uint32_t result = G<byte>(0x0605e05c);
    const auto record = [](std::uint32_t rec, int at) {
        f_06028400(0xc, P<short>(G<uint>(rec).get()), at, int(G<uint>(rec + 4).get()));
    };
    const auto line = [](int at, std::uint32_t ptr) { f_060284ae(0xc, at, 0x90, Ptr<char>(G<uint>(ptr).get())); };
    if (G<uint>(0x06078644).get() == 1) {
        f_0600511e(0x25e72194, 0x17700, 0, 8);
        f_0602761e(0x25f00600, 0x0604894c, 0x20);
        if (result == 4) record(0x06063a10, 0);
        else if (result == 8) record(0x06063a18, 0x380);
        else if (result == 0xc) record(0x06063a20, 0x400);
    } else {
        f_0602761e(0x25f00600, 0x0605cd9c, 0x20);
        if (result == 4) {
            line(0x80, 0x0605e0a4);
            record(0x06063ce8, 0x98);
            line(0x180, 0x0605e0a8);
            line(0x280, 0x0605e0ac);
            record(0x06063ce0, 0x296);
            line(0x400, 0x0605e0b0);
            line(0x500, 0x0605e0b4);
            record(0x06063ce0, 0x536);
            line(0x600, 0x0605e0b8);
            line(0x700, 0x0605e0bc);
            record(0x06063ce0, 0x730);
            line(0x800, 0x0605e0c0);
            line(0x900, 0x0605e0c4);
            line(0xa00, 0x0605e0c8);
            line(0xb00, 0x0605e0cc);
            record(0x06063ce0, 0xb0e);
            line(0xc80, 0x0605e0e4);
            record(0x06063ce0, 0xcd2);
        } else if (result == 8) {
            line(0x380, 0x0605e0d0);
            record(0x06063ce8, 0x398);
            line(0x500, 0x0605e0d4);
            record(0x06063ce0, 0x51e);
            line(0x680, 0x0605e0d8);
            record(0x06063ce0, 0x6b2);
            line(0x880, 0x0605e0e4);
            record(0x06063ce0, 0x8d2);
        } else if (result == 0xc) {
            line(0x480, 0x0605e0dc);
            record(0x06063ce8, 0x498);
            line(0x600, 0x0605e0e0);
            record(0x06063ce0, 0x620);
            line(0x800, 0x0605e0e4);
            record(0x06063ce0, 0x852);
        }
    }
    f_06038bd4(0x100, 0);
    f_06038bd4(4, 0);
    f_06038bd4(8, 0);
    f_06038bd4(0x10, 0);
    f_06038bd4(0x20, 7);
    f_06038bd4(1, 0);
    f_06036e90(0x25e7fffe, 1, back.addr);
    f_06038bd4(0x20, 7);
}

// 0x0601f936: the save memory check at boot. Result 0 is silent; for a failure (0x0605e05c: 4 no room, 8 unreadable,
// 0xc not written) the message screen (0x0601f9cc) is shown until the start button (0x800 of the pad word at
// 0x06063d9a) is pressed.
void f_0601f936() {
    G<byte>(0x0605e05c) = 0;
    f_0601f87a(0);
    f_0601e958();
    if (G<byte>(0x0605e05c) == 0) return;
    G<uint>(0x0605b6d8) |= 0x80000000;
    f_06026ce0();
    f_06026ce0();
    f_0601f9cc();
    G<uint>(0x0605b6d8) |= 0x40000000;
    do {
        f_0601fd20();
    } while ((G<ushort>(0x06063d9a) & 0x800) == 0);
    f_0601fd20();
    G<uint>(0x0605b6d8) |= 0x80000000;
}

// 0x0601fd20: one frame of the message screen's wait: flag 4 in 0x0605b6d8, the frame wait, and the pad / input
// words cleared.
void f_0601fd20() {
    G<uint>(0x0605b6d8) |= 4;
    f_06026ce0();
    G<uint>(0x060620d0) = 0;
    G<uint>(0x0605a000) = 0;
    G<uint>(0x0605a004) = 0;
    G<uint>(0x0605a008) = 0;
    G<uint>(0x06059f44) = 0;
}

// 0x0601fd74: runs the per-state routine of the race: the 4-entry table at 0x0605f498 (copied to the stack by 0x06035168
// first; read in place here) indexed by the state halfword 0x06087804.
void f_0601fd74() {
    call(G<uint>(0x0605f498 + std::uint32_t(G<ushort>(0x06087804).get()) * 4));
}

// 0x0601fd9c: state 0 of the race routine: picks the course's start-grid record (0x060877f8 from the table at 0x0605f62c
// when bit 0x800000 of 0x0607ebc4 is set, else 0x0605f5ec, by course 0x0607ead8; 0x060877f4 = its first word), sets
// the objects up (0x0601fe20) and, when the scene word 0x0605ad10 is 0x16 or 0x17, ends with 0x060200a4.
void f_0601fd9c() {
    const std::uint32_t course = G<uint>(0x0607ead8);
    const std::uint32_t table = (G<uint>(0x0607ebc4).get() & 0x800000) != 0 ? 0x0605f62c : 0x0605f5ec;
    G<uint>(0x060877f8) = G<uint>(table + course * 4).get();
    G<uint>(0x060877f4) = G<uint>(G<uint>(0x060877f8)).get();
    f_0601fe20();
    const std::uint32_t scene = G<uint>(0x0605ad10);
    if (scene == 0x16 || scene == 0x17) f_060200a4();
}

// 0x0601fe20: sets up the race objects from the grid record at 0x060877f4 (words: count, 0x060877fc value, the argument
// of 0x060054ea, and the list of 8-byte slot records): 0x0607ea98 = count - 1, 0x06087800/02 cleared, every object
// 0 .. count-1 (0x0607e940 pointing at it) set up by 0x0601fec0 from its record, the rank lists (0x0600d280), and the
// state 0x06087804 = 2.
void f_0601fe20() {
    const std::uint32_t record = G<uint>(0x060877f4);
    G<uint>(0x060877fc) = G<uint>(record + 4).get();
    G<uint>(0x0607ea98) = G<uint>(record).get() - 1;
    f_060054ea(G<uint>(record + 8).get());
    std::uint32_t slot = G<uint>(record + 12);
    G<ushort>(0x06087800) = 0;
    G<ushort>(0x06087802) = 0;
    for (std::uint32_t i = 0; i <= G<uint>(0x0607ea98).get(); ++i) {
        G<uint>(0x0607e940) = 0x06078900 + i * 0x268;
        f_0601fec0(slot);
        slot += 8;
    }
    f_0600d280();
    G<ushort>(0x06087804) = 2;
}

// 0x0601fec0: sets up the current object (0x0607e940) from a slot record at `rec` (halfwords: lap-position a, y b,
// steering c): +0x1ec, +0x1f0, +0x1e8, +0x1e4 = a/2; +8 = b, +0xc and +0x194 = b-scaled by 0x35a; +0x1fc, +0x1f8 = c;
// the course-line position at 0x06078680 for a (0x0600cb90) copied to +0x10..+0x24 and the copies +0x28, +0x30,
// +0x1b0, +0x1a4..+0x1ac; then +0x1ec is advanced by one (wrapped by 0x0607ea9c) and copied to +0x1e4.
void f_0601fec0(uint rec) {
    const std::uint32_t obj = G<uint>(0x0607e940);
    const std::uint32_t a = G<ushort>(rec).get() >> 1;
    G<uint>(obj + 0x1ec) = a;
    G<uint>(obj + 0x1f0) = a;
    G<uint>(obj + 0x1e8) = a;
    G<uint>(obj + 0x1e4) = a;
    const std::uint32_t b = G<ushort>(rec + 2).get();
    G<uint>(obj + 8) = b;
    const uint scaled = f_06027552(0x35a, int(b << 16));
    G<uint>(obj + 0xc) = scaled;
    G<uint>(obj + 0x194) = scaled;
    const std::uint32_t c = G<ushort>(rec + 4).get();
    G<uint>(obj + 0x1fc) = c;
    G<uint>(obj + 0x1f8) = c;
    f_0600cb90(Ptr<int>(0x06078680), G<ushort>(rec).get());
    G<uint>(obj + 0x10) = G<uint>(0x06078680).get();
    G<uint>(obj + 0x14) = G<uint>(0x06078684).get();
    G<uint>(obj + 0x18) = G<uint>(0x06078688).get();
    G<int>(obj + 0x1c) = G<short>(0x0607868c).get();
    G<int>(obj + 0x20) = G<short>(0x0607868e).get();
    G<int>(obj + 0x24) = G<short>(0x06078690).get();
    G<uint>(obj + 0x30) = G<uint>(obj + 0x20).get();
    G<uint>(obj + 0x28) = G<uint>(obj + 0x20).get();
    G<uint>(obj + 0x1b0) = G<uint>(obj + 0x20).get();
    G<uint>(obj + 0x1a4) = G<uint>(obj + 0x1c).get();
    G<uint>(obj + 0x1a8) = G<uint>(obj + 0x20).get();
    G<uint>(obj + 0x1ac) = G<uint>(obj + 0x24).get();
    G<int>(obj + 0x1ec) = G<int>(obj + 0x1ec).get() + 1;
    if (G<int>(obj + 0x1ec).get() > G<int>(0x0607ea9c).get())
        G<int>(obj + 0x1ec) = G<int>(obj + 0x1ec).get() - G<int>(0x0607ea9c).get();
    G<uint>(obj + 0x1e4) = G<uint>(obj + 0x1ec).get();
}

// 0x0601ffa8: state 2 of the race routine, the demo's scripted inputs: from the 8-byte event at *0x060877fc + 8 *
// the word 0x06087800, while the event's frame word (+0) is below the frame counter word 0x06087802 (unsigned): an
// event with a non-negative object word (+2) sets that object's (0x06078900 + 0x268 * it) +0x194 to 0x35a x (+4 << 16)
// (16.16), +0x1f8 to the word +6 and +0x204 to 0x200, and the next event follows; a negative one ends the script
// (0x060877f4 = the longword at 0x060877f8 + 4 * the word +4, state 0x06087804 = 1). Then 0x060201b8 in scene 0x17,
// and the frame counter counts.
void f_0601ffa8() {
    std::uint32_t ev = G<uint>(0x060877fc).get() + std::uint32_t(G<ushort>(0x06087800).get()) * 8;
    while (G<ushort>(0x06087802).get() > G<ushort>(ev).get()) {
        const std::int16_t who = G<short>(ev + 2).get();
        if (who < 0) {
            G<uint>(0x060877f4) = G<uint>(G<uint>(0x060877f8).get() + std::uint32_t(G<ushort>(ev + 4).get()) * 4).get();
            G<ushort>(0x06087804) = 1;
            break;
        }
        const std::uint32_t obj = 0x06078900 + std::uint32_t(std::int32_t(who) * 0x268);
        G<uint>(obj + 0x194) = f_06027552(0x35a, int(std::uint32_t(G<ushort>(ev + 4).get()) << 16));
        G<uint>(obj + 0x1f8) = G<ushort>(ev + 6).get();
        G<uint>(obj + 0x204) = 0x200;
        G<ushort>(0x06087800) = ushort(G<ushort>(0x06087800).get() + 1);
        ev += 8;
    }
    if (G<uint>(0x0605ad10).get() == 0x17) f_060201b8();
    if (rate::full()) G<ushort>(0x06087802) = ushort(G<ushort>(0x06087802).get() + 1);  // (ticks at 60, D0007)
}

// 0x06020090 (no Ghidra function; the 4th entry of the table 0x0605f498): state 3 of the race routine, only
// 0x060201b8 (a tail branch) while the scene word 0x0605ad10 is 0x17.
void f_06020090() {
    if (G<uint>(0x0605ad10).get() == 0x17) f_060201b8();
}

}  // namespace spe::game
