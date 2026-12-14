// Starting the ported game on the port's Saturn.
#pragma once

#include <string>

#include "cd/chd_disc.h"
#include "cd/iso9660.h"
#include "sat/machine.h"

namespace spe::game {

// Boots like the BIOS (IP.BIN, APROG.BIN at 0x06003000), registers the ported code and runs the entry point until
// the machine's stop field, a fatal error, or forever. Returns false and sets error if booting fails.
bool run_game(sat::Machine& m, cd::ChdDisc& disc, const cd::Iso9660& fs, std::string& error);

// A snapshot may be taken in Machine::on_field when this is true (sat/snapshot.h): during the frame wait of the
// attract race's or the race's frame end (0x060078dc), so the native stack holds nothing a restore must rebuild.
bool at_frame_point(const sat::Machine& m);

// The pieces a resume runs (game.cpp): the rest of the frame wait (0x06026ce0), the frame end's tail (0x060078dc),
// then the main loop (0x06003000).
void frame_wait_finish();
void frame_end_tail();
void main_loop();
// At 60, for objects that step every sub-step (D0007 steps 10, 11): no pose follows a whole tick (code_0600e.cpp).
void follow_none();
// At a scene change: the followed poses' and the effect sprites' thirds still to come of the tick (code_0600e.cpp).
void finish_thirds();
// The race record at 60 (code_0602f.cpp): record_tick after sub-step 0 wrote the tick's pair at `slot`, record_sub
// for sub-steps 1 and 2; replay_pair gives the replaying car's pair for this step (and keeps its slot).
void record_tick(std::uint32_t slot);
void record_sub(std::uint8_t rec, std::uint8_t wheel);
void replay_pair(std::uint8_t& rec, std::uint8_t& wheel);

// The CD drive's table of contents from the disc: track 1's INDEX 01 is FAD 150; each track's pregap lies before
// its INDEX 01, whether or not the CHD stores it.
void fill_toc(sat::Machine::CdDrive& cd, const cd::ChdDisc& disc);

}  // namespace spe::game
