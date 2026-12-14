// 0x0600e000-0x0600efff.
#include <algorithm>
#include <array>

#include "game/functions.h"
#include "game/game.h"
#include "game/rate.h"
#include "game/select_textures.h"

namespace spe::game {

// 0x0600e060: the pit stop's object update: as 0x0600dfd0 with the crew's step 0x0602dc18 in place of the set-up, and
// the player's height +0x14 lifted by the jack (0x06033020) before the others (0x0600e0c0, a tail call).
void pit_stop_step();
void f_0600e060() {
    // At 60 (D0007 step 11) every sub-step, as the race's: the car by thirds, the camera script's moves by thirds and
    // its counts once a tick, the crew's scripts and frames once a tick with their poses between, the jack's easing
    // by its cube root, the other cars as 0x0600e0c0's. (Step 3 to 10 stepped it in whole ticks, drawn by thirds.)
    if (rate::thirds()) follow_none();
    pit_stop_step();
}

void pit_stop_step() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    G<ushort>(0x060786ca) = ushort(G<int>(0x0607ea98).get() >> 1);
    G<uint>(0x0607e940) = obj;
    G<uint>(0x0607e948) = 0x06078b68;
    f_0602dc18();
    G<uint>(0x060786b8) = uint(f_06006838(G<int>(obj + 0x10), G<int>(obj + 0x18)));
    f_06005ecc();
    f_06027ca4(Ptr<uint>(0x06063eb0), 0);
    f_06027ca4(Ptr<uint>(0x06063e9c), 1);
    f_06027ca4(Ptr<uint>(0x06063ed8), 2);
    f_06027ca4(Ptr<uint>(0x06063ec4), 3);
    f_06033020(Ptr<int>(obj + 0x14));
    f_0600e0c0();
}

// 0x0600e0c0: the other cars' frame step: unless 0x0607eae0 is set, for each object 1..count-1 (0x0607ea98) it becomes
// the current object (0x0607e940), runs 0x06030a06 and 0x06030ee0, then, if bit 0x8000 of 0x0607ebc4 is set, 0x0600e906,
// else 0x0600e71a and, for an object whose byte +1 has bit 0x80, 0x060061c8, 0x06027ca4 for the four tables at
// 0x06063eb0, 0x06063e9c, 0x06063ed8, 0x06063ec4 (indices 0..3) and 0x0603053c(1).
namespace {

// The pose words finish_thirds completes: positions, the body's height and the angles (kept within 16 bits, as the
// game keeps them).
struct PoseWord {
    std::uint32_t offset;
    bool angle;
};
constexpr PoseWord kPose[8] = {{0x10, false}, {0x14, false}, {0x18, false}, {0x1b4, false},
                               {0x1c, true},  {0x20, true},  {0x24, true},  {0x30, true}};

std::int32_t pose_add(std::int32_t v, std::int32_t d, bool angle) {
    const std::int32_t s = std::int32_t(std::uint32_t(v) + std::uint32_t(d));
    return angle ? std::int32_t(std::int16_t(s)) : s;
}

}  // namespace

// (Steps 3 to 10 stepped objects in whole ticks on sub-step 0 and moved their pose a third of the way each sub-step,
// keeping the tick's change in Machine::Rate::follow; since step 11 nothing does, every object steps every field.
// follow_none and finish_thirds keep the array cleared.)
void follow_none() {
    for (auto& f : rate::state().follow) f.fill(0);
}

