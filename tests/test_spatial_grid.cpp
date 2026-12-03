#include "ecosim/SpatialGrid.hpp"
#include "ecosim/World.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <random>
#include <stdexcept>
#include <vector>

using Catch::Matchers::WithinRel;
using ecosim::SpatialGrid;
using ecosim::Vec2;

namespace {

bool contains(const std::vector<std::size_t>& ids, std::size_t id) {
    return std::find(ids.begin(), ids.end(), id) != ids.end();
}

bool hasDuplicates(std::vector<std::size_t> ids) {
    std::sort(ids.begin(), ids.end());
    return std::adjacent_find(ids.begin(), ids.end()) != ids.end();
}

std::vector<std::size_t> queryOf(const SpatialGrid& grid, Vec2 position, float radius) {
    std::vector<std::size_t> out;
    grid.query(position, radius, out);
    return out;
}

} // namespace

// ---------------------------------------------------------------------------
// Construction
// ---------------------------------------------------------------------------

TEST_CASE("SpatialGrid rejects invalid sizes", "[grid]") {
    constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();
    constexpr float kInf = std::numeric_limits<float>::infinity();

    for (const float bad : {0.0f, -0.0f, -1.0f, kNaN, kInf, -kInf}) {
        CAPTURE(bad);
        REQUIRE_THROWS_AS(SpatialGrid(bad, 100.0f, 10.0f), std::invalid_argument);
        REQUIRE_THROWS_AS(SpatialGrid(100.0f, bad, 10.0f), std::invalid_argument);
        REQUIRE_THROWS_AS(SpatialGrid(100.0f, 100.0f, bad), std::invalid_argument);
    }
}

TEST_CASE("SpatialGrid splits the world into cells of at least minCellSize", "[grid]") {
    SECTION("exact multiple") {
        const SpatialGrid grid(200.0f, 100.0f, 10.0f);
        REQUIRE(grid.columns() == 20);
        REQUIRE(grid.rows() == 10);
        REQUIRE(grid.cellWidth() == 10.0f);
        REQUIRE(grid.cellHeight() == 10.0f);
    }
    SECTION("not a multiple: the cells are stretched, never shrunk") {
        const SpatialGrid grid(205.0f, 100.0f, 10.0f);
        REQUIRE(grid.columns() == 20);
        REQUIRE_THAT(grid.cellWidth(), WithinRel(10.25f, 1e-6f));
    }
    SECTION("cell larger than the world: a single cell") {
        const SpatialGrid grid(5.0f, 3.0f, 10.0f);
        REQUIRE(grid.columns() == 1);
        REQUIRE(grid.rows() == 1);
        REQUIRE(grid.cellWidth() == 5.0f);
        REQUIRE(grid.cellHeight() == 3.0f);
    }
    SECTION("tiny cells in a huge world: capped") {
        const SpatialGrid grid(1e6f, 1e6f, 0.001f);
        REQUIRE(grid.columns() == SpatialGrid::kMaxCellsPerAxis);
        REQUIRE(grid.rows() == SpatialGrid::kMaxCellsPerAxis);
    }
    SECTION("a ratio that overflows a float is capped, not undefined behaviour") {
        // FLT_MAX / 1e-30 is infinite in float and far beyond any size_t.
        const SpatialGrid grid(std::numeric_limits<float>::max(), 10.0f, 1e-30f);
        REQUIRE(grid.columns() == SpatialGrid::kMaxCellsPerAxis);
    }
    SECTION("a new grid is empty") {
        const SpatialGrid grid(200.0f, 100.0f, 10.0f);
        REQUIRE(grid.size() == 0);
        REQUIRE(queryOf(grid, {50.0f, 50.0f}, 1000.0f).empty());
    }
}

// ---------------------------------------------------------------------------
// cellOf
// ---------------------------------------------------------------------------

