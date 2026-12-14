// Native stand-in for the SMPC side of the peripheral library (docs/porting.md rule 7): the INTBACK request
// 0x0603a72c and the SMPC interrupt 0x0603990e that parses its result into the record buffer being filled.
//
// The library (0x0603950c, 0x06039808 and the record helpers, ported in code_06039.cpp / code_0603a.cpp) keeps two
// record buffers and swaps them every read: the game gets the completed one and the next INTBACK fills the other.
// Here the INTBACK completes at once, into the buffer being filled; the game sees it at the next swap, a field later,
// as on the Saturn, where the interrupt comes a few milliseconds after the request.
//
// What the interrupt leaves, for the case the game sets up at boot (mode 2: pads and the clock; format 0x10, records
// of 0x12 bytes) and two standard pads (port status 0xf1, id 0x02, two data bytes), read from 0x0603990e,
// 0x0603a01c, 0x0603aa82 and 0x0603a0b0 and checked on the oracle (local/oracle/det1, frame 3600):
//   clock (mode 2, first interrupt): 7 bytes to *0x060a4ce8: second, minute, hour, day, weekday << 4 | month,
//     year low, year high (BCD);
//   record: +0 the data bytes (buttons, active low), +2/+4/+6 0 (no axes), +8 ~previous +0 | +0 (presses since the
//     last completed record), +0xa/+0xc/+0xe previous minus current axes (0), +0x10 id & 0xf0 (0);
//   a port with no device: id 0xff and the idle record (0x0603a7b0).
// The parser's own scratch variables (0x060a4cec..0x060a4d11) are set to what it leaves in that case. A 3D pad in
// analog mode (sat::Machine::analog; oracle analog1, run_trace.ps1 -Pad3D) gives id 0x10 and its axes record
// (analog_record) and moves the output register pointer 16 on. Other modes, formats and peripherals are not
// modelled: they stop the run.
#include "game/functions.h"
#include "sat/machine.h"

