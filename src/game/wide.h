// The widescreen and modern-renderer capture (Hornet D0005 steps 3-4, after Stratos's game/wide.h): read-only hooks in
// Daytona's polygon writers that keep, for the enhanced picture, the polygons the game drops at its 4:3 screen edges
// (the wide sides) and the camera-space corners of every polygon it writes (the modern renderer's float geometry).
//
// Daytona's writers (the cached and clipping writers of code_0602a / code_0602b / code_06029 and the object projectors
// 0x06031df4 / 0x06031a28) project each polygon record and drop it when all four points lie past one edge of the
// screen (x -176 / 176, y -127 / 81; `on_screen`); the VDP1 clips the rest. They do not cut polygons at the screen
// (the clipping writers cut at the near depth and pull far points in). So the wide sides need only the dropped ones:
// with capture on, a record dropped by the screen test that the wider screen (x within -(176 + margin) ..
// 176 + margin) shows is kept here as a side record (its 24-byte output and its sort key, as the game would have
// written them), with no change to game memory. When the game builds the frame's command list (0x060078dc, after its
// radix sort), seal() places each side record in the game's sort order (stable, ascending by the key word, master
// records before the slave's) and builds its VDP1 command as 0x060280f8 / 0x060281b8 would: the frame's side commands,
// anchored before the game command that follows them (or after the last), for the host (app/widescreen.h).
//
// The modern capture (step 4): each record the writers emit or keep as a side record also reports its four corners in
// camera space (before the divide, before any near or screen clip: the whole polygon) and the near depth it was tested
// against; seal() turns them into the frame's polygons in draw order, each anchored at its own command (a side
// record at the command it precedes). Capture off (the original picture, `run`): every hook returns at once.
#pragma once

#include <array>
#include <cstdint>
#include <deque>
#include <vector>

