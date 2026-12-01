#include "ecosim/Genome.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <limits>
#include <random>
#include <stdexcept>

using Catch::Matchers::WithinAbs;
using ecosim::Genome;
using ecosim::GenomeBounds;

namespace {

bool sameGenome(const Genome& a, const Genome& b) {
    return a.maxSpeed == b.maxSpeed && a.perceptionRadius == b.perceptionRadius;
}

bool isInside(const Genome& g, const GenomeBounds& b) {
    return g.maxSpeed >= b.min.maxSpeed && g.maxSpeed <= b.max.maxSpeed &&
           g.perceptionRadius >= b.min.perceptionRadius && g.perceptionRadius <= b.max.perceptionRadius;
}

} // namespace

TEST_CASE("Default genome and bounds", "[genome]") {
    const Genome g;
    REQUIRE(g.maxSpeed == 0.0f);
    REQUIRE(g.perceptionRadius == 0.0f);

    const GenomeBounds b;
    REQUIRE(b.min.maxSpeed == 0.5f);
    REQUIRE(b.min.perceptionRadius == 0.0f);
    REQUIRE(b.max.maxSpeed == 50.0f);
    REQUIRE(b.max.perceptionRadius == 50.0f);
}

TEST_CASE("clamped() keeps each trait inside its bounds", "[genome][clamp]") {
    const GenomeBounds bounds{Genome{1.0f, 2.0f}, Genome{10.0f, 20.0f}};

    SECTION("values inside are unchanged") {
        REQUIRE(sameGenome(clamped(Genome{5.0f, 7.0f}, bounds), Genome{5.0f, 7.0f}));
    }
    SECTION("values exactly on the bounds are unchanged") {
        REQUIRE(sameGenome(clamped(Genome{1.0f, 20.0f}, bounds), Genome{1.0f, 20.0f}));
    }
    SECTION("values below are raised to the minimum") {
        REQUIRE(sameGenome(clamped(Genome{0.0f, -3.0f}, bounds), Genome{1.0f, 2.0f}));
    }
    SECTION("values above are lowered to the maximum") {
        REQUIRE(sameGenome(clamped(Genome{99.0f, 99.0f}, bounds), Genome{10.0f, 20.0f}));
    }
    SECTION("each trait is clamped independently") {
        REQUIRE(sameGenome(clamped(Genome{0.0f, 99.0f}, bounds), Genome{1.0f, 20.0f}));
    }
}

TEST_CASE("mutated() with a standard deviation of 0 copies the parent", "[genome][mutation]") {
    std::mt19937_64 rng(7);
    const std::mt19937_64 before = rng;
    const GenomeBounds bounds;

    SECTION("a parent inside the bounds is copied exactly") {
        REQUIRE(sameGenome(mutated(Genome{10.0f, 5.0f}, 0.0f, bounds, rng), Genome{10.0f, 5.0f}));
    }
    SECTION("a parent outside the bounds is clamped") {
        REQUIRE(sameGenome(mutated(Genome{80.0f, 5.0f}, 0.0f, bounds, rng), Genome{50.0f, 5.0f}));
    }
    // No random number was drawn: the engine is still in its initial state.
    REQUIRE(rng == before);
}

TEST_CASE("mutated() never leaves the bounds", "[genome][mutation]") {
    std::mt19937_64 rng(1);
    const GenomeBounds bounds{Genome{1.0f, 0.0f}, Genome{20.0f, 15.0f}};

    for (int i = 0; i < 2000; ++i) {
        // A huge deviation: many raw values would fall outside without clamping.
        const Genome child = mutated(Genome{10.0f, 10.0f}, 2.0f, bounds, rng);
        CAPTURE(i, child.maxSpeed, child.perceptionRadius);
        REQUIRE(isInside(child, bounds));
    }
}

TEST_CASE("mutated() changes each trait by a relative amount", "[genome][mutation]") {
    // With stdDev = 0.1, child / parent follows a normal distribution of
    // mean 1 and standard deviation 0.1, for both traits and whatever their scale.
    std::mt19937_64 rng(2024);
    const GenomeBounds wide{Genome{0.0f, 0.0f}, Genome{1000.0f, 1000.0f}};
    const Genome parent{10.0f, 40.0f};
    constexpr int kSamples = 20000;

    double sumSpeed = 0.0, sumSpeedSq = 0.0, sumPerception = 0.0, sumPerceptionSq = 0.0;
    for (int i = 0; i < kSamples; ++i) {
        const Genome child = mutated(parent, 0.1f, wide, rng);
        const double rs = child.maxSpeed / parent.maxSpeed;
        const double rp = child.perceptionRadius / parent.perceptionRadius;
        sumSpeed += rs;
        sumSpeedSq += rs * rs;
        sumPerception += rp;
        sumPerceptionSq += rp * rp;
    }
    const double meanSpeed = sumSpeed / kSamples;
    const double meanPerception = sumPerception / kSamples;
    const double sdSpeed = std::sqrt(sumSpeedSq / kSamples - meanSpeed * meanSpeed);
    const double sdPerception = std::sqrt(sumPerceptionSq / kSamples - meanPerception * meanPerception);

    REQUIRE_THAT(meanSpeed, WithinAbs(1.0, 0.01));
    REQUIRE_THAT(meanPerception, WithinAbs(1.0, 0.01));
    REQUIRE_THAT(sdSpeed, WithinAbs(0.1, 0.01));
    REQUIRE_THAT(sdPerception, WithinAbs(0.1, 0.01));
}

TEST_CASE("mutated() advances the engine it is given", "[genome][mutation]") {
    // The engine is passed by reference: two calls give two different children.
    std::mt19937_64 rng(3);
    const Genome parent{10.0f, 10.0f};

    const Genome first = mutated(parent, 0.1f, GenomeBounds{}, rng);
    const Genome second = mutated(parent, 0.1f, GenomeBounds{}, rng);

    REQUIRE_FALSE(sameGenome(first, second));
}

