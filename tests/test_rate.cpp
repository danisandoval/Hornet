// D0009. Check signed integration, event timing, live analog steering,
// pedal response at each replay phase and the filter coefficients.
#include <cmath>
#include <cstdint>

#include "check.h"
#include "game/rate.h"
#include "game/functions.h"
#include "sat/devices.h"

namespace rate = spe::game::rate;

int main() {
    // D0009. Even with changing signs and both int32 extremes the cumulative
    // error is bounded by a third of a RAM unit, at every prefix.
    spe::sat::Motion::Integral integral;
    std::int64_t input = 0, output = 0;
    for (int v : {0, 1, 2, -3, 7, 0x7fffffff, -0x7fffffff - 1, 12345, -98765}) {
        input += v;
        output += integral.advance(v);
        CHECK_EQ(input, 3 * output + integral.carry);
        CHECK(std::abs(integral.carry) <= 1);
    }
    spe::sat::Motion::Timer timer;
    for (int n = 5; n > 0; --n) {
        CHECK(!timer.step(n));
        CHECK(!timer.step(n));
        CHECK(timer.step(n));
    }
    CHECK(!timer.step(3));
    CHECK(!timer.step(5));
    CHECK(!timer.step(5));
    CHECK(timer.step(5));
    for (int phase = 0; phase < 3; ++phase) {
        spe::sat::Motion::Car car;
        for (int i = 0; i < phase; ++i) car.finish();
        for (int i = 0; i < 8; ++i) {
            CHECK_EQ(car.impact(63), i % 3 == 0);
            CHECK(!car.impact(63));
            if (i == 1) CHECK(car.impact(7));
            car.finish();
        }
        car.finish();
        CHECK(car.impact(63));
    }
    // Exercise the real control handler with the same samples at every
    // replay phase. Analog changes must reach RAM on the current field.
    auto& m = spe::sat::machine();
    spe::sat::map_default_devices(m.mem);
    constexpr std::uint32_t car = 0x06078900;
    m.mem.w32(0x0605ad10, 0x11);
    m.mem.w8(0x06059f69, 3);
    m.mem.w32(0x0607e944, car);
    m.mem.w16(0x0608188c, 0x200);
    m.mem.w16(car + 0x9e, 1);
    m.mem.w8(0x06078663, 1);
    m.rate.tick = 60;
    std::array<int, 90> reference{};
    for (int phase = 0; phase < 3; ++phase) {
        rate::enter_scene(0x11);
        m.rate.sub = std::uint8_t(phase);
        m.mem.w32(car + 0x74, 56);
        m.mem.w32(car + 0x90, 56);
        for (int i = 0; i < 90; ++i) {
            m.mem.w16(0x06063d98, i < 36 ? 0x200 : 0);
            m.mem.w16(0x06063d9c, std::uint16_t(80 + i));
            spe::game::f_0602fda4();
            CHECK_EQ(int(m.mem.r32(car + 0xac)), i - 48);
            const int gas = int(m.mem.r32(car + 0x74));
            if (phase == 0) reference[i] = gas;
            CHECK_EQ(gas, reference[i]);
            rate::end_step();
        }
    }
    CHECK_EQ(reference[2], 66);
    CHECK_EQ(reference[35], 184);
    CHECK(reference[35 + 48] > 56);  // no premature drop to idle at 800 ms
    CHECK_EQ(reference.back(), 56);
    // Reverse repeatedly without a neutral field. Compare the wheel and
    // filtered input to the original handler every 50 ms, at each phase.
    m.mem.w16(car + 0x9e, 0);
    m.mem.w16(0x06063f48, 0x4000);
    m.mem.w16(0x06063f4a, 0x8000);
    const auto steer = [&](int direction) {
        m.mem.w16(0x06063d98, direction > 0 ? 0x8000 : 0x4000);
        spe::game::f_0602fda4();
        spe::game::f_0602eff0();
        spe::game::f_0602f0e8();
        rate::end_step();
    };
    std::array<int, 8> original{};
    for (int phase = -1; phase < 3; ++phase) {
        m.rate.tick = phase < 0 ? 20 : 60;
        rate::enter_scene(0x11);
        m.rate.sub = std::uint8_t(phase < 0 ? 0 : phase);
        m.mem.w32(car + 0xac, 29);
        m.mem.w32(car + 0xb0, 40);
        m.mem.w32(car + 0xd0, 6500);
        for (int i = 0; i < 8; ++i) {
            const int direction = i % 2 ? 1 : -1;
            for (int k = 0; k < (phase < 0 ? 1 : 3); ++k) {
                steer(direction);
                CHECK(int(m.mem.r32(car + 0xac)) * direction > 0);
            }
            CHECK_EQ(int(m.mem.r32(car + 0xac)), direction * 16);
            const int filtered = int(m.mem.r32(car + 0xd0));
            if (phase < 0) original[i] = filtered;
            else CHECK(std::abs(filtered - original[i]) <= 48);
        }
    }

    // Real wall response with a flat test face. Avoid sound dispatch.
    // +250 is decremented before the drag lookup, including on re-impact.
    m.mem.w32(0x0607e940, car);
    m.mem.w16(0x06030fbe, 1);
    for (int phase = 0; phase < 3; ++phase) {
        rate::enter_scene(0x11);
        m.rate.sub = std::uint8_t(phase);
        m.mem.w32(car + 0xc, 0x10000);
        for (int field = 0; field < 33; ++field) {
            if (field == 0 || field == 5) {
                spe::game::f_06030a9c(spe::game::Ptr<int>(0x06063ec4), 0);
                CHECK_EQ(m.mem.r16(car + 0x250), 10);
            }
            spe::game::f_06030a06();
            const int age = field < 5 ? field : field - 5;
            CHECK_EQ(int(m.mem.r16(car + 0x250)), 9 - age / 3);
            rate::end_step();
        }
    }
    // With no further forces the three native displacements must sum
    // to the original post-drag displacement. +190 is the Z velocity.
    m.mem.w32(0x002f3f20, 0x10000);  // cos(0) in the synthetic sine table
    m.mem.w32(car + 8, 200);
    m.mem.w32(car + 0x248, 0);
    m.mem.w32(car + 0x24c, 0);
    for (const int drag : {0xb333, 0xcccc, 0xe666, 0x10000}) {
        m.mem.w32(0x0602e8b8 + 9 * 4, std::uint32_t(drag));
        m.mem.w16(car + 0x250, 9);
        m.mem.w32(car + 0xc, 0x40000);
        m.mem.w32(car + 0x18, 0);
        m.rate.tick = 20;
        rate::enter_scene(0x11);
        spe::game::f_0602d924();
        const int distance = int(m.mem.r32(car + 0x18));
        const int speed = int(m.mem.r32(car + 0xc));
        CHECK_EQ(distance, 4 * drag);
        m.mem.w32(car + 0xc, 0x40000);
        m.mem.w32(car + 0x18, 0);
        m.rate.tick = 60;
        rate::enter_scene(0x11);
        for (int i = 0; i < 3; ++i) {
            spe::game::f_0602d924();
            rate::end_step();
        }
        CHECK(std::abs(int(m.mem.r32(car + 0xc)) - speed) <= 3);
        CHECK(std::abs(int(m.mem.r32(car + 0x18)) - distance) <= 3);
    }
    // Cube roots: k = 0.9 (16.16) applied three times as cbrt(k) is k within a unit of the last place.
    for (std::int32_t k : {0xe666, 0xfd70, 0x8000, 0x10000, 0x18000}) {
        const std::uint64_t r = rate::root_q32(k);
        const double back = std::pow(double(r) / 4294967296.0, 3.0) * 65536.0;
        CHECK(std::fabs(back - double(k)) < 0.01);
    }
    // Easing: a share k per tick leaves (1 - k); three steps of e leave (1 - e)^3 = 1 - k.
    for (std::int32_t k : {0x1000, 0x4000, 0x8000, 0xc000}) {
        const double e = double(rate::ease_q32(k)) / 4294967296.0;
        CHECK(std::fabs(std::pow(1.0 - e, 3.0) - (1.0 - double(k) / 65536.0)) < 1e-9);
    }
    // mul_q32 floors as the SH-2's products: 1.0 times v is v.
    CHECK_EQ(rate::mul_q32(-7, std::uint64_t(1) << 32), -7);
    CHECK_EQ(rate::mul_q32(7, std::uint64_t(1) << 31), 3);
    CHECK_EQ(rate::mul_q32(-7, std::uint64_t(1) << 31), -4);
    return spe::test::result();
}
