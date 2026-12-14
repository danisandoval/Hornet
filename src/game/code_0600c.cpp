// 0x0600c000-0x0600cfff.
#include <algorithm>
#include <cmath>

#include "game/fine.h"
#include "game/functions.h"
#include "game/rate.h"
#include "game/wide.h"

namespace spe::game {

// 0x0600c170: the slave's job for the frame (posted by 0x0600bffc, run where it is posted). The cache clear 0x0603c000,
// then 0x0600afb2, or 0x0600b340 while the byte 0x06083255 is set; 0x0600b914; then 0x06006a9c when 0x06063e1c + 0x06063e20
// is 8, else 0x06006cdc (its result is the job's). The done counter 0x06059f4c takes 0x06059f40, and the slave's done
// flag 0x21800000 is set to 0xffff.
undefined4 f_0600c170() {
    f_0603c000();
    if (G<byte>(0x06083255).get() == 0) f_0600afb2();
    else f_0600b340();
    f_0600b914();
    const int a = G<int>(0x06063e1c).get() + G<int>(0x06063e20).get();
    const undefined4 result = a == 8 ? undefined4(f_06006a9c()) : undefined4(f_06006cdc());
    G<uint>(0x06059f4c) = G<uint>(0x06059f40).get();
    G<ushort>(0x21800000) = 0xffff;
    return result;
}

// 0x0600c218: the pit stop's drawing pass (scenes 0x1c / 0x1d), 0x0600bffc's shape without its options: the matrix
// stack pointer 0x0608a52c up 0x30 with the current matrix copied there, the course-line display 0x0600d31c, the slave
// job 0x0600c286 posted (0x06063574 and the write 0x21000000; run where it is posted, decision 0001, its pointer then
// cleared as the slave's idle loop does), the master's share (0x060058fa, 0x06006868, 0x0601bdec), the wait on bit
// 0x80 of 0xfffffe11 (already done) and its flags cleared, 0x0603c000, the matrix pointer back down. The load counter
// 0x0605a1dd and the share 0x06078664 are left as they are.
void f_0600c218() {
    fine::DrawScope draw;  // (exact turns in the enhanced picture: game/fine.h)
    const std::uint32_t top = G<uint>(0x0608a52c).get() + 0x30;
    G<uint>(0x0608a52c) = top;
    f_06027630(int(top), int(G<uint>(0x06089edc).get()), 0x30);
    f_0600d31c();
    G<uint>(0x06063574) = 0x0600c286;
    G<ushort>(0x21000000) = 0xffff;
    call(0x0600c286);  // the slave job, run where it is posted
    G<uint>(0x06063574) = 0;
    f_060058fa();
    f_06006868();
    f_0601bdec();
    G<byte>(0xfffffe11) = byte(G<byte>(0xfffffe11).get() & 0x0f);
    f_0603c000();
    G<uint>(0x0608a52c) = G<uint>(0x0608a52c).get() - 0x30;
}

// 0x0600c286: the slave's job in the pit (posted by 0x0600c218): the cache clear 0x0603c000, 0x0600afb2, then by the
// crew's state 0x06082a26 the cell walk 0x06006cdc (0) or 0x06006a9c (1), none otherwise; the done flag 0x21800000.
void f_0600c286() {
    f_0603c000();
    f_0600afb2();
    const std::uint8_t crew = G<byte>(0x06082a26);
    if (crew == 0) f_06006cdc();
    else if (crew == 1) f_06006a9c();
    G<ushort>(0x21800000) = 0xffff;
}

// 0x0600c302: the player's engine during the standing start (0x0607e944): the pitch +0xe0 and +0xe4 = 32 x the
// revs +0x68; the timers +0x172 and +0x174 count down; with no gear change (+0xdc clear), revs from 0xe6 start
// +0x172 = 18 (+0x174 = 0), and with the accelerator +0x84 at 0x8c or more, revs 0x9c..0xe5 start +0x174 = 18
// (+0x172 = 0).
void f_0600c302() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    const int pitch = G<int>(obj + 0x68).get() << 5;
    G<int>(obj + 0xe4) = pitch;
    G<int>(obj + 0xe0) = pitch;
    if (rate::full()) {  // (counts of ticks: sub-step 0 at 60, D0007)
        if (G<short>(obj + 0x172).get() > 0) G<short>(obj + 0x172) = short(G<short>(obj + 0x172).get() - 1);
        if (G<short>(obj + 0x174).get() > 0) G<short>(obj + 0x174) = short(G<short>(obj + 0x174).get() - 1);
    }
    if (G<short>(obj + 0xdc).get() != 0) return;
    const int revs = G<int>(obj + 0x68);
    if (revs > 0xe5) {
        G<short>(obj + 0x172) = 18;
        G<short>(obj + 0x174) = 0;
        return;
    }
    if (G<int>(obj + 0x84).get() < 0x8c) return;
    if (revs > 0x9b && revs < 0xe6) {
        G<short>(obj + 0x172) = 0;
        G<short>(obj + 0x174) = 18;
    }
}

// 0x0600c3a8: the view buttons (pad edges `edge`): with the four direct buttons configured (0x0607865e = 0x8000)
// 0x06078656/58/5a/5c pick the view 0x06063e20 = 0/1/2/3 (1 not in Saturn mode 0x06083255); otherwise 0x0607865e
// steps the view in (by 2 from view 2 in Saturn mode) above 0 and 0x06078660 out below the limit byte 0x06078662 (by
// 2 from 0 in Saturn mode). Replaying a ghost without one recorded (0x06078635 clear, 0x0607ed8c set), 0x0605a016 = 3
// when 0x06063e1c + the view is above 6, else 4.
void f_0600c3a8(ushort edge) {
    const std::uint32_t e = edge;
    const bool saturn = G<byte>(0x06083255).get() != 0;
    const std::uint32_t view = G<uint>(0x06063e20);
    if (G<ushort>(0x0607865e).get() == 0x8000) {
        if ((e & G<ushort>(0x06078656).get()) != 0)
            G<uint>(0x06063e20) = 0;
        else if ((e & G<ushort>(0x06078658).get()) != 0) {
            if (!saturn) G<uint>(0x06063e20) = 1;
        } else if ((e & G<ushort>(0x0607865a).get()) != 0)
            G<uint>(0x06063e20) = 2;
        else if ((e & G<ushort>(0x0607865c).get()) != 0)
            G<uint>(0x06063e20) = 3;
    } else if ((e & G<ushort>(0x0607865e).get()) != 0 && view > 0) {
        G<uint>(0x06063e20) = view - ((saturn && view == 2) ? 2 : 1);
    } else if ((e & G<ushort>(0x06078660).get()) != 0 &&
               view < std::uint32_t(int(std::int8_t(G<byte>(0x06078662).get())))) {
        G<uint>(0x06063e20) = view + ((saturn && view == 0) ? 2 : 1);
    }
    if (G<byte>(0x06078635).get() == 0 && G<ushort>(0x0607ed8c).get() != 0)
        G<ushort>(0x0605a016) = G<uint>(0x06063e1c).get() + G<uint>(0x06063e20).get() > 6 ? 3 : 4;
}

