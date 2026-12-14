// Starting the ported game (after Stratos's src/game/game.cpp), and going on from a snapshot taken at the frame point
// (the library stand-ins keep their state in game RAM; the CD's file reads are not in flight during a race).
#include "game/game.h"

#include <memory>

#include "game/functions.h"
#include "game/lib.h"
#include "sat/bios.h"
#include "sat/devices.h"
#include "sat/snapshot.h"

namespace spe::game {

void fill_toc(sat::Machine::CdDrive& cd, const cd::ChdDisc& disc) {
    std::uint32_t fad = 150;
    for (const cd::Track& t : disc.tracks()) {
        if (t.number <= 0 || std::size_t(t.number) >= cd.toc.size()) continue;
        const std::uint32_t start = fad + t.pregap;
        const std::uint32_t end = start + (t.frames - t.stored_pregap());
        cd.toc[std::size_t(t.number)] = {start, end};
        fad = end;
    }
}

bool run_game(sat::Machine& m, cd::ChdDisc& disc, const cd::Iso9660& fs, std::string& error) {
    sat::map_default_devices(m.mem);
    fill_toc(m.cd, disc);
    sat::BootInfo info;
    if (!sat::boot_load(m, disc, fs, info, error)) return false;
    if (info.first_read_address != 0x06003000 || info.first_file != "APROG.BIN") {
        error = "unexpected first program " + info.first_file + " (this port is for Daytona USA, USA)";
        return false;
    }
    register_ported(m);
    // The BIOS's backup-library init (slot 0x358) is native (lib_bup.cpp).
    m.register_code(m.mem.r32(0x06000358), &bup_init_slot, "bios-bup-init");
    gfs_attach(disc, fs);
    std::shared_ptr<const sat::Snapshot> resume;
    for (;;) {
        try {
            if (!resume) {
                f_06003000();
            } else {
                // A snapshot taken at the frame point: the wait goes on, then the frame end's tail and the main loop.
                if (resume->frame_point != 0x060078dc) sat::fatal("snapshot: not taken at a frame point");
                resume.reset();
                frame_wait_finish();
                frame_end_tail();
                main_loop();
            }
            return true;
        } catch (const sat::Machine::StopRun&) {
            return true;
        } catch (const sat::RestoreRun& r) {
            // The native stack has unwound: load the snapshot and go on from its frame point.
            resume = r.snap;
        }
        sat::load_snapshot(m, *resume);
        if (m.on_restore) m.on_restore(m);
    }
}

bool at_frame_point(const sat::Machine& m) { return m.frame_point == 0x060078dc; }

}  // namespace spe::game