TEST_CASE("cellOf() numbers the cells row by row", "[grid]") {
    const SpatialGrid grid(200.0f, 100.0f, 10.0f); // 20 x 10 cells

    REQUIRE(grid.cellOf({0.0f, 0.0f}) == 0);
    REQUIRE(grid.cellOf({9.99f, 9.99f}) == 0);
    REQUIRE(grid.cellOf({10.0f, 0.0f}) == 1);
    REQUIRE(grid.cellOf({0.0f, 10.0f}) == 20);
    REQUIRE(grid.cellOf({15.0f, 25.0f}) == 2 * 20 + 1);
    REQUIRE(grid.cellOf({199.9f, 99.9f}) == 10 * 20 - 1);
}

TEST_CASE("cellOf() never returns an invalid cell", "[grid][edge]") {
    // 3 columns of width 33.333332f: the largest float below 100 divided by
    // the cell width rounds to exactly 3.0f, one past the last column.
    const float width = 100.0f;
    const SpatialGrid grid(width, width, 30.0f);
    REQUIRE(grid.columns() == 3);

    const float justBelow = std::nextafter(width, 0.0f);
    REQUIRE(grid.cellOf({justBelow, justBelow}) == grid.columns() * grid.rows() - 1);
}

// ---------------------------------------------------------------------------
// insert, clear and query
// ---------------------------------------------------------------------------

TEST_CASE("insert() and clear()", "[grid]") {
    SpatialGrid grid(100.0f, 100.0f, 10.0f);
    grid.insert(0, {5.0f, 5.0f});
    grid.insert(1, {55.0f, 55.0f});
    grid.insert(7, {55.0f, 56.0f});
    REQUIRE(grid.size() == 3);

    const auto near = queryOf(grid, {55.0f, 55.0f}, 2.0f);
    REQUIRE(contains(near, 1));
    REQUIRE(contains(near, 7));
    REQUIRE_FALSE(contains(near, 0));

    grid.clear();
    REQUIRE(grid.size() == 0);
    REQUIRE(queryOf(grid, {55.0f, 55.0f}, 1000.0f).empty());

    // Usable again after clear().
    grid.insert(3, {55.0f, 55.0f});
    REQUIRE(queryOf(grid, {55.0f, 55.0f}, 1.0f) == std::vector<std::size_t>{3});
}

TEST_CASE("query() clears the output first", "[grid]") {
    SpatialGrid grid(100.0f, 100.0f, 10.0f);
    grid.insert(4, {50.0f, 50.0f});

    std::vector<std::size_t> out{99, 98, 97};
    grid.query({50.0f, 50.0f}, 1.0f, out);
    REQUIRE(out == std::vector<std::size_t>{4});

    grid.query({5.0f, 5.0f}, 1.0f, out);
    REQUIRE(out.empty());
}

TEST_CASE("query() only looks at the neighbouring cells", "[grid]") {
    // One id in the centre of every cell of a 10 x 10 grid.
    SpatialGrid grid(100.0f, 100.0f, 10.0f);
    for (std::size_t row = 0; row < 10; ++row) {
        for (std::size_t col = 0; col < 10; ++col) {
            grid.insert(row * 10 + col, {static_cast<float>(col) * 10.0f + 5.0f,
                                         static_cast<float>(row) * 10.0f + 5.0f});
        }
    }

    // From the centre of cell (4, 4), a radius of 4 stays inside that cell...
    REQUIRE(queryOf(grid, {45.0f, 45.0f}, 4.0f) == std::vector<std::size_t>{44});

    // ...and a radius of half a cell at a corner touches at most 3 x 3 cells.
    const auto ids = queryOf(grid, {40.0f, 40.0f}, 5.0f);
    REQUIRE(ids.size() <= 9);
    REQUIRE(contains(ids, 33));
    REQUIRE(contains(ids, 34));
    REQUIRE(contains(ids, 43));
    REQUIRE(contains(ids, 44));
    REQUIRE_FALSE(contains(ids, 0));
    REQUIRE_FALSE(contains(ids, 99));
}