namespace spe::game::wide {

// The wide sides' extra width each side in native dots (0: none) and the modern capture (camera corners).
void set_capture(int margin, bool modern = false);
int margin();
bool modern();

// A record's camera-space corners A..D (16.16 x, y, depth; the depth forward) and the near depth it was tested at.
struct Corners {
    std::int32_t c[4][3] = {};
    std::int32_t near_depth = 0;
};

// A record the game wrote: `slave` (counter 0x060620d4, records from 600), `counter` the record's index. Modern only.
void kept(bool slave, std::uint32_t counter, const Corners& corners);
// A record the game dropped (the screen test of `on_screen`): kept when the wide screen shows it. `slave`: written by
// the slave's writers; `counter`: the writer's counter when it was dropped (the records before it); `mode`: the
// record's mode word (+12); `word6`: its +14 word; `flag`: the writer's flag byte; `key`: the sort key (before the
// game's -key >> 12); `corners` (modern). `range`: dropped by the writer's range check instead (a point past x ±400
// or its y limits; issue #2): off the 4:3 screen, its points can lie past what a VDP1 command's words hold, so it is
// kept for the modern renderer only (its camera corners), never as a wide walk command.
void dropped(bool slave, std::uint32_t counter, const std::int32_t (&xy)[8], std::uint16_t mode, std::uint16_t word6,
             std::uint8_t flag, std::uint32_t key, const Corners& corners = {}, bool range = false);
// The wide screen's test for a record the game dropped: within x -(176 + m) .. 175 + m (all four points past one edge
// drops) and the game's y edges.
bool wide_on_screen(const std::int32_t (&xy)[8]);

// Full draw distance (D0005 step 5, modern only): the course's cells (64 x 64, two record lists each) within `radius`
// cells of the view cell that the game's walks leave out (its 3 x 3 near cells, the slave's 11 x 11 window masked by
// a 4:3 view cone per yaw sector, the rim walk of view 8) are emitted by the host at seal: each record transformed by
// the camera matrix the slave's walk used and tested as the cached writers do (near depth, facing, the 0x97 rule),
// read only, drawn before the game's polygons (depth-tested). 0: off.
void set_far(int radius);
// Hooks: the slave's cell walk starts (0x06006cdc / 0x06006a9c: the camera matrix, the near depth and the flag word
// are taken), and a cell a walk drew (its index, row * 64 + column).
void course_view();
void cell_drawn(std::uint32_t cell);

// Best level of detail (D0005 step 5, modern only): a car the game draws at its middle or far model (0x0600b914 /
// 0x0600b6a0, the bits 0x40 / 0x20 of the object's byte +1, or every car in view 8) is drawn by the host at its near
// one instead: the shadow, the three pieces of 0x0600ac44 and the body, posed from a copy of the car's matrix and
// tested as the object projector does (read only); the game's records of the car are left out and the host's take the
// place of the first of them in the draw order.
void set_best_lod(bool on);
// Hooks around a car's model draw, after its matrix is posed: `slave` (the slave's stack 0x0608a52c, else the master's
// 0x06089edc), the object, and whether the game draws its near model (nothing to do then).
void car_begin(bool slave, std::uint32_t obj, bool near_model);
void car_end();
// A menu's car (the mission select's turning cars, 0x06010d94 / 0x06010f04): the records written between on and off
// are a car's parts (Polygon::car), as a race car's between car_begin and car_end.
void car_parts(bool on);
// Round wheels (modern; Stratos's, 2026-12-12/13): a car's wheel models (the hexagonal prisms the three pieces of
// 0x0600ac44 draw) are drawn with a 96-sided tread and caps at the radius the side's tyre texture covers, the side
// cut to an exact circle. Around one piece's listing (after its matrix is posed, `slave` as car_begin; `kind` the
// table entry, `flag` its flag word): when the piece holds a wheel the host draws the piece and the game's records of
// it are left out. Nothing when the host already draws the car (car_begin).
void piece_begin(bool slave, std::uint32_t kind, std::uint8_t flag);
void piece_end();
// Full draw distance's cars (D0005 step 5, modern with the draw distance on): the game draws no car past 120 units
// (0x0600d50c's Manhattan reach, flags 0x00e00000 of the object's word clear), where its course window ended. Called
// from the frame's draw pass (0x0600bffc) once the flags are set: the host poses each such car from the camera (its
// height from the collision face under it, as 0x06027ede finds it; its pitch and roll from its course record, its
// simulation leaving them stale) and draws it at the near model (best level of detail) or the far one, as a host car
// group. A car the game takes back is posed by the host on that field too (its step left its height at 0).
void cars_frame();
// The height a car is drawn at, at 60: the drawn road's under it, where the game's +0x14 is the collision face's
// (wide.cpp's height_on_road; rate::drawn_height asks for the cars that follow the course). +0x14 itself at the
// original tick.
std::int32_t car_height(std::uint32_t obj);

// The frame's command list was built (0x060078dc, after 0x06007bcc): seal the side records into it. `slave_from`:
// the master's record count before the merge (where the slave's records start; 600 or more: they were not merged).
void seal(std::uint32_t slave_from);

struct Command {
    std::array<std::uint8_t, 32> b{};  // VDP1 command words, big-endian (as in VRAM)
};
// A polygon of the modern capture: its command's words, its camera corners and its place in the shown list.
struct Polygon {
    Command command;
    Corners corners;
    std::uint32_t anchor = 0;  // the VRAM offset of the game command it is drawn with (its own, or the one it precedes)
    std::uint32_t order = 0;   // the draw order (the game's sorted order, side records in their places)
    // (round wheels, wide.cpp) A car wheel's side square cut to an exact circle: its radii in half the patch along
    // A->B and A->D (gfx::Vdp1Poly3D::disc), 0 none.
    float disc[2] = {0, 0};
    // A car's part: written between car_begin and car_end (the game's own records of a car, its wheels and shadow),
    // or the host's polygons of a car. The modern renderer decides between two car parts by depth, the game's order
    // only within kCarWindow (vdp1m.hlsl; Stratos's "Polygon fighting on close cars"): the game's one sort key a
    // polygon swapped the spoiler and the boot lid of car select's turning cars from field to field (owner,
    // 2026-12-13).
    bool car = false;
};
struct Frame {
    std::uint64_t serial = 0;
    std::uint32_t table = 0;   // the command table's VDP1 VRAM offset (0x06063f5c - 0x25c00000)
    std::uint32_t count = 0;   // the 3D commands after the set-up command (table + 0x20 ...)
    std::vector<std::uint8_t> scene;  // their 32-byte words as written (to match the shown list)
    // Side commands by the VRAM offset of the game command they precede (`before`) or follow (`after`, the last one).
    std::vector<std::pair<std::uint32_t, Command>> before, after;
    // The modern capture: every polygon in draw order; `modern_ok` false when a written record had no corners (a
    // writer without the hook: the frame is drawn by the wide walk instead).
    std::vector<Polygon> polygons;
    bool modern_ok = false;
    std::uint32_t far_count = 0;  // the first ones: the host's far cells (set_far)
};
// The last sealed frames, newest last (a few: the VDP1 shows a list a field or two after it was built).
const std::deque<Frame>& sealed();

}  // namespace spe::game::wide