// 0x0600c4f8: the current object's speed (+0xc, and +8 its 16.16 high half scaled by 0x480000 for the gear): the timer
// halfword +0xd4 counts down; unless bit 0x8000 of 0x0607ebc4 is set, the acceleration +0xfc is -0xfae (while +0xbc is
// positive or +0xb8 is set) or the smaller of the headroom to the limit +0x194 and half of the drag curve value
// ((tables at 0x060477ec / 0x060454cc by +8) - 0x1400000, scaled by 1 and by +0x198), never below -0xfae; +0xc moves by
// it (not below 0) and +8 = the signed high half of +0xc * 0x480000.
// At 60 (D0007 step 9: the other cars step every sub-step) the count and the acceleration are the tick's, on sub-step 0
// (from the state the tick starts with, as the 20 Hz step reads it); the speed takes a third of it each step.
void f_0600c4f8() {
    const std::uint32_t obj = G<uint>(0x0607e940);
    if (rate::full() && G<short>(obj + 0xd4).get() > 0) G<short>(obj + 0xd4) = short(G<short>(obj + 0xd4).get() - 1);
    if ((G<uint>(0x0607ebc4).get() & 0x8000) != 0) return;
    constexpr int kBrake = -0xfae;
    if (!rate::full()) {
    } else if (G<int>(obj + 0xbc).get() > 0 || G<uint>(obj + 0xb8).get() != 0) {
        G<int>(obj + 0xfc) = kBrake;
    } else {
        const std::uint32_t speed = G<uint>(obj + 8);
        const int curve = G<int>(0x060477ec + speed * 4).get() - G<int>(0x060454cc + speed * 4).get() + int(0xfec00000u);
        const int drag = int(f_06027552(int(f_06027552(curve, 1)), G<int>(obj + 0x198).get()));
        const int half = drag >> 1;
        const int room = G<int>(obj + 0x194).get() - G<int>(obj + 0xc).get();
        if (room < kBrake) G<int>(obj + 0xfc) = kBrake;
        else if (half >= room) G<int>(obj + 0xfc) = room;
        else G<int>(obj + 0xfc) = half;
    }
    const int speed = G<int>(obj + 0xc).get() + rate::third(G<int>(obj + 0xfc).get());
    G<int>(obj + 0xc) = speed > 0 ? speed : 0;
    G<int>(obj + 8) = int(short(f_06027552(G<int>(obj + 0xc).get(), 0x480000) >> 16));
}

