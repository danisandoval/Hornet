// Native stand-in for the SDK's GFS file system (docs/porting.md rule 8), after Stratos's src/game/lib_gfs.cpp.
// Daytona uses three GFS calls only: GFS_Init (0x06012cf4, 0x06012b58), GFS_NameToId and a whole-file GFS_Load
// (the loader 0x06012c3c). Here the file comes straight from the CHD and a load completes at once.
//
// Contract kept from the library: file ids are positions in the root directory record list (0 ".", 1 "..", then
// the files in disc order); GFS_Init returns that count. Not modelled: the directory records GFS writes into the
// game's directory table (0x0608436c, never read by game code) and the library's own state in its work area
// (0x06083274, and the pointer GFS keeps at 0x060a4d14).
#include <cstring>
#include <string>
#include <vector>

#include "game/functions.h"
#include "game/lib.h"

namespace spe::game {

namespace {

constexpr std::uint32_t kSector = cd::kUserSectorBytes;
constexpr int kFirstFileId = 2;  // after "." and ".."

struct Gfs {
    cd::SectorSource* disc = nullptr;
    const cd::Iso9660* fs = nullptr;
};

Gfs& gfs() {
    static Gfs g;
    return g;
}

int entry_count() { return int(gfs().fs->files().size()) + kFirstFileId; }

std::string saturn_string(std::uint32_t s, std::size_t max) {
    std::string out;
    for (std::size_t i = 0; i < max; ++i) {
        const char c = char(mem().r8(s + std::uint32_t(i)));
        if (c == 0) break;
        out += c;
    }
    return out;
}

}  // namespace

void gfs_attach(cd::SectorSource& disc, const cd::Iso9660& fs) {
    gfs() = Gfs{};
    gfs().disc = &disc;
    gfs().fs = &fs;
}

void copy_to_saturn(std::uint32_t address, const std::uint8_t* data, std::uint32_t size) {
    if (size == 0) return;
    if (std::uint8_t* p = mem().host(address, size)) {
        std::memcpy(p, data, size);
        return;
    }
    for (std::uint32_t i = 0; i < size; ++i) mem().w8(address + i, data[i]);
}

// 0x0603ac1c: GFS_Init(open_max, work, dirtbl): the number of entries in the root directory, or the library's
// argument errors (-5: open_max outside 1..24, -21: work not 4-byte aligned).
int f_0603ac1c(int open_max, uint work, Ptr<int> dirtbl) {
    if (!gfs().fs) sat::fatal("GFS_Init before a disc was attached");
    if (open_max < 1 || open_max > 24) return -5;
    if (work & 3) return -21;
    return entry_count();
}

// 0x0603ae08: GFS_NameToId(name): the file id of a name in the root directory, or -1.
int f_0603ae08(undefined4 name) {
    const std::string wanted = saturn_string(name, 32);
    const auto& files = gfs().fs->files();
    for (std::size_t i = 0; i < files.size(); ++i)
        if (files[i].path == wanted) return int(i) + kFirstFileId;
    return -1;
}

// 0x0603b1b6: GFS_Load(fid, offset, buffer, size): loads the file from sector `offset` into `buffer`, at most `size`
// bytes (-1: to the end of the file). Returns the bytes loaded, or -9 when the id is not a file.
int f_0603b1b6(undefined4 fid, int offset, undefined4 buffer, int size) {
    const int id = int(fid);
    if (id < kFirstFileId || id >= entry_count()) return -9;
    const cd::FileEntry& f = gfs().fs->files()[std::size_t(id - kFirstFileId)];
    const std::uint32_t start = std::uint32_t(offset) * kSector;
    if (offset < 0 || start >= f.size) return 0;
    std::uint32_t bytes = f.size - start;
    if (size >= 0 && std::uint32_t(size) < bytes) bytes = std::uint32_t(size);
    std::vector<std::uint8_t> data((bytes + kSector - 1) / kSector * kSector);
    for (std::uint32_t s = 0; s * kSector < bytes; ++s) {
        std::span<std::uint8_t, kSector> out(data.data() + s * kSector, kSector);
        if (!gfs().disc->read_user_sector(f.lba + std::uint32_t(offset) + s, out))
            sat::fatal("GFS: cannot read a sector of " + f.path);
    }
    copy_to_saturn(buffer, data.data(), bytes);
    return int(bytes);
}

}  // namespace spe::game
