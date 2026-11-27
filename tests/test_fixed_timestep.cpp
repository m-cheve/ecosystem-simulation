#include "ecosim/FixedTimestep.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <limits>
#include <stdexcept>

using Catch::Matchers::WithinAbs;
using ecosim::FixedTimestep;

// Most tests use a step of 0.25 s: it is exactly representable in binary,
// so the expected values are exact and the tests are not flaky.

namespace {
constexpr double kInf = std::numeric_limits<double>::infinity();
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
} // namespace

TEST_CASE("A new timestep stores its settings and starts empty", "[timestep]") {
    const FixedTimestep timestep(0.25, 4);

    REQUIRE_THAT(timestep.stepSeconds(), WithinAbs(0.25, 1e-12));
    REQUIRE(timestep.maxStepsPerFrame() == 4);
    REQUIRE_THAT(timestep.accumulator(), WithinAbs(0.0, 1e-12));
    REQUIRE_THAT(timestep.alpha(), WithinAbs(0.0, 1e-12));
}

TEST_CASE("The default maximum is 5 steps per frame", "[timestep]") {
    const FixedTimestep timestep(0.25);

    REQUIRE(timestep.maxStepsPerFrame() == 5);
}

TEST_CASE("A timestep rejects invalid settings", "[timestep]") {
    SECTION("step duration") {
        REQUIRE_THROWS_AS(FixedTimestep(0.0), std::invalid_argument);
        REQUIRE_THROWS_AS(FixedTimestep(-0.25), std::invalid_argument);
        REQUIRE_THROWS_AS(FixedTimestep(kNaN), std::invalid_argument);
        REQUIRE_THROWS_AS(FixedTimestep(kInf), std::invalid_argument);
    }
    SECTION("maximum steps per frame") {
        REQUIRE_THROWS_AS(FixedTimestep(0.25, 0), std::invalid_argument);
        REQUIRE_THROWS_AS(FixedTimestep(0.25, -1), std::invalid_argument);
        REQUIRE_NOTHROW(FixedTimestep(0.25, 1));
    }
}

TEST_CASE("advance() returns no step while less than one step has accumulated", "[timestep][advance]") {
    FixedTimestep timestep(0.25);

    REQUIRE(timestep.advance(0.0) == 0);
    REQUIRE(timestep.advance(0.125) == 0);
    REQUIRE_THAT(timestep.accumulator(), WithinAbs(0.125, 1e-12));
    REQUIRE_THAT(timestep.alpha(), WithinAbs(0.5, 1e-12));
}

TEST_CASE("advance() returns one step for exactly one step of time", "[timestep][advance]") {
    FixedTimestep timestep(0.25);

    REQUIRE(timestep.advance(0.25) == 1);
    REQUIRE_THAT(timestep.accumulator(), WithinAbs(0.0, 1e-12));
}

TEST_CASE("advance() keeps the remainder for the next frame", "[timestep][advance]") {
    FixedTimestep timestep(0.25);

    REQUIRE(timestep.advance(0.625) == 2); // 2 steps, 0.125 left over
    REQUIRE_THAT(timestep.accumulator(), WithinAbs(0.125, 1e-12));

    REQUIRE(timestep.advance(0.125) == 1); // 0.125 + 0.125 = one more step
    REQUIRE_THAT(timestep.accumulator(), WithinAbs(0.0, 1e-12));
}

TEST_CASE("Many small frames add up to the right number of steps", "[timestep][advance]") {
    FixedTimestep timestep(0.25);
    int total = 0;

    for (int i = 0; i < 16; ++i) {
        total += timestep.advance(0.0625); // 16 x 0.0625 = 1 second
    }

    REQUIRE(total == 4);
    REQUIRE_THAT(timestep.accumulator(), WithinAbs(0.0, 1e-12));
}

TEST_CASE("advance() works with a realistic 60 Hz step", "[timestep][advance]") {
    constexpr double dt = 1.0 / 60.0;
    FixedTimestep timestep(dt);
    int total = 0;

    // One second of frames at 144 Hz must give about 60 steps.
    for (int i = 0; i < 144; ++i) {
        total += timestep.advance(1.0 / 144.0);
    }

    // Rounding may leave the last step in the accumulator.
    REQUIRE((total == 59 || total == 60));
    REQUIRE(timestep.accumulator() >= 0.0);
    REQUIRE(timestep.accumulator() < dt);
}

TEST_CASE("advance() never returns more than the maximum", "[timestep][advance][clamp]") {
    FixedTimestep timestep(0.25, 3);

    SECTION("a long frame is clamped and the extra time is dropped") {
        REQUIRE(timestep.advance(10.0) == 3);
        REQUIRE_THAT(timestep.accumulator(), WithinAbs(0.0, 1e-12));
    }
    SECTION("exactly the maximum is not clamped and keeps its remainder") {
        REQUIRE(timestep.advance(0.875) == 3); // 3 steps, 0.125 left over
        REQUIRE_THAT(timestep.accumulator(), WithinAbs(0.125, 1e-12));
    }
    SECTION("the next frame starts fresh after a clamp") {
        REQUIRE(timestep.advance(10.0) == 3);
        REQUIRE(timestep.advance(0.25) == 1);
    }
}

