#include "ecosim/Vec2.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <limits>

using Catch::Matchers::WithinAbs;
using ecosim::Vec2;

TEST_CASE("A default Vec2 is the zero vector", "[vec2]") {
    const Vec2 v;
    REQUIRE(v.x == 0.0f);
    REQUIRE(v.y == 0.0f);
}

TEST_CASE("Vec2 arithmetic works component by component", "[vec2]") {
    const Vec2 a{1.0f, 2.0f};
    const Vec2 b{3.0f, -5.0f};

    SECTION("addition") {
        REQUIRE(a + b == Vec2{4.0f, -3.0f});
    }
    SECTION("subtraction") {
        REQUIRE(a - b == Vec2{-2.0f, 7.0f});
        REQUIRE(b - a == Vec2{2.0f, -7.0f});
    }
    SECTION("multiplication by a scalar, on both sides") {
        REQUIRE(a * 2.0f == Vec2{2.0f, 4.0f});
        REQUIRE(2.0f * a == Vec2{2.0f, 4.0f});
        REQUIRE(a * 0.0f == Vec2{0.0f, 0.0f});
        REQUIRE(a * -1.0f == Vec2{-1.0f, -2.0f});
    }
    SECTION("compound addition modifies the left operand and returns it") {
        Vec2 c = a;
        Vec2& result = (c += b);
        REQUIRE(c == Vec2{4.0f, -3.0f});
        REQUIRE(&result == &c);
    }
}

TEST_CASE("Vec2 equality compares both components", "[vec2]") {
    REQUIRE(Vec2{1.0f, 2.0f} == Vec2{1.0f, 2.0f});
    REQUIRE_FALSE(Vec2{1.0f, 2.0f} == Vec2{1.0f, 3.0f});
    REQUIRE_FALSE(Vec2{1.0f, 2.0f} == Vec2{0.0f, 2.0f});
}

TEST_CASE("length() and lengthSquared() of a Vec2", "[vec2]") {
    const Vec2 v{3.0f, 4.0f}; // the classic 3-4-5 triangle

    REQUIRE_THAT(lengthSquared(v), WithinAbs(25.0, 1e-5));
    REQUIRE_THAT(length(v), WithinAbs(5.0, 1e-5));
    REQUIRE_THAT(length(Vec2{-3.0f, -4.0f}), WithinAbs(5.0, 1e-5));
    REQUIRE_THAT(length(Vec2{}), WithinAbs(0.0, 1e-6));
}

TEST_CASE("normalized() keeps the direction with a length of 1", "[vec2]") {
    SECTION("a general vector") {
        const Vec2 n = normalized(Vec2{3.0f, 4.0f});
        REQUIRE_THAT(n.x, WithinAbs(0.6, 1e-5));
        REQUIRE_THAT(n.y, WithinAbs(0.8, 1e-5));
        REQUIRE_THAT(length(n), WithinAbs(1.0, 1e-5));
    }
    SECTION("an axis-aligned vector") {
        const Vec2 n = normalized(Vec2{0.0f, -7.0f});
        REQUIRE_THAT(n.x, WithinAbs(0.0, 1e-6));
        REQUIRE_THAT(n.y, WithinAbs(-1.0, 1e-6));
    }
    SECTION("a very small vector") {
        REQUIRE_THAT(length(normalized(Vec2{1e-3f, 1e-3f})), WithinAbs(1.0, 1e-5));
    }
    SECTION("the zero vector stays zero instead of becoming NaN") {
        const Vec2 n = normalized(Vec2{});
        REQUIRE(n == Vec2{0.0f, 0.0f});
        REQUIRE_FALSE(std::isnan(n.x));
        REQUIRE_FALSE(std::isnan(n.y));
    }
}

// ---------------------------------------------------------------------------
// Edge cases
// ---------------------------------------------------------------------------

