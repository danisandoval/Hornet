// 0x0601e000-0x0601efff: the save memory check at boot (the backup library, BUP, through the BIOS vector table at
// 0x06000354) and the packing of the game's settings and records into the save buffer.
#include "game/functions.h"

namespace spe::game {

namespace {

constexpr std::uint32_t kRecords = 0x06087094;  // per present device: the BUP stat (0x18 bytes), +0x1c device number,
                                                // +0x1e 1 when the free space holds a save, +0x1f formatted flag
constexpr std::uint32_t kRecordSize = 0x20;
constexpr std::uint32_t kSaveSize = 0x0604a5c0;  // the save size, a word per save kind (0x060877d8)
constexpr std::uint32_t kSaveName = 0x0604a57c;  // the save names, 12 bytes per kind
constexpr std::uint32_t kKind = 0x060877d8;
constexpr std::uint32_t kBuffer = 0x0605e098;  // pointer to the save buffer

// The SMPC command sequence the game repeats inline (RESDISA 0x1a before a backup access, RESENAB 0x19 after).
void smpc_command(std::uint8_t command) {
    while ((G<byte>(0x20100063).get() & 1) == 1) {
    }
    G<byte>(0x20100063) = 1;
    G<byte>(0x2010001f) = command;
    while ((G<byte>(0x20100063).get() & 1) != 0) {
    }
}

// The BUP function at `offset` of the library's vector table.
std::uint32_t bup(std::uint32_t offset) { return G<uint>(G<uint>(0x06000354) + offset); }

std::uint32_t record(std::uint32_t index) { return kRecords + index * kRecordSize; }

// Copies the game's tables to the save buffer (to_buffer) or back, in the order the buffer holds them after its
// 16-byte header: the nine record tables the pointer list at 0x0605dd6c names (20 records of 12 bytes each), six
// 8-byte blocks the list at 0x0605de24 names, the two 32-byte tables at 0x0605ddb4 and 0x0605ddd4, three 12-byte
// blocks at 0x0605de40, then the settings (the game's words and bytes, listed below).
void transfer(bool to_buffer) {
    std::uint32_t pos = G<uint>(kBuffer) + 0x10;
    auto copy = [&](std::uint32_t game, std::uint32_t count) {
        for (std::uint32_t i = 0; i < count; ++i) {
            if (to_buffer) G<byte>(pos + i) = G<byte>(game + i).get();
            else G<byte>(game + i) = G<byte>(pos + i).get();
        }
        pos += count;
    };
    for (std::uint32_t a = 0x0605dd6c; a < 0x0605ddb4; a += 8) copy(G<uint>(a), 0xf0);
    for (std::uint32_t a = 0x0605de24; a < 0x0605de3c; a += 4) copy(G<uint>(a), 8);
    copy(0x0605ddb4, 0x40);
    copy(0x0605de40, 0x24);
    static const struct {
        std::uint32_t address, count;
    } settings[] = {
        {0x0605ad00, 4}, {0x0605ad04, 4}, {0x0605ad0c, 4}, {0x0605ab16, 2}, {0x0605d240, 2}, {0x06060d44, 4},
        {0x06060d40, 4}, {0x06060d48, 8}, {0x06060d54, 4}, {0x06060d58, 4}, {0x06060d50, 4}, {0x06060d60, 4},
        {0x06060d5c, 4}, {0x06060d64, 8}, {0x06060d70, 8}, {0x06060d6c, 4},
    };
    for (const auto& s : settings) copy(s.address, s.count);
}

}  // namespace

// 0x0601e0de: nothing (an rts).
void f_0601e0de() {}

// 0x0601e100: the race screen's time panel (screen 8): without 0x0607eae0, the colours 0x0604892c (0x20 bytes to
// colour RAM 0x100), the record 0x06063760 at 0x344 and 0x060639c0 at 0x6c6 (bank 0x8000). With it, the colours
// 0x0605dfcc, the record 0x06063848 (0x06078644 = 1) or 0x06063850 at 0xc4 (bank 0x8000), the records 0x060639c8,
// 0x060639d0, 0x060639e0 at 0x3c2, 0x4c2, 0x5c2 (bank 0x9000), the best times (0x0601ab8c) as glyph maps
// (0x0601e26c into 0x0605dff4) at 0x444 and 0x544 and an empty one at 0x644 (bank 0x9000 of the record 0x060639f8).
// Last 0x06087068 (byte) and 0x0605dff0 (long) are cleared.
void f_0601e100() {
    std::uint32_t map, word;
    int offset;
    if (G<uint>(0x0607eae0).get() == 0) {
        f_0602761e(0x25f00100, 0x0604892c, 0x20);
        f_06028400(8, Ptr<short>(G<uint>(0x06063760)), 0x344, int(G<uint>(0x06063764).get()) + 0x8000);
        map = G<uint>(0x060639c0);
        word = G<uint>(0x060639c4).get() + 0x8000;
        offset = 0x6c6;
    } else {
        f_0602761e(0x25f00100, 0x0605dfcc, 0x20);
        const std::uint32_t rec = 0x06063750 + (G<uint>(0x06078644).get() == 1 ? 0xf8u : 0x100u);
        f_06028400(8, Ptr<short>(G<uint>(rec)), 0xc4, int(G<uint>(rec + 4).get()) + 0x8000);
        f_06028400(8, Ptr<short>(G<uint>(0x060639c8)), 0x3c2, int(G<uint>(0x060639cc).get()) + 0x9000);
        f_06028400(8, Ptr<short>(G<uint>(0x060639d0)), 0x4c2, int(G<uint>(0x060639d4).get()) + 0x9000);
        f_06028400(8, Ptr<short>(G<uint>(0x060639e0)), 0x5c2, int(G<uint>(0x060639e4).get()) + 0x9000);
        f_0601ab8c();
        f_0601e26c(G<uint>(0x06086008));
        f_06028400(8, Ptr<short>(0x0605dff4), 0x444, int(G<uint>(0x060639fc).get()) + 0x9000);
        f_0601e26c(G<uint>(0x06086004));
        f_06028400(8, Ptr<short>(0x0605dff4), 0x544, int(G<uint>(0x060639fc).get()) + 0x9000);
        f_0601e26c(0);
        map = 0x0605dff4;
        word = G<uint>(0x060639fc).get() + 0x9000;
        offset = 0x644;
    }
    f_06028400(8, Ptr<short>(map), offset, int(word));
    G<byte>(0x06087068) = 0;
    G<uint>(0x0605dff0) = 0;
}

// 0x0601e26c: a time as a glyph map: the glyph string of `time` (0x06005dd4, pointer kept in 0x06087064) widened to
// eight halfwords at 0x0605dff8 (the map 0x0605dff4's cells).
void f_0601e26c(uint time) {
    G<uint>(0x06087064) = f_06005dd4(time).addr;
    for (std::uint32_t i = 0; i < 8; ++i)
        G<ushort>(0x0605dff8 + i * 2) = G<byte>(G<uint>(0x06087064).get() + i).get();
}

// 0x0601e2b4: opens the backup library: clears the save buffer (device 0 only), starts the library with the game's
// two work areas and the device table at 0x06087086 (reset disabled meanwhile), then lists the devices.
void f_0601e2b4() {
    if (G<byte>(0x06087080) == 0) {
        const std::uint32_t size = G<uint>(kSaveSize + G<byte>(kKind) * 4);
        for (std::uint32_t i = 0; i < size; ++i) G<byte>(G<uint>(0x0605e068) + i) = 0;
    }
    smpc_command(0x1a);
    call(G<uint>(0x06000358), G<uint>(0x0605e060), G<uint>(0x0605e064), 0x06087086);
    f_0601e37c();
    smpc_command(0x19);
}

// 0x0601e37c: builds the record list at 0x06087094 for the devices the library reports (a halfword of 0x06087086 +
// 4 * device is non-zero): the device number, its stat, a format of a device that is not formatted, and whether its
// free space holds a save. The count of records goes to 0x06087084.
void f_0601e37c() {
    std::uint32_t count = 0;
    for (std::uint32_t device = 0; device <= 2; ++device) {
        if (G<ushort>(0x06087086 + device * 4) == 0) continue;
        const std::uint32_t rec = record(count);
        G<ushort>(rec + 0x1c) = device;
        const std::uint32_t status = f_0601e488(ushort(count));
        if (status == 1) continue;  // no such device: the record is reused
        if (status == 2) G<byte>(rec + 0x1f) = f_0601e6a4(G<ushort>(rec + 0x1c)) == 0 ? 1 : 0xff;
        G<byte>(rec + 0x1e) = G<uint>(rec + 0xc) < G<uint>(kSaveSize + G<byte>(kKind) * 4) + 0x20 ? 0 : 1;
        ++count;
    }
    G<ushort>(0x06087084) = count;
}

// 0x0601e488: selects the partition 0 of the record's device and reads its stat into the record (BUP SelPart, then
// Stat for the save size; the Stat result is the result).
uint f_0601e488(ushort index) {
    const std::uint32_t rec = record(index);
    call(bup(4), G<ushort>(rec + 0x1c), 0);
    return call(bup(0xc), G<ushort>(rec + 0x1c), G<uint>(kSaveSize + G<byte>(kKind) * 4), rec);
}

// 0x0601e4d4: looks for the game's save on each listed device (select the device, read the save named for the
// current kind into the buffer): returns the record index of the first device holding it (0..2), else 3 + the index
// of the first device with room for one, else 8. The read is passed the device number where the function takes a
// record index.
uint f_0601e4d4() {
    std::uint8_t found[3] = {};
    std::uint8_t room[3] = {};
    for (int i = 0; i < int(G<ushort>(0x06087084)); ++i) {
        const std::uint32_t rec = record(std::uint32_t(i));
        smpc_command(0x1a);
        call(bup(4), G<ushort>(rec + 0x1c), 0);
        const std::uint32_t result = f_0601e764(G<ushort>(rec + 0x1c), int(kSaveName + G<byte>(kKind) * 12), G<uint>(kBuffer));
        smpc_command(0x19);
        if (result == 0) found[i] = 1;
        if (G<byte>(rec + 0x1e) != 0) room[i] = 1;
    }
    for (std::uint32_t i = 0; i < 3; ++i) {
        if (found[i] != 0) return i;
    }
    for (std::uint32_t i = 0; i < 3; ++i) {
        if (room[i] != 0) return i + 3;
    }
    return 8;
}

// 0x0601e6a4: formats a device, trying up to ten times; the result is 0 or the last failure.
int f_0601e6a4(undefined4 device) {
    int result = 0;
    for (int tries = 0; tries < 10; ++tries) {
        result = int(call(bup(8), device));
        if (result == 0) return 0;
    }
    return result;
}

// 0x0601e764: reads the save `name` (cut to 11 characters) of record `index`'s device into `buffer` (BUP Read, reset
// disabled meanwhile). The result is the library's.
undefined4 f_0601e764(ushort index, int name, undefined4 buffer) {
    if (f_06035c1c(Ptr<char>(name)) > 0xb) G<byte>(std::uint32_t(name) + 0xb) = 0;
    smpc_command(0x1a);
    const std::uint32_t result = call(bup(0x14), G<ushort>(record(index) + 0x1c), std::uint32_t(name), buffer);
    smpc_command(0x19);
    return result;
}

// 0x0601e810: writes the save `name` of the current kind from `buffer` to record `index`'s device (BUP Write): the
// directory entry at 0x060877b4 gets the name (11 characters), the comment 0x0605e06c + 11 * kind (10 characters),
// the date from the clock (0x0601f4b4 and SetDate) and the save size. The result is the library's.
undefined4 f_0601e810(ushort index, int name, undefined4 buffer) {
    const std::uint32_t kind = G<byte>(kKind);
    const std::uint32_t comment = 0x0605e06c + kind * 11;
    if (f_06035c1c(Ptr<char>(name)) > 0xb) G<byte>(std::uint32_t(name) + 0xb) = 0;
    if (f_06035c1c(Ptr<char>(comment)) > 10) G<byte>(comment + 10) = 0;
    f_0601f4b4(Ptr<char>(0x060877e8));
    f_06035c08(Ptr<char>(0x060877b4), Ptr<char>(std::uint32_t(name)));
    f_06035c08(Ptr<char>(0x060877c0), Ptr<char>(comment));
    G<byte>(0x060877cb) = 0;
    G<uint>(0x060877cc) = call(bup(0x28), 0x060877e8);
    G<uint>(0x060877d0) = G<uint>(kSaveSize + kind * 4);
    smpc_command(0x1a);
    const std::uint32_t result = call(bup(0x10), G<ushort>(record(index) + 0x1c), 0x060877b4, buffer, 0);
    smpc_command(0x19);
    return result;
}

// 0x0601e958: the save check. With the flag at 0x0605e05d set, only clears the result byte 0x0605e05c. Otherwise
// opens the library and looks for the save (0x0601e4d4): none on any device but room on one (3..6) starts a fresh
// buffer and writes it (0x0601eb70, 0x0601f40c); no room (7 and up) leaves the kind without a save and result 4;
// a save found is read and checked for the header text at 0x0604a5ac (device 0 only), a read or header failure gives
// result 8 and a good one loads the settings (0x0601ebda). Result 0 is a good save, 4 / 8 / 0xc the failures
// 0x0601f9cc has messages for.
void f_0601e958() {
    if (G<byte>(0x0605e05d) != 0) {
        G<byte>(0x0605e05c) = 0;
        return;
    }
    f_0601e2b4();
    const std::uint32_t kind = G<byte>(kKind);
    const std::uint32_t choice = f_0601e4d4() & 0xff;
    if (choice >= 7) {
        f_0601eb70();
        G<byte>(0x060877dd + kind) = 0;
        G<byte>(0x0605e05c) = 4;
        f_0601f8bc();
        return;
    }
    G<byte>(0x060877dd + kind) = 1;
    if (choice >= 3) {
        G<byte>(0x060877d9 + kind) = std::uint8_t(choice - 3);
        f_0601eb70();
        f_0601f40c();
        return;
    }
    G<byte>(0x060877d9 + kind) = std::uint8_t(choice);
    if (f_0601e764(std::uint16_t(choice), int(kSaveName + kind * 12), G<uint>(kBuffer)) != 0) {
        G<byte>(0x0605e05c) = 8;
        f_0601f8bc();
        return;
    }
    if (G<byte>(0x06087080) != 0) return;
    for (std::uint32_t i = 0; i < 16; ++i) {
        if (G<byte>(G<uint>(kBuffer) + i) != G<byte>(0x0604a5ac + i)) {
            G<byte>(0x0605e05c) = 8;
            f_0601f8bc();
            return;
        }
    }
    f_0601ebda();
}

// 0x0601eaa0: looks for the current kind's save (0x0601e4d4): found on a device (0..2) or room for one (3..6), the
// kind's present flag 0x060877dd[kind] = 1 and its device 0x060877d9[kind] = the result (minus 3 for room); none,
// the flag cleared. Returns 1 when the save was found, else 0.
uint f_0601eaa0() {
    const std::uint8_t r = std::uint8_t(f_0601e4d4());
    const std::uint32_t kind = G<byte>(kKind);
    if (r >= 7) {
        G<byte>(0x060877dd + kind) = 0;
        return 0;
    }
    G<byte>(0x060877dd + kind) = 1;
    if (r < 3) {
        G<byte>(0x060877d9 + kind) = r;
        return 1;
    }
    G<byte>(0x060877d9 + kind) = byte(r - 3);
    return 0;
}

// 0x0601eb1c: writes the save (0x0601e810) to the device 0x060877d8 when it has one (0x060877dd[device]): its slot
// 0x060877d9[device], the file name at 0x0604a57c + 12 * device, the buffer at the pointer 0x0605e098.
void f_0601eb1c() {
    const std::uint32_t dev = G<byte>(0x060877d8);
    if (G<byte>(0x060877dd + dev).get() == 0) return;
    f_0601e810(G<byte>(0x060877d9 + dev).get(), int(0x0604a57c + dev * 12), G<uint>(0x0605e098).get());
}

// 0x0601eb70: starts a fresh save buffer (device 0 only): the buffer cleared to the save size and the 16-byte header
// text from 0x0604a5ac copied to the pointer at 0x0605e09c.
void f_0601eb70() {
    if (G<byte>(0x06087080) != 0) return;
    const std::uint32_t size = G<uint>(kSaveSize + G<byte>(kKind) * 4);
    for (std::uint32_t i = 0; i < size; ++i) G<byte>(G<uint>(kBuffer) + i) = 0;
    for (std::uint32_t i = 0; i < 16; ++i) G<byte>(G<uint>(0x0605e09c) + i) = G<byte>(0x0604a5ac + i).get();
}

// 0x0601ebda: loads the settings and records from the save buffer into the game's tables (device 0 only; the layout
// is `transfer`'s).
void f_0601ebda() {
    if (G<byte>(0x06087080) != 0) return;
    transfer(false);
}

// 0x0601efc4: the reverse of 0x0601ebda: stores the game's tables into the save buffer (device 0 only).
void f_0601efc4() {
    if (G<byte>(0x06087080) != 0) return;
    transfer(true);
}

}  // namespace spe::game
