// Scripted pad input in the oracle's .inp syntax (tools/oracle/trace.lua), so one script drives both:
//   <frame> <buttons>                     held that frame
//   <first>-<last> <buttons>              held every frame from first to last
//   <first>-<last>/<period>x<hold> <buttons>  from first to last, every period frames, held for hold frames
// Buttons are comma-separated BizHawk names with '_' for ' ' (P1_Start, P2_B); '#' starts a comment.
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "sat/machine.h"

namespace spe::app {

struct InputScript {
    // Pad bits per port (sat::Machine::pad layout) by frame.
    std::map<std::uint64_t, std::array<std::uint16_t, 2>> frames;
    // A recording the port wrote (first line "# Recorded by spe ...", autodrive.cpp) is in port fields; any other
    // script is in oracle frames. A pad set in the oracle at frame f reaches the game's pad record (0x060AA990) two
    // frames on, a port pad one field on (sat::Machine::pad is for the field about to run; the port's INTBACK samples
    // it when it completes, at the next vblank-out). In a race (work started by the vblank-out) that puts the port one
    // field early, so spe run plays an oracle script's pads one field later there (race_lag(); 2P Battle,
    // m_battle: 284 of 297 race frames' car objects differed, 1 after, the counter-0 record). Menus (work started by
    // the vblank-in) need no lag: on the Saturn the vblank-out's pad read lands inside the menu's work, which then
    // reacts in the same frame; the port runs the work before the vblank-out (CPU time, debt B0002), and the two
    // offsets cancel (oracle n_battle_watch vs port n_bw: pad record and handler change in one oracle frame, 4962 and
    // 5202; with the lag in menus the port's handler came a field after its pad record, 3566/3567, 3789/3790, and
    // menus that matched moved). trace.lua does the converse for port recordings (one frame early, in races only).
    bool port_fields = false;
    int race_lag() const { return port_fields ? 0 : 1; }

    std::array<std::uint16_t, 2> at(std::uint64_t frame) const {
        const auto it = frames.find(frame);
        return it == frames.end() ? std::array<std::uint16_t, 2>{} : it->second;
    }

    // The 3D pad (oracle scripts run with run_trace.ps1 -Pad3D): "P1_StickX=v" / "P1_StickY=v" (0-65535, rest 32768)
    // and "P1_R=v" / "P1_L=v" (0-65535, rest 0) set its axes in BizHawk's units; P1_AnalogMode / P1_DigitalMode
    // press its mode switch, which holds until the next press (the pad starts digital). In analog mode a bare R / L
    // is that trigger fully pressed, as trace.lua plays it.
    std::map<std::uint64_t, std::array<std::array<std::int32_t, 4>, 2>> axes;  // X, Y, R, L; -1 = rest
    std::map<std::uint64_t, std::array<std::int8_t, 2>> modes;                 // 1 analog, 0 digital, -1 none

    // The pads for oracle frame `frame` (none before frame 0) into the machine: buttons, and each port's analog
    // mode and axes.
    void apply(std::int64_t frame, sat::Machine& m) const;
};

// BizHawk's 3D pad axes (0-65535) as the SMPC reports them (oracle ramp / ramp2): round(v * 255 / 65535), but the
// stick reads 0x80 from 32640 to 32767 as well.
std::uint8_t stick_byte(std::int32_t v);
std::uint8_t trigger_byte(std::int32_t v);

// Reads a script; returns false and sets error on a bad line or an unknown button.
bool load_input_script(const std::string& path, InputScript& out, std::string& error);

// Maps port fields to oracle frames by game events, so an oracle input script stays in step although the port
// loads faster: the n-th time the port enters a scene/mode state at field p, oracle frame f of the n-th time the
// oracle entered it (its scenes.tsv) lines up with p, and later fields keep that offset until the next state.
// Before the first shared state, the oracle frame is the field.
// Menu handlers are events too: a menu scene writes its pointer before it loads from the CD, so in the oracle the
// menu starts running up to ~90 frames after the scene event, and only its first handler (0x060A8800) marks that.
// The oracle's handlers.tsv beside scenes.tsv (same columns) is read when present; the port reports a handler as
// the state "h:<pointer>" (kHandlerPrefix).
// The race frame counter (0x060AA168) is a third kind of event: a race is one state for minutes while the oracle
// spends a varying number of frames per race frame, so each change of it, keyed "<state>#<times entered>@<value
// hex>", re-anchors too (counters.tsv beside scenes.tsv, when the oracle run has one).
class EventClock {
public:
    static constexpr const char* kHandlerPrefix = "h:";
    // Reads the oracle's scenes.tsv (frame, old state, new state) and handlers.tsv beside it if there is one; false
    // and `error` set if scenes.tsv is unreadable.
    bool load(const std::string& scenes_tsv, std::string& error);
    bool loaded() const { return loaded_; }
    // The port entered `state` at `field`.
    void port_state(const std::string& state, std::uint64_t field);
    // The oracle frame that corresponds to port field `field`.
    std::int64_t oracle_frame(std::uint64_t field) const { return std::int64_t(field) + offset_; }

private:
    bool loaded_ = false;
    std::map<std::string, std::vector<std::uint64_t>> oracle_;  // state -> frames it was entered, in order
    std::map<std::string, std::size_t> seen_;                   // state -> times the port entered it
    std::int64_t offset_ = 0;
};

}  // namespace spe::app