TEST_CASE("query() goes through the edges of the world", "[grid][torus]") {
    SpatialGrid grid(100.0f, 50.0f, 10.0f);
    grid.insert(0, {99.0f, 25.0f});  // right edge
    grid.insert(1, {50.0f, 49.0f});  // bottom edge
    grid.insert(2, {99.5f, 49.5f});  // corner
    grid.insert(3, {50.0f, 25.0f});  // far from every edge

    SECTION("left edge sees the right edge") {
        const auto ids = queryOf(grid, {1.0f, 25.0f}, 3.0f);
        REQUIRE(contains(ids, 0));
        REQUIRE_FALSE(contains(ids, 3));
    }
    SECTION("top edge sees the bottom edge") {
        REQUIRE(contains(queryOf(grid, {50.0f, 0.5f}, 3.0f), 1));
    }
    SECTION("corner sees the opposite corner") {
        REQUIRE(contains(queryOf(grid, {0.5f, 0.5f}, 2.0f), 2));
    }
}

TEST_CASE("query() returns each id once, even when the radius exceeds the world", "[grid][edge]") {
    SpatialGrid grid(100.0f, 50.0f, 10.0f);
    for (std::size_t i = 0; i < 50; ++i) {
        grid.insert(i, {static_cast<float>(i) * 2.0f, static_cast<float>(i)});
    }

    for (const float radius : {45.0f, 60.0f, 99.0f, 1e6f, std::numeric_limits<float>::max()}) {
        CAPTURE(radius);
        const auto ids = queryOf(grid, {50.0f, 25.0f}, radius);
        REQUIRE(ids.size() == 50);
        REQUIRE_FALSE(hasDuplicates(ids));
    }
}

TEST_CASE("query() with a radius of 0 still returns the ids of its own cell", "[grid][edge]") {
    SpatialGrid grid(100.0f, 100.0f, 10.0f);
    grid.insert(5, {52.0f, 57.0f});
    REQUIRE(contains(queryOf(grid, {51.0f, 51.0f}, 0.0f), 5));
    REQUIRE(contains(queryOf(grid, {52.0f, 57.0f}, 0.0f), 5));
}

TEST_CASE("A single-cell grid returns everything", "[grid][edge]") {
    SpatialGrid grid(5.0f, 5.0f, 10.0f);
    grid.insert(0, {0.0f, 0.0f});
    grid.insert(1, {4.9f, 4.9f});
    const auto ids = queryOf(grid, {2.5f, 2.5f}, 0.1f);
    REQUIRE(ids.size() == 2);
}

TEST_CASE("query() never misses an id within the radius (random check)", "[grid][property]") {
    // Odd sizes on purpose: cells that are not round numbers, a world that is
    // not a multiple of the cell size.
    const float width = 123.4f;
    const float height = 77.7f;
    const ecosim::World world(width, height); // only for its toroidal distanceSquared()
    std::mt19937_64 rng(2024);
    std::uniform_real_distribution<float> rx(0.0f, width);
    std::uniform_real_distribution<float> ry(0.0f, height);
    std::uniform_real_distribution<float> rr(0.0f, 60.0f);

    for (const float cellSize : {9.3f, 1.0f, 30.0f, 200.0f}) {
        CAPTURE(cellSize);
        SpatialGrid grid(width, height, cellSize);
        REQUIRE(grid.columns() > 0);
        std::vector<Vec2> points;
        for (std::size_t i = 0; i < 400; ++i) {
            // Some points exactly on cell borders and world edges.
            Vec2 p{rx(rng), ry(rng)};
            if (i % 10 == 0) p.x = grid.cellWidth() * static_cast<float>(i % grid.columns());
            if (i % 15 == 0) p.y = 0.0f;
            points.push_back(p);
            grid.insert(i, p);
        }

        // Performance of the test itself: one flag per point ("returned by
        // the query?") makes each check O(1). Searching the list of ids for
        // every point (std::find) was O(points x ids) per query, about
        // 300 million comparisons in total, 10 s in a debug build.
        // Same for CAPTURE: it formats its values into strings each time it
        // runs, so it is only reached when a check has already failed.
        std::vector<std::size_t> ids;
        std::vector<char> returned(points.size());
        for (int q = 0; q < 500; ++q) {
            const Vec2 center{rx(rng), ry(rng)};
            const float radius = (q % 7 == 0) ? 0.0f : rr(rng);
            grid.query(center, radius, ids);

            std::fill(returned.begin(), returned.end(), 0);
            for (const std::size_t id : ids) {
                if (id >= points.size()) {
                    CAPTURE(q, id);
                    FAIL("query() returned an id that was never inserted");
                }
                if (returned[id] != 0) {
                    CAPTURE(q, id, center.x, center.y, radius);
                    FAIL("query() returned the same id twice");
                }
                returned[id] = 1;
            }

            for (std::size_t i = 0; i < points.size(); ++i) {
                if (returned[i] == 0 && world.distanceSquared(center, points[i]) <= radius * radius) {
                    CAPTURE(q, i, center.x, center.y, radius, points[i].x, points[i].y);
                    FAIL("query() missed an id within the radius");
                }
            }
        }
    }
}