// A scene change after sub-step 0 or 1 (the pause's Start, the goal, the pit lane): the followed poses and the
// effect sprites take the thirds still to come, so they end where the whole tick put the objects' state (the scene
// that comes next starts at sub-step 0). The rate's own sub, not rate::sub(): the scene word is the new scene's.
// Then the changes are cleared, so a scene that follows nothing (the pause) has none to finish.
void finish_thirds() {
    sat::Machine::Rate& r = rate::state();
    const std::uint32_t count = std::min<std::uint32_t>(G<uint>(0x0607ea98).get(), std::uint32_t(r.follow.size()));
    for (int sub = r.sub == 0 ? 3 : r.sub; sub <= 2; ++sub) {
        for (std::uint32_t i = 0; i < count; ++i) {
            const std::uint32_t obj = 0x06078900 + i * 0x268;
            for (int w = 0; w < 8; ++w)
                G<int>(obj + kPose[w].offset) =
                    pose_add(G<int>(obj + kPose[w].offset), rate::third_of(r.follow[i][w], sub), kPose[w].angle);
        }
        for (std::uint32_t k = 0; k < std::uint32_t(r.sprite_follow.size()); ++k)
            for (std::uint32_t w = 0; w < 8; ++w) {
                const std::uint32_t a = 0x06085490 + k * 0x18 + 8 + w * 2;
                G<ushort>(a) = ushort(G<ushort>(a).get() + rate::third_of(r.sprite_follow[k][w], sub));
            }
    }
    for (auto& f : r.follow) f.fill(0);
    for (auto& f : r.sprite_follow) f.fill(0);
}

namespace {
void other_cars_whole();
}  // namespace

uint f_0600e0c0() {
    if (G<uint>(0x0607eae0).get() != 0) return 0;
    // At 60 (D0007 step 9) the other cars take a real step every sub-step, as Stratos's: their motion (speed, lane,
    // heading, the move) by thirds, their 20 Hz bookkeeping (the counters, the scripts, the lane choices, the kick)
    // on sub-step 0, their contacts every step with the tick's losses paid once. The replay state (bit 0x8000 of
    // 0x0607ebc4: the course-line cars of 0x0600e906 in the attract and the intro) too (step 10: 0x0600c74e by
    // thirds), and the pit stop's (step 11).
    if (rate::thirds())
        for (std::uint32_t i = 1; i < std::uint32_t(rate::state().follow.size()); ++i) rate::state().follow[i].fill(0);
    other_cars_whole();
    return 0;
}

namespace {

void other_cars_whole() {
    for (std::uint32_t i = 1; i < G<uint>(0x0607ea98).get(); ++i) {
        G<uint>(0x0607e940) = 0x06078900 + i * 0x268;
        f_06030a06();
        f_06030ee0();
        if ((G<uint>(0x0607ebc4).get() & 0x8000) != 0) {
            f_0600e906();
        } else {
            f_0600e71a();
            if ((G<byte>(G<uint>(0x0607e940).get() + 1).get() & 0x80) != 0) {
                f_060061c8();
                f_06027ca4(Ptr<uint>(0x06063eb0), 0);
                f_06027ca4(Ptr<uint>(0x06063e9c), 1);
                f_06027ca4(Ptr<uint>(0x06063ed8), 2);
                f_06027ca4(Ptr<uint>(0x06063ec4), 3);
                f_0603053c(1);
            }
        }
    }
}

}  // namespace

