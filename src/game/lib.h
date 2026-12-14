// Native stand-ins for the SDK library code linked into APROG.BIN (docs/porting.md rule 8). They keep the library's
// calling contract (same entry addresses, same arguments and results) and do the work natively.
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "cd/iso9660.h"
#include "cd/sector_source.h"

namespace spe::game {

// GFS (lib_gfs.cpp) reads files from the disc the game was booted from.
void gfs_attach(cd::SectorSource& disc, const cd::Iso9660& fs);

// Copies host bytes into Saturn memory (any mapped image; devices byte by byte).
void copy_to_saturn(std::uint32_t address, const std::uint8_t* data, std::uint32_t size);

// The BIOS's backup-library init (lib_bup.cpp): installs the native BUP vector table and writes the device
// configuration. bup_init_slot is its BIOS slot 0x358 entry.
void bup_init(std::uint32_t library, std::uint32_t work, std::uint32_t config);
std::uint32_t bup_init_slot(std::uint32_t library, std::uint32_t work, std::uint32_t config, std::uint32_t);

// The backup memories from a save-RAM image (Mednafen's .SaveRAM layout). A missing file is not an error (empty
// internal memory, no cartridge).
bool bup_load_image(const std::string& path, std::string& error);
bool bup_load_bytes(const std::vector<std::uint8_t>& image, std::string& error);

// The saves as a save-RAM image in the layout bup_load_image reads (`run` never writes it).
bool bup_save_image(std::vector<std::uint8_t>& image, std::string& error);

// Called after every change of a save (Format, Write, Delete).
void bup_on_change(std::function<void()> callback);

// Saves on a device (0 internal, 1 cartridge); 0 when the device is absent.
std::size_t bup_save_count(std::uint32_t device);

// The backup memories as part of a state snapshot.
void bup_state_part();

}  // namespace spe::game
