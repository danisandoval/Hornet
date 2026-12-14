// Native stand-ins for the CD block calls of the SDK's CDC library (docs/porting.md rule 7), after Stratos's
// src/game/lib_cdc.cpp. They answer from the drive model in sat::Machine::cd instead of reading the CD block's
// registers.
//
// Status record (the library's unpacking 0x06035f16 of the CD block's CR1-CR4 report; the same layout as Stratos's,
// checked there on the oracle): status byte (low nibble the drive state: 1 pause, 3 play, 4 seek, 6 tray open; 0x20
// = periodic report), three bytes the unpacking leaves alone, the repeat count, CONTROL/ADR of the current track
// (0x41 data, 0x01 audio), track number, index number and the 24-bit frame address in the low bytes of a longword.
#include "game/functions.h"
#include "sat/machine.h"

namespace spe::game {

namespace {
constexpr std::uint8_t kPeriodic = 0x20, kPause = 0x01, kPlay = 0x03;
constexpr std::uint32_t kTrackPosition = 2, kFadPosition = 1;

// The FAD a position record at `a` names (a longword type: 1 = frame address in the next longword, 2 = track and
// index bytes at +4 and +5, 0xFF = unchanged): a track's INDEX 01 (later indexes are not modelled), its end when
// `end` is set, or a frame address; `keep` for a type that leaves the position unchanged.
std::uint32_t position_fad(std::uint32_t a, bool end, std::uint32_t keep) {
    const sat::Machine::CdDrive& cd = sat::machine().cd;
    const std::uint32_t type = G<uint>(a);
    if (type == kTrackPosition) {
        const auto& t = cd.toc[G<byte>(a + 4) % cd.toc.size()];
        if (t.end == 0) return keep;  // no such track
        return end ? t.end : t.start;
    }
    if (type == kFadPosition) return G<uint>(a + 4) & 0xffffffu;
    return keep;
}

void seek_to(std::uint32_t a) {
    sat::Machine::CdDrive& cd = sat::machine().cd;
    cd.fad = position_fad(a, false, cd.fad);
    cd.track = cd.track_at(cd.fad);
    cd.index = 1;
    cd.sector_phase = 0;
}

void write_status(std::uint32_t a, std::uint8_t status) {
    const sat::Machine::CdDrive& cd = sat::machine().cd;
    G<byte>(a) = byte(status);
    G<byte>(a + 4) = byte(cd.repeat);
    G<byte>(a + 5) = byte(cd.track == 1 ? 0x41 : 0x01);  // track 1 is the data track, the rest CD-DA
    G<byte>(a + 6) = byte(cd.track);
    G<byte>(a + 7) = byte(cd.index);
    G<uint>(a + 8) = cd.fad & 0xffffffu;
}
}  // namespace

// 0x060349c4: CDC periodic status into `status` (the library reads CR1-CR4 twice until two reads agree, at most 100
// times: the drive model is always consistent). Returns 0, or -8 when the report is not a periodic one (never here).
int f_060349c4(Ptr<byte> status) {
    write_status(status.addr, std::uint8_t(kPeriodic | sat::machine().cd.state));
    return 0;
}

// 0x06034d1c: CD play (CD block command 0x10): from the start position at `request` to the end position at +8 (a
// track as an end means through that track), play mode at +0x10 (low nibble: repeats, 0x0F forever). The drive model
// starts at once; the host plays the CD-DA under its frame address.
void f_06034d1c(int request) {
    sat::Machine::CdDrive& cd = sat::machine().cd;
    const std::uint32_t a = std::uint32_t(request);
    seek_to(a);
    cd.play_start = cd.fad;
    cd.play_end = position_fad(a + 8, true, cd.toc[cd.track].end != 0 ? cd.toc[cd.track].end : cd.fad + 1);
    cd.repeat = std::uint8_t(G<byte>(a + 0x10) & 0x0f);
    cd.state = kPlay;
}

// 0x06034dea: CD seek (command 0x11) to the position at `position`, pausing there (done at once).
void f_06034dea(int position) {
    seek_to(std::uint32_t(position));
    sat::machine().cd.state = kPause;
}

}  // namespace spe::game
