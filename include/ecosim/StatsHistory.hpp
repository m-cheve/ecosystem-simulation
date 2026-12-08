#pragma once

#include "ecosim/Stats.hpp"

#include <array>
#include <cstddef>
#include <string_view>
#include <vector>

namespace ecosim {

/// @brief One point of the history: the population statistics at a simulated time.
struct StatsSample {
    double time = 0.0;      ///< Simulated time, in seconds.
    PopulationStats stats;  ///< The statistics at that time.
};

/// @brief The values of PopulationStats that can be plotted.
enum class StatField {
    AgentCount,
    FoodCount,
    MeanEnergy,
    MeanSpeed,
    MeanPerception,
};

/// @brief Every StatField, in declaration order: lets the viewer loop over them.
inline constexpr std::array<StatField, 5> kAllStatFields = {
    StatField::AgentCount, StatField::FoodCount, StatField::MeanEnergy,
    StatField::MeanSpeed, StatField::MeanPerception,
};

/**
 * @brief Returns the value of @p field in @p stats, as a float (the type the
 *        plotting functions expect). Counts are converted to float.
 *
 * A float represents every integer only up to 2^24 (16 777 216): larger
 * counts are rounded to the nearest representable value, which is fine for
 * a plot.
 */
[[nodiscard]] float statValue(const PopulationStats& stats, StatField field) noexcept;

/**
 * @brief Returns a short name for @p field, to label a plot:
 *        "Agents", "Food", "Mean energy", "Mean speed", "Mean perception".
 */
[[nodiscard]] std::string_view statName(StatField field) noexcept;

/**
 * @brief The last capacity() samples of the simulation, for the plots.
 *
 * A ring buffer: the memory is allocated once, at construction. When the
 * history is full, push() overwrites the oldest sample, so the plots always
 * show the most recent period and the memory never grows, however long the
 * simulation runs.
 *
 * Indices are chronological: at(0) is the oldest sample kept, at(size() - 1)
 * the newest, whatever the position of the samples in the internal storage.
 */
class StatsHistory {
public:
    /**
     * @brief Creates an empty history that keeps at most @p capacity samples.
     * @throws std::invalid_argument if @p capacity is 0.
     */
    explicit StatsHistory(std::size_t capacity);

    /// @brief Returns the maximum number of samples kept.
    [[nodiscard]] std::size_t capacity() const noexcept;
    /// @brief Returns the number of samples currently kept, in [0, capacity()].
    [[nodiscard]] std::size_t size() const noexcept;
    /// @brief Returns true when no sample is kept.
    [[nodiscard]] bool empty() const noexcept;

    /**
     * @brief Adds @p sample as the newest one.
     *
     * When the history is full, the oldest sample is dropped to make room.
     * Never allocates memory.
     */
    void push(const StatsSample& sample) noexcept;

    /// @brief Removes every sample. The capacity is kept.
    void clear() noexcept;

    /**
     * @brief Returns the sample at chronological index @p index (0 is the oldest).
     * @throws std::out_of_range if @p index >= size().
     */
    [[nodiscard]] const StatsSample& at(std::size_t index) const;

    /**
     * @brief Returns the newest sample.
     * @throws std::out_of_range if the history is empty.
     */
    [[nodiscard]] const StatsSample& latest() const;

    /**
     * @brief Writes the values of @p field into @p out, oldest first.
     *
     * @p out is resized to size(). Its memory is reused: the viewer calls this
     * every frame with the same vector, which then never allocates again once
     * it has reached capacity() elements.
     */
    void copySeries(StatField field, std::vector<float>& out) const;

private:
    std::vector<StatsSample> samples_;  ///< Storage, of size capacity() from construction.
    std::size_t start_ = 0;             ///< Storage index of the oldest sample.
    std::size_t size_ = 0;              ///< Number of samples kept.
};

} // namespace ecosim