namespace spe::game {

namespace {

std::uint8_t bcd(unsigned v) { return std::uint8_t((v / 10) << 4 | (v % 10)); }

// The SMPC clock. The oracle's starts at 2010-01-01 00:00:00 (a Friday) at power-on and counts NTSC fields (59.94
// per second); port field 0 is the game's entry point, about oracle frame 554 (the BIOS boot).
void clock_bytes(std::uint8_t out[7]) {
    constexpr std::uint64_t kBootFields = 554;
    const std::uint64_t seconds = (sat::machine().field + kBootFields) * 1001 / 60000;
    const unsigned s = unsigned(seconds % 60), m = unsigned(seconds / 60 % 60), h = unsigned(seconds / 3600 % 24);
    const unsigned days = unsigned(seconds / 86400);  // the oracle never runs into February
    out[0] = bcd(s);
    out[1] = bcd(m);
    out[2] = bcd(h);
    out[3] = bcd(1 + days);
    out[4] = std::uint8_t((5 + days) % 7 << 4 | 1);
    out[5] = 0x10;
    out[6] = 0x20;
}

// One standard pad's record, as 0x0603a01c / 0x0603a0b0 build it for format 0x10.
void pad_record(std::uint16_t data) {
    const int n = G<int>(0x060a4cb4);
    const uint rec = uint(n) * 0x12 + G<uint>(0x060a4cc0);
    const uint prev = uint(n) * 0x12 + G<uint>(0x060a4cbc);
    // The conversion scratch at 0x060a4cc8 (0x0603aa82 idle, then the two data bytes).
    const uint scratch = G<uint>(0x060a4cc8);
    G<byte>(scratch) = byte(data >> 8);
    G<byte>(scratch + 1) = byte(data & 0xff);
    G<byte>(scratch + 2) = 0;
    G<byte>(scratch + 3) = 0;
    G<byte>(scratch + 4) = 0;
    G<uint>(0x060a4cd0) = scratch;
    G<uint>(0x060a4cd4) = scratch + 2;
    G<byte>(0x060a4ccc) = 1;
    G<ushort>(rec) = data;
    G<ushort>(rec + 2) = 0;
    G<ushort>(rec + 4) = 0;
    G<ushort>(rec + 6) = 0;
    G<ushort>(rec + 8) = ushort(~G<ushort>(prev).get() | data);
    G<ushort>(rec + 10) = ushort(G<ushort>(prev + 2) - 0);
    G<ushort>(rec + 0xc) = ushort(G<ushort>(prev + 4) - 0);
    G<ushort>(rec + 0xe) = ushort(G<ushort>(prev + 6) - 0);
}

// A 3D pad's record in analog mode (oracle analog1 / ramp): +0 the buttons, +2/+4/+6 the stick X, stick Y and R
// trigger (the L trigger is not kept), the presses and the axes' change since the previous record as above, the id
// 0x16 & 0xf0 = 0x10 at +0x10 (0x0603ab46). The scratch bytes hold the six data bytes (only seen overwritten by
// port 2's pad, which the parser reads after it).
void analog_record(std::uint16_t data, const std::array<std::uint8_t, 4>& axes) {
    const int n = G<int>(0x060a4cb4);
    const uint rec = uint(n) * 0x12 + G<uint>(0x060a4cc0);
    const uint prev = uint(n) * 0x12 + G<uint>(0x060a4cbc);
    const uint scratch = G<uint>(0x060a4cc8);
    G<byte>(scratch) = byte(data >> 8);
    G<byte>(scratch + 1) = byte(data & 0xff);
    for (uint i = 0; i < 4; ++i) G<byte>(scratch + 2 + i) = byte(axes[i]);
    G<uint>(0x060a4cd0) = scratch;
    G<uint>(0x060a4cd4) = scratch + 2;
    G<byte>(0x060a4ccc) = 1;
    G<ushort>(rec) = data;
    G<ushort>(rec + 2) = axes[0];
    G<ushort>(rec + 4) = axes[1];
    G<ushort>(rec + 6) = axes[2];
    G<ushort>(rec + 8) = ushort(~G<ushort>(prev).get() | data);
    G<ushort>(rec + 10) = ushort(G<ushort>(prev + 2) - axes[0]);
    G<ushort>(rec + 0xc) = ushort(G<ushort>(prev + 4) - axes[1]);
    G<ushort>(rec + 0xe) = ushort(G<ushort>(prev + 6) - axes[2]);
}

// The 3D pad's digital R / L from its triggers (Mednafen's 3D pad, measured: set at 0x8e, cleared at 0x55).
std::uint16_t trigger_bits(sat::Machine::AnalogPad& a) {
    for (const auto [axis, bit] : {std::pair{2, 0x80}, std::pair{3, 0x08}}) {
        if (a.axes[std::size_t(axis)] >= 0x8e) a.trigger_bits = std::uint16_t(a.trigger_bits | bit);
        else if (a.axes[std::size_t(axis)] <= 0x55) a.trigger_bits = std::uint16_t(a.trigger_bits & ~bit);
    }
    return a.trigger_bits;
}

// The INTBACK result, parsed: what 0x0603990e leaves after its last interrupt for this INTBACK.
void complete_intback() {
    const byte mode = G<byte>(0x060a4caa);
    if (mode != 1 && mode != 2) unported(0x0603990e);
    if (G<byte>(0x060a4caf) != 0x10) unported(0x0603990e);
    sat::Machine& m = sat::machine();
    if (mode == 2 && G<byte>(0x060a4cd8) == 0) {
        std::uint8_t clock[7];
        clock_bytes(clock);
        const uint dst = G<uint>(0x060a4ce8);
        for (uint i = 0; i < 7; ++i) G<byte>(dst + i) = byte(clock[i]);
        G<byte>(0x060a4cd8) = 1;
        G<byte>(0x060a4ca9) = byte(~G<byte>(0x060a4ca9));  // continue: the peripheral data comes next
    }
    uint oreg = 0x20100021;
    const int ports = int(G<ushort>(0x060a4cac).get());
    for (int port = 0; port < 2 && G<int>(0x060a4cb4) < ports; ++port) {
        if (m.pad_connected[port] && m.analog[std::size_t(port)].on) {
            sat::Machine::AnalogPad& a = m.analog[std::size_t(port)];
            f_0603ab46(0x10);
            G<byte>(0x060a4cfc) = 0;
            const std::uint16_t buttons = std::uint16_t((m.pad[std::size_t(port)] & ~0x0088u) | trigger_bits(a));
            analog_record(std::uint16_t(~buttons | 0x0007), a.axes);
            oreg += 16;  // port status, id, six data bytes
        } else if (m.pad_connected[port]) {
            f_0603ab46(0x00);
            G<byte>(0x060a4cfc) = 0;
            // Buttons active low; the low three bits of the second byte are always set (Stratos, oracle).
            pad_record(std::uint16_t(~m.pad[port] | 0x0007));
            oreg += 8;  // port status, id, two data bytes
        } else {
            f_0603ab46(0xff);
            f_0603a7b0();
            oreg += 2;
        }
        G<int>(0x060a4cb4) = G<int>(0x060a4cb4) + 1;
    }
    // The parser's state after the last record, as the oracle shows it (det1 3600, sync966 966): one pass of its
    // outer loop, one port entry left in its count, the data-size and next-byte flags cleared.
    G<uint>(0x060a4cec) = oreg;
    G<int>(0x060a4cf0) = 1;
    G<byte>(0x060a4cf4) = 1;
    G<int>(0x060a4cf8) = 1;
    G<uint>(0x060a4d04) = 0;
    G<byte>(0x060a4d0c) = 0;
    G<byte>(0x20100001) = byte((G<byte>(0x060a4ca9) & 0x80) | 0x40);  // break: INTBACK done
}

}  // namespace

// 0x0603a72c: issues INTBACK with the library's parameters (0x06063602..04) unless the SMPC is busy (returns 1);
// returns 0. Completes it at once (see the top of the file).
uint f_0603a72c() {
    if ((G<byte>(0x20100063) & 1) == 1) return 1;
    G<byte>(0x20100063) = 1;
    G<byte>(0x20100001) = G<byte>(0x06063602);
    G<byte>(0x20100003) = G<byte>(0x06063603);
    G<byte>(0x20100005) = G<byte>(0x06063604);
    G<byte>(0x2010001f) = 0x10;
    if (G<byte>(0x060a4caa) != 0) complete_intback();
    else unported(0x0603990e);  // mode 0 (status only) is not used by the game
    return 0;
}

}  // namespace spe::game
