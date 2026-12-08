#include "ecosim/StatsHistory.hpp"

#include <catch2/catch_test_macros.hpp>

#include <set>
#include <stdexcept>
#include <string>
#include <vector>

using ecosim::PopulationStats;
using ecosim::StatField;
using ecosim::StatsHistory;
using ecosim::StatsSample;

namespace {

/// A sample whose time and agent count both equal @p n: easy to recognise.
StatsSample sampleNumber(std::size_t n) {
    StatsSample sample;
    sample.time = static_cast<double>(n);
    sample.stats.agentCount = n;
    return sample;
}

/// The times of every sample, oldest first.
std::vector<double> times(const StatsHistory& history) {
    std::vector<double> result;
    for (std::size_t i = 0; i < history.size(); ++i) result.push_back(history.at(i).time);
    return result;
}

} // namespace

// ---------------------------------------------------------------------------
// statValue() and statName()
// ---------------------------------------------------------------------------

TEST_CASE("statValue() reads each field", "[history]") {
    PopulationStats stats;
    stats.agentCount = 12;
    stats.foodCount = 345;
    stats.meanEnergy = 6.5f;
    stats.meanSpeed = 7.25f;
    stats.meanPerception = 8.75f;

    REQUIRE(ecosim::statValue(stats, StatField::AgentCount) == 12.0f);
    REQUIRE(ecosim::statValue(stats, StatField::FoodCount) == 345.0f);
    REQUIRE(ecosim::statValue(stats, StatField::MeanEnergy) == 6.5f);
    REQUIRE(ecosim::statValue(stats, StatField::MeanSpeed) == 7.25f);
    REQUIRE(ecosim::statValue(stats, StatField::MeanPerception) == 8.75f);
}

TEST_CASE("statName() gives the documented names", "[history]") {
    REQUIRE(ecosim::statName(StatField::AgentCount) == "Agents");
    REQUIRE(ecosim::statName(StatField::FoodCount) == "Food");
    REQUIRE(ecosim::statName(StatField::MeanEnergy) == "Mean energy");
    REQUIRE(ecosim::statName(StatField::MeanSpeed) == "Mean speed");
    REQUIRE(ecosim::statName(StatField::MeanPerception) == "Mean perception");
}

TEST_CASE("kAllStatFields lists every field once", "[history]") {
    std::set<std::string> names;
    for (const StatField field : ecosim::kAllStatFields) {
        names.insert(std::string(ecosim::statName(field)));
    }
    REQUIRE(names.size() == ecosim::kAllStatFields.size());
}

// ---------------------------------------------------------------------------
// Ring buffer
// ---------------------------------------------------------------------------

TEST_CASE("A new history is empty", "[history]") {
    const StatsHistory history(4);
    REQUIRE(history.capacity() == 4);
    REQUIRE(history.size() == 0);
    REQUIRE(history.empty());
    REQUIRE_THROWS_AS(history.latest(), std::out_of_range);
    REQUIRE_THROWS_AS(history.at(0), std::out_of_range);
}

TEST_CASE("A capacity of 0 is rejected", "[history][error]") {
    REQUIRE_THROWS_AS(StatsHistory(0), std::invalid_argument);
}

TEST_CASE("Samples are kept in chronological order until the history is full", "[history]") {
    StatsHistory history(4);
    for (std::size_t n = 1; n <= 3; ++n) history.push(sampleNumber(n));

    REQUIRE(history.size() == 3);
    REQUIRE_FALSE(history.empty());
    REQUIRE(times(history) == std::vector<double>{1.0, 2.0, 3.0});
    REQUIRE(history.latest().time == 3.0);
    REQUIRE(history.at(1).stats.agentCount == 2);
    REQUIRE_THROWS_AS(history.at(3), std::out_of_range);
}

TEST_CASE("When full, the oldest sample is overwritten", "[history]") {
    StatsHistory history(4);
    for (std::size_t n = 1; n <= 6; ++n) history.push(sampleNumber(n));

    REQUIRE(history.size() == 4);
    REQUIRE(history.capacity() == 4);
    REQUIRE(times(history) == std::vector<double>{3.0, 4.0, 5.0, 6.0});
    REQUIRE(history.latest().time == 6.0);
}

TEST_CASE("The order stays right after many turns of the ring", "[history]") {
    StatsHistory history(3);
    for (std::size_t n = 1; n <= 100; ++n) {
        history.push(sampleNumber(n));
        const std::size_t kept = n < 3 ? n : 3;
        REQUIRE(history.size() == kept);
        for (std::size_t i = 0; i < kept; ++i) {
            if (history.at(i).time != static_cast<double>(n - kept + 1 + i)) {
                CAPTURE(n, i, history.at(i).time);
                FAIL("wrong sample at this index");
            }
        }
    }
}