// ---------------------------------------------------------------------------
// Edge cases
// ---------------------------------------------------------------------------

TEST_CASE("Cells are never smaller than minCellSize, even after float rounding", "[grid][edge]") {
    // width = minCellSize * n is rounded to a float: the exact ratio
    // width / minCellSize may be just below n, while the float division
    // rounds it up to n. Then width / n is just below minCellSize.
    //
    // 240 000 grids are checked: CAPTURE and REQUIRE cost a few microseconds
    // each in Catch2 (CAPTURE formats strings every time it runs), more than
    // building a small grid. So the loop counts the failures with a plain
    // comparison, keeps the first one, and reports it once at the end.
    std::size_t failures = 0;
    float firstSize = 0.0f;
    float firstMinCellSize = 0.0f;
    for (int i = 0; i < 400; ++i) {
        const float minCellSize = 0.01f + 0.1237f * static_cast<float>(i);
        for (int n = 1; n <= 300; ++n) {
            const float size = minCellSize * static_cast<float>(n);
            // One row (or one column) only: n x n cells would make the test slow.
            const SpatialGrid wide(size, minCellSize, minCellSize);
            const SpatialGrid tall(minCellSize, size, minCellSize);
            if (!(wide.cellWidth() >= minCellSize) || !(tall.cellHeight() >= minCellSize)) {
                if (failures == 0) {
                    firstSize = size;
                    firstMinCellSize = minCellSize;
                }
                ++failures;
            }
        }
    }
    CAPTURE(firstSize, firstMinCellSize);
    REQUIRE(failures == 0);
}

TEST_CASE("SpatialGrid at the limit of the cap", "[grid][edge]") {
    constexpr auto kMax = SpatialGrid::kMaxCellsPerAxis;
    SECTION("exactly kMaxCellsPerAxis cells: not stretched") {
        const SpatialGrid grid(static_cast<float>(kMax) * 8.0f, 8.0f, 8.0f);
        REQUIRE(grid.columns() == kMax);
        REQUIRE(grid.rows() == 1);
        REQUIRE(grid.cellWidth() == 8.0f);
    }
    SECTION("one cell too many: capped, and the cells grow") {
        const SpatialGrid grid(static_cast<float>(kMax + 1) * 8.0f, 8.0f, 8.0f);
        REQUIRE(grid.columns() == kMax);
        REQUIRE(grid.cellWidth() > 8.0f);
    }
}