namespace {

// The speed the current tick ends with: +0xc plus the parts of the acceleration +0xfc still to come (at 60; +0xc
// itself at the original rate). The 20 Hz step moves by the speed after the tick's change, so a move by thirds of this
// adds up to the tick's (D0007's "the move adds up to v0 + a", for the other cars).
int speed_end(std::uint32_t obj) {
    const int v = G<int>(obj + 0xc).get();
    if (!rate::thirds() || (G<uint>(0x0607ebc4).get() & 0x8000) != 0) return v;
    int rest = 0;
    for (int s = rate::sub() + 1; s <= 2; ++s) rest += rate::third_of(G<int>(obj + 0xfc).get(), s);
    return std::max(0, v + rest);
}

// The object's move along the direction (+0x18c, +0x190) by the tick's end speed: a third of it a step at 60.
std::int32_t g_arc_gain = 0;  // the arc's extra way this step, 16.16 (arc_turn, set by 0x0600c8cc for its object)
void move_by(std::uint32_t obj) {
    int v = speed_end(obj);
    if (rate::thirds() && g_arc_gain != 0) v += int(f_06027552(v, g_arc_gain));
    G<int>(obj + 0x10) = G<int>(obj + 0x10).get() + rate::third(int(f_06027552(v, G<int>(obj + 0x18c).get())));
    G<int>(obj + 0x18) = G<int>(obj + 0x18).get() + rate::third(int(f_06027552(v, G<int>(obj + 0x190).get())));
}

// The lane +0x1fc's step towards its goal +0x1f8 by `step` a tick: it snaps to the goal within 8 (tested on sub-step 0,
// from the tick's start, as the 20 Hz step tests it), else moves by the step; at 60 by thirds of it, never past the
// goal.
void lane_step(std::uint32_t obj, int step) {
    const int diff = G<int>(obj + 0x1f8).get() - G<int>(obj + 0x1fc).get();
    if (rate::full() && diff < 8 && diff > -8) {
        G<uint>(obj + 0x1fc) = G<uint>(obj + 0x1f8).get();
        return;
    }
    int d = rate::third(diff > 0 ? step : -step);
    if (rate::thirds()) d = diff > 0 ? std::min(d, diff) : std::max(d, diff);
    G<int>(obj + 0x1fc) = G<int>(obj + 0x1fc).get() + d;
}

// The pitch and roll a course-following car's own ease towards at 60 (D0007 step 14). The game's are its course's,
// one value a section: the section's lane point's (0x0600ca96: the slot's +8 and +12) or the course record's
// (0x0600cc38: +0xc and +0x10), held until the car is past the next record's line and then the next value, eased
// by half a tick (0x0600c7d4). On the oval's banking the values step by 1 to 6 degrees, so a car's tilt went
// in bursts (1.4 degrees in the first field, a tenth of that by the section's end), and the attract's and the race
// intro's key camera, fixed to a car's frame (0x0600553c), swung with it. At 60 the value is read where the car
// is: between the line it is past and the one ahead (0x0600cd40's lines: the record's point +0 / +4 across its
// direction +0xe), the values of the two sections around it blended by the way gone, so that the middle of a
// section has the game's own value. From the game's words only (no host state). False when the lines do not tell
// (the game's value then).
int g_tilt_source = 0;  // which reader filled the position record 0x06078680: 1 0x0600ca96, 2 0x0600cc38

// Where the object is between the line of the course record it is past and the line of the one ahead (+0x1e4).
struct Way {
    std::uint32_t table = 0;  // the records (+0x1e0)
    std::int64_t last = 0;    // the last record's number (0x0607ea9c)
    std::int64_t at = 0;      // the record ahead (+0x1e4)
    double gone = 0;          // the way gone since the line before (16.16)
    double length = 0;        // the way from that line to the one ahead
    std::uint32_t wrap(std::int64_t i) const { return std::uint32_t(((i % (last + 1)) + last + 1) % (last + 1)); }
};
bool course_way(std::uint32_t obj, Way& w) {
    w.table = G<uint>(obj + 0x1e0).get();
    w.last = G<int>(0x0607ea9c).get();
    w.at = G<uint>(obj + 0x1e4).get();
    if (w.table == 0 || w.last <= 0 || w.at > w.last) return false;
    // The distance still to go to record i's line (below 0 once past it), along its direction.
    const auto ahead = [&](std::uint32_t i) {
        const std::uint32_t rec = w.table + i * 0x18;
        const double x = double(G<int>(obj + 0x10).get()) - double(G<int>(rec).get());
        const double z = double(G<int>(rec + 4).get()) - double(G<int>(obj + 0x18).get());
        const double dir = double(int(G<short>(rec + 0xe).get()) * 4) * (3.14159265358979323846 / 32768.0);
        return x * std::sin(dir) + z * std::cos(dir);
    };
    const double to_go = std::max(0.0, ahead(std::uint32_t(w.at)));
    w.gone = std::max(0.0, -ahead(w.wrap(w.at - 1)));
    w.length = to_go + w.gone;
    return w.length >= 65536.0;
}

bool course_tilt(std::uint32_t obj, int source, int& pitch, int& roll) {
    Way w;
    if (!course_way(obj, w)) return false;
    const std::uint32_t table = w.table;
    const std::int64_t at = w.at;
    const double gone = w.gone, length = w.length;
    const auto wrap = [&](std::int64_t i) { return w.wrap(i); };
    // In record numbers: approaching the line of record `at`, the game holds record at + 1's value (0x0600cc38), from
    // the step after the one that finds the car past the line before, or the value of record at's section
    // (0x0600ca96: the next tick's 0x0600cd40 takes the record's cell to +0x184 and 0x0600ceba gives its section,
    // read a step later still: 4 fields after the line). The way gone is counted from there.
    const double late = double(source == 2 ? 1 : 4) * double(speed_end(obj)) / 3.0;
    const double r = double(at) + (source == 2 ? 0.5 : -0.5) + (gone - late) / length;
    const std::int64_t i0 = std::int64_t(std::floor(r));
    const double t = r - double(i0);
    const auto value = [&](std::int64_t i, int& p, int& q) {
        const std::uint32_t rec = table + wrap(i) * 0x18;
        if (source == 2) {
            p = G<short>(rec + 0xc).get(), q = G<short>(rec + 0x10).get();
            return;
        }
        const std::uint32_t section = G<ushort>(std::uint32_t(G<ushort>(rec + 0x16).get()) * 4 + G<uint>(0x0607eb84).get()).get();
        const std::uint32_t entry = (G<uint>(obj + 0x1fc).get() & 0xffff) >> 8;
        const std::uint32_t slot = (entry + section * 8) * 0x10 + G<uint>(0x0607eb88).get();
        p = G<short>(slot + 8).get(), q = G<short>(slot + 12).get();
    };
    int p0, q0, p1, q1;
    value(i0, p0, q0);
    value(i0 + 1, p1, q1);
    const auto blend = [&](int a, int b) {
        return int(std::int16_t(a + int(std::lround(double(std::int16_t(b - a)) * t))));
    };
    pitch = blend(p0, p1), roll = blend(q0, q1);
    return true;
}

// The course-line cars' drawn yaw at 60 (D0007 step 12). Their heading +0x28 points at the aim point of their course
// section (0x0600ca96, in the car's lane), so it turns by the corner's whole angle (512 to 2300) when the section moves
// on (+0x1ec, when the car is 60-90% of the way there), turning at most 0x200 a field (0x0600c8cc), and stays still
// between: at 60 a bend's corners came as 4 or 5 fields of fast turn, then 7 or 8 of none, and the race intro's key
// camera, fixed to the car (0x0600553c), turned the view in those bursts. The drawn yaw goes through each corner over
// the time the car spends in a section instead: when the section moves on, it blends from the yaw it was drawn at
// to the game's live yaw over as many fields as the last section took (3 to 30), so a bend of even corners turns at
// a steady rate, and after it the drawn yaw is the game's. The game's +0x20 stays the original's (the hand-over to
// the driving physics, +0x30, the logic). Host side, drawing only: a rewind (the triple test) starts it afresh.
struct DrawnYaw {
    std::uint64_t field = ~std::uint64_t(0);  // the field it was set in
    int yaw = 0;                              // the yaw drawn
    int section = -1;                         // the section at the last change
    std::uint64_t change = 0;                 // the field the section last moved on
    int span = 0;                             // the blend's fields (0: none yet)
    int from = 0;                             // the drawn yaw at the change
};
DrawnYaw g_drawn_yaw[40];

int course_drawn_yaw(DrawnYaw& d, std::uint32_t obj) {
    const std::uint64_t field = sat::machine().field;
    const int yaw = G<int>(obj + 0x20);
    const int section = G<int>(obj + 0x1ec);
    const bool fresh = d.field == ~std::uint64_t(0) || field < d.field || field > d.field + 3;
    if (fresh) {
        d = DrawnYaw{};
        d.section = section;
        d.change = field;
        return yaw;
    }
    if (section != d.section) {
        const std::uint64_t took = field - d.change;
        d.span = took >= 3 && took <= 30 ? int(took) : 0;
        d.from = d.yaw;
        d.section = section;
        d.change = field;
    }
    if (d.span == 0) return yaw;
    const std::uint64_t in = field - d.change + 1;  // (the change's own field turns too, a first step)
    if (in >= std::uint64_t(d.span)) return yaw;
    // Towards where the game's turn goes: the direction to the aim point 0x06078680 (0x0600c8cc's angle, which +0x28
    // reaches within 0x200 a field), with the record's turn +0x20 - +0x28 (0x0600c7d4) on it.
    const int aim = int(std::int16_t(-f_0602744c(G<int>(0x06078680).get() - G<int>(obj + 0x10).get(),
                                                 G<int>(0x06078688).get() - G<int>(obj + 0x18).get())));
    const int section_forced = section > 45 && section < 60 ? 0x4000 : aim;  // (as 0x0600c74e)
    const int goal = int(std::int16_t(section_forced + int(std::int16_t(yaw - G<int>(obj + 0x28).get()))));
    const int left = int(std::int16_t(goal - d.from));
    return int(std::int16_t(d.from + int(std::int64_t(left) * std::int64_t(in) / d.span)));
}

// The computer cars' drawn yaw at 60 (the owner, 2026-12-13: "cars don't follow a line and jump position slightly
// from frame to frame ... it happens with all the cars in every scene"). Past their gate (the flags 0x00e00000 of the
// object's word clear) 0x0600c5d6 sets the heading +0x20 to the course record's +0xe, the section's own direction:
// it holds, then turns by the whole corner (1092 and more) when the record moves on, and by up to 6300 where the car
// crosses the gate. The original draws none of those cars; at 60 with the full draw distance they are on screen and
// their bodies snapped round every few fields while they moved on a smooth line. The drawn yaw there eases towards
// the car's travel (+0x28) by the gated heading's own law (0x0600c7d4, on the position record 0x06078680); once the
// car is gated again the game's heading, started from the section's, eases by that same law towards the same point,
// so the drawn one keeps to it until the game's meets it (within 16) and from then on is the game's. Host side,
// drawing only.
struct FarYaw {
    std::uint64_t field = ~std::uint64_t(0);  // the field it was set in
    int yaw = 0;                              // the yaw drawn
    bool synced = false;                      // the drawn yaw is the game's
};
FarYaw g_far_yaw[40];

void far_drawn_yaw(std::uint32_t obj) {
    const std::uint32_t i = (obj - 0x06078900u) / 0x268u;
    if (i >= 40) return;
    FarYaw& f = g_far_yaw[i];
    const std::uint64_t field = sat::machine().field;
    const int game = int(std::int16_t(G<int>(obj + 0x20).get()));
    const bool gated = (G<uint>(obj).get() & 0x00e00000) != 0;
    const bool fresh = f.field == ~std::uint64_t(0) || field < f.field || field > f.field + 3;
    f.field = field;
    if (fresh || (gated && f.synced)) {
        f.yaw = game;
        f.synced = gated;
        return;
    }
    f.synced = false;
    // (0x0600c7d4's step at 60: the easing share by the speed, towards +0x28 and the record's turn.)
    const std::uint32_t rec = 0x06078680;
    const int speed = G<int>(obj + 8).get();
    const int shift = speed > 0x118 ? 3 : speed > 0xfa ? 2 : speed > 0xdc ? 1 : 0;
    const int add = -int(G<short>(rec + 0x12).get()) >> 2;
    const int target = int(std::int16_t(G<int>(obj + 0x28).get() + add * (1 << shift)));
    f.yaw = int(std::int16_t(f.yaw + rate::ease(0x10000 >> shift, int(std::int16_t(target - f.yaw)))));
    const int d = int(std::int16_t(game - f.yaw));
    if (gated && d <= 16 && d >= -16) {
        f.yaw = game;
        f.synced = true;
    }
}

}  // namespace

