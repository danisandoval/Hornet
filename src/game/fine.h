// Fine angles for the enhanced picture (Hornet D0005, the owner's drive at 60: "the camera seems choppy ... panning
// the camera jumps"). The game's matrix turns take their sine and cosine from a table of 4096 entries a turn
// (0x06027358: 16 angle units an entry), and the attract camera's yaw and pitch come from the arc tangent table of
// 0x0602744c (the ratio in 1/256 steps). At 20 Hz the steps hid in the motion's own; at 60 they show as a pan that
// moves 27, 29, 28, 32 table steps a field where it should glide (about 1.4 dots a step at 3x 16:9).
//
// While enabled (the presenter, with the enhanced picture) and inside a DrawScope (the view matrices 0x060053ac and
// 0x060055bc, the frame's draw pass 0x0600bffc), the turns take exact sines of their angle, and the attract camera
// turns by the exact angles of its eye and target (its sky scroll with them). The game's own words keep the game's
// values (the angles at 0x06063eec.., the eye 0x06063df8..: the car culling and the cell walks read them), and the
// game's logic (the wheel probes 0x060061c8 turn the same matrices) never runs in a scope: the original picture, `run`
// and the logic are unchanged.
#pragma once

#include <cstdint>

namespace spe::game::fine {

void set_enabled(bool on);
bool active();

class DrawScope {
public:
    DrawScope();
    ~DrawScope();
    DrawScope(const DrawScope&) = delete;
    DrawScope& operator=(const DrawScope&) = delete;
};

// The exact 16.16 sine and cosine of `angle` (65536 a turn), rounded.
void sincos(std::int32_t angle, std::int32_t& s, std::int32_t& c);
// A turn's table pair (0x06027358's outputs at `sin_at` and `cos_at`) replaced by the exact one when active.
void turn(std::int32_t angle, std::uint32_t sin_at, std::uint32_t cos_at);
// The angle of the vector (a, b) as 0x0602744c measures it (atan2(a, b), 65536 a turn), exactly.
std::int32_t angle(double a, double b);

}  // namespace spe::game::fine