TEST_CASE("A capacity of 1 keeps only the newest sample", "[history]") {
    StatsHistory history(1);
    history.push(sampleNumber(1));
    history.push(sampleNumber(2));
    REQUIRE(history.size() == 1);
    REQUIRE(history.at(0).time == 2.0);
    REQUIRE(history.latest().time == 2.0);
}

TEST_CASE("clear() empties the history and keeps the capacity", "[history]") {
    StatsHistory history(3);
    for (std::size_t n = 1; n <= 5; ++n) history.push(sampleNumber(n));
    history.clear();

    REQUIRE(history.empty());
    REQUIRE(history.capacity() == 3);
    REQUIRE_THROWS_AS(history.latest(), std::out_of_range);

    history.push(sampleNumber(10));
    history.push(sampleNumber(11));
    REQUIRE(times(history) == std::vector<double>{10.0, 11.0});
}

// ---------------------------------------------------------------------------
// copySeries()
// ---------------------------------------------------------------------------

TEST_CASE("copySeries() writes one field, oldest first, even after wrapping", "[history]") {
    StatsHistory history(3);
    for (std::size_t n = 1; n <= 5; ++n) {
        StatsSample sample = sampleNumber(n);
        sample.stats.meanSpeed = static_cast<float>(n) * 10.0f;
        history.push(sample);
    }

    std::vector<float> series;
    history.copySeries(StatField::AgentCount, series);
    REQUIRE(series == std::vector<float>{3.0f, 4.0f, 5.0f});

    history.copySeries(StatField::MeanSpeed, series);
    REQUIRE(series == std::vector<float>{30.0f, 40.0f, 50.0f});
}

TEST_CASE("copySeries() resizes the output, up and down", "[history]") {
    StatsHistory history(10);
    std::vector<float> series(7, -1.0f);
    history.copySeries(StatField::FoodCount, series);
    REQUIRE(series.empty());

    history.push(sampleNumber(1));
    history.push(sampleNumber(2));
    history.copySeries(StatField::AgentCount, series);
    REQUIRE(series == std::vector<float>{1.0f, 2.0f});
}

TEST_CASE("copySeries() reuses the memory of the output", "[history]") {
    StatsHistory history(5);
    for (std::size_t n = 1; n <= 5; ++n) history.push(sampleNumber(n));

    std::vector<float> series;
    history.copySeries(StatField::AgentCount, series);
    const float* const data = series.data();
    for (std::size_t n = 6; n <= 20; ++n) {
        history.push(sampleNumber(n));
        history.copySeries(StatField::AgentCount, series);
        REQUIRE(series.data() == data); // no new allocation once at full size
    }
    REQUIRE(series == std::vector<float>{16.0f, 17.0f, 18.0f, 19.0f, 20.0f});
}

// ---------------------------------------------------------------------------
// Edge cases
// ---------------------------------------------------------------------------

TEST_CASE("Filling exactly to capacity overwrites nothing, the next push drops one", "[history]") {
    StatsHistory history(4);
    for (std::size_t n = 1; n <= 4; ++n) history.push(sampleNumber(n));

    REQUIRE(history.size() == history.capacity());
    REQUIRE(times(history) == std::vector<double>{1.0, 2.0, 3.0, 4.0});

    history.push(sampleNumber(5));
    REQUIRE(history.size() == 4);
    REQUIRE(times(history) == std::vector<double>{2.0, 3.0, 4.0, 5.0});
}

TEST_CASE("at() rejects every index past size(), including the largest one", "[history][error]") {
    StatsHistory history(4);
    for (std::size_t n = 1; n <= 6; ++n) history.push(sampleNumber(n)); // wrapped

    REQUIRE_THROWS_AS(history.at(4), std::out_of_range);  // == capacity
    REQUIRE_THROWS_AS(history.at(5), std::out_of_range);
    REQUIRE_THROWS_AS(history.at(static_cast<std::size_t>(-1)), std::out_of_range);
}

TEST_CASE("latest() is the same object as at(size() - 1)", "[history]") {
    StatsHistory history(3);
    for (std::size_t n = 1; n <= 7; ++n) {
        history.push(sampleNumber(n));
        REQUIRE(&history.latest() == &history.at(history.size() - 1));
        REQUIRE(history.latest().time == static_cast<double>(n));
    }
}

TEST_CASE("clear() after wrapping, then wrapping again, keeps the order right", "[history]") {
    // After 5 pushes into a capacity of 3 the oldest sample is no longer at the
    // start of the storage: clear() must not depend on that position.
    StatsHistory history(3);
    for (std::size_t n = 1; n <= 5; ++n) history.push(sampleNumber(n));
    history.clear();

    for (std::size_t n = 10; n <= 14; ++n) history.push(sampleNumber(n));
    REQUIRE(history.size() == 3);
    REQUIRE(times(history) == std::vector<double>{12.0, 13.0, 14.0});
    REQUIRE(history.latest().time == 14.0);
}