int rate::drawn_height(std::uint32_t obj) {
    const std::uint32_t i = (obj - 0x06078900u) / 0x268u;
    const std::uint64_t field = sat::machine().field;
    if (i < 40 && thirds() && (g_drawn_yaw[i].field == field || g_far_yaw[i].field == field)) return wide::car_height(obj);
    return G<int>(obj + 0x14);
}

int rate::drawn_yaw(std::uint32_t obj) {
    const std::uint32_t i = (obj - 0x06078900u) / 0x268u;
    if (i < 40 && g_drawn_yaw[i].field == sat::machine().field) return g_drawn_yaw[i].yaw;
    if (i < 40 && g_far_yaw[i].field == sat::machine().field) return g_far_yaw[i].yaw;
    return G<int>(obj + 0x20);
}

// 0x0600c5d6: places the current object (0x0607e940) on the course: `rec` = the record from 0x0600cd40 + 0x18. The
// course-line position at 0x06078680 comes from 0x0600ca96 when the state 0x06087804 is 2 or +0x1bc / +0xb8 are
// positive; else, with flag 0x08 of the player's byte +3 and +0x208 and flag 0x20 of the byte +0x161 clear, from
// 0x0600cf58 (while 0x0607ebdc <= 10 and +0x204 < 0x66) then 0x0600cc38, or while +0x204 is positive it is lowered by
// 2, 0x0600ca96 runs and 0x0607ebdc counts up; otherwise 0x0600cc38. In state 3 +0x194 = rec +0x20 * +0x198 (16.16).
// Then 0x0600c8cc. Without the flags 0x00e00000 of the word at the object: +0x20 = the position record's +0xe halfword,
// the direction (0x06027358 of -(+0x28)) is put in +0x18c / +0x190, +0x10 and +0x18 advance by +0xc times them and
// +0x14 = 0. With them: 0x0600c928, 0x0600c7d4, and the face under the object (0x06006838, 0x06027ede).
void f_0600c5d6() {
    const std::uint32_t obj = G<uint>(0x0607e940);
    // (At 60 the course record moves on once a tick, on sub-step 0, from the tick's first position, as the 20 Hz
    // step's: the record gives the lane's goal and the speed limit; D0007 step 9.)
    const std::uint32_t rec =
        (rate::full() ? std::uint32_t(f_0600cd40().addr)
                      : G<uint>(obj + 0x1e4).get() * 0x18 + G<uint>(obj + 0x1e0).get()) + 0x18;
    if (G<ushort>(0x06087804).get() == 2 || G<int>(obj + 0x1bc).get() > 0 || G<int>(obj + 0xb8).get() > 0) {
        f_0600ca96(Ptr<int>(0x06078680));
    } else if ((G<byte>(G<uint>(0x0607e944) + 3).get() & 8) == 0 && G<int>(obj + 0x208).get() <= 0 &&
               (G<byte>(obj + 0x161).get() & 0x20) == 0) {
        // (At 60 the lane choice and its timer once a tick, on sub-step 0: D0007 step 9.)
        if (rate::full() && G<int>(0x0607ebdc).get() <= 10 && G<int>(obj + 0x204).get() < 0x66) f_0600cf58(int(rec));
        if (G<int>(obj + 0x204).get() > 0) {
            if (rate::full()) G<int>(obj + 0x204) = G<int>(obj + 0x204).get() - 2;
            f_0600ca96(Ptr<int>(0x06078680));
            G<int>(0x0607ebdc) = G<int>(0x0607ebdc).get() + 1;
        } else {
            f_0600cc38(int(rec), Ptr<int>(0x06078680));
        }
    } else {
        f_0600cc38(int(rec), Ptr<int>(0x06078680));
    }
    // (At 60 the speed limit from the tick's first record, on sub-step 0: the next tick's acceleration reads it.)
    if (G<ushort>(0x06087804).get() == 3 && rate::full())
        G<uint>(obj + 0x194) = f_06027552(G<int>(rec + 8).get(), G<int>(obj + 0x198).get());
    f_0600c8cc(int(obj), Ptr<int>(0x06078680));
    if ((G<uint>(G<uint>(0x0607e940)).get() & 0x00e00000) == 0) {
        G<int>(obj + 0x20) = G<short>(0x0607868e).get();
        f_06027358(-G<int>(obj + 0x28).get(), Ptr<undefined4>(obj + 0x18c), Ptr<undefined4>(obj + 0x190));
        move_by(obj);
        G<uint>(obj + 0x14) = 0;
    } else {
        f_0600c928(int(obj));
        f_0600c7d4(int(obj), 0x06078680);
        SatStack frame;
        const auto face = frame.alloc<undefined2>(4);
        f_06027ede(f_06006838(G<int>(obj + 0x10).get(), G<int>(obj + 0x18).get()), Ptr<int>(obj + 0x10), face);
    }
    if (rate::thirds()) far_drawn_yaw(obj);  // (the yaw it is drawn by at 60, above)
}

