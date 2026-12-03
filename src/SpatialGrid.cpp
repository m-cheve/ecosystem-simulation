#include "ecosim/SpatialGrid.hpp"

#include <cmath>
#include <stdexcept>

namespace ecosim {

namespace {

// Number of cells along one axis: floor(size / minCellSize), clamped to [1, kMaxCellsPerAxis].
std::size_t cellCount(float size, float minCellSize) {
    // In double, the quotient of two floats is never rounded up to the next
    // integer, so size / count stays >= minCellSize. Compare before converting:
    // the ratio can be far beyond what a std::size_t holds (or infinite).
    const double ratio = std::floor(static_cast<double>(size) / static_cast<double>(minCellSize));
    if (!(ratio < static_cast<double>(SpatialGrid::kMaxCellsPerAxis))) return SpatialGrid::kMaxCellsPerAxis;
    if (ratio < 1.0) return 1;
    return static_cast<std::size_t>(ratio);
}

} // namespace

SpatialGrid::SpatialGrid(float width, float height, float minCellSize)
    :width_(width), height_(height)
{
    if (!((std::isfinite(width) && width > 0.0f) && (std::isfinite(height) && height > 0.0f))) {
        throw std::invalid_argument("The width and height must be finite and strictly positive");
    }
    if (!(std::isfinite(minCellSize) && minCellSize > 0.0f)) {
        throw std::invalid_argument("minCellSize must be finite and strictly positive");
    }

    columns_ = cellCount(width, minCellSize);
    rows_ = cellCount(height, minCellSize);
    cellWidth_ = width / static_cast<float>(columns_);
    cellHeight_ = height / static_cast<float>(rows_);

    size_ = 0;
    cells_.resize(columns_ * rows_);
}

std::size_t SpatialGrid::columns() const noexcept {
    return columns_;
}

std::size_t SpatialGrid::rows() const noexcept {
    return rows_;
}

float SpatialGrid::cellWidth() const noexcept {
    return cellWidth_;
}

float SpatialGrid::cellHeight() const noexcept {
    return cellHeight_;
}

std::size_t SpatialGrid::size() const noexcept {
    return size_;
}

std::size_t SpatialGrid::cellOf(Vec2 position) const noexcept {
    float column = std::floor(position.x / cellWidth());
    float row = std::floor(position.y / cellHeight());
    if (column >= static_cast<float>(columns())) column -= 1.0f;
    if (row >= static_cast<float>(rows())) row -= 1.0f;
    return static_cast<std::size_t>(row) * columns() + static_cast<std::size_t>(column);
}

void SpatialGrid::clear() noexcept {
    for (auto& cell: cells_) {
        cell.clear();
    }
    size_ = 0;
}

void SpatialGrid::insert(std::size_t id, Vec2 position) {
    std::size_t cell = cellOf(position);
    cells_.at(cell).push_back(id);
    ++size_;
}

namespace {

// Range of cells [first, first + count) along one axis; first is already wrapped into [0, cells).
struct AxisRange {
    long long first;
    long long count;
};

AxisRange axisRange(double center, double radius, double cellSize, long long cells) {
    constexpr double kMargin = 1e-4; // fraction of a cell: never miss a point lying exactly on a border
    const double lo = std::floor((center - radius) / cellSize - kMargin);
    const double hi = std::floor((center + radius) / cellSize + kMargin);
    // Compare in double before converting to handle radius = FLT_MAX.
    if (!(hi - lo + 1.0 < static_cast<double>(cells))) {
        return {0, cells}; // the range covers the whole axis: visit each cell exactly once
    }
    // A center far outside the world (or NaN) gives a lo that a long long
    // cannot hold: converting it would be undefined behaviour. Visiting every
    // cell is always correct, only slower, and never happens for a point
    // inside the world (|lo| <= kMaxCellsPerAxis + 1 there).
    constexpr double kLimit = 1e15; // far below 2^63, far above any cell count
    if (!(std::fabs(lo) < kLimit)) {
        return {0, cells};
    }
    const long long first = ((static_cast<long long>(lo) % cells) + cells) % cells; // modulo that stays positive
    return {first, static_cast<long long>(hi - lo) + 1};
}

} // namespace

void SpatialGrid::query(Vec2 position, float radius, std::vector<std::size_t>& out) const {
    out.clear();
    const auto cols = static_cast<long long>(columns_);
    const auto rws  = static_cast<long long>(rows_);
    const AxisRange c = axisRange(position.x, radius, cellWidth_,  cols);
    const AxisRange r = axisRange(position.y, radius, cellHeight_, rws);

    for (long long a = 0; a < r.count; ++a) {
        const auto row = static_cast<std::size_t>((r.first + a) % rws);
        for (long long b = 0; b < c.count; ++b) {
            const auto col = static_cast<std::size_t>((c.first + b) % cols);
            const auto& cell = cells_[row * columns_ + col];
            out.insert(out.end(), cell.begin(), cell.end());
        }
    }
}

} // namespace ecosim