// 0x0600e1d4: initialises the object at 0x0607e940 (its slot number at +4 picks its row in the 12-byte table at
// 0x06047de4): lap and speed settings (+0x1e8, +0x1ec the remainder 0x06035c2c, +0x1f0, +0x1e0, +0x210), its scale
// (+0x194, +0x198 by 16.16 multiplies), the "behind" flag +0x228, the steering target (+0x1f8, +0x1fc and the
// pointers +0xc, +0xe0, +0xe4 by course and slot parity), its position from the course line (0x0600ca96 into
// 0x06078680 -> +0x10, +0x18, then the face under it 0x06027ede and +0x1c..+0x24, +0x28, +0x30, +0x34, +0x1b0).
void f_0600e1d4() {
    const std::uint32_t obj = G<uint>(0x0607e940);
    const std::uint32_t course = G<uint>(0x0607ead8);
    G<uint>(obj + 0x244) = 0;
    const std::uint32_t slot = G<uint>(obj + 4);
    const std::uint32_t row = 0x06047de4 + slot * 12;
    const std::uint32_t grid = G<ushort>(row + 6).get();
    G<uint>(obj + 0x1f0) = grid;
    G<uint>(obj + 0x1e8) = grid;
    const int lap = f_06035c2c(G<int>(0x0607ea9c).get(), int(G<ushort>(0x0605a220 + course * 2).get() + grid));
    G<int>(obj + 0x1ec) = lap;
    G<uint>(obj + 0x1e0) = G<uint>(0x06085fd0 + std::uint32_t(G<ushort>(row + 4).get()) * 4);
    G<uint>(obj + 0x210) = G<ushort>(row + 8).get();
    std::uint32_t pick = std::uint32_t(G<byte>(0x06047dd0 + std::uint32_t(std::int8_t(course * 5)) + G<uint>(0x0605ad04)).get()) + G<uint>(0x0605ad00);
    if (G<byte>(0x06086030) != 0) pick = G<byte>(0x06047ddf + course);
    const uint a = f_06027552(G<int>(0x06047d8c + pick * 4).get(), G<int>(row).get());
    G<uint>(obj + 0x194) = a;
    G<uint>(obj + 0x198) = f_06027552(int(a), 0x372f);
    const int half = (G<int>(0x0607ea9c).get() + (G<int>(0x0607ea9c).get() < 0 ? 1 : 0)) >> 1;
    G<int>(obj + 0x228) = lap < half ? 0 : -1;
    G<uint>(obj + 0x1e4) = G<uint>(obj + 0x1ec);
    const std::uint32_t parity = slot & 1;
    if (course == 0) {
        if (parity == 0) {
            G<uint>(obj + 0x1fc) = 0x180;
            G<uint>(obj + 0xc) = 0x42000;
            G<uint>(obj + 0xe4) = 0x1a90;
            G<uint>(obj + 0xe0) = 0x1a90;
        } else {
            G<uint>(obj + 0x1fc) = 0x580;
            G<uint>(obj + 0xc) = 0x42e38;
        }
    } else {
        G<uint>(obj + 0x1fc) = parity == 0 ? 0x580 : 0x180;
        G<uint>(obj + 0xe4) = 0;
        G<uint>(obj + 0xe0) = 0;
    }
    G<uint>(obj + 0x1f8) = G<uint>(obj + 0x1fc);
    f_0600ca96(Ptr<int>(0x06078680));
    G<uint>(obj + 0x10) = G<uint>(0x06078680);
    G<uint>(obj + 0x18) = G<uint>(0x06078688);
    if (G<uint>(obj + 4) == 0 && course == 2) G<ushort>(0x0607868e) = 0x1ec0;
    const int cell = f_06006838(G<int>(obj + 0x10).get(), G<int>(obj + 0x18).get());
    SatStack frame;
    const auto face = frame.alloc<undefined2>(4);
    f_06027ede(cell, Ptr<int>(obj + 0x10), face);
    G<int>(obj + 0x1c) = G<short>(0x0607868c).get();
    G<int>(obj + 0x20) = G<short>(0x0607868e).get();
    G<int>(obj + 0x24) = G<short>(0x06078690).get();
    G<uint>(obj + 0x30) = G<uint>(obj + 0x20);
    G<uint>(obj + 0x34) = G<uint>(obj + 0x20);
    G<uint>(obj + 0x28) = G<uint>(obj + 0x20);
    G<uint>(obj + 0x1b0) = G<uint>(obj + 0x20);
}

// 0x0600e410: the player's object (0x0607e944, also made the current one 0x0607e940): its per-frame steps (0x060081f4,
// 0x060085b8, 0x06030a06, 0x06030ee0, 0x0600e71a), then +0xe0 and +0xe4 = the signed high half of (+0xc * 0x066505b3)
// in 16.16.
void f_0600e410() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    G<uint>(0x0607e940) = obj;
    f_060081f4();
    f_060085b8();
    f_06030a06();
    f_06030ee0();
    f_0600e71a();
    const int v = int(short(f_06027552(G<int>(obj + 0xc).get(), 0x066505b3) >> 16));
    G<int>(obj + 0xe4) = v;
    G<int>(obj + 0xe0) = v;
}