// 0x0600c74e: a non-racing object's (0x0607e940) step along the course line: 0x0600cd40, 0x0600ca96 for the position,
// the target heading +0x28 is 0x4000 for sections 46..59 (+0x1ec) else turned by 0x0600c8cc; +0x20 = +0x28; for object
// slot 0 the speed bonus 0x0600c970; then 0x0600c928, 0x0600c7d4 and the face under it (0x06006838, 0x06027ede).
void f_0600c74e() {
    const std::uint32_t obj = G<uint>(0x0607e940);
    // At 60 (D0007 step 10) a third of the tick each step (0x0600ca96, 0x0600c8cc, 0x0600c928, 0x0600c7d4 by thirds);
    // the course record moves on and the speed bonus is added once a tick, on sub-step 0, as the computer cars'
    // record (0x0600c5d6): a record passed a third early cuts the bends.
    if (rate::full()) f_0600cd40();
    f_0600ca96(Ptr<int>(0x06078680));
    const int section = G<int>(obj + 0x1ec).get();
    if (section > 45 && section < 60) G<int>(obj + 0x28) = 0x4000;
    else f_0600c8cc(int(obj), Ptr<int>(0x06078680));
    G<uint>(obj + 0x20) = G<uint>(obj + 0x28).get();
    if (G<uint>(obj + 4).get() == 0 && rate::full()) f_0600c970(int(obj));
    f_0600c928(int(obj));
    f_0600c7d4(int(obj), 0x06078680);
    if (rate::thirds()) {
        // At 60 the yaw it is drawn and viewed by turns through the course's corners (course_drawn_yaw above).
        const std::uint32_t i = (obj - 0x06078900u) / 0x268u;
        if (i < 40) {
            DrawnYaw& d = g_drawn_yaw[i];
            const int yaw = course_drawn_yaw(d, obj);
            d.field = sat::machine().field;
            d.yaw = yaw;
        }
    }
    SatStack frame;
    const auto face = frame.alloc<undefined2>(4);
    f_06027ede(f_06006838(G<int>(obj + 0x10).get(), G<int>(obj + 0x18).get()), Ptr<int>(obj + 0x10), face);
}

// 0x0600c7d4: the current object's heading step (`obj`, the position record `rec`): +0x1b0 = +0x20, the heading +0x20
// moves towards +0x28 by 1/8, 1/4 or 1/2 of the (16-bit) difference at speeds above 0x118, 0xfa and 0xdc; +0x30 = the
// heading minus +0x1d8 and the record's halfword +0x12; +0x1c and +0x24 average with the record's +0xc and +0x10;
// +0x38, +0x3c = +0x10, +0x18; the heading drops by a quarter of the record's +0x12; and the object moves by +0xc
// along the direction of -(+0x28) (0x06027358 into +0x18c / +0x190).
void f_0600c7d4(int obj_, int rec_) {
    const std::uint32_t obj = std::uint32_t(obj_), rec = std::uint32_t(rec_);
    auto s16 = [](int v) { return int(std::int16_t(v)); };
    G<int>(obj + 0x1b0) = G<int>(obj + 0x20).get();
    if (rate::thirds()) {
        // At 60 (D0007 step 9), a third of the tick each step. The tick's heading step x' = x + k (t - x) + add (the
        // easing share k by the speed, then the record's turn add) is affine, so its cube root is an easing by
        // rate::ease towards the same fixed point t + add / k; +0x30 keeps its relation to the heading. The pitch and
        // roll average with the record's: an easing share of 1/2. The move by thirds of the tick's end speed.
        const int speed = G<int>(obj + 8).get();
        const int shift = speed > 0x118 ? 3 : speed > 0xfa ? 2 : speed > 0xdc ? 1 : 0;
        const int add = -int(G<short>(rec + 0x12).get()) >> 2;
        const int target = s16(G<int>(obj + 0x28).get() + add * (1 << shift));
        const int heading =
            s16(G<int>(obj + 0x20).get() + rate::ease(0x10000 >> shift, s16(target - G<int>(obj + 0x20).get())));
        G<int>(obj + 0x20) = heading;
        G<int>(obj + 0x30) = s16(heading - add - G<int>(obj + 0x1d8).get() - G<short>(rec + 0x12).get());
        // (Towards the course's pitch and roll where the car is, not the section's held values: course_tilt above.)
        int pitch = G<short>(rec + 0xc).get(), roll = G<short>(rec + 0x10).get();
        if (g_tilt_source != 0) course_tilt(obj, g_tilt_source, pitch, roll);
        G<int>(obj + 0x1c) = s16(G<int>(obj + 0x1c).get() + rate::ease(0x8000, s16(pitch - G<int>(obj + 0x1c).get())));
        G<int>(obj + 0x24) = s16(G<int>(obj + 0x24).get() + rate::ease(0x8000, s16(roll - G<int>(obj + 0x24).get())));
        G<uint>(obj + 0x38) = G<uint>(obj + 0x10).get();
        G<uint>(obj + 0x3c) = G<uint>(obj + 0x18).get();
        f_06027358(-G<int>(obj + 0x28).get(), Ptr<undefined4>(obj + 0x18c), Ptr<undefined4>(obj + 0x190));
        move_by(obj);
        return;
    }
    int d = s16(G<int>(obj + 0x28).get() - G<int>(obj + 0x20).get());
    const int speed = G<int>(obj + 8).get();
    if (speed > 0x118) d >>= 3;
    else if (speed > 0xfa) d >>= 2;
    else if (speed > 0xdc) d >>= 1;
    G<int>(obj + 0x20) = s16(G<int>(obj + 0x20).get() + d);
    G<int>(obj + 0x30) = s16(G<int>(obj + 0x20).get() - G<int>(obj + 0x1d8).get() - G<short>(rec + 0x12).get());
    G<int>(obj + 0x1c) = s16(G<short>(rec + 0xc).get() + G<int>(obj + 0x1c).get()) >> 1;
    G<int>(obj + 0x24) = s16(G<short>(rec + 0x10).get() + G<int>(obj + 0x24).get()) >> 1;
    G<uint>(obj + 0x38) = G<uint>(obj + 0x10).get();
    G<uint>(obj + 0x3c) = G<uint>(obj + 0x18).get();
    G<int>(obj + 0x20) = s16(G<int>(obj + 0x20).get() + (-int(G<short>(rec + 0x12).get()) >> 2));
    f_06027358(-G<int>(obj + 0x28).get(), Ptr<undefined4>(obj + 0x18c), Ptr<undefined4>(obj + 0x190));
    G<int>(obj + 0x10) = G<int>(obj + 0x10).get() + int(f_06027552(G<int>(obj + 0xc).get(), G<int>(obj + 0x18c).get()));
    G<int>(obj + 0x18) = G<int>(obj + 0x18).get() + int(f_06027552(G<int>(obj + 0xc).get(), G<int>(obj + 0x190).get()));
}