TEST_CASE("mutated() is deterministic for a given seed", "[genome][mutation][determinism]") {
    std::mt19937_64 a(99);
    std::mt19937_64 b(99);
    const Genome parent{10.0f, 10.0f};

    for (int i = 0; i < 100; ++i) {
        REQUIRE(sameGenome(mutated(parent, 0.3f, GenomeBounds{}, a), mutated(parent, 0.3f, GenomeBounds{}, b)));
    }
}

// ---------------------------------------------------------------------------
// Edge cases
// ---------------------------------------------------------------------------

TEST_CASE("clamped() handles non-finite traits", "[genome][clamp][edge]") {
    const GenomeBounds bounds{Genome{1.0f, 2.0f}, Genome{10.0f, 20.0f}};
    const float inf = std::numeric_limits<float>::infinity();
    const float nan = std::numeric_limits<float>::quiet_NaN();

    SECTION("infinities go to the matching bound") {
        REQUIRE(sameGenome(clamped(Genome{inf, -inf}, bounds), Genome{10.0f, 2.0f}));
        REQUIRE(sameGenome(clamped(Genome{-inf, inf}, bounds), Genome{1.0f, 20.0f}));
    }
    SECTION("NaN becomes the minimum") {
        REQUIRE(sameGenome(clamped(Genome{nan, 7.0f}, bounds), Genome{1.0f, 7.0f}));
        REQUIRE(sameGenome(clamped(Genome{5.0f, nan}, bounds), Genome{5.0f, 2.0f}));
    }
}

TEST_CASE("clamped() with min == max gives that value", "[genome][clamp][edge]") {
    const GenomeBounds fixed{Genome{3.0f, 4.0f}, Genome{3.0f, 4.0f}};
    REQUIRE(sameGenome(clamped(Genome{0.0f, 99.0f}, fixed), Genome{3.0f, 4.0f}));
}

TEST_CASE("clamped() with min > max gives the min", "[genome][clamp][edge]") {
    // Documented: validate() forbids such bounds in a config, but clamped()
    // stays defined (std::clamp would be undefined behaviour here).
    const GenomeBounds inverted{Genome{10.0f, 20.0f}, Genome{1.0f, 2.0f}};
    REQUIRE(sameGenome(clamped(Genome{5.0f, 0.0f}, inverted), Genome{10.0f, 20.0f}));
    REQUIRE(sameGenome(clamped(Genome{99.0f, 99.0f}, inverted), Genome{10.0f, 20.0f}));
}

TEST_CASE("mutated() rejects an invalid standard deviation", "[genome][mutation][edge]") {
    std::mt19937_64 rng(11);
    const std::mt19937_64 before = rng;
    const Genome parent{10.0f, 10.0f};

    for (const float bad : {-0.1f, -std::numeric_limits<float>::infinity(),
                            std::numeric_limits<float>::infinity(),
                            std::numeric_limits<float>::quiet_NaN()}) {
        CAPTURE(bad);
        REQUIRE_THROWS_AS(mutated(parent, bad, GenomeBounds{}, rng), std::invalid_argument);
    }
    // Nothing was drawn.
    REQUIRE(rng == before);
}

TEST_CASE("mutated() with a standard deviation of 0 still clamps NaN traits", "[genome][mutation][edge]") {
    std::mt19937_64 rng(5);
    const GenomeBounds bounds;
    const Genome child = mutated(Genome{std::numeric_limits<float>::quiet_NaN(), 5.0f}, 0.0f, bounds, rng);
    REQUIRE(sameGenome(child, Genome{0.5f, 5.0f}));
}

TEST_CASE("mutated() stays in bounds for non-finite parents", "[genome][mutation][edge]") {
    std::mt19937_64 rng(8);
    const GenomeBounds bounds;
    const float inf = std::numeric_limits<float>::infinity();
    const float nan = std::numeric_limits<float>::quiet_NaN();

    for (int i = 0; i < 200; ++i) {
        // 1 + n is often negative with stdDev = 2: inf * (1 + n) is then -inf.
        const Genome child = mutated(Genome{inf, nan}, 2.0f, bounds, rng);
        CAPTURE(i, child.maxSpeed, child.perceptionRadius);
        REQUIRE(isInside(child, bounds));
    }
}

TEST_CASE("mutated() never changes a trait equal to 0", "[genome][mutation][edge]") {
    // The mutation is relative: 0 * (1 + n) is 0. A blind lineage stays blind.
    std::mt19937_64 rng(13);
    const GenomeBounds bounds; // min perceptionRadius is 0

    for (int i = 0; i < 100; ++i) {
        const Genome child = mutated(Genome{10.0f, 0.0f}, 0.5f, bounds, rng);
        REQUIRE(child.perceptionRadius == 0.0f);
    }
}

TEST_CASE("mutated() keeps the declared order of the draws", "[genome][mutation][edge]") {
    // maxSpeed uses the first draw, perceptionRadius the second.
    std::mt19937_64 rng(21);
    std::mt19937_64 replay(21);
    const GenomeBounds wide{Genome{0.0f, 0.0f}, Genome{1000.0f, 1000.0f}};

    const Genome child = mutated(Genome{10.0f, 10.0f}, 0.2f, wide, rng);

    std::normal_distribution<float> dist(0.0f, 0.2f);
    const float first = dist(replay);
    const float second = dist(replay);
    REQUIRE(child.maxSpeed == 10.0f * (1.0f + first));
    REQUIRE(child.perceptionRadius == 10.0f * (1.0f + second));
}