// 0x0600e4f2: the player's race step (0x0607e944, made current; 0x0607e948 = the ghost 0x06078b68; 0x06063f44 = the
// pad word 0x06063d9e): 0x060081f4, 0x060085b8, 0x06030a06, 0x06030ee0; during a scripted glide (0x060786bc counting
// down, no ghost) the position and yaw move by 0x060786c0 / 0x060786c4 / the halfword 0x060786c8 (the yaw also to
// +0x28, +0x30 and the camera 0x06063ef0), else the driving physics 0x0602ecf2 and the four wheel probes
// (0x06027ca4); either way the road cell 0x060786b8 (0x06006838) and 0x06005ecc. Then +0x1b0 = the yaw, 0x0600db64
// (the player 0x06078900 only), 0x0600da7c, 0x0600ce66, the wall contact 0x0603053c, 0x0600d780 (1 for the ghost),
// the course distance +0x1f4 = +0x228 * 0x0607ea9c + +0x1ec, 0x0600c994; 0x0600ea18 without the glide and ghost;
// the wrong-way check 0x0602d9f0 (a tail call) without the ghost and outside Saturn mode.
void f_0600e4f2() {
    G<ushort>(0x06063f44) = G<ushort>(0x06063d9e).get();
    const std::uint32_t obj = G<uint>(0x0607e944);
    G<uint>(0x0607e940) = obj;
    G<uint>(0x0607e948) = 0x06078b68;
    const int other = obj != 0x06078900 ? 1 : 0;
    f_060081f4();
    f_060085b8();
    f_06030a06();
    f_06030ee0();
    if (G<int>(0x060786bc).get() > 0 && G<byte>(0x06078635).get() == 0) {
        // At 60 (D0007) the glide back onto the course moves by thirds; its count drops on the tick's last step, so
        // every tick of it takes its three.
        if (!rate::thirds() || rate::sub() == 2) G<int>(0x060786bc) = G<int>(0x060786bc).get() - 1;
        G<int>(obj + 0x10) = G<int>(obj + 0x10).get() + rate::third(G<int>(0x060786c0).get());
        G<int>(obj + 0x18) = G<int>(obj + 0x18).get() + rate::third(G<int>(0x060786c4).get());
        const int yaw = G<int>(obj + 0x20).get() + rate::third(G<short>(0x060786c8).get());
        G<int>(obj + 0x20) = yaw;
        G<int>(obj + 0x30) = yaw;
        G<int>(obj + 0x28) = yaw;
        G<int>(0x06063ef0) = yaw;
        G<uint>(0x060786b8) = uint(f_06006838(G<int>(obj + 0x10), G<int>(obj + 0x18)));
        f_06005ecc();
    } else {
        f_0602ecf2();
        G<uint>(0x060786b8) = uint(f_06006838(G<int>(obj + 0x10), G<int>(obj + 0x18)));
        f_06005ecc();
        f_06027ca4(Ptr<uint>(0x06063eb0), 0);
        f_06027ca4(Ptr<uint>(0x06063e9c), 1);
        f_06027ca4(Ptr<uint>(0x06063ed8), 2);
        f_06027ca4(Ptr<uint>(0x06063ec4), 3);
    }
    G<uint>(obj + 0x1b0) = G<uint>(obj + 0x20).get();
    if (other == 0) f_0600db64();
    f_0600da7c();
    f_0600ce66();
    // At 60 (D0007 step 9) the wall contact runs every sub-step: found at the field the car reaches the wall, pushed
    // clear and turned along it there (geometric, whole); its speed loss and hit cue are the tick's, paid once a tick
    // (rate::pay_once), as a contact held over the tick pays once at 20 Hz.
    f_0603053c(0);
    f_0600d780(other);
    G<int>(obj + 0x1f4) = G<int>(obj + 0x228).get() * G<int>(0x0607ea9c).get() + G<int>(obj + 0x1ec).get();
    f_0600c994();
    if (G<int>(0x060786bc).get() <= 0 && G<byte>(0x06078635).get() == 0) f_0600ea18(int(obj));
    if (G<byte>(0x06078635).get() == 0 && G<byte>(0x06083255).get() == 0) f_0602d9f0();
}