namespace {

// A course-following car's turn of +0x28 for one field at 60; 0 when the game's own turn is to be taken. The game
// points +0x28 at the aim point (the lane point of the car's section), by at most 0x600 a tick, and the aim moves on
// a section at a time: the car's path is a chain of straight lines, the whole corner (6 to 12 degrees on the
// oval's banking) turned within a tick or two of each change and nothing between. At 20 Hz the picture's own steps
// hide it; at 60 a camera travelling with the cars shows every one of them swaying sideways at each section, 5
// times a second, and stepping up and down the banking (the owner, 2026-12-13: "cars don't follow a line and
// jumping position slightly from frame to frame"). At 60 the car steers along the arc that leaves its heading and
// passes through the aim point instead: an arc turns by twice the bearing d over the way to the point, so a field's
// turn is 2 d step / distance. On a bend of even sections that is one steady turn, the next aim's arc carrying on
// from the last one's, through the same lane points the game's straight lines join. From the game's words only (no
// host state). Never more than the game's 0x200 a field; the game's turn within two fields of the point (the
// arc's last part) and for a car that stands.
int arc_turn(std::uint32_t obj, std::uint32_t aim, int d) {
    const std::int64_t x = std::int64_t(G<int>(aim).get()) - G<int>(obj + 0x10).get();
    const std::int64_t z = std::int64_t(G<int>(aim + 8).get()) - G<int>(obj + 0x18).get();
    const std::int64_t distance = std::llround(std::sqrt(double(x * x + z * z)));
    const std::int64_t step = speed_end(obj) / 3;
    if (step <= 0 || distance <= 2 * step) return 0;
    const std::int64_t turn = 2 * std::int64_t(d) * step / distance;
    if (turn == 0) return d > 0 ? 1 : d < 0 ? -1 : 0;  // (the last units: the bearing is reached, as the game's)
    // The arc is longer than the game's straight line between the same points, by angle / 2 over its sine for
    // the angle a section turns by (1 + angle^2 / 24: 0.17% on the oval's banking, where the computer cars lapped
    // 3 fields in 1164 slower). The move takes that much more (move_by), so a section takes the game's time. The
    // section's angle: this field's turn times the section's fields (the way between the section's lane point
    // and the one before, over the step).
    const std::uint32_t section = G<uint>(obj + 0x1ec).get();
    const std::uint32_t entry = (G<uint>(obj + 0x1fc).get() & 0xffff) >> 8;
    const std::uint32_t at = (entry + section * 8) * 0x10 + G<uint>(0x0607eb88).get();
    const std::uint32_t other = section > 0 ? at - 0x80 : at + 0x80;
    const double sx = double(G<int>(at).get()) - double(G<int>(other).get());
    const double sz = double(G<int>(at + 4).get()) - double(G<int>(other + 4).get());
    const double angle = std::min(0.6, std::fabs(2.0 * double(d) * (3.14159265358979323846 / 32768.0) *
                                                 std::sqrt(sx * sx + sz * sz) / double(distance)));
    g_arc_gain = std::int32_t(std::lround(angle * angle / 24.0 * 65536.0));
    return int(std::clamp<std::int64_t>(turn, -0x200, 0x200));
}

}  // namespace

// 0x0600c8cc: turns the object's target heading +0x28 towards the angle to the position record's point (record +0 and +8
// against the object's +0x10 and +0x18) by at most 0x600 (16-bit arithmetic); within that it is set to the angle
// itself. Returns the angle (r0).
int f_0600c8cc(int obj_, Ptr<int> rec) {
    const std::uint32_t obj = std::uint32_t(obj_);
    const int angle = f_0602744c(G<int>(rec.addr).get() - G<int>(obj + 0x10).get(), G<int>(rec.addr + 8).get() - G<int>(obj + 0x18).get());
    const int target = -angle;
    const int d = int(std::int16_t(std::uint16_t(target) - std::uint16_t(G<uint>(obj + 0x28).get())));
    const std::uint32_t turn = rate::thirds() ? 0x200 : 0x600;  // (a third of the tick's turn at 60, D0007 step 9)
    g_arc_gain = 0;
    if (rate::thirds()) {
        // (At 60 along the arc to the aim point, not straight at it: arc_turn above, D0007 step 14.)
        const int step = arc_turn(obj, rec.addr, d);
        if (step != 0) {
            G<int>(obj + 0x28) = int(std::int16_t(G<int>(obj + 0x28).get() + step));
            return angle;
        }
    }
    if (d > int(turn)) G<int>(obj + 0x28) = int(std::int16_t(G<uint>(obj + 0x28).get() + turn));
    else if (d >= -int(turn)) G<int>(obj + 0x28) = target;
    else G<int>(obj + 0x28) = int(std::int16_t(G<uint>(obj + 0x28).get() + (0x10000 - turn)));
    return angle;
}

// 0x0600c928: the object's +0x48 drops by a drag value from its speed +0xc (((speed >> 9) as 16 bits, times 0xffff)
// >> 8, as 16 bits, at most 0x2000); +0x50 = +0x48.
void f_0600c928(int obj_) {
    const std::uint32_t obj = std::uint32_t(obj_);
    const std::uint32_t s = (G<uint>(obj + 0xc).get() >> 9) & 0xffff;
    const std::uint32_t drag = std::uint32_t(std::int32_t((s << 16) - s) >> 8) & 0xffff;
    const std::uint32_t used = std::uint32_t(rate::third(int(std::int32_t(drag) >= 0x2000 ? 0x2000 : drag)));
    const std::uint32_t v = G<uint>(obj + 0x48).get() - used;
    G<uint>(obj + 0x48) = v;
    G<uint>(obj + 0x50) = v;
}

// 0x0600c970: in sections 69..98 (+0x1ec) the speed +0xc gets the halfword at 0x0605a1e0 + (section - 69) * 2 added.
void f_0600c970(int obj_) {
    const std::uint32_t obj = std::uint32_t(obj_);
    const int section = G<int>(obj + 0x1ec).get();
    if (section >= 69 && section <= 98)
        G<int>(obj + 0xc) = G<int>(obj + 0xc).get() + G<short>(0x0605a1e0 + (section - 69) * 2).get();
}

// 0x0600c994: the player's (0x0607e944) lane: of the 8 course-line points of the next section (+0x1ec + 1; the table at
// *0x0607eb88, 16 bytes each), the one whose bearing from the car (-0x0602744c of the offset, a halfword) is nearest
// the road direction (the halfword at +10 of the section's point 3, x 4) gives +0x1fc = its index x 0x100.
void f_0600c994() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    const std::uint32_t first = std::uint32_t(G<int>(obj + 0x1ec).get() + 1) * 8;
    const std::uint32_t road = std::uint32_t(int(G<short>(G<uint>(0x0607eb88).get() + (first + 3) * 16 + 10).get())) << 2;
    std::uint16_t bearing[8];
    for (std::uint32_t k = 0; k < 8; ++k) {
        const std::uint32_t p = G<uint>(0x0607eb88).get() + (first + k) * 16;
        bearing[k] = std::uint16_t(-f_0602744c(G<int>(p).get() - G<int>(obj + 0x10).get(),
                                              G<int>(p + 4).get() - G<int>(obj + 0x18).get()));
    }
    const auto off = [&](std::uint16_t b) {
        int d = std::int16_t(std::uint16_t(b + std::uint16_t(0u - road)));
        return std::uint16_t(d < 0 ? -d : d);
    };
    std::uint16_t best = off(bearing[0]);
    std::uint32_t pick = 0;
    for (std::uint32_t k = 1; k < 8; ++k) {
        const std::uint16_t d = off(bearing[k]);
        if (best > d) {
            best = d;
            pick = k * 0x100;
        }
    }
    G<uint>(obj + 0x1fc) = pick;
}

