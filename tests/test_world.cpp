#include "ecosim/World.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <limits>
#include <stdexcept>

using Catch::Matchers::WithinAbs;
using ecosim::World;

TEST_CASE("A new world stores its size and starts at time zero", "[world]") {
    const World world(100.0f, 50.0f);

    REQUIRE_THAT(world.width(), WithinAbs(100.0, 1e-6));
    REQUIRE_THAT(world.height(), WithinAbs(50.0, 1e-6));
    REQUIRE(world.tickCount() == 0);
    REQUIRE_THAT(world.elapsedTime(), WithinAbs(0.0, 1e-12));
}

TEST_CASE("A world rejects a size that is not strictly positive", "[world]") {
    REQUIRE_THROWS_AS(World(0.0f, 10.0f), std::invalid_argument);
    REQUIRE_THROWS_AS(World(10.0f, 0.0f), std::invalid_argument);
    REQUIRE_THROWS_AS(World(-1.0f, 10.0f), std::invalid_argument);
    REQUIRE_THROWS_AS(World(10.0f, -1.0f), std::invalid_argument);
}

TEST_CASE("step() advances the tick counter and the elapsed time", "[world][step]") {
    World world(100.0f, 100.0f);
    constexpr double dt = 1.0 / 60.0;

    SECTION("one step") {
        world.step(dt);
        REQUIRE(world.tickCount() == 1);
        REQUIRE_THAT(world.elapsedTime(), WithinAbs(dt, 1e-12));
    }

    SECTION("sixty steps add up to one second") {
        for (int i = 0; i < 60; ++i) {
            world.step(dt);
        }
        REQUIRE(world.tickCount() == 60);
        REQUIRE_THAT(world.elapsedTime(), WithinAbs(1.0, 1e-9));
    }
}

TEST_CASE("step() rejects a time step that is not strictly positive", "[world][step]") {
    World world(100.0f, 100.0f);

    REQUIRE_THROWS_AS(world.step(0.0), std::invalid_argument);
    REQUIRE_THROWS_AS(world.step(-0.1), std::invalid_argument);

    // A rejected step must not change the state of the world.
    REQUIRE(world.tickCount() == 0);
    REQUIRE_THAT(world.elapsedTime(), WithinAbs(0.0, 1e-12));
}

TEST_CASE("wrapX() keeps x coordinates inside 0 <= x < width", "[world][wrap]") {
    const World world(100.0f, 50.0f);

    SECTION("a coordinate already inside is unchanged") {
        REQUIRE_THAT(world.wrapX(0.0f), WithinAbs(0.0, 1e-5));
        REQUIRE_THAT(world.wrapX(42.5f), WithinAbs(42.5, 1e-5));
    }
    SECTION("past the right edge comes back on the left") {
        REQUIRE_THAT(world.wrapX(105.0f), WithinAbs(5.0, 1e-5));
        REQUIRE_THAT(world.wrapX(250.0f), WithinAbs(50.0, 1e-5));
    }
    SECTION("past the left edge comes back on the right") {
        REQUIRE_THAT(world.wrapX(-5.0f), WithinAbs(95.0, 1e-5));
        REQUIRE_THAT(world.wrapX(-150.0f), WithinAbs(50.0, 1e-5));
    }
    SECTION("exactly on the right edge maps to zero") {
        REQUIRE_THAT(world.wrapX(100.0f), WithinAbs(0.0, 1e-5));
    }
}

TEST_CASE("wrapY() keeps y coordinates inside 0 <= y < height", "[world][wrap]") {
    const World world(100.0f, 50.0f);

    REQUIRE_THAT(world.wrapY(25.0f), WithinAbs(25.0, 1e-5));
    REQUIRE_THAT(world.wrapY(55.0f), WithinAbs(5.0, 1e-5));
    REQUIRE_THAT(world.wrapY(-5.0f), WithinAbs(45.0, 1e-5));
    REQUIRE_THAT(world.wrapY(50.0f), WithinAbs(0.0, 1e-5));
}

// ---------------------------------------------------------------------------
// Edge cases
// ---------------------------------------------------------------------------

namespace {
constexpr float kNaNf = std::numeric_limits<float>::quiet_NaN();
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
constexpr float kInff = std::numeric_limits<float>::infinity();
constexpr double kInf = std::numeric_limits<double>::infinity();

bool isInside(float value, float size) {
    return value >= 0.0f && value < size;
}
} // namespace

TEST_CASE("A world accepts very small and non-integer sizes", "[world][edge]") {
    REQUIRE_NOTHROW(World(1e-6f, 1e-6f));

    const World world(0.5f, 2.25f);
    REQUIRE_THAT(world.width(), WithinAbs(0.5, 1e-6));
    REQUIRE_THAT(world.height(), WithinAbs(2.25, 1e-6));
}

TEST_CASE("A world rejects a NaN size", "[world][edge]") {
    // NaN is not "strictly positive", but NaN <= 0 is false.
    REQUIRE_THROWS_AS(World(kNaNf, 10.0f), std::invalid_argument);
    REQUIRE_THROWS_AS(World(10.0f, kNaNf), std::invalid_argument);
}