// 0x0600e71a: one object's movement step (the current object 0x0607e940, cached): 0x06008318, 0x06008640, 0x0600d266,
// 0x0600c4f8, 0x0600c5d6; then the countdown +0x208 (when it reaches 0 the steering goal +0x1f8 is the halfword at
// +0x14 of the 24-byte record number +0x1e4 in the table +0x1e0, and +0x204 = 0x400); 0x0600ceba; and +0x1f4 =
// +0x228 * 0x0607ea9c + +0x1ec.
void f_0600e71a() {
    const std::uint32_t obj = G<uint>(0x0607e940);
    f_06008318();
    f_06008640();
    f_0600d266();
    f_0600c4f8();
    f_0600c5d6();
    // (At 60 the countdown on the tick's last sub-step, so all three read the tick's value, as the 20 Hz step does.)
    if (rate::last() && G<int>(obj + 0x208).get() > 0) {
        const int left = G<int>(obj + 0x208).get() - 1;
        G<int>(obj + 0x208) = left;
        if (left == 0) {
            G<int>(obj + 0x1f8) = G<short>(G<uint>(obj + 0x1e0).get() + G<uint>(obj + 0x1e4).get() * 0x18 + 0x14).get();
            G<uint>(obj + 0x204) = 0x400;
        }
    }
    f_0600ceba();
    G<int>(obj + 0x1f4) = G<int>(obj + 0x228).get() * G<int>(0x0607ea9c).get() + G<int>(obj + 0x1ec).get();
}

// 0x0600e906: a non-player car in the replay/attract state (bit 0x8000 of 0x0607ebc4): on course 0 (0x0607ead8) the
// course-line step 0x0600d266 and 0x0600c74e, +8 = the high half of +0xc * 0x480000, +0x30 = +0x20, the section update
// 0x0600ceba, +0x1f4 = +0x228 * lap length + +0x1ec and, at section 0, +0x21c = 0 and +0x204 = 0x200; on the other
// courses the speed +0xc is 0.
void f_0600e906() {
    const std::uint32_t obj = G<uint>(0x0607e940);
    if (G<uint>(0x0607ead8).get() != 0) {
        G<uint>(obj + 0xc) = 0;
        return;
    }
    f_0600d266();
    f_0600c74e();
    G<int>(obj + 8) = int(short(f_06027552(G<int>(obj + 0xc).get(), 0x480000) >> 16));
    G<uint>(obj + 0x30) = G<uint>(obj + 0x20).get();
    f_0600ceba();
    G<int>(obj + 0x1f4) = G<int>(obj + 0x228).get() * G<int>(0x0607ea9c).get() + G<int>(obj + 0x1ec).get();
    if (G<int>(obj + 0x1ec).get() == 0) {
        G<uint>(obj + 0x21c) = 0;
        G<uint>(obj + 0x204) = 0x200;
    }
}

// 0x0600e99c: the player during the intro (0x0607e944): 0x0600e906; on course 0 the engine pitch +0xe0 and +0xe4 =
// the high half of +0xc * 0x066505b3; at section 0 (+0x1ec) the lap state 0x0607ead0, +0x228 and +0x21c cleared.
void f_0600e99c() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    f_0600e906();
    if (G<uint>(0x0607ead8).get() == 0) {
        const int pitch = short(f_06027552(G<int>(obj + 0xc).get(), 0x066505b3) >> 16);
        G<int>(obj + 0xe4) = pitch;
        G<int>(obj + 0xe0) = pitch;
    }
    if (G<uint>(obj + 0x1ec).get() == 0) {
        G<uint>(0x0607ead0) = 0;
        G<uint>(obj + 0x228) = 0;
        G<uint>(obj + 0x21c) = 0;
    }
}