TEST_CASE("After clear(), the old indices are out of range", "[history][error]") {
    StatsHistory history(3);
    for (std::size_t n = 1; n <= 3; ++n) history.push(sampleNumber(n));
    history.clear();

    REQUIRE(history.size() == 0);
    REQUIRE_THROWS_AS(history.at(0), std::out_of_range);
    REQUIRE_THROWS_AS(history.at(2), std::out_of_range);
}

TEST_CASE("clear() on an empty history, or twice, is harmless", "[history]") {
    StatsHistory history(2);
    history.clear();
    history.clear();
    REQUIRE(history.empty());
    REQUIRE(history.capacity() == 2);

    history.push(sampleNumber(1));
    REQUIRE(times(history) == std::vector<double>{1.0});
}

TEST_CASE("A capacity of 1 survives many pushes and a clear()", "[history]") {
    StatsHistory history(1);
    for (std::size_t n = 1; n <= 50; ++n) {
        history.push(sampleNumber(n));
        REQUIRE(history.size() == 1);
        REQUIRE(history.latest().time == static_cast<double>(n));
        REQUIRE_THROWS_AS(history.at(1), std::out_of_range);
    }

    history.clear();
    REQUIRE(history.empty());
    REQUIRE_THROWS_AS(history.latest(), std::out_of_range);

    std::vector<float> series{1.0f, 2.0f};
    history.copySeries(StatField::AgentCount, series);
    REQUIRE(series.empty());
}

TEST_CASE("Every sample field is stored, not only time and agentCount", "[history]") {
    StatsHistory history(2);
    StatsSample sample;
    sample.time = 1.5;
    sample.stats.agentCount = 7;
    sample.stats.foodCount = 8;
    sample.stats.meanEnergy = 9.5f;
    sample.stats.meanSpeed = 10.25f;
    sample.stats.meanPerception = 11.75f;
    history.push(sample);

    const StatsSample& kept = history.latest();
    REQUIRE(kept.time == 1.5);
    REQUIRE(kept.stats.agentCount == 7);
    REQUIRE(kept.stats.foodCount == 8);
    REQUIRE(kept.stats.meanEnergy == 9.5f);
    REQUIRE(kept.stats.meanSpeed == 10.25f);
    REQUIRE(kept.stats.meanPerception == 11.75f);
}

TEST_CASE("copySeries() agrees with statValue(at(i)) for every field after wrapping", "[history]") {
    StatsHistory history(4);
    for (std::size_t n = 1; n <= 9; ++n) {
        StatsSample sample = sampleNumber(n);
        sample.stats.foodCount = n * 100;
        sample.stats.meanEnergy = static_cast<float>(n) + 0.5f;
        sample.stats.meanSpeed = static_cast<float>(n) * 2.0f;
        sample.stats.meanPerception = -static_cast<float>(n);
        history.push(sample);
    }

    std::vector<float> series;
    for (const StatField field : ecosim::kAllStatFields) {
        history.copySeries(field, series);
        CAPTURE(ecosim::statName(field));
        REQUIRE(series.size() == history.size());
        for (std::size_t i = 0; i < history.size(); ++i) {
            REQUIRE(series[i] == ecosim::statValue(history.at(i).stats, field));
        }
    }
}

TEST_CASE("copySeries() after clear() empties a previously filled output", "[history]") {
    StatsHistory history(3);
    for (std::size_t n = 1; n <= 3; ++n) history.push(sampleNumber(n));
    std::vector<float> series;
    history.copySeries(StatField::AgentCount, series);
    REQUIRE(series.size() == 3);

    history.clear();
    history.copySeries(StatField::AgentCount, series);
    REQUIRE(series.empty());
}

TEST_CASE("A copied history is independent of the original", "[history]") {
    StatsHistory original(3);
    for (std::size_t n = 1; n <= 4; ++n) original.push(sampleNumber(n)); // wrapped

    StatsHistory copy = original;
    REQUIRE(times(copy) == times(original));

    original.push(sampleNumber(5));
    copy.clear();
    REQUIRE(times(original) == std::vector<double>{3.0, 4.0, 5.0});
    REQUIRE(copy.empty());
    REQUIRE(copy.capacity() == 3);
}

TEST_CASE("push() and clear() are noexcept, at() and latest() may throw", "[history]") {
    StatsHistory history(1);
    STATIC_REQUIRE(noexcept(history.push(StatsSample{})));
    STATIC_REQUIRE(noexcept(history.clear()));
    STATIC_REQUIRE(noexcept(history.size()));
    STATIC_REQUIRE_FALSE(noexcept(history.at(0)));
    STATIC_REQUIRE_FALSE(noexcept(history.latest()));
}