TEST_CASE("advance() rejects an invalid frame duration and keeps its state", "[timestep][advance]") {
    FixedTimestep timestep(0.25);
    REQUIRE(timestep.advance(0.125) == 0);

    REQUIRE_THROWS_AS(timestep.advance(-0.1), std::invalid_argument);
    REQUIRE_THROWS_AS(timestep.advance(kNaN), std::invalid_argument);
    REQUIRE_THROWS_AS(timestep.advance(kInf), std::invalid_argument);

    REQUIRE_THAT(timestep.accumulator(), WithinAbs(0.125, 1e-12));
}

TEST_CASE("alpha() is always >= 0 and < 1", "[timestep][alpha]") {
    FixedTimestep timestep(0.25);

    for (const double frame : {0.1, 0.2, 0.05, 0.3, 0.25, 0.01}) {
        timestep.advance(frame);
        CAPTURE(frame, timestep.alpha());
        REQUIRE(timestep.alpha() >= 0.0);
        REQUIRE(timestep.alpha() < 1.0);
    }
}

// ---------------------------------------------------------------------------
// Edge cases
// ---------------------------------------------------------------------------

TEST_CASE("advance() clamps a huge frame instead of overflowing", "[timestep][advance][clamp][edge]") {
    // accumulator / step can exceed INT_MAX: converting it to int is
    // undefined behaviour (on x86 it gives INT_MIN, a negative step count).
    FixedTimestep timestep(0.25, 3);

    SECTION("an absurdly long frame") {
        REQUIRE(timestep.advance(1e30) == 3);
        REQUIRE_THAT(timestep.accumulator(), WithinAbs(0.0, 1e-12));
    }
    SECTION("a long pause with a realistic 60 Hz step") {
        FixedTimestep realistic(1.0 / 60.0, 5);
        // 1e9 s * 60 = 6e9 steps, more than INT_MAX (~2.1e9).
        REQUIRE(realistic.advance(1e9) == 5);
        REQUIRE_THAT(realistic.accumulator(), WithinAbs(0.0, 1e-12));
    }
}

TEST_CASE("advance() neither creates nor loses time", "[timestep][advance][edge]") {
    // Without clamping, steps * stepSeconds + accumulator must equal the
    // total time passed to advance(). With step = 0.1 (not exact in binary),
    // 1.0 / 0.1 rounds up to 10 while fmod(1.0, 0.1) is ~0.1: computing
    // the count and the remainder separately can create a whole extra step.
    FixedTimestep timestep(0.1, 100);

    const int steps = timestep.advance(1.0);
    CAPTURE(steps, timestep.accumulator());

    REQUIRE_THAT(steps * 0.1 + timestep.accumulator(), WithinAbs(1.0, 1e-9));
    REQUIRE(timestep.accumulator() >= 0.0);
    REQUIRE(timestep.accumulator() < timestep.stepSeconds());
}

TEST_CASE("Time is conserved over many frames with an inexact step", "[timestep][advance][edge]") {
    constexpr double dt = 1.0 / 60.0;
    FixedTimestep timestep(dt, 1000);
    int total = 0;
    double elapsed = 0.0;

    for (const double frame : {0.1, 0.3, 1.0 / 144.0, 0.05, 0.7, 0.016, 0.2}) {
        total += timestep.advance(frame);
        elapsed += frame;
        CAPTURE(frame, total, timestep.accumulator());
        REQUIRE_THAT(total * dt + timestep.accumulator(), WithinAbs(elapsed, 1e-9));
    }
}

TEST_CASE("advance() accepts a negative zero frame", "[timestep][advance][edge]") {
    // -0.0 >= 0.0 is true: it is a valid zero-length frame.
    FixedTimestep timestep(0.25);

    REQUIRE(timestep.advance(-0.0) == 0);
    REQUIRE_THAT(timestep.accumulator(), WithinAbs(0.0, 1e-12));
}

TEST_CASE("advance() with a maximum of 1 step per frame", "[timestep][advance][clamp][edge]") {
    FixedTimestep timestep(0.25, 1);

    REQUIRE(timestep.advance(0.25) == 1);   // exactly the maximum: no clamp
    REQUIRE(timestep.advance(0.375) == 1);  // 1 step, 0.125 left over
    REQUIRE_THAT(timestep.accumulator(), WithinAbs(0.125, 1e-12));
    REQUIRE(timestep.advance(0.5) == 1);    // 2.5 steps due: clamped, reset
    REQUIRE_THAT(timestep.accumulator(), WithinAbs(0.0, 1e-12));
}