TEST_CASE("SpatialGrid accepts extreme but valid sizes", "[grid][edge]") {
    constexpr float kMaxFloat = std::numeric_limits<float>::max();
    constexpr float kDenorm = std::numeric_limits<float>::denorm_min();

    SECTION("denormal minCellSize: the ratio is infinite, capped") {
        const SpatialGrid grid(1.0f, 1.0f, kDenorm);
        REQUIRE(grid.columns() == SpatialGrid::kMaxCellsPerAxis);
        REQUIRE(grid.rows() == SpatialGrid::kMaxCellsPerAxis);
        REQUIRE(grid.cellWidth() > 0.0f);
    }
    SECTION("largest float everywhere: a single cell") {
        const SpatialGrid grid(kMaxFloat, kMaxFloat, kMaxFloat);
        REQUIRE(grid.columns() == 1);
        REQUIRE(grid.rows() == 1);
        REQUIRE(grid.cellWidth() == kMaxFloat);
        REQUIRE(grid.cellOf({kMaxFloat / 2.0f, 0.0f}) == 0);
    }
    SECTION("microscopic world") {
        const SpatialGrid grid(1e-30f, 1e-30f, 1.0f);
        REQUIRE(grid.columns() == 1);
        REQUIRE(grid.cellWidth() == 1e-30f);
    }
}

TEST_CASE("cellOf() handles the borders of every axis", "[grid][edge]") {
    // Non-square worlds and cell sizes that are not round numbers, so that
    // the x and y axes are checked separately.
    for (const float width : {100.0f, 123.4f, 1e6f, 0.3f}) {
        for (const float height : {7.0f, 77.7f, 100.0f}) {
            for (const float cellSize : {0.001f, 0.1f, 9.3f, 30.0f, 33.3f}) {
                CAPTURE(width, height, cellSize);
                const SpatialGrid grid(width, height, cellSize);
                const std::size_t cells = grid.columns() * grid.rows();

                REQUIRE(grid.cellOf({0.0f, 0.0f}) == 0);
                REQUIRE(grid.cellOf({-0.0f, -0.0f}) == 0);
                const float lastX = std::nextafter(width, 0.0f);
                const float lastY = std::nextafter(height, 0.0f);
                REQUIRE(grid.cellOf({lastX, lastY}) == cells - 1);
                REQUIRE(grid.cellOf({lastX, 0.0f}) == grid.columns() - 1);
                REQUIRE(grid.cellOf({0.0f, lastY}) == (grid.rows() - 1) * grid.columns());
            }
        }
    }
}

TEST_CASE("insert() keeps duplicates and any id value", "[grid][edge]") {
    SpatialGrid grid(100.0f, 100.0f, 10.0f);
    constexpr std::size_t kHuge = std::numeric_limits<std::size_t>::max();
    grid.insert(kHuge, {50.0f, 50.0f});
    grid.insert(kHuge, {50.0f, 50.0f});
    REQUIRE(grid.size() == 2);
    auto ids = queryOf(grid, {50.0f, 50.0f}, 1.0f);
    REQUIRE(ids == std::vector<std::size_t>{kHuge, kHuge});
}

TEST_CASE("clear() on an empty or already cleared grid", "[grid][edge]") {
    SpatialGrid grid(100.0f, 100.0f, 10.0f);
    grid.clear();
    REQUIRE(grid.size() == 0);
    grid.insert(1, {5.0f, 5.0f});
    grid.clear();
    grid.clear();
    REQUIRE(grid.size() == 0);
    REQUIRE(queryOf(grid, {5.0f, 5.0f}, 1000.0f).empty());
}

TEST_CASE("query() finds a point at the very end of the world with a radius of 0", "[grid][edge]") {
    // cellOf() puts this point in the last cell, but nextafter(100) / 33.333332
    // rounds to 3.0: a query that computes the range without care looks at
    // column 3 % 3 == 0 and misses the last column.
    const float width = 100.0f;
    SpatialGrid grid(width, width, 30.0f);
    const float justBelow = std::nextafter(width, 0.0f);
    grid.insert(8, {justBelow, justBelow});
    REQUIRE(contains(queryOf(grid, {justBelow, justBelow}, 0.0f), 8));
}

