// 0x0603A000-0x0603AFFF (SDK library range: the peripheral library's record helpers; GFS from 0x0603ac1c is native,
// lib_gfs.cpp).
#include "game/functions.h"

namespace spe::game {

namespace {
// Record `n` of the buffer being filled, for the record size of the format.
uint record(uint size) { return uint(G<int>(0x060a4cb4)) * size + G<uint>(0x060a4cc0); }
}  // namespace

// 0x0603a6c0: resets the INTBACK parser's state before a new INTBACK.
void f_0603a6c0() {
    G<byte>(0x060a4d0c) = 1;
    G<byte>(0x060a4d0d) = 0;
    G<byte>(0x060a4d0e) = 0;
    G<byte>(0x060a4d0f) = 0;
    G<byte>(0x060a4d10) = 0;
    G<byte>(0x060a4d11) = 0;
    G<byte>(0x060a4cd8) = 0;
    G<int>(0x060a4cb4) = 0;
    G<int>(0x060a4cf0) = 0;
    G<int>(0x060a4cf8) = 0;
    G<byte>(0x060a4ca9) = 0;
}

// 0x0603a766: marks the records from the current one to the last port as "no device" (id 0xff, idle data).
void f_0603a766() {
    for (; G<int>(0x060a4cb4) < int(G<ushort>(0x060a4cac).get()); G<int>(0x060a4cb4) = G<int>(0x060a4cb4) + 1) {
        f_0603ab46(0xff);
        f_0603a7b0();
    }
}

// 0x0603a7b0: the current record's idle data for the format (buttons 0xffff, active low; axes 0). Returns what the
// SH-2 leaves in r0; no caller uses it.
uint f_0603a7b0() {
    const byte format = G<byte>(0x060a4caf);
    switch (format) {
    case 0x00:
        G<ushort>(record(6)) = 0xffff;
        break;
    case 0x10: {
        const uint r = record(0x12);
        G<ushort>(r) = 0xffff;
        G<ushort>(r + 2) = 0;
        G<ushort>(r + 4) = 0;
        G<ushort>(r + 6) = 0;
        G<ushort>(r + 8) = 0xffff;
        G<ushort>(r + 10) = 0;
        G<ushort>(r + 0xc) = 0;
        G<ushort>(r + 0xe) = 0;
        return 0;
    }
    case 0x20: {
        const uint r = record(0x12);
        G<ushort>(r + 2) = 0xffff;
        G<ushort>(r + 4) = 0;
        G<ushort>(r + 6) = 0;
        G<ushort>(r) = 0xffff;
        G<ushort>(r + 10) = 0xffff;
        G<ushort>(r + 0xc) = 0;
        G<ushort>(r + 0xe) = 0;
        G<ushort>(r + 8) = 0xffff;
        return 0xffff;
    }
    case 0x30: {
        const uint r = record(10);
        G<ushort>(r) = 0xffff;
        G<byte>(r + 2) = 0xff;
        G<byte>(r + 3) = 0xff;
        G<ushort>(r + 4) = 0xffff;
        G<byte>(r + 6) = 0xff;
        G<byte>(r + 7) = 0xff;
        return 0xff;
    }
    case 0xe1: {
        const uint r = record(3);
        G<byte>(r) = 0xff;
        G<byte>(r + 1) = 0xff;
        return 0xff;
    }
    case 0xe2:
        G<ushort>(record(6)) = 0xffff;
        break;
    case 0xff: {
        const uint size = G<byte>(0x060a4cae);
        const uint r = record(size + 1);
        for (uint i = 0; i < size; ++i) G<byte>(r + i + 1) = 0xff;
        return 0xff;
    }
    default:
        return format;
    }
    // Formats 0x00 and 0xe2: both words idle.
    G<ushort>(record(6) + 2) = 0xffff;
    return 0xffff;
}

// 0x0603ab46: stores the current record's device id (where the format keeps it).
void f_0603ab46(byte id) {
    const byte format = G<byte>(0x060a4caf);
    switch (format) {
    case 0x10:
    case 0x20:
        G<byte>(record(0x12) + 0x10) = id;
        return;
    case 0x30:
        G<byte>(record(10) + 8) = id;
        return;
    case 0xe1:
        G<byte>(record(3) + 2) = id;
        return;
    case 0xff:
        G<byte>(record(G<byte>(0x060a4cae) + 1u)) = id;
        return;
    case 0x00:
    case 0xe2:
        G<byte>(record(6) + 4) = id;
        return;
    default:
        return;
    }
}

}  // namespace spe::game
