// A driver for headless runs (hornet run --autodrive [TUNING]), Hornet D0007 step 6: in the race (scene 0x11) it
// holds the accelerator (C) and steers left / right towards a point of the course-line table (*0x0607eb88: 8 lane
// points of 16 bytes per section, x +0, z +4) `look` sections ahead of the player's section (+0x1ec of the player
// 0x0607e944), between lanes floor(lane) and ceil(lane), moving across to the lane farthest from the computer cars
// near it; it lifts off (and brakes) before sharp bends at speed. It is the oracle autopilot of
// tools/oracle/trace.lua (which made race_finish.inp's presses), taken to the port so it drives live at either rate:
// it decides once per race tick (when the lap clock 0x0607ebd0 moves; three fields at the original rate, one at 60,
// where the pad step takes whole ticks), and takes the heading from the tick's move (+0x18c / +0x190, kept whole at
// 60). Elsewhere it leaves the pads to the input script.
#pragma once

#include <cstdint>
#include <cstdio>
#include <string>

namespace spe::sat {
class Memory;
}

namespace spe::app {

struct AutoDriveTuning {
    double look = 3;          // sections ahead of the player's to aim at
    double lane = 2;          // the preferred lane (0..7, fractional between two lane points)
    double dead = 0.04;       // bearing error ignored (radians)
    double kd = 1.0;          // steering: gain on the error's change over a tick
    double lift = 0.6;        // bearing error above which the accelerator is released
    double cl = 6;            // sections over which a bend ahead is measured
    double curv = 0.8;        // bend (radians over cl sections) that is sharp
    double vlift = 250000;    // speed (+0xc) above which a sharp bend lifts off
    double vbrake = 300000;   // and above which it brakes (B)
    double ahead = 4000000;   // traffic: computer cars this far ahead along the road (world units) are avoided
    double back = 300000;     // and this far behind
    double clear = 2.0;       // lane units of clearance wanted from a computer car
    double lstep = 0.15;      // lane units the followed lane moves a tick
};

class AutoDrive {
public:
    explicit AutoDrive(AutoDriveTuning tuning = {}) : t_(tuning) {}
    // Reads "key=value" pairs separated by commas (look=3,lane=2.5,...); false on an unknown key.
    static bool parse_tuning(const std::string& text, AutoDriveTuning& out, std::string& error);

    // In the race: true, with the pad of port 1 for the field about to run (sat::Machine::pad bits). Elsewhere false.
    bool decide(sat::Memory& mem, std::uint16_t& pad);
    // A line per decision (tick, section, speed, bearing error, bend, wall probes, lane, presses) into `log`.
    void log_to(std::FILE* log) { log_ = log; }

private:
    std::FILE* log_ = nullptr;
    AutoDriveTuning t_;
    bool in_race_ = false;
    std::uint32_t clock_ = 0;
    std::uint16_t current_ = 0;
    double cur_lane_ = -1, last_err_ = 0;
    bool have_err_ = false;
};

}  // namespace spe::app