// 0x0600ca96: reads the course-line position record into `out` (0x06078680): the object's steering target +0x1fc
// moves towards its goal +0x1f8 by 4 (or snaps to it within 8), its high byte picks the entry of the table pointed to
// by 0x0607eb88 (16 bytes each, 8 per object slot +0x1ec) and its low 2 bits blend entry n with n+1 in quarters (not
// when the position is 0 or the entry index above 6). Out: +0 and +8 ints, +12, +14 (<< 2), +16 halfwords, +18 = 0.
void f_0600ca96(Ptr<int> out) {
    const std::uint32_t obj = G<uint>(0x0607e940);
    lane_step(obj, 4);
    const std::uint32_t pos = G<uint>(obj + 0x1fc).get();
    const std::uint32_t frac = (pos & 0xff) >> 6;
    const std::uint32_t entry = ((pos & 0xffff) >> 8);
    const std::uint32_t base = G<uint>(0x0607eb88).get();
    const std::uint32_t slot = (entry + std::uint32_t(G<int>(obj + 0x1ec).get()) * 8) * 0x10 + base;
    const std::uint32_t o = out.addr;
    if (frac == 0 || entry > 6) {
        G<uint>(o) = G<uint>(slot).get();
        G<uint>(o + 8) = G<uint>(slot + 4).get();
    } else {
        const std::uint32_t next = slot + 0x10;
        G<int>(o) = int(G<int>(slot).get() * int(4 - frac) + G<int>(next).get() * int(frac)) >> 2;
        G<int>(o + 8) = int(G<int>(slot + 4).get() * int(4 - frac) + G<int>(next + 4).get() * int(frac)) >> 2;
    }
    G<ushort>(o + 12) = G<ushort>(slot + 8).get();
    G<ushort>(o + 14) = ushort(G<short>(slot + 10).get() << 2);
    G<ushort>(o + 16) = G<ushort>(slot + 12).get();
    G<ushort>(o + 18) = 0;
    g_tilt_source = 1;  // (host note for 0x0600c7d4 at 60: course_tilt)
}

// 0x0600cb90: as 0x0600ca96 but for the position `pos` (a halfword: bit 0 set means halfway between entry pos/2 and the
// next one, which wraps to 0 past 0x0607ea9c): the entry is at ((object +0x1f8 >> 8) + (pos / 2) * 8) * 16 from the table
// at 0x0607eb88; the two ints are copied (or averaged), the halfwords as in 0x0600ca96.
void f_0600cb90(Ptr<int> out, uint pos) {
    const std::uint32_t obj = G<uint>(0x0607e940);
    const std::uint32_t base = G<uint>(0x0607eb88).get();
    const std::uint32_t index = (pos & 0xffff) >> 1;
    const std::uint32_t lane = G<uint>(obj + 0x1f8).get() >> 8;
    const std::uint32_t first = (lane + index * 8) * 0x10 + base;
    const std::uint32_t o = out.addr;
    if ((pos & 1) == 0) {
        G<uint>(o) = G<uint>(first).get();
        G<uint>(o + 8) = G<uint>(first + 4).get();
    } else {
        std::uint32_t next = index + 1;
        if (next > G<uint>(0x0607ea9c).get()) next = 0;
        const std::uint32_t second = (lane + next * 8) * 0x10 + base;
        G<int>(o) = (G<int>(first).get() + G<int>(second).get()) >> 1;
        G<int>(o + 8) = (G<int>(first + 4).get() + G<int>(second + 4).get()) >> 1;
    }
    G<ushort>(o + 12) = G<ushort>(first + 8).get();
    G<ushort>(o + 14) = ushort(G<short>(first + 10).get() << 2);
    G<ushort>(o + 16) = G<ushort>(first + 12).get();
    G<ushort>(o + 18) = 0;
}

// 0x0600cc38: as 0x0600ca96 with steps of 8, taking the goal from the record `rec` (halfword +0x14 -> +0x1f8, which is
// also the position blended into `out`; +0xc, +0xe (<< 2), +0x10, +0x12 copied to out's halfwords +12, +14, +16, +18).
void f_0600cc38(int rec_, Ptr<int> out) {
    const std::uint32_t rec = std::uint32_t(rec_);
    const std::uint32_t obj = G<uint>(0x0607e940);
    lane_step(obj, 8);
    G<int>(obj + 0x1f8) = G<short>(rec + 0x14).get();
    const std::uint32_t pos = G<ushort>(rec + 0x14).get();
    const std::uint32_t frac = (pos & 0xff) >> 6;
    const std::uint32_t entry = pos >> 8;
    const std::uint32_t base = G<uint>(0x0607eb88).get();
    const std::uint32_t first = (entry + std::uint32_t(G<int>(obj + 0x1ec).get()) * 8) * 0x10 + base;
    const std::uint32_t o = out.addr;
    if (frac == 0 || entry >= 7) {
        G<uint>(o) = G<uint>(first).get();
        G<uint>(o + 8) = G<uint>(first + 4).get();
    } else {
        const std::uint32_t next = first + 0x10;
        G<int>(o) = (G<int>(first).get() * int(4 - frac) + G<int>(next).get() * int(frac)) >> 2;
        G<int>(o + 8) = (G<int>(first + 4).get() * int(4 - frac) + G<int>(next + 4).get() * int(frac)) >> 2;
    }
    G<ushort>(o + 12) = G<ushort>(rec + 0xc).get();
    G<ushort>(o + 14) = ushort(G<short>(rec + 0xe).get() << 2);
    G<ushort>(o + 16) = G<ushort>(rec + 0x10).get();
    G<ushort>(o + 18) = G<ushort>(rec + 0x12).get();
    g_tilt_source = 2;  // (host note for 0x0600c7d4 at 60: course_tilt)
}

// 0x0600cd40: the course record the current object is at: the 24-byte record number +0x1e4 of the table +0x1e0 (its
// halfword +0x16 goes to +0x184). When the angle from the record's point (x +0, z +4) to the object differs from the
// record's direction (halfword +0xe, times 4) by more than 0x4000 the object has passed it: +0x1e4 moves on (wrapping
// to 0 past 0x0607ea9c). Returns the record (r0).
Ptr<int> f_0600cd40() {
    const std::uint32_t obj = G<uint>(0x0607e940);
    const std::uint32_t rec = G<uint>(obj + 0x1e4).get() * 0x18 + G<uint>(obj + 0x1e0).get();
    G<uint>(obj + 0x184) = G<ushort>(rec + 0x16).get();
    const int angle = f_0602744c(G<int>(obj + 0x10).get() - G<int>(rec).get(), G<int>(rec + 4).get() - G<int>(obj + 0x18).get());
    const int turn = int(G<short>(rec + 0xe).get()) * 4;
    int diff = angle - turn;
    if (diff < 0) diff = turn - angle;
    if (diff > 0x4000) {
        G<int>(obj + 0x1e4) = G<int>(obj + 0x1e4).get() + 1;
        if (G<int>(obj + 0x1e4).get() > G<int>(0x0607ea9c).get()) G<uint>(obj + 0x1e4) = 0;
    }
    return Ptr<int>(rec);
}

