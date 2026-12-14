// Native stand-ins for what the Saturn BIOS does for the game: the boot load (IP.BIN and the first program file
// from the disc) and the BIOS calls the game makes through the function table at 0x06000200-0x060003FF.
#pragma once

#include <cstdint>
#include <string>

#include "cd/iso9660.h"
#include "sat/machine.h"

namespace spe::sat {

struct BootInfo {
    std::uint32_t ip_size = 0;
    std::uint32_t first_read_address = 0;  // where the first program file was loaded (0x06004000 here)
    std::string first_file;
    std::uint32_t first_file_size = 0;
};

// Loads IP.BIN to 0x06002000 and the first file of the root directory to the IP's first-read address, fills the
// BIOS function table with native routines, and sets the interrupt mask as the BIOS leaves it.
bool boot_load(Machine& m, cd::SectorSource& disc, const cd::Iso9660& fs, BootInfo& info, std::string& error);

// The port's BIOS ROM is not mapped; a game read of its exception vector table (ROM 0x000-0x3FF, 256 longwords; e.g.
// a field read through a null object pointer, Daytona's 0x0600d12c for the leading car) gets these words, the
// handler addresses of the US BIOS's table: the reset vectors (0, 2) 0x20000200 with the stack top (1, 3) 0x06002000,
// the same the game loads into r15 at its entry (literal at 0x060040AC); 0x20000222 for vectors 4, 6, 9 and 10,
// 0x20000534 for vector 11, 0x20000226 for the rest.
constexpr std::uint32_t kMasterStackTop = 0x06002000;
constexpr std::uint32_t kBiosVectorBytes = 0x400;
constexpr std::uint32_t bios_rom_vector(std::uint32_t index) {
    switch (index) {
    case 0: case 2: return 0x20000200;
    case 1: case 3: return kMasterStackTop;
    case 4: case 6: case 9: case 10: return 0x20000222;
    case 11: return 0x20000534;
    default: return 0x20000226;
    }
}

// Code address the BIOS table slot at `slot` (0x06000200..0x060003FC) points to.
constexpr std::uint32_t bios_routine_address(std::uint32_t slot) { return 0x00001000 + (slot - 0x06000200); }

}  // namespace spe::sat