// 0x0600ea18 (r4 = the object): the stuck check: with no probe face (+0x120..+0x12c all 0) or all four on flag 0x80,
// or after 160 frames (0x0605a228 counts) with no probe on flags 0x33, the car is put back on the course line: the
// 16-frame move 0x060786bc with the steps 0x060786c0 / 0x060786c4 (to the section's point 3, / 16) and the turn
// 0x060786c8 (halfword, to the road direction, / 16); the speed +0xc, +8, the revs +0xe0 / +0xe4 cleared and the
// probe words +0x120..+0x12c set to 1. A probe on flags 0x33 resets the count.
void f_0600ea18(int obj_) {
    const std::uint32_t obj = std::uint32_t(obj_);
    const std::uint32_t f0 = G<uint>(obj + 0x120), f1 = G<uint>(obj + 0x124);
    const std::uint32_t f2 = G<uint>(obj + 0x128), f3 = G<uint>(obj + 0x12c);
    const std::uint32_t any = f0 | f1 | f2 | f3;
    if (any != 0 && ((f0 & f1 & f2 & f3) & 0x80) == 0) {
        if ((any & 0x33) != 0) {
            G<uint>(0x0605a228) = 0;
            return;
        }
        if (!rate::full()) return;  // (a count of ticks: sub-step 0 at 60, D0007)
        const int n = G<int>(0x0605a228).get() + 1;
        G<int>(0x0605a228) = n;
        if (n < 0xa0) return;
    }
    G<uint>(0x0605a228) = 0;
    const std::uint32_t p = (G<uint>(obj + 0x1ec).get() * 8 + 3) * 16 + G<uint>(0x0607eb88).get();
    G<uint>(0x060786bc) = 0x10;
    G<int>(0x060786c0) = (G<int>(p).get() - G<int>(obj + 0x10).get()) >> 4;
    G<int>(0x060786c4) = (G<int>(p + 4).get() - G<int>(obj + 0x18).get()) >> 4;
    G<short>(0x060786c8) = short(int(std::int16_t(G<short>(p + 10).get() * 4 - G<int>(obj + 0x30).get())) >> 4);
    G<uint>(obj + 0xc) = 0;
    G<uint>(obj + 8) = 0;
    G<uint>(obj + 0xe0) = 0;
    G<uint>(obj + 0xe4) = 0;
    for (std::uint32_t k = 0; k < 4; ++k) G<uint>(obj + 0x120 + k * 4) = 1;
}

// 0x0600eb14: race state reset: the 0x1810 words at 0x06078900 cleared, the sub-resets (0x06026e02, 0x060270c6,
// 0x0600629c), the four words at 0x06078a20 set to 1 and the race's counters and flags cleared (0x06078654 set to 5),
// then the object set-up (0x06021450) and, as a tail call, 0x06018634.
void f_0600eb14() {
    for (std::uint32_t i = 0; i < 0x1810; ++i) G<uint>(0x06078900 + i * 4) = 0;
    f_06026e02();
    f_060270c6();
    f_0600629c();
    G<uint>(0x06078a20) = 1;
    G<uint>(0x06078a24) = 1;
    G<uint>(0x06078a28) = 1;
    G<uint>(0x06078a2c) = 1;
    G<ushort>(0x06063f46) = 0;
    G<uint>(0x0607eae4) = 0;
    G<uint>(0x0607eae8) = 0;
    G<uint>(0x0607eaec) = 0;
    G<uint>(0x0607ebd0) = 0;
    G<uint>(0x0607ebf4) = 0;
    G<byte>(0x06078654) = 5;
    G<uint>(0x0605a1c4) = 0;
    G<uint>(0x06082a30) = 0;
    G<uint>(0x0607eabc) = 0;
    G<uint>(0x0607eac0) = 0;
    G<byte>(0x06083260) = 0;
    G<byte>(0x06082a26) = 0;
    G<uint>(0x060788fc) = 0;
    G<uint>(0x06082a38) = 0;
    G<byte>(0x06083261) = 0;
    G<uint>(0x0608325c) = 0;
    G<uint>(0x06083258) = 0;
    G<uint>(0x0605a21c) = 0;
    G<ushort>(0x06086058) = 0;
    G<byte>(0x0608605a) = 0;
    G<byte>(0x0605de3c) = 0;
    G<uint>(0x060786a8) = 0;
    G<uint>(0x060786bc) = 0;
    G<byte>(0x06085fcc) = 0;
    G<byte>(0x06087060) = 0;
    for (std::uint32_t a = 0x0602fd98; a <= 0x0602fda0; a += 2) G<ushort>(a) = 0;
    f_06021450();
    f_06018634();
}