TEST_CASE("query() includes points exactly on the border of its range", "[grid][edge]") {
    SpatialGrid grid(100.0f, 100.0f, 10.0f);
    grid.insert(1, {10.0f, 50.0f}); // first point of column 1
    grid.insert(2, {50.0f, 10.0f}); // first point of row 1

    // The square ends exactly where column 1 (or row 1) starts.
    REQUIRE(contains(queryOf(grid, {5.0f, 50.0f}, 5.0f), 1));
    REQUIRE(contains(queryOf(grid, {50.0f, 5.0f}, 5.0f), 2));
    // The square starts exactly on it, from the other side.
    REQUIRE(contains(queryOf(grid, {15.0f, 50.0f}, 5.0f), 1));
    REQUIRE(contains(queryOf(grid, {50.0f, 15.0f}, 5.0f), 2));
    // Across the edge of the world: 95 + 5 = 100 wraps to 0.
    grid.insert(3, {0.0f, 50.0f});
    REQUIRE(contains(queryOf(grid, {95.0f, 50.0f}, 5.0f), 3));
}

namespace {

/// Inserts a few points per cell, then checks that every query is complete
/// and has no duplicates, for radii going from 0 to beyond the world.
void checkEveryRadius(float width, float height, float cellSize, float radiusStep) {
    const ecosim::World world(width, height);
    SpatialGrid grid(width, height, cellSize);
    std::vector<Vec2> points;
    for (std::size_t r = 0; r < grid.rows(); ++r) {
        for (std::size_t c = 0; c < grid.columns(); ++c) {
            const float x0 = static_cast<float>(c) * grid.cellWidth();
            const float y0 = static_cast<float>(r) * grid.cellHeight();
            for (const Vec2 p : {Vec2{x0, y0}, Vec2{x0 + grid.cellWidth() * 0.5f, y0 + grid.cellHeight() * 0.7f}}) {
                const Vec2 wrapped = world.wrap(p);
                grid.insert(points.size(), wrapped);
                points.push_back(wrapped);
            }
        }
    }

    const float maxRadius = 1.5f * std::max(width, height);
    std::vector<std::size_t> ids;
    for (const Vec2 center : {Vec2{0.0f, 0.0f}, Vec2{width * 0.5f, height * 0.5f},
                              Vec2{std::nextafter(width, 0.0f), std::nextafter(height, 0.0f)},
                              Vec2{grid.cellWidth(), grid.cellHeight()}}) {
        const Vec2 c = world.wrap(center);
        for (float radius = 0.0f; radius <= maxRadius; radius += radiusStep) {
            grid.query(c, radius, ids);
            CAPTURE(c.x, c.y, radius);
            REQUIRE_FALSE(hasDuplicates(ids));
            REQUIRE(ids.size() <= points.size());
            for (std::size_t i = 0; i < points.size(); ++i) {
                if (world.distanceSquared(c, points[i]) <= radius * radius) {
                    CAPTURE(i, points[i].x, points[i].y);
                    REQUIRE(contains(ids, i));
                }
            }
        }
    }
}

} // namespace

TEST_CASE("query() on very narrow grids (1, 2 or 3 cells on an axis)", "[grid][edge]") {
    // With 1 or 2 cells, a small square already wraps onto the same cell
    // from both sides: easy to visit a cell twice.
    SECTION("1 column") { checkEveryRadius(10.0f, 100.0f, 10.0f, 0.7f); }
    SECTION("2 columns") { checkEveryRadius(20.0f, 100.0f, 10.0f, 0.7f); }
    SECTION("3 columns, 1 row") { checkEveryRadius(30.0f, 7.0f, 10.0f, 0.3f); }
    SECTION("2 x 2 stretched cells") { checkEveryRadius(25.0f, 29.0f, 10.0f, 0.3f); }
}

