// Native stand-in for the BIOS backup-memory library (BUP), which the game reaches through the vector table whose
// address the BIOS keeps at 0x06000354 (docs/porting.md rule 7). From Stratos (src/game/lib_bup.cpp), without its
// replay side file. Daytona starts it through the BIOS slot 0x358 (0x0601e2b4) and uses SelPart (+0x04), Format
// (+0x08), Stat (+0x0C), Write (+0x10), Read (+0x14) and SetDate (+0x28).
//
// Devices: 0 = internal backup memory (32 KB, 64-byte blocks), 1 = backup cartridge (512 KB, 512-byte blocks). Both
// start from a save-RAM image (bup_load_image) when one is given, as the oracle's BizHawk/Mednafen keeps them;
// without one the internal memory starts empty and there is no cartridge. Saves live in a native list for the run;
// `play` writes them back to its own save file (bup_save_image, bup_on_change), never to the oracle's pinned
// image, and `run` never writes. Not modelled: the library code the BIOS copies into the game's library
// area (a RAM compare masks that area).
//
// Image layout (Mednafen's .SaveRAM, checked on the oracle's): the internal memory's 32 KB, then the cartridge's
// 512 KB, then 12 bytes of other state, each memory one byte per backup byte (the Saturn sees them on odd
// addresses; no padding in the file). Each memory is BIOS-formatted: block 0 repeats "BackUpRam Format", blocks 0
// and 1 are reserved. A save's first block starts with 0x80000000; the other blocks start with 4 bytes of 0. After
// those 4 bytes, the save's blocks in order carry one stream: name (11), language (1), comment (10), date (4,
// minutes since 1980), data size (4), the numbers of its other blocks (2 bytes each, ending with 0), then the data.
#include <algorithm>
#include <cstdio>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "game/functions.h"
#include "game/lib.h"
#include "sat/snapshot.h"

