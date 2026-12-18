// D0009. State that has no representation in the disc game's integer words.
#pragma once

#include <array>
#include <cstdint>
#include <map>

namespace spe::sat {

struct Motion {
    // Residual in thirds of one RAM unit. Round to nearest, including for negative
    // velocities. Over any interval 3 * sum(output) + final carry = sum(input) + initial carry.
    struct Integral {
        int carry = 0;
        int advance(int velocity) {
            const auto total = std::int64_t(velocity) + carry;
            const int delta = int((total + (total > 0 ? 1 : -1)) / 3);
            carry = int(total - 3LL * delta);
            return delta;
        }
    };
    struct Car {
        Integral speed, x, z, yaw, lane, drag, throttle, brake, roll, spin, slip, kick;
        Integral rev_down, rev_up, clutch, steering, rear_roll;
        int gas_q16 = 0, brake_q16 = 0;
        int grip = 0;
        std::uint64_t road_field = ~std::uint64_t(0);
        // A sustained contact transfers momentum at the original 50 ms interval.
        // Separation re-arms it immediately. Each pair has its own clock.
        std::uint64_t touching = 0, previous = 0, older = 0;
        bool impact(int other) {
            const auto bit = std::uint64_t(1) << other;
            if (touching & bit) return false;
            touching |= bit;
            return !((previous | older) & bit);
        }
        void finish() {
            const auto paid = touching & ~(previous | older);
            older = previous & touching;
            previous = paid;
            touching = 0;
        }
    };
    std::array<Car, 40> cars{};
    std::array<Integral, 5> zoom{};
    // Scenery, camera and HUD records are identified by their RAM word.
    std::map<std::uint32_t, Integral> channels;
    // Timers stored in units of 50 ms expire after three calls per unit,
    // starting at the event, independent of the global replay cursor.
    struct Timer {
        int expected = 0;
        int elapsed = 0;
        bool step(int value) {
            if (value != expected || !value) elapsed = 0;
            expected = value;
            if (!value || ++elapsed < 3) return false;
            elapsed = 0;
            expected += value > 0 ? -1 : 1;
            return true;
        }
    };
    std::map<std::uint32_t, Timer> timers;
    int camera_fraction = 0;
};

}  // namespace spe::sat