TEST_CASE("Vec2 arithmetic edge cases", "[vec2][edge]") {
    const Vec2 a{1.5f, -2.5f};

    SECTION("a vector minus itself is the zero vector") {
        REQUIRE(a - a == Vec2{});
    }
    SECTION("adding the zero vector changes nothing") {
        REQUIRE(a + Vec2{} == a);
        REQUIRE(Vec2{} + a == a);
    }
    SECTION("compound addition with itself doubles the vector") {
        Vec2 c = a;
        c += c;
        REQUIRE(c == Vec2{3.0f, -5.0f});
    }
    SECTION("compound addition can be chained") {
        Vec2 c{};
        (c += a) += a;
        REQUIRE(c == Vec2{3.0f, -5.0f});
    }
}

TEST_CASE("Vec2 equality is exact", "[vec2][edge]") {
    SECTION("a tiny difference makes two vectors different") {
        // The header promises EXACT equality: no tolerance hidden in operator==.
        REQUIRE_FALSE(Vec2{1.0f, 0.0f} == Vec2{std::nextafter(1.0f, 2.0f), 0.0f});
        REQUIRE_FALSE(Vec2{0.0f, 0.0f} == Vec2{1e-7f, 0.0f});
        REQUIRE_FALSE(Vec2{0.0f, 0.0f} == Vec2{0.0f, -1e-7f});
    }
    SECTION("equality is symmetric") {
        const Vec2 a{1.0f, 2.0f};
        const Vec2 b{1.0f, 2.5f};
        REQUIRE((a == b) == (b == a));
    }
    SECTION("+0 and -0 are equal, as in IEEE 754") {
        REQUIRE(Vec2{-0.0f, 0.0f} == Vec2{0.0f, -0.0f});
    }
    SECTION("a vector containing NaN is not equal to itself, as in IEEE 754") {
        const Vec2 n{std::numeric_limits<float>::quiet_NaN(), 0.0f};
        REQUIRE_FALSE(n == n);
    }
}

TEST_CASE("lengthSquared() and length() edge cases", "[vec2][edge]") {
    SECTION("the zero vector has a squared length of 0") {
        REQUIRE(lengthSquared(Vec2{}) == 0.0f);
    }
    SECTION("negative components give a positive squared length") {
        REQUIRE_THAT(lengthSquared(Vec2{-3.0f, -4.0f}), WithinAbs(25.0, 1e-5));
    }
    SECTION("an axis-aligned vector has the absolute value of its component as length") {
        REQUIRE_THAT(length(Vec2{-7.0f, 0.0f}), WithinAbs(7.0, 1e-6));
        REQUIRE_THAT(length(Vec2{0.0f, 2.5f}), WithinAbs(2.5, 1e-6));
    }
}

TEST_CASE("normalized() edge cases", "[vec2][edge]") {
    SECTION("a unit vector is unchanged") {
        const Vec2 n = normalized(Vec2{0.0f, 1.0f});
        REQUIRE_THAT(n.x, WithinAbs(0.0, 1e-6));
        REQUIRE_THAT(n.y, WithinAbs(1.0, 1e-6));
    }
    SECTION("a vector with negative components keeps its direction") {
        const Vec2 n = normalized(Vec2{-3.0f, -4.0f});
        REQUIRE_THAT(n.x, WithinAbs(-0.6, 1e-5));
        REQUIRE_THAT(n.y, WithinAbs(-0.8, 1e-5));
    }
    SECTION("normalizing twice gives the same result") {
        const Vec2 once = normalized(Vec2{5.0f, -12.0f});
        const Vec2 twice = normalized(once);
        REQUIRE_THAT(twice.x, WithinAbs(once.x, 1e-6));
        REQUIRE_THAT(twice.y, WithinAbs(once.y, 1e-6));
    }
    SECTION("a tiny but non-zero vector still gets a length of 1") {
        // Only the exact zero vector may return zero (see Vec2.hpp).
        REQUIRE_THAT(length(normalized(Vec2{1e-7f, 1e-7f})), WithinAbs(1.0, 1e-5));
    }
    SECTION("negative zero is treated as the zero vector") {
        const Vec2 n = normalized(Vec2{-0.0f, -0.0f});
        REQUIRE_FALSE(std::isnan(n.x));
        REQUIRE_FALSE(std::isnan(n.y));
        REQUIRE(n == Vec2{});
    }
}
