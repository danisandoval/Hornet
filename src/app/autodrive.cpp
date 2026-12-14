#include "app/autodrive.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

#include "sat/memory.h"

namespace spe::app {

namespace {

constexpr std::uint16_t kRight = 0x8000, kLeft = 0x4000, kC = 0x0200, kB = 0x0100;

std::int32_t s32(sat::Memory& mem, std::uint32_t a) { return std::int32_t(mem.r32(a)); }

}  // namespace

bool AutoDrive::parse_tuning(const std::string& text, AutoDriveTuning& out, std::string& error) {
    std::size_t at = 0;
    while (at < text.size()) {
        std::size_t end = text.find(',', at);
        if (end == std::string::npos) end = text.size();
        const std::string pair = text.substr(at, end - at);
        at = end + 1;
        if (pair.empty()) continue;
        const std::size_t eq = pair.find('=');
        if (eq == std::string::npos) {
            error = "autodrive: '" + pair + "' is not key=value";
            return false;
        }
        const std::string key = pair.substr(0, eq);
        const double v = std::strtod(pair.c_str() + eq + 1, nullptr);
        double* field = key == "look"     ? &out.look
                        : key == "lane"   ? &out.lane
                        : key == "dead"   ? &out.dead
                        : key == "kd"     ? &out.kd
                        : key == "lift"   ? &out.lift
                        : key == "cl"     ? &out.cl
                        : key == "curv"   ? &out.curv
                        : key == "vlift"  ? &out.vlift
                        : key == "vbrake" ? &out.vbrake
                        : key == "ahead"  ? &out.ahead
                        : key == "back"   ? &out.back
                        : key == "clear"  ? &out.clear
                        : key == "lstep"  ? &out.lstep
                                          : nullptr;
        if (!field) {
            error = "autodrive: unknown key '" + key + "'";
            return false;
        }
        *field = v;
    }
    return true;
}

bool AutoDrive::decide(sat::Memory& mem, std::uint16_t& pad) {
    if (mem.r32(0x0605ad10) != 0x11) {
        in_race_ = false;
        return false;
    }
    const std::uint32_t clock = mem.r32(0x0607ebd0);
    if (in_race_ && clock == clock_) {
        pad = current_;
        return true;
    }
    if (!in_race_) {
        cur_lane_ = t_.lane;
        have_err_ = false;
    }
    in_race_ = true;
    clock_ = clock;

    const std::uint32_t obj = mem.r32(0x0607e944);
    const double x = s32(mem, obj + 0x10), z = s32(mem, obj + 0x18);
    const std::int32_t sec = s32(mem, obj + 0x1ec);
    const std::int32_t n = s32(mem, 0x0607ea9c) + 1;
    const std::uint32_t base = mem.r32(0x0607eb88);
    if (n <= 0) return false;
    const auto wrap = [&](std::int32_t k) { return std::uint32_t(((k % n) + n) % n); };
    const auto point = [&](std::uint32_t section, int lane, double& px, double& pz) {
        const std::uint32_t p = base + (section * 8 + std::uint32_t(lane)) * 16;
        px = s32(mem, p);
        pz = s32(mem, p + 4);
    };
    const std::uint32_t s = wrap(sec + std::int32_t(t_.look));

    // Traffic: the computer cars between `back` behind and `ahead` in front along the road, placed across it in lane
    // units (0..7, from section s's lane points); the lane wanted is the candidate farthest from them (ties to the
    // preferred lane), and the lane followed moves towards it by lstep a tick.
    double lx0, lz0, lx7, lz7;
    point(s, 0, lx0, lz0);
    point(s, 7, lx7, lz7);
    const double lvx = lx7 - lx0, lvz = lz7 - lz0, lv2 = lvx * lvx + lvz * lvz;
    double q0x, q0z, q1x, q1z;
    point(wrap(sec), 3, q0x, q0z);
    point(wrap(sec + 1), 3, q1x, q1z);
    double ux = q1x - q0x, uz = q1z - q0z;
    const double ul = std::sqrt(ux * ux + uz * uz);
    std::vector<double> others;
    if (ul > 0 && lv2 > 0) {
        ux /= ul;
        uz /= ul;
        const std::uint32_t count = std::min<std::uint32_t>(mem.r32(0x0607ea98), 40);
        for (std::uint32_t i = 1; i < count; ++i) {
            const std::uint32_t o = 0x06078900 + i * 0x268;
            const double ox = s32(mem, o + 0x10), oz = s32(mem, o + 0x18);
            const double along = (ox - x) * ux + (oz - z) * uz;
            if (along > -t_.back && along < t_.ahead) others.push_back(((ox - lx0) * lvx + (oz - lz0) * lvz) / lv2 * 7);
        }
    }
    double want = t_.lane;
    if (!others.empty()) {
        double best = t_.lane, bestv = -1;
        for (double c = 1; c <= 6; c += 0.5) {
            double m = 99;
            for (double o : others) m = std::min(m, std::abs(c - o));
            const double v = std::min(m, t_.clear) - 0.01 * std::abs(c - t_.lane);
            if (v > bestv) best = c, bestv = v;
        }
        want = best;
    }
    if (cur_lane_ < want) cur_lane_ = std::min(want, cur_lane_ + t_.lstep);
    else if (cur_lane_ > want) cur_lane_ = std::max(want, cur_lane_ - t_.lstep);
    const int l0 = std::clamp(int(std::floor(cur_lane_)), 0, 7), l1 = std::min(l0 + 1, 7);
    const double w = cur_lane_ - l0;
    double p0x, p0z, p1x, p1z;
    point(s, l0, p0x, p0z);
    point(s, l1, p1x, p1z);
    const double tx = p0x * (1 - w) + p1x * w, tz = p0z * (1 - w) + p1z * w;

    // Steering by the bearing of the target from the tick's move (PD on the error), the accelerator held but before
    // sharp bends at speed (and far off the line).
    std::uint16_t out = kC;
    const double vx = s32(mem, obj + 0x18c), vz = s32(mem, obj + 0x190);
    double err = 0, bend = 0;
    if (vx * vx + vz * vz > 0) {
        const double dx = tx - x, dz = tz - z;
        err = std::atan2(vx * dz - vz * dx, vx * dx + vz * dz);
        const double e = err + t_.kd * (err - (have_err_ ? last_err_ : err));
        last_err_ = err;
        have_err_ = true;
        if (-e > t_.dead) out |= kRight;
        else if (-e < -t_.dead) out |= kLeft;
        const auto dir = [&](std::int32_t k, double& ax, double& az) {
            double ax0, az0, ax1, az1;
            point(wrap(sec + k), 3, ax0, az0);
            point(wrap(sec + k + 1), 3, ax1, az1);
            ax = ax1 - ax0;
            az = az1 - az0;
        };
        double ax, az, bx, bz;
        dir(1, ax, az);
        dir(1 + std::int32_t(t_.cl), bx, bz);
        bend = std::abs(std::atan2(ax * bz - az * bx, ax * bx + az * bz));
        const double speed = s32(mem, obj + 0xc);
        if (bend > t_.curv && speed > t_.vlift) out &= std::uint16_t(~kC);
        if (bend > t_.curv && speed > t_.vbrake) out |= kB;
        if (std::abs(err) > t_.lift) out &= std::uint16_t(~kC);
    }
    current_ = out;
    pad = out;
    if (log_) {
        const std::uint32_t walls = (mem.r32(obj + 0x120) | mem.r32(obj + 0x124) | mem.r32(obj + 0x128) |
                                     mem.r32(obj + 0x12c)) & 0x80;
        std::fprintf(log_, "%u\t%d\t%d\t%d\t%.3f\t%.2f\t%s\t%x\t%.2f\t%zu\t%s%s%s\n", clock, s32(mem, obj + 0x228), sec,
                     s32(mem, obj + 0xc), err, bend, walls ? "W" : "-", mem.r32(obj) >> 28, cur_lane_, others.size(),
                     (out & kRight) ? "R" : (out & kLeft) ? "L" : "-", (out & kC) ? "C" : "", (out & kB) ? "B" : "");
    }
    return true;
}

}  // namespace spe::app
