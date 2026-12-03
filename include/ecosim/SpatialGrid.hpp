#pragma once

#include "ecosim/Vec2.hpp"

#include <cstddef>
#include <vector>

namespace ecosim {

/**
 * @brief A uniform grid that answers "which ids are near this point?" quickly.
 *
 * The world (a toroidal rectangle of size width x height) is cut into
 * columns() x rows() cells of the same size. Each cell stores the ids
 * (typically indices into a std::vector) of the entities inserted inside it.
 * A query only looks at the cells around a point instead of every entity:
 * with entities spread evenly, a query costs O(entities per cell) instead of
 * O(all entities).
 *
 * The grid knows nothing about agents or food: it stores ids and positions
 * given by its owner, who is responsible for keeping it in sync (clear() and
 * insert() again when the entities move or are removed).
 *
 * Cells are numbered row by row: the cell in column c and row r has the
 * index r * columns() + c.
 */
class SpatialGrid {
public:
    /// Upper limit of columns() and rows(), whatever the sizes given: a tiny
    /// cell size in a huge world must not allocate billions of cells.
    static constexpr std::size_t kMaxCellsPerAxis = 1024;

    /**
     * @brief Creates an empty grid covering a world of @p width x @p height.
     *
     * columns() is floor(width / minCellSize), at least 1 and at most
     * kMaxCellsPerAxis; same for rows() with the height. The cells are then
     * stretched to cover the world exactly: cellWidth() = width / columns()
     * is always >= minCellSize, unless the cap was hit.
     * Example: width 205 and minCellSize 10 give 20 columns of width 10.25.
     *
     * @param width       Width of the world. Must be finite and > 0.
     * @param height      Height of the world. Must be finite and > 0.
     * @param minCellSize Smallest allowed side of a cell. Must be finite and > 0.
     * @throws std::invalid_argument if a parameter is not finite (NaN or
     *         infinity) or not strictly positive.
     */
    SpatialGrid(float width, float height, float minCellSize);

    /// @brief Returns the number of cells along the x axis (>= 1).
    [[nodiscard]] std::size_t columns() const noexcept;

    /// @brief Returns the number of cells along the y axis (>= 1).
    [[nodiscard]] std::size_t rows() const noexcept;

    /// @brief Returns the width of one cell: width / columns().
    [[nodiscard]] float cellWidth() const noexcept;

    /// @brief Returns the height of one cell: height / rows().
    [[nodiscard]] float cellHeight() const noexcept;

    /// @brief Returns the total number of ids stored, all cells together.
    [[nodiscard]] std::size_t size() const noexcept;

    /**
     * @brief Returns the index of the cell containing @p position.
     *
     * Column floor(x / cellWidth()), row floor(y / cellHeight()). A coordinate
     * that rounds to columns() (or rows()) goes to the last column (or row),
     * so the result is always a valid cell index.
     *
     * @param position A point inside the world: [0, width) x [0, height).
     */
    [[nodiscard]] std::size_t cellOf(Vec2 position) const noexcept;

    /**
     * @brief Removes every id from every cell.
     *
     * The memory of the cells is kept, so filling the grid again in the next
     * step does not allocate.
     */
    void clear() noexcept;

    /**
     * @brief Stores @p id in the cell of @p position.
     *
     * The grid does not check for duplicates: inserting the same id twice
     * stores it twice.
     *
     * @param id       Any value chosen by the owner, typically an index.
     * @param position A point inside the world: [0, width) x [0, height).
     */
    void insert(std::size_t id, Vec2 position);

    /**
     * @brief Collects the ids that may lie within @p radius of @p position.
     *
     * Visits every cell that overlaps the square
     * [x - radius, x + radius] x [y - radius, y + radius], wrapped around the
     * edges of the world, and appends all their ids to @p out. Each cell is
     * visited at most once, even when the square is wider than the world, so
     * each inserted id appears at most once (if it was inserted once).
     *
     * Guarantee: every id inserted at a point whose toroidal distance to
     * @p position is <= radius is in the result. The result may also contain
     * ids that are farther away: the caller must check the exact distance.
     * The order of the ids is unspecified.
     *
     * @param position A point inside the world. A point outside it, even
     *                 very far or NaN, is safe: at worst, every cell is visited.
     * @param radius   Search radius. Must be finite and >= 0 (not checked).
     * @param out      Cleared first, then filled. Passing the same vector to
     *                 every query reuses its memory.
     */
    void query(Vec2 position, float radius, std::vector<std::size_t>& out) const;

private:
    float width_ = 0.0f;
    float height_ = 0.0f;
    std::size_t columns_ = 1;
    std::size_t rows_ = 1;
    float cellWidth_ = 0.0f;
    float cellHeight_ = 0.0f;
    std::size_t size_ = 0;
    /// cells_[r * columns_ + c] holds the ids inserted in column c, row r.
    std::vector<std::vector<std::size_t>> cells_;
};

} // namespace ecosim