namespace spe::game {

namespace {

constexpr std::uint32_t kVectorBase = 0x06000354;
constexpr std::uint32_t kTableOffset = 0x100;  // the native table sits in the library area, after the header
constexpr std::uint32_t kEntryOffset = 0x200;  // the code addresses the table entries name

// Results (the SDK's BUP_* codes).
constexpr std::uint32_t kOk = 0, kNoDevice = 1, kNotFound = 5, kFound = 6;

constexpr std::uint32_t kReservedBlocks = 2;
constexpr std::uint32_t kHeaderBytes = 30;  // name, language, comment, date, size at the start of a save's stream
constexpr std::uint32_t kStartMark = 0x80000000u;

struct Save {
    std::vector<std::uint8_t> dir;  // the 34-byte directory entry (name 12, comment 11, language, date, size,
                                    // blocks)
    std::vector<std::uint8_t> data;
};

struct Device {
    bool present;
    std::uint32_t block_size, blocks;
    std::map<std::string, Save> saves;
    std::vector<std::uint8_t> format;  // the reserved blocks as loaded (written back unchanged)
};

Device& device(std::uint32_t d) {
    static Device devices[2] = {{true, 64, 512, {}, {}}, {false, 512, 1024, {}, {}}};
    return devices[d & 1];
}

constexpr std::uint32_t kInternalBytes = 0x8000, kCartridgeBytes = 0x80000, kTrailerBytes = 12;
std::vector<std::uint8_t> g_trailer(kTrailerBytes);  // the image's other state, as loaded
std::function<void()> g_on_change;

void changed() {
    if (g_on_change) g_on_change();
}

bool present(std::uint32_t d) { return d < 2 && device(d).present; }

std::string name_at(std::uint32_t a) {
    std::string s;
    for (std::uint32_t i = 0; i < 11; ++i) {
        const char c = char(mem().r8(a + i));
        if (!c) break;
        s += c;
    }
    return s;
}

// Blocks a save of `bytes` takes: its stream (header, block list with its end mark, data) in blocks of
// block_size - 4 usable bytes.
std::uint32_t blocks_for(const Device& dev, std::uint32_t bytes) {
    const std::uint32_t usable = dev.block_size - 4;
    std::uint32_t n = 1;
    while (n * usable < kHeaderBytes + 2 * n + bytes) ++n;
    return n;
}

std::uint32_t used_blocks(const Device& dev) {
    std::uint32_t n = 0;
    for (const auto& [name, save] : dev.saves) n += blocks_for(dev, std::uint32_t(save.data.size()));
    return n;
}

std::uint32_t be32(const std::uint8_t* p) {
    return std::uint32_t(p[0]) << 24 | std::uint32_t(p[1]) << 16 | std::uint32_t(p[2]) << 8 | p[3];
}

// The saves of one formatted memory image (`size` bytes) into `dev`. False when it is not formatted.
bool parse_memory(const std::uint8_t* img, std::uint32_t size, Device& dev) {
    static const char kFormat[] = "BackUpRam Format";
    for (std::uint32_t i = 0; i < 16; ++i)
        if (img[i] != std::uint8_t(kFormat[i])) return false;
    const std::uint32_t bs = dev.block_size, usable = bs - 4;
    for (std::uint32_t b = kReservedBlocks; b < size / bs; ++b) {
        if (be32(img + b * bs) != kStartMark) continue;
        std::vector<std::uint32_t> chain{b};  // the save's blocks in stream order
        bool ok = true;
        auto at = [&](std::uint32_t k) -> int {
            const std::uint32_t chunk = k / usable;
            if (chunk >= chain.size() || chain[chunk] >= size / bs) return -1;
            return img[chain[chunk] * bs + 4 + k % usable];
        };
        auto u16 = [&](std::uint32_t k) -> int {
            const int hi = at(k), lo = at(k + 1);
            return hi < 0 || lo < 0 ? -1 : hi << 8 | lo;
        };
        std::uint32_t k = kHeaderBytes;
        for (;;) {
            const int next = u16(k);
            k += 2;
            if (next < 0) {
                ok = false;
                break;
            }
            if (next == 0) break;
            chain.push_back(std::uint32_t(next));
        }
        std::uint8_t header[kHeaderBytes];
        for (std::uint32_t i = 0; ok && i < kHeaderBytes; ++i) {
            const int v = at(i);
            if (v < 0) ok = false;
            else header[i] = std::uint8_t(v);
        }
        if (!ok) continue;
        Save save;
        const std::uint32_t data_size = be32(header + 26);
        save.data.resize(data_size);
        for (std::uint32_t i = 0; ok && i < data_size; ++i) {
            const int v = at(k + i);
            if (v < 0) ok = false;
            else save.data[i] = std::uint8_t(v);
        }
        if (!ok) continue;
        // Directory entry as the game's BupDir: name + NUL, comment + NUL, language, date, size, blocks.
        save.dir.assign(34, 0);
        for (std::uint32_t i = 0; i < 11; ++i) save.dir[i] = header[i];
        for (std::uint32_t i = 0; i < 10; ++i) save.dir[12 + i] = header[12 + i];
        save.dir[23] = header[11];
        for (std::uint32_t i = 0; i < 8; ++i) save.dir[24 + i] = header[22 + i];
        save.dir[32] = std::uint8_t(chain.size() >> 8);
        save.dir[33] = std::uint8_t(chain.size());
        std::string name;
        for (std::uint32_t i = 0; i < 11 && header[i]; ++i) name += char(header[i]);
        dev.saves[name] = std::move(save);
    }
    dev.format.assign(img, img + kReservedBlocks * bs);
    return true;
}

// One memory image (`size` bytes) from `dev`'s saves: the reserved blocks, then each save's stream (header, the
// numbers of its other blocks ending with 0, data) in block_size - 4 byte pieces after each block's 4-byte mark.
bool write_memory(const Device& dev, std::uint8_t* img, std::uint32_t size) {
    const std::uint32_t bs = dev.block_size, usable = bs - 4;
    std::fill(img, img + size, std::uint8_t(0));
    if (!dev.present) return true;
    if (dev.format.size() == kReservedBlocks * bs) {
        std::copy(dev.format.begin(), dev.format.end(), img);
    } else {
        static const char kFormat[] = "BackUpRam Format";
        for (std::uint32_t i = 0; i < bs; ++i) img[i] = std::uint8_t(kFormat[i % 16]);
    }
    std::uint32_t next_free = kReservedBlocks;
    for (const auto& [name, save] : dev.saves) {
        const std::uint32_t n = blocks_for(dev, std::uint32_t(save.data.size()));
        if (next_free + n > size / bs) return false;
        std::vector<std::uint32_t> chain(n);
        for (std::uint32_t i = 0; i < n; ++i) chain[i] = next_free + i;
        next_free += n;
        std::vector<std::uint8_t> stream(kHeaderBytes, 0);
        const auto& d = save.dir;
        for (std::uint32_t i = 0; i < 11; ++i) stream[i] = d[i];
        stream[11] = d[23];
        for (std::uint32_t i = 0; i < 10; ++i) stream[12 + i] = d[12 + i];
        for (std::uint32_t i = 0; i < 8; ++i) stream[22 + i] = d[24 + i];
        for (std::uint32_t i = 1; i < n; ++i) {
            stream.push_back(std::uint8_t(chain[i] >> 8));
            stream.push_back(std::uint8_t(chain[i]));
        }
        stream.push_back(0);
        stream.push_back(0);
        stream.insert(stream.end(), save.data.begin(), save.data.end());
        for (std::uint32_t k = 0; k < stream.size(); ++k)
            img[chain[k / usable] * bs + 4 + k % usable] = stream[k];
        img[chain[0] * bs] = 0x80;  // the start mark; the other blocks start with 4 bytes of 0
    }
    return true;
}

std::uint32_t bup_selpart(std::uint32_t dev, std::uint32_t, std::uint32_t, std::uint32_t) {
    return present(dev) ? kOk : kNoDevice;
}

std::uint32_t bup_format(std::uint32_t dev, std::uint32_t, std::uint32_t, std::uint32_t) {
    if (!present(dev)) return kNoDevice;
    device(dev).saves.clear();
    changed();
    return kOk;
}

// Stat(device, data_size, &stat): sizes of the device and how many saves of data_size still fit.
std::uint32_t bup_stat(std::uint32_t dev, std::uint32_t data_size, std::uint32_t stat, std::uint32_t) {
    if (!present(dev)) return kNoDevice;
    const Device& d = device(dev);
    const std::uint32_t free_blocks = d.blocks - kReservedBlocks - used_blocks(d);
    // The free size is what one save could hold: each block's bytes after its 4-byte mark, less the stream's
    // header (30) and a 2-byte block number per block (checked on the oracle: 467 free 64-byte blocks report
    // 27056, 1022 free 512-byte blocks 517102).
    const std::uint32_t free_size = free_blocks ? free_blocks * (d.block_size - 6) - kHeaderBytes : 0;
    const std::uint32_t values[6] = {d.blocks * d.block_size, d.blocks, d.block_size, free_size,
                                     free_blocks, data_size ? free_blocks / blocks_for(d, data_size) : 0};
    for (std::uint32_t i = 0; i < 6; ++i) G<uint>(stat + i * 4) = values[i];
    return kOk;
}

// Write(device, &dir, data, no_overwrite): dir holds the name (12), comment (11), language, date and data size.
std::uint32_t bup_write(std::uint32_t dev, std::uint32_t dir, std::uint32_t data, std::uint32_t no_overwrite) {
    if (!present(dev)) return kNoDevice;
    auto& saves = device(dev).saves;
    const std::string name = name_at(dir);
    if (no_overwrite && saves.count(name)) return kFound;
    Save save;
    save.dir.resize(34);
    for (std::uint32_t i = 0; i < 34; ++i) save.dir[i] = mem().r8(dir + i);
    const std::uint32_t size = G<uint>(dir + 28);
    save.data.resize(size);
    for (std::uint32_t i = 0; i < size; ++i) save.data[i] = mem().r8(data + i);
    saves[name] = std::move(save);
    changed();
    return kOk;
}

// Read(device, name, data).
std::uint32_t bup_read(std::uint32_t dev, std::uint32_t name, std::uint32_t data, std::uint32_t) {
    if (!present(dev)) return kNoDevice;
    const auto& saves = device(dev).saves;
    const auto it = saves.find(name_at(name));
    if (it == saves.end()) return kNotFound;
    const std::uint32_t size = std::uint32_t(it->second.data.size());
    copy_to_saturn(data, it->second.data.data(), size);
    return kOk;
}

// Delete(device, name).
std::uint32_t bup_delete(std::uint32_t dev, std::uint32_t name, std::uint32_t, std::uint32_t) {
    if (!present(dev)) return kNoDevice;
    const std::string key = name_at(name);
    if (!device(dev).saves.erase(key)) return kNotFound;
    changed();
    return kOk;
}

// SetDate(&date): packs {year - 1980, month, day, hour, minute, weekday} into minutes since 1980-01-01.
std::uint32_t bup_setdate(std::uint32_t date, std::uint32_t, std::uint32_t, std::uint32_t) {
    const unsigned year = 1980u + mem().r8(date), month = mem().r8(date + 1), day = mem().r8(date + 2);
    const unsigned hour = mem().r8(date + 3), minute = mem().r8(date + 4);
    static const unsigned before_month[12] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
    std::uint32_t days = 0;
    for (unsigned y = 1980; y < year; ++y) days += (y % 4 == 0) ? 366 : 365;
    if (month >= 1 && month <= 12) days += before_month[month - 1] + ((month > 2 && year % 4 == 0) ? 1 : 0);
    days += day ? day - 1 : 0;
    return (days * 24 + hour) * 60 + minute;
}

std::uint32_t bup_unported(std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t) {
    sat::fatal("the game called a backup-library function the port does not provide yet (Dir, Verify or GetDate)");
}

}  // namespace

bool bup_load_image(const std::string& path, std::string& error) {
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return true;  // no image: empty internal memory, no cartridge
    std::vector<std::uint8_t> img(kInternalBytes + kCartridgeBytes + kTrailerBytes);
    const std::size_t got = std::fread(img.data(), 1, img.size(), f);
    std::fclose(f);
    if (got < kInternalBytes + kCartridgeBytes)
        return error = path + ": shorter than a save-RAM image (32 KB + 512 KB)", false;
    img.resize(got);
    if (!bup_load_bytes(img, error)) return error = path + ": " + error, false;
    return true;
}

bool bup_load_bytes(const std::vector<std::uint8_t>& img, std::string& error) {
    if (img.size() < kInternalBytes + kCartridgeBytes)
        return error = "shorter than a save-RAM image (32 KB + 512 KB)", false;
    Device& internal = device(0);
    Device& cartridge = device(1);
    internal.saves.clear();
    cartridge.saves.clear();
    cartridge.format.clear();
    if (!parse_memory(img.data(), kInternalBytes, internal))
        return error = "the internal backup memory is not formatted", false;
    cartridge.present = parse_memory(img.data() + kInternalBytes, kCartridgeBytes, cartridge);
    g_trailer.assign(kTrailerBytes, 0);
    for (std::size_t i = 0; i < kTrailerBytes && kInternalBytes + kCartridgeBytes + i < img.size(); ++i)
        g_trailer[i] = img[kInternalBytes + kCartridgeBytes + i];
    return true;
}

bool bup_save_image(std::vector<std::uint8_t>& img, std::string& error) {
    img.assign(kInternalBytes + kCartridgeBytes + kTrailerBytes, 0);
    if (!write_memory(device(0), img.data(), kInternalBytes))
        return error = "the internal backup memory's saves do not fit", false;
    if (!write_memory(device(1), img.data() + kInternalBytes, kCartridgeBytes))
        return error = "the backup cartridge's saves do not fit", false;
    std::copy(g_trailer.begin(), g_trailer.end(), img.begin() + kInternalBytes + kCartridgeBytes);
    return true;
}

void bup_on_change(std::function<void()> callback) { g_on_change = std::move(callback); }

std::size_t bup_save_count(std::uint32_t dev) { return present(dev) ? device(dev).saves.size() : 0; }

void bup_init(std::uint32_t library, std::uint32_t work, std::uint32_t config) {
    // Table entries 1..10 (offsets 0x04..0x28): SelPart, Format, Stat, Write, Read, Delete, Dir, Verify, GetDate,
    // SetDate.
    static const sat::Thunk entries[11] = {bup_unported, bup_selpart, bup_format,   bup_stat,     bup_write,  bup_read,
                                           bup_delete,   bup_unported, bup_unported, bup_unported, bup_setdate};
    static const char* const names[11] = {"BUP (none)", "BUP_SelPart", "BUP_Format",  "BUP_Stat",
                                          "BUP_Write",  "BUP_Read",    "BUP_Delete",  "BUP_Dir",
                                          "BUP_Verify", "BUP_GetDate", "BUP_SetDate"};
    const std::uint32_t table = library + kTableOffset;
    for (std::uint32_t i = 0; i < 11; ++i) {
        const std::uint32_t entry = library + kEntryOffset + i * 4;
        sat::machine().register_code(entry, entries[i], names[i]);
        G<uint>(table + i * 4) = entry;
    }
    G<uint>(kVectorBase) = table;
    // Device configuration, 3 x {unit id, partitions}: internal memory, the cartridge when present, no external
    // drive. (The game does not read it.)
    const std::uint16_t cfg[6] = {1, 1, std::uint16_t(device(1).present ? 2 : 0), std::uint16_t(device(1).present ? 1 : 0),
                                  0, 0};
    for (std::uint32_t i = 0; i < 6; ++i) G<ushort>(config + i * 2) = cfg[i];
}

void bup_state_part() {
    sat::add_state_value("bup internal", device(0));
    sat::add_state_value("bup cartridge", device(1));
    sat::add_state_value("bup trailer", g_trailer);
}

// BIOS slot 0x358 (BUP_Init): called by the game as (library, work, &config) through the slot's pointer.
std::uint32_t bup_init_slot(std::uint32_t library, std::uint32_t work, std::uint32_t config, std::uint32_t) {
    bup_init(library, work, config);
    return 0;
}

}  // namespace spe::game