TEST_CASE("query() in a huge world where the grid is capped", "[grid][edge]") {
    // 1024 columns of ~9766 units: the float spacing near 1e7 is 1 unit,
    // so rounding matters more than in small worlds.
    const float width = 1e7f;
    const float height = 50.0f;
    const ecosim::World world(width, height);
    SpatialGrid grid(width, height, 1.0f);
    REQUIRE(grid.columns() == SpatialGrid::kMaxCellsPerAxis);

    std::mt19937_64 rng(7);
    std::uniform_real_distribution<float> rx(0.0f, width);
    std::uniform_real_distribution<float> ry(0.0f, height);
    std::vector<Vec2> points;
    for (std::size_t i = 0; i < 300; ++i) {
        Vec2 p = world.wrap({rx(rng), ry(rng)});
        if (i % 3 == 0) p.x = grid.cellWidth() * static_cast<float>(i % grid.columns()); // on a border
        if (i % 5 == 0) p.x = std::nextafter(width, 0.0f);                              // last float
        points.push_back(p);
        grid.insert(i, p);
    }

    std::vector<std::size_t> ids;
    for (int q = 0; q < 300; ++q) {
        Vec2 center = points[static_cast<std::size_t>(q) % points.size()];
        if (q % 2 == 0) center = world.wrap({rx(rng), ry(rng)});
        const float radius = (q % 4 == 0) ? 0.0f : static_cast<float>(q) * 37.0f;
        grid.query(center, radius, ids);
        REQUIRE_FALSE(hasDuplicates(ids));
        for (std::size_t i = 0; i < points.size(); ++i) {
            if (world.distanceSquared(center, points[i]) <= radius * radius) {
                CAPTURE(q, i, center.x, radius, points[i].x);
                REQUIRE(contains(ids, i));
            }
        }
    }
}

TEST_CASE("query() with a center outside the world", "[grid][edge]") {
    // Not a valid input for World, but query() must stay defined behaviour:
    // a center of 1e30 gives a first cell of ~1e29, which does not fit in an
    // integer. Run with ECOSIM_ENABLE_SANITIZERS (float-cast-overflow) to
    // catch a regression.
    constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();
    constexpr float kMaxFloat = std::numeric_limits<float>::max();
    SpatialGrid grid(100.0f, 50.0f, 10.0f);
    for (std::size_t i = 0; i < 20; ++i) {
        grid.insert(i, {static_cast<float>(i) * 5.0f, static_cast<float>(i) * 2.5f});
    }

    SECTION("just outside: wrapped like any other square") {
        // x = 101 is x = 1 on the torus: sees the point at x = 0.
        REQUIRE(contains(queryOf(grid, {101.0f, 0.0f}, 2.0f), 0));
        REQUIRE(contains(queryOf(grid, {-4.0f, 47.5f}, 2.0f), 19)); // -4 is 96, 2 from 95
    }
    SECTION("very far or not a number on both axes: every id, each once") {
        for (const Vec2 center : {Vec2{1e30f, -1e30f}, Vec2{kMaxFloat, kMaxFloat}, Vec2{kNaN, kNaN}}) {
            CAPTURE(center.x, center.y);
            const auto ids = queryOf(grid, center, 1.0f);
            REQUIRE(ids.size() == 20);
            REQUIRE_FALSE(hasDuplicates(ids));
        }
    }
    SECTION("very far on one axis: that whole axis, the other one as usual") {
        // y = 5 with a radius of 1 only touches row 0, which holds ids 0 to 3.
        for (const float x : {1e30f, -1e30f, kMaxFloat, kNaN}) {
            CAPTURE(x);
            auto ids = queryOf(grid, {x, 5.0f}, 1.0f);
            std::sort(ids.begin(), ids.end());
            REQUIRE(ids == std::vector<std::size_t>{0, 1, 2, 3});
        }
    }
}

TEST_CASE("query() with a NaN radius visits every cell", "[grid][edge]") {
    // NaN is outside the documented range, but must not crash nor duplicate.
    SpatialGrid grid(100.0f, 100.0f, 10.0f);
    grid.insert(0, {5.0f, 5.0f});
    grid.insert(1, {95.0f, 95.0f});
    const auto ids = queryOf(grid, {50.0f, 50.0f}, std::numeric_limits<float>::quiet_NaN());
    REQUIRE(ids.size() == 2);
    REQUIRE_FALSE(hasDuplicates(ids));
}