// 0x0600ec78: the selection screens' set-up (scene 12, after the VDP1 reset 0x0600a0c0): both frame buffers cleared
// (0x0600a140); the pointers 0x06078880..0x06078890 into the VDP1 table's page (0x06059ffc * 8 + 0x40, + 0x100,
// + 0x3c0, + 0x3e0, + 0x400); the texture entries reset (count 0x0606a4f4 = 0, slot offset 0x0606a4ec = 0x20d8);
// TEX_PL.BIN loaded (0x06012e00) with vblank-in, vblank-out and the SMPC masked; the frame's first commands (0x60 bytes
// of 0x0605a018 by DMA, count 0x0605a008 = 3, an end command after them); the screens' texture entries unpacked from
// 0x002a0000 (0x06007658) and their copies (0x06007540), entries 0x101-0x103 and their copies 0x104-0x106; the
// fade colour word 0x8000 (0x06036e90), 0x060149e0, the screens reset (0x0600a026), 0x0601d2dc, the colours
// (0x0602761e, by the CPU), and 0x0605aaa0, 0x0607887f cleared, flag 0x40000000 in 0x0605b6d8 and a frame waited.
void f_0600ec78() {
    f_0600a140();
    const std::uint32_t page = G<uint>(0x06059ffc).get() * 8 + G<uint>(0x06063f5c).get();
    G<uint>(0x06078884) = page + 0x40;
    G<uint>(0x06078880) = page + 0x100;
    G<uint>(0x06078888) = page + 0x3c0;
    G<uint>(0x0607888c) = page + 0x3e0;
    G<uint>(0x06078890) = page + 0x400;
    G<uint>(0x0606a4f4) = 0;
    G<uint>(0x0606a4ec) = 0x20d8;
    call(G<uint>(0x06000344), 0xffffffff, 0x83);  // BIOS SCU mask: mask vblank-in, vblank-out and SMPC
    f_06012e00();
    call(G<uint>(0x06000344), 0xffffff7c, 0);  // BIOS SCU mask: unmask vblank-in, vblank-out and SMPC
    f_0602766c(G<uint>(0x06063f5c).get(), 0x0605a018, 0x60);
    G<uint>(0x0605a008) = 3;
    G<ushort>(G<uint>(0x06063f5c).get() + 0x60) = 0x8000;
    G<ushort>(0x06089e44) = 0;
    // The entries and their copies (select_textures.h).
    for (const SelectEntry& e : kSelectEntries) f_06007658(e.index, e.size, e.value, 0x002a0000 + e.data);
    G<ushort>(0x06089e46) = 1;
    for (const SelectCopy& c : kSelectCopies) f_06007540(c.index, c.source, c.value);
    f_06007658(0x101, 0xb40, 0x78, 0x002a4b46);
    f_06007658(0x102, 0xb40, 0x7c, 0x002a5313);
    f_06007658(0x103, 0xb40, 0x80, 0x002a5b86);
    f_06007540(0x104, 0x101, 0x84);
    f_06007540(0x105, 0x102, 0x88);
    f_06007540(0x106, 0x103, 0x8c);
    G<ushort>(0x06086028) = 0x8000;
    f_06036e90(0x25f00ffe, 1, 0x06086028);
    f_060149e0();
    f_0600a026();
    f_0601d2dc();
    f_0602761e(0x25f00060, 0x060484ec, 0xc0);
    f_0602761e(0x25f00460, 0x060484ec, 0xc0);
    f_0602761e(0x25f00520, 0x0604870c, 0x20);
    f_0602761e(0x25f00540, 0x0604870c, 0x20);
    f_0602761e(0x25f001a0, 0x0604842c, 0x40);
    f_0602761e(0x25f007a0, 0x0604842c, 0x40);
    f_0602761e(0x25f001e0, 0x0604846c, 0x20);
    f_0602761e(0x25f007e0, 0x0604846c, 0x20);
    f_0602761e(0x25f005a0, 0x0605ca5c, 0x40);
    f_0602761e(0x25f00000, 0x0604814c, 0x60);
    f_0602761e(0x25f00600, 0x0604814c, 0x60);
    f_0602761e(0x25f006a0, 0x060484cc, 0x20);
    f_0602761e(0x25f00120, 0x060487ac, 0x80);
    f_0602761e(0x25f00720, 0x060487ac, 0x80);
    f_0602761e(0x25f00680, 0x060487cc, 0x20);
    f_0602761e(0x25f00140, 0x060487cc, 0x20);
    f_0602761e(0x25f000c0, 0x060483ec, 0x20);
    f_0602761e(0x25f006c0, 0x060483ec, 0x20);
    G<ushort>(0x0605aaa0) = 0;
    G<byte>(0x0607887f) = 0;
    G<uint>(0x0605b6d8) |= 0x40000000;
    f_06026ce0();
    G<uint>(0x06059f44) = 0;
}

}  // namespace spe::game