TEST_CASE("A world rejects an infinite size", "[world][edge]") {
    // inf > 0 is true, but an infinite world would break wrapX/wrapY:
    // fmod(x, inf) returns x unchanged.
    REQUIRE_THROWS_AS(World(kInff, 10.0f), std::invalid_argument);
    REQUIRE_THROWS_AS(World(10.0f, kInff), std::invalid_argument);
    REQUIRE_THROWS_AS(World(-kInff, 10.0f), std::invalid_argument);
    REQUIRE_THROWS_AS(World(10.0f, -kInff), std::invalid_argument);
}

TEST_CASE("step() rejects an infinite time step", "[world][step][edge]") {
    World world(100.0f, 100.0f);

    REQUIRE_THROWS_AS(world.step(kInf), std::invalid_argument);
    REQUIRE_THROWS_AS(world.step(-kInf), std::invalid_argument);
    REQUIRE(world.tickCount() == 0);
    REQUIRE_THAT(world.elapsedTime(), WithinAbs(0.0, 1e-12));
}

TEST_CASE("step() rejects a NaN time step", "[world][step][edge]") {
    World world(100.0f, 100.0f);

    REQUIRE_THROWS_AS(world.step(kNaN), std::invalid_argument);
    REQUIRE(world.tickCount() == 0);
    REQUIRE_THAT(world.elapsedTime(), WithinAbs(0.0, 1e-12));
}

TEST_CASE("step() keeps working after a rejected step", "[world][step][edge]") {
    World world(100.0f, 100.0f);

    world.step(0.5);
    REQUIRE_THROWS_AS(world.step(-1.0), std::invalid_argument);
    world.step(0.25);

    REQUIRE(world.tickCount() == 2);
    REQUIRE_THAT(world.elapsedTime(), WithinAbs(0.75, 1e-12));
}

TEST_CASE("step() accumulates time steps of different sizes", "[world][step][edge]") {
    World world(100.0f, 100.0f);

    world.step(1e-9); // a tiny but positive dt is valid
    world.step(0.1);
    world.step(2.0);

    REQUIRE(world.tickCount() == 3);
    REQUIRE_THAT(world.elapsedTime(), WithinAbs(2.100000001, 1e-12));
}

TEST_CASE("wrapX() handles exact multiples of the width", "[world][wrap][edge]") {
    const World world(100.0f, 50.0f);

    REQUIRE_THAT(world.wrapX(200.0f), WithinAbs(0.0, 1e-5));
    REQUIRE_THAT(world.wrapX(-100.0f), WithinAbs(0.0, 1e-5));
    REQUIRE_THAT(world.wrapX(-200.0f), WithinAbs(0.0, 1e-5));
}

TEST_CASE("wrapX() keeps a coordinate just below the right edge", "[world][wrap][edge]") {
    const World world(100.0f, 50.0f);
    const float justBelow = std::nextafter(100.0f, 0.0f);

    REQUIRE(world.wrapX(justBelow) == justBelow);
}

TEST_CASE("wrapX() never returns width for tiny negative coordinates", "[world][wrap][edge]") {
    // fmod(-1e-7, 100) + 100 rounds to exactly 100.0f in float,
    // which is outside the documented range [0, width).
    const World world(100.0f, 50.0f);

    for (const float x : {-1e-7f, -1e-6f, -std::numeric_limits<float>::denorm_min()}) {
        CAPTURE(x);
        const float wrapped = world.wrapX(x);
        CAPTURE(wrapped);
        REQUIRE(isInside(wrapped, world.width()));
    }
}

TEST_CASE("wrapX() stays inside the world for very large coordinates", "[world][wrap][edge]") {
    const World world(100.0f, 50.0f);

    for (const float x : {1e9f, -1e9f, 1e30f, -1e30f}) {
        CAPTURE(x);
        REQUIRE(isInside(world.wrapX(x), world.width()));
    }
}

TEST_CASE("wrapX() works with a non-integer width", "[world][wrap][edge]") {
    const World world(2.5f, 1.0f);

    REQUIRE_THAT(world.wrapX(3.0f), WithinAbs(0.5, 1e-5));
    REQUIRE_THAT(world.wrapX(-0.5f), WithinAbs(2.0, 1e-5));
    REQUIRE_THAT(world.wrapX(2.5f), WithinAbs(0.0, 1e-5));
}

TEST_CASE("wrapY() handles the same edge cases as wrapX()", "[world][wrap][edge]") {
    const World world(100.0f, 50.0f);

    SECTION("several heights away") {
        REQUIRE_THAT(world.wrapY(125.0f), WithinAbs(25.0, 1e-5));
        REQUIRE_THAT(world.wrapY(-75.0f), WithinAbs(25.0, 1e-5));
    }
    SECTION("exact multiples of the height") {
        REQUIRE_THAT(world.wrapY(0.0f), WithinAbs(0.0, 1e-5));
        REQUIRE_THAT(world.wrapY(-50.0f), WithinAbs(0.0, 1e-5));
        REQUIRE_THAT(world.wrapY(150.0f), WithinAbs(0.0, 1e-5));
    }
    SECTION("uses the height, not the width") {
        // 75 is inside [0, width) but outside [0, height).
        REQUIRE_THAT(world.wrapY(75.0f), WithinAbs(25.0, 1e-5));
    }
    SECTION("tiny negative coordinates stay strictly below height") {
        for (const float y : {-1e-7f, -1e-6f}) {
            CAPTURE(y);
            REQUIRE(isInside(world.wrapY(y), world.height()));
        }
    }
}
