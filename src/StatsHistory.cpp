#include "ecosim/StatsHistory.hpp"

#include <stdexcept>

namespace ecosim {

float statValue(const PopulationStats& stats, StatField field) noexcept {
    switch (field) {
        case StatField::AgentCount:
            return static_cast<float>(stats.agentCount);

        case StatField::FoodCount:
            return static_cast<float>(stats.foodCount);

        case StatField::MeanEnergy:
            return static_cast<float>(stats.meanEnergy);

        case StatField::MeanPerception:
            return static_cast<float>(stats.meanPerception);

        case StatField::MeanSpeed:
            return static_cast<float>(stats.meanSpeed);
    } // Not adding a default will result in a warning if a case is not matched
    return 0.0f; // Must not occur
}

std::string_view statName(StatField field) noexcept {
    switch (field) {
        case StatField::AgentCount:
            return "Agents";

        case StatField::FoodCount:
            return "Food";

        case StatField::MeanEnergy:
            return "Mean energy";

        case StatField::MeanPerception:
            return "Mean perception";

        case StatField::MeanSpeed:
            return "Mean speed";
    } // Not adding a default will result in a warning if a case is not matched
    return {};
}

StatsHistory::StatsHistory(std::size_t capacity)
    :start_(0), size_(0)
{
    if (capacity == 0) {
        throw std::invalid_argument("Cannot create a StatsHistory with a capacity of 0");
    }
    samples_.resize(capacity);
}

std::size_t StatsHistory::capacity() const noexcept { return samples_.size(); }
std::size_t StatsHistory::size() const noexcept { return size_; }
bool StatsHistory::empty() const noexcept { return size_ == 0; }

void StatsHistory::push(const StatsSample& sample) noexcept {
    if (capacity() == size()) {
        samples_[start_] = sample;
        start_ = (start_ + 1) % capacity();
        return;
    }
    std::size_t index = (start_ + size_) % capacity();
    samples_[index] = sample;
    ++size_;
}

void StatsHistory::clear() noexcept {
    size_ = 0;
}

const StatsSample& StatsHistory::at(std::size_t index) const {
    if (index >= size()) {
        throw std::out_of_range("The index is higher than the size of the samples");
    }
    std::size_t i = (start_ + index) % capacity();
    return samples_[i]; // i < capacity(): no need for a second bounds check
}

const StatsSample& StatsHistory::latest() const {
    if (size() == 0) {
        throw std::out_of_range("The sample vector is empty");
    }
    return at(size() - 1);
}

void StatsHistory::copySeries(StatField field, std::vector<float>& out) const {
    out.resize(size());
    for (std::size_t i = 0; i < size(); ++i) {
        std::size_t index = (start_ + i) % capacity();
        out[i] = statValue(samples_[index].stats, field);
    }
}

} // namespace ecosim