// 0x0600cdd0: 0x0600cd40 going backwards: +0x184 = the halfword +0x16 of the current record (+0x1e4 of the table
// +0x1e0); when the angle from the object to the previous record's point (x +0, z +4; the previous of record 0 is
// record 0x0607ea9c) differs from the current record's direction (halfword +0xe, times 4) by more than 0x4000, the
// object has gone back past it: +0x1e4 = the previous record. Returns the current record (r0).
int f_0600cdd0() {
    const std::uint32_t obj = G<uint>(0x0607e940);
    const std::uint32_t rec = G<uint>(obj + 0x1e4).get() * 0x18 + G<uint>(obj + 0x1e0).get();
    G<uint>(obj + 0x184) = G<ushort>(rec + 0x16).get();
    const std::uint32_t cur = G<uint>(obj + 0x1e4);
    const std::uint32_t prev_index = cur != 0 ? cur - 1 : G<uint>(0x0607ea9c).get();
    const std::uint32_t prev = prev_index * 0x18 + G<uint>(obj + 0x1e0).get();
    const int angle = std::int16_t(f_0602744c(G<int>(prev).get() - G<int>(obj + 0x10).get(),
                                              G<int>(obj + 0x18).get() - G<int>(prev + 4).get()));
    const int turn = int(G<short>(rec + 0xe).get()) * 4;
    int diff = angle - turn;
    if (diff < 0) diff = turn - angle;
    if (diff > 0x4000) G<uint>(obj + 0x1e4) = prev_index;
    return int(rec);
}

// 0x0600ce66: the current car's (0x0607e940) course cell: the old section +0x1ec to +0x1f0; the cell search 0x0600cd40,
// or 0x0600cdd0 with flag 8 of byte +3; the section +0x1ec = the halfword of the course table 0x0607eb84 at cell
// +0x184.
void f_0600ce66() {
    const std::uint32_t obj = G<uint>(0x0607e940);
    G<uint>(obj + 0x1f0) = G<uint>(obj + 0x1ec).get();
    if ((G<byte>(obj + 3).get() & 8) == 0)
        f_0600cd40();
    else
        f_0600cdd0();
    G<uint>(obj + 0x1ec) = G<ushort>(G<uint>(obj + 0x184).get() * 4 + G<uint>(0x0607eb84).get()).get();
}

// 0x0600ceba: the object's lap-section tracking: the table (0x0607eb84) entry for the record number +0x184 gives the new
// section +0x1ec (the old goes to +0x1f0), and its two halfwords are pushed into the history at +0x160 (copies of 2 bytes
// each, 0x06035228). When the section went back by more than (lap length - 16) (a wrap past the start) the lap count
// +0x228 is incremented into +0x21c, the lap time +0x220 = 0x0607ebd0 - +0x22c, and +0x22c = 0x0607ebd0.
void f_0600ceba() {
    const std::uint32_t obj = G<uint>(0x0607e940);
    const std::uint32_t entry = G<uint>(obj + 0x184).get() * 4 + G<uint>(0x0607eb84).get();
    G<uint>(obj + 0x1f0) = G<uint>(obj + 0x1ec).get();
    G<uint>(obj + 0x1ec) = G<ushort>(entry).get();
    f_06035228(2, obj + 0x162, obj + 0x160);
    f_06035228(2, obj + 0x160, entry + 2);
    const int d = int(std::int16_t(G<uint>(obj + 0x1f0).get() - G<uint>(obj + 0x1ec).get()));
    if (d > 0 && d > G<int>(0x0607ea9c).get() - 0x10) {
        const int lap = G<int>(obj + 0x228).get() + 1;
        G<int>(obj + 0x228) = lap;
        G<int>(obj + 0x21c) = lap;
        G<int>(obj + 0x220) = G<int>(0x0607ebd0).get() - G<int>(obj + 0x22c).get();
        G<int>(obj + 0x22c) = G<int>(0x0607ebd0).get();
    }
}

// 0x0600cf58: a computer car's lane choice against the player's car (the object 0x0607e944; the current one is
// 0x0607e940). r4 is not read (the SH-2 overwrites it at once). With +4 set and +8 (the speed) above 0x96: a car
// without a nearness flag (0x00c00000 in its first word) does nothing more; otherwise the first byte of its first word
// (copied to the stack by 0x06035168, 4 bytes) decides. With +0x210 = 0 the lane follows the player's (0x0600d0b8).
// Bit 1 (the player behind): when the player's +8 is at least the car's the target lane +0x1f8 = +0x1fc and the timer
// +0x204 = 0x80, and that is all; else 0x0600d12c. Then, unless the player's +8 is below the car's, bit 0 (the
// player ahead): +0x210 = 2 picks 0x0600d210 (player's +8 above 0xaf0 and the car's +0x224 below 10) or 0x0600d12c;
// +0x210 = 1 compares the lanes in 0x100 units (+0x1fc >> 8, arithmetic, compared unsigned): player's below 2 and the
// car's below 3 set the target 0x300, player's above 5 and the car's above 4 set 0x400 (timer 0x80 either way). Bit 0
// clear calls 0x0600d12c. Last (also when +4 is 0 or the speed is low, and after bit 0's clear path), 0x0600d12c again
// while +4 is 0.
void f_0600cf58(int /*param_1*/) {
    const std::uint32_t car = G<uint>(0x0607e940);
    const std::uint32_t player = G<uint>(0x0607e944);
    auto tail = [&]() {
        if (G<uint>(car + 4).get() == 0) f_0600d12c();
    };
    if (G<uint>(car + 4).get() == 0 || G<int>(car + 8).get() <= 0x96) return tail();
    if ((G<uint>(car).get() & 0x00c00000) == 0) return;
    SatStack frame;
    const auto local = frame.alloc<undefined4>(1);
    f_06035168(4, local.addr, car);
    if (G<uint>(car + 0x210).get() == 0) {
        f_0600d0b8();
        return;
    }
    const std::uint8_t flags = G<byte>(local.addr).get();
    if ((flags & 2) != 0) {
        if (G<int>(player + 8).get() >= G<int>(car + 8).get()) {
            G<uint>(car + 0x1f8) = G<uint>(car + 0x1fc).get();
            G<uint>(car + 0x204) = 0x80;
            return;
        }
        f_0600d12c();
    }
    if (G<int>(player + 8).get() < G<int>(car + 8).get()) return;
    if ((flags & 1) == 0) {
        f_0600d12c();
        return tail();
    }
    const std::uint32_t mode = G<uint>(car + 0x210).get();
    if (mode == 2) {
        if (G<int>(player + 8).get() > 0xaf0 && G<int>(car + 0x224).get() < 10) f_0600d210();
        else f_0600d12c();
        return;
    }
    if (mode != 1) return;
    const std::uint32_t lp = std::uint32_t(G<int>(player + 0x1fc).get() >> 8);
    const std::uint32_t lc = std::uint32_t(G<int>(car + 0x1fc).get() >> 8);
    if (lp < 2 && lc < 3) {
        G<uint>(car + 0x1f8) = 0x300;
        G<uint>(car + 0x204) = 0x80;
    } else if (lp > 5 && lc > 4) {
        G<uint>(car + 0x1f8) = 0x400;
        G<uint>(car + 0x204) = 0x80;
    }
}

}  // namespace spe::game
