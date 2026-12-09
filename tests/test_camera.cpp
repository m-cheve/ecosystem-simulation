#include "ecosim/Camera.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <limits>
#include <stdexcept>

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
using ecosim::Camera;
using ecosim::Vec2;

namespace {

constexpr float kInf = std::numeric_limits<float>::infinity();
const float kNaN = std::numeric_limits<float>::quiet_NaN();

/// Checks both components of a computed point, with a tolerance in pixels or world units.
void requireNear(Vec2 actual, Vec2 expected, float tolerance = 1e-3f) {
    CAPTURE(actual.x, actual.y, expected.x, expected.y);
    REQUIRE_THAT(actual.x, WithinAbs(expected.x, tolerance));
    REQUIRE_THAT(actual.y, WithinAbs(expected.y, tolerance));
}

} // namespace

// ---------------------------------------------------------------------------
// Construction and fit
// ---------------------------------------------------------------------------

TEST_CASE("A new camera shows the whole world, centered", "[camera]") {
    // World 200 x 100 in a square viewport of 400 x 400 pixels:
    // fitScale = min(400 / 200, 400 / 100) = 2 pixels per unit.
    const Camera camera({200.0f, 100.0f}, {400.0f, 400.0f});

    REQUIRE(camera.zoom() == 1.0f);
    REQUIRE(camera.center() == Vec2{100.0f, 50.0f});
    REQUIRE(camera.pixelsPerUnit() == 2.0f);
    REQUIRE(camera.viewportOrigin() == Vec2{0.0f, 0.0f});
    REQUIRE(camera.viewportSize() == Vec2{400.0f, 400.0f});
    REQUIRE(camera.worldSize() == Vec2{200.0f, 100.0f});

    // The world fills the width, and is centered vertically (100 empty pixels above and below).
    requireNear(camera.worldToScreen({0.0f, 0.0f}), {0.0f, 100.0f});
    requireNear(camera.worldToScreen({200.0f, 100.0f}), {400.0f, 300.0f});
    requireNear(camera.worldToScreen({100.0f, 50.0f}), {200.0f, 200.0f});
}

TEST_CASE("The fit scale uses the tighter axis", "[camera]") {
    // Wide viewport: the height limits the scale.
    REQUIRE(Camera({100.0f, 100.0f}, {800.0f, 200.0f}).pixelsPerUnit() == 2.0f);
    // Tall viewport: the width limits it.
    REQUIRE(Camera({100.0f, 100.0f}, {300.0f, 900.0f}).pixelsPerUnit() == 3.0f);
}

TEST_CASE("Invalid sizes are rejected", "[camera][error]") {
    for (const Vec2 bad : {Vec2{0.0f, 10.0f}, Vec2{10.0f, 0.0f}, Vec2{-1.0f, 10.0f},
                           Vec2{kInf, 10.0f}, Vec2{10.0f, kNaN}}) {
        CAPTURE(bad.x, bad.y);
        REQUIRE_THROWS_AS(Camera(bad, {100.0f, 100.0f}), std::invalid_argument);
        REQUIRE_THROWS_AS(Camera({100.0f, 100.0f}, bad), std::invalid_argument);
    }
}

TEST_CASE("fit() brings back the initial view", "[camera]") {
    Camera camera({200.0f, 200.0f}, {400.0f, 400.0f});
    camera.zoomAt({10.0f, 30.0f}, 5.0f);
    camera.pan({123.0f, -45.0f});
    camera.fit();
    REQUIRE(camera.zoom() == 1.0f);
    REQUIRE(camera.center() == Vec2{100.0f, 100.0f});
}

// ---------------------------------------------------------------------------
// Conversions
// ---------------------------------------------------------------------------

TEST_CASE("screenToWorld() is the inverse of worldToScreen()", "[camera]") {
    Camera camera({200.0f, 150.0f}, {640.0f, 480.0f});
    camera.setViewport({35.0f, 60.0f}, {640.0f, 480.0f});
    camera.zoomAt({300.0f, 200.0f}, 3.7f);
    camera.pan({-21.0f, 13.5f});

    for (const Vec2 world : {Vec2{0.0f, 0.0f}, Vec2{200.0f, 150.0f}, Vec2{12.5f, 99.0f},
                             Vec2{-40.0f, 300.0f}}) {
        requireNear(camera.screenToWorld(camera.worldToScreen(world)), world);
    }
    for (const Vec2 screen : {Vec2{0.0f, 0.0f}, Vec2{35.0f, 60.0f}, Vec2{675.0f, 540.0f}}) {
        requireNear(camera.worldToScreen(camera.screenToWorld(screen)), screen);
    }
}

TEST_CASE("The viewport origin shifts everything on screen", "[camera]") {
    Camera camera({100.0f, 100.0f}, {200.0f, 200.0f});
    const Vec2 before = camera.worldToScreen({30.0f, 70.0f});
    camera.setViewport({15.0f, 40.0f}, {200.0f, 200.0f});
    requireNear(camera.worldToScreen({30.0f, 70.0f}), {before.x + 15.0f, before.y + 40.0f});
}

TEST_CASE("Resizing the viewport keeps the center and the zoom", "[camera]") {
    Camera camera({100.0f, 100.0f}, {200.0f, 200.0f});
    camera.zoomAt({50.0f, 50.0f}, 2.0f);
    const Vec2 center = camera.center();

    camera.setViewport({0.0f, 0.0f}, {400.0f, 300.0f});
    REQUIRE(camera.center() == center);
    REQUIRE(camera.zoom() == 2.0f);
    // The fit scale is now min(4, 3) = 3, times the zoom.
    REQUIRE(camera.pixelsPerUnit() == 6.0f);
    // The center is still drawn at the middle of the viewport.
    requireNear(camera.worldToScreen(center), {200.0f, 150.0f});
}

TEST_CASE("setViewport() rejects invalid values and keeps the old viewport", "[camera][error]") {
    Camera camera({100.0f, 100.0f}, {200.0f, 200.0f});
    REQUIRE_THROWS_AS(camera.setViewport({0.0f, 0.0f}, {0.0f, 100.0f}), std::invalid_argument);
    REQUIRE_THROWS_AS(camera.setViewport({0.0f, 0.0f}, {100.0f, -5.0f}), std::invalid_argument);
    REQUIRE_THROWS_AS(camera.setViewport({kNaN, 0.0f}, {100.0f, 100.0f}), std::invalid_argument);
    REQUIRE_THROWS_AS(camera.setViewport({0.0f, 0.0f}, {kInf, 100.0f}), std::invalid_argument);
    REQUIRE(camera.viewportOrigin() == Vec2{0.0f, 0.0f});
    REQUIRE(camera.viewportSize() == Vec2{200.0f, 200.0f});
}

// ---------------------------------------------------------------------------
// Zoom
// ---------------------------------------------------------------------------

TEST_CASE("zoomAt() keeps the world point under the cursor in place", "[camera]") {
    Camera camera({200.0f, 200.0f}, {500.0f, 400.0f});
    camera.setViewport({20.0f, 10.0f}, {500.0f, 400.0f});

    for (const Vec2 cursor : {Vec2{20.0f, 10.0f}, Vec2{270.0f, 210.0f}, Vec2{400.0f, 77.0f}}) {
        for (const float factor : {1.25f, 0.8f, 3.0f, 0.5f}) {
            CAPTURE(cursor.x, cursor.y, factor);
            const Vec2 anchor = camera.screenToWorld(cursor);
            const float zoomBefore = camera.zoom();
            camera.zoomAt(cursor, factor);
            REQUIRE_THAT(camera.zoom(), WithinRel(zoomBefore * factor, 1e-6f));
            requireNear(camera.worldToScreen(anchor), cursor, 1e-2f);
        }
    }
}

TEST_CASE("Zooming at the middle of the viewport keeps the center", "[camera]") {
    Camera camera({100.0f, 100.0f}, {200.0f, 200.0f});
    camera.zoomAt({100.0f, 100.0f}, 4.0f);
    requireNear(camera.center(), {50.0f, 50.0f});
    REQUIRE(camera.pixelsPerUnit() == 8.0f);
}

TEST_CASE("The zoom is clamped, and the cursor point stays in place anyway", "[camera]") {
    Camera camera({100.0f, 100.0f}, {200.0f, 200.0f});
    const Vec2 cursor{30.0f, 170.0f};

    const Vec2 anchor = camera.screenToWorld(cursor);
    camera.zoomAt(cursor, 1000.0f);
    REQUIRE(camera.zoom() == Camera::kMaxZoom);
    requireNear(camera.worldToScreen(anchor), cursor, 1e-2f);

    for (int i = 0; i < 50; ++i) camera.zoomAt(cursor, 0.5f);
    REQUIRE(camera.zoom() == Camera::kMinZoom);
}

TEST_CASE("zoomAt() rejects invalid values and leaves the camera unchanged", "[camera][error]") {
    Camera camera({100.0f, 100.0f}, {200.0f, 200.0f});
    for (const float bad : {0.0f, -2.0f, kInf, kNaN}) {
        CAPTURE(bad);
        REQUIRE_THROWS_AS(camera.zoomAt({10.0f, 10.0f}, bad), std::invalid_argument);
    }
    REQUIRE_THROWS_AS(camera.zoomAt({kNaN, 10.0f}, 2.0f), std::invalid_argument);
    REQUIRE_THROWS_AS(camera.zoomAt({10.0f, kInf}, 2.0f), std::invalid_argument);
    REQUIRE(camera.zoom() == 1.0f);
    REQUIRE(camera.center() == Vec2{50.0f, 50.0f});
}

// ---------------------------------------------------------------------------
// Pan
// ---------------------------------------------------------------------------

TEST_CASE("pan() makes the world follow the mouse", "[camera]") {
    Camera camera({100.0f, 100.0f}, {200.0f, 200.0f});
    camera.zoomAt({60.0f, 80.0f}, 2.5f);

    const Vec2 point{42.0f, 17.0f};
    const Vec2 before = camera.worldToScreen(point);
    camera.pan({25.0f, -10.0f});
    requireNear(camera.worldToScreen(point), {before.x + 25.0f, before.y - 10.0f});
    REQUIRE(camera.zoom() == 2.5f);
}

TEST_CASE("pan() can leave the world: the center is not clamped", "[camera]") {
    Camera camera({100.0f, 100.0f}, {200.0f, 200.0f}); // 2 pixels per unit
    camera.pan({1000.0f, 0.0f});
    requireNear(camera.center(), {50.0f - 500.0f, 50.0f});
}

TEST_CASE("pan() rejects a non-finite delta and leaves the camera unchanged", "[camera][error]") {
    Camera camera({100.0f, 100.0f}, {200.0f, 200.0f});
    REQUIRE_THROWS_AS(camera.pan({kNaN, 0.0f}), std::invalid_argument);
    REQUIRE_THROWS_AS(camera.pan({0.0f, -kInf}), std::invalid_argument);
    REQUIRE(camera.center() == Vec2{50.0f, 50.0f});
}

// ---------------------------------------------------------------------------
// Edge cases
// ---------------------------------------------------------------------------

TEST_CASE("Construction rejects every kind of invalid component", "[camera][error]") {
    // -0.0f compares equal to 0, so it is not > 0; -inf and NaN on each axis.
    for (const Vec2 bad : {Vec2{-0.0f, 10.0f}, Vec2{10.0f, -1.0f}, Vec2{-kInf, 10.0f},
                           Vec2{10.0f, kInf}, Vec2{kNaN, 10.0f}, Vec2{kNaN, kNaN}}) {
        CAPTURE(bad.x, bad.y);
        REQUIRE_THROWS_AS(Camera(bad, {100.0f, 100.0f}), std::invalid_argument);
        REQUIRE_THROWS_AS(Camera({100.0f, 100.0f}, bad), std::invalid_argument);
    }
}

TEST_CASE("Tiny but valid sizes are accepted", "[camera]") {
    // A 1 x 1 pixel viewport (a nearly collapsed window) is still valid.
    const Camera camera({100.0f, 50.0f}, {1.0f, 1.0f});
    REQUIRE(camera.pixelsPerUnit() == 0.01f);
    requireNear(camera.worldToScreen(camera.center()), {0.5f, 0.5f}, 1e-6f);
}

TEST_CASE("The fit scale of a non-square world in a non-square viewport", "[camera]") {
    // min(600 / 300, 400 / 100) = 2: the width limits, although the viewport is wider than tall.
    const Camera camera({300.0f, 100.0f}, {600.0f, 400.0f});
    REQUIRE(camera.pixelsPerUnit() == 2.0f);
    // The world fills the width and is centered vertically: (400 - 100 * 2) / 2 = 100.
    requireNear(camera.worldToScreen({0.0f, 0.0f}), {0.0f, 100.0f});
    requireNear(camera.worldToScreen({300.0f, 100.0f}), {600.0f, 300.0f});
}

TEST_CASE("screenToWorld() gives the expected world points at the viewport corners", "[camera]") {
    Camera camera({100.0f, 100.0f}, {200.0f, 200.0f});
    camera.setViewport({50.0f, 20.0f}, {200.0f, 200.0f});
    camera.zoomAt({150.0f, 120.0f}, 2.0f); // middle of the viewport: 4 pixels per unit
    REQUIRE(camera.pixelsPerUnit() == 4.0f);

    // Half a viewport is 100 pixels, that is 25 world units on each side of the center (50, 50).
    requireNear(camera.screenToWorld({50.0f, 20.0f}), {25.0f, 25.0f});
    requireNear(camera.screenToWorld({250.0f, 220.0f}), {75.0f, 75.0f});
    requireNear(camera.screenToWorld({150.0f, 120.0f}), {50.0f, 50.0f});
}

TEST_CASE("setViewport() accepts a negative origin", "[camera]") {
    // A window dragged partly off the screen, left or above.
    Camera camera({100.0f, 100.0f}, {200.0f, 200.0f});
    camera.setViewport({-30.0f, -500.0f}, {200.0f, 200.0f});
    REQUIRE(camera.viewportOrigin() == Vec2{-30.0f, -500.0f});
    requireNear(camera.worldToScreen(camera.center()), {70.0f, -400.0f});
}

TEST_CASE("setViewport() rejects every invalid component and changes nothing", "[camera][error]") {
    Camera camera({100.0f, 100.0f}, {200.0f, 200.0f});
    camera.zoomAt({20.0f, 20.0f}, 3.0f);
    const Vec2 center = camera.center();

    REQUIRE_THROWS_AS(camera.setViewport({0.0f, kInf}, {100.0f, 100.0f}), std::invalid_argument);
    REQUIRE_THROWS_AS(camera.setViewport({-kInf, 0.0f}, {100.0f, 100.0f}), std::invalid_argument);
    REQUIRE_THROWS_AS(camera.setViewport({0.0f, 0.0f}, {kNaN, 100.0f}), std::invalid_argument);
    REQUIRE_THROWS_AS(camera.setViewport({0.0f, 0.0f}, {100.0f, -0.0f}), std::invalid_argument);
    // A valid size with an invalid origin: the size must not be applied either.
    REQUIRE_THROWS_AS(camera.setViewport({kNaN, 0.0f}, {640.0f, 480.0f}), std::invalid_argument);

    REQUIRE(camera.viewportOrigin() == Vec2{0.0f, 0.0f});
    REQUIRE(camera.viewportSize() == Vec2{200.0f, 200.0f});
    REQUIRE(camera.center() == center);
    REQUIRE(camera.zoom() == 3.0f);
    REQUIRE(camera.worldSize() == Vec2{100.0f, 100.0f});
}

TEST_CASE("fit() keeps the viewport", "[camera]") {
    Camera camera({100.0f, 100.0f}, {200.0f, 200.0f});
    camera.setViewport({10.0f, 20.0f}, {400.0f, 300.0f});
    camera.zoomAt({0.0f, 0.0f}, 8.0f);
    camera.fit();
    REQUIRE(camera.viewportOrigin() == Vec2{10.0f, 20.0f});
    REQUIRE(camera.viewportSize() == Vec2{400.0f, 300.0f});
    REQUIRE(camera.pixelsPerUnit() == 3.0f);
    requireNear(camera.worldToScreen({50.0f, 50.0f}), {210.0f, 170.0f});
}

TEST_CASE("zoomAt() with a factor of 1 changes nothing", "[camera]") {
    Camera camera({100.0f, 100.0f}, {200.0f, 200.0f});
    camera.zoomAt({37.0f, 151.0f}, 1.0f);
    REQUIRE(camera.zoom() == 1.0f);
    requireNear(camera.center(), {50.0f, 50.0f}, 1e-5f);
}

TEST_CASE("Zooming in then out at the same point restores the view", "[camera]") {
    Camera camera({100.0f, 100.0f}, {200.0f, 200.0f});
    camera.pan({13.0f, -7.0f});
    const Vec2 center = camera.center();
    const Vec2 cursor{170.0f, 30.0f};

    camera.zoomAt(cursor, 2.0f);
    camera.zoomAt(cursor, 0.5f);
    REQUIRE(camera.zoom() == 1.0f);
    requireNear(camera.center(), center, 1e-4f);
}

TEST_CASE("zoomAt() works with a cursor outside the viewport", "[camera]") {
    Camera camera({100.0f, 100.0f}, {200.0f, 200.0f});
    const Vec2 cursor{-150.0f, 900.0f};
    const Vec2 anchor = camera.screenToWorld(cursor);
    camera.zoomAt(cursor, 1.5f);
    requireNear(camera.worldToScreen(anchor), cursor, 1e-2f);
}

TEST_CASE("The zoom reaches its limits exactly", "[camera]") {
    Camera camera({100.0f, 100.0f}, {200.0f, 200.0f});
    camera.zoomAt({100.0f, 100.0f}, Camera::kMaxZoom); // 1 * 64: exactly the max, not clamped
    REQUIRE(camera.zoom() == Camera::kMaxZoom);
    camera.fit();
    camera.zoomAt({100.0f, 100.0f}, Camera::kMinZoom); // 1 * 0.25: exactly the min
    REQUIRE(camera.zoom() == Camera::kMinZoom);
}

TEST_CASE("Clamping at the minimum zoom keeps the cursor point in place", "[camera]") {
    Camera camera({100.0f, 100.0f}, {200.0f, 200.0f});
    const Vec2 cursor{180.0f, 15.0f};
    const Vec2 anchor = camera.screenToWorld(cursor);
    camera.zoomAt(cursor, 0.001f);
    REQUIRE(camera.zoom() == Camera::kMinZoom);
    requireNear(camera.worldToScreen(anchor), cursor, 1e-2f);
}

TEST_CASE("Zooming further at a limit does not move the view", "[camera]") {
    Camera camera({100.0f, 100.0f}, {200.0f, 200.0f});
    const Vec2 cursor{10.0f, 190.0f};

    camera.zoomAt(cursor, 1000.0f);
    const Vec2 atMax = camera.center();
    for (int i = 0; i < 100; ++i) camera.zoomAt(cursor, 2.0f);
    REQUIRE(camera.zoom() == Camera::kMaxZoom);
    requireNear(camera.center(), atMax, 1e-4f);

    camera.zoomAt(cursor, 0.0001f);
    const Vec2 atMin = camera.center();
    for (int i = 0; i < 100; ++i) camera.zoomAt(cursor, 0.5f);
    REQUIRE(camera.zoom() == Camera::kMinZoom);
    requireNear(camera.center(), atMin, 1e-3f);
}

TEST_CASE("zoomAt() clamps extreme but valid factors", "[camera]") {
    Camera camera({100.0f, 100.0f}, {200.0f, 200.0f});
    // zoom * FLT_MAX overflows to +inf before the clamp: the result must still be kMaxZoom.
    camera.zoomAt({100.0f, 100.0f}, std::numeric_limits<float>::max());
    REQUIRE(camera.zoom() == Camera::kMaxZoom);
    requireNear(camera.center(), {50.0f, 50.0f});
    // The smallest positive float (a subnormal) is > 0, so it is accepted and clamped.
    camera.zoomAt({100.0f, 100.0f}, std::numeric_limits<float>::denorm_min());
    REQUIRE(camera.zoom() == Camera::kMinZoom);
    requireNear(camera.center(), {50.0f, 50.0f});
}

TEST_CASE("zoomAt() rejects -0 and -inf factors", "[camera][error]") {
    Camera camera({100.0f, 100.0f}, {200.0f, 200.0f});
    REQUIRE_THROWS_AS(camera.zoomAt({10.0f, 10.0f}, -0.0f), std::invalid_argument);
    REQUIRE_THROWS_AS(camera.zoomAt({10.0f, 10.0f}, -kInf), std::invalid_argument);
    REQUIRE(camera.zoom() == 1.0f);
    REQUIRE(camera.center() == Vec2{50.0f, 50.0f});
}

TEST_CASE("pan() of zero changes nothing", "[camera]") {
    Camera camera({100.0f, 100.0f}, {200.0f, 200.0f});
    camera.pan({0.0f, 0.0f});
    REQUIRE(camera.center() == Vec2{50.0f, 50.0f});
}

TEST_CASE("pan() moves the center less when zoomed in", "[camera]") {
    Camera camera({100.0f, 100.0f}, {200.0f, 200.0f});
    camera.zoomAt({100.0f, 100.0f}, 4.0f); // 8 pixels per unit
    camera.pan({80.0f, -40.0f});
    requireNear(camera.center(), {50.0f - 10.0f, 50.0f + 5.0f});
}

TEST_CASE("Panning back and forth returns to the same view", "[camera]") {
    Camera camera({100.0f, 100.0f}, {200.0f, 200.0f});
    camera.zoomAt({33.0f, 66.0f}, 3.0f);
    const Vec2 center = camera.center();
    camera.pan({57.0f, -12.5f});
    camera.pan({-57.0f, 12.5f});
    requireNear(camera.center(), center, 1e-4f);
}

TEST_CASE("Sizes whose ratio overflows the scale are rejected", "[camera][error]") {
    // Each size is valid alone, but pixelsPerUnit() would be infinite...
    REQUIRE_THROWS_AS(Camera({1e-30f, 1e-30f}, {1e30f, 1e30f}), std::invalid_argument);
    // ... or 0, and screenToWorld() would divide by it.
    REQUIRE_THROWS_AS(Camera({1e30f, 1e30f}, {1e-20f, 1e-20f}), std::invalid_argument);
    // Not 0 but subnormal at the minimum zoom: its inverse would be infinite.
    REQUIRE_THROWS_AS(Camera({1e30f, 1e30f}, {1e-8f, 1e-8f}), std::invalid_argument);
    // Finite at zoom 1, but infinite at the maximum zoom.
    REQUIRE_THROWS_AS(Camera({1.0f, 1.0f}, {1e37f, 1e37f}), std::invalid_argument);
}

TEST_CASE("setViewport() rejects a size that breaks the scale and changes nothing", "[camera][error]") {
    // A world of 1 x 1: 1e37 pixels per unit is finite at zoom 1, not at zoom 64.
    Camera camera({1.0f, 1.0f}, {2.0f, 2.0f});
    REQUIRE_THROWS_AS(camera.setViewport({5.0f, 5.0f}, {1e37f, 1e37f}), std::invalid_argument);
    // 1e-39 pixels per unit, and a quarter of it at the minimum zoom: subnormal.
    REQUIRE_THROWS_AS(camera.setViewport({5.0f, 5.0f}, {1e-39f, 1e-39f}), std::invalid_argument);
    REQUIRE(camera.viewportOrigin() == Vec2{0.0f, 0.0f});
    REQUIRE(camera.viewportSize() == Vec2{2.0f, 2.0f});
    REQUIRE(camera.pixelsPerUnit() == 2.0f);
}

TEST_CASE("Every zoom gives a finite scale and a finite inverse at the extreme valid ratios", "[camera]") {
    // Large but valid ratio: 1e36 pixels per unit, still finite at the maximum zoom.
    Camera big({1.0f, 1.0f}, {1e36f, 1e36f});
    big.zoomAt({0.0f, 0.0f}, 1000.0f);
    REQUIRE(std::isfinite(big.pixelsPerUnit()));
    // Small but valid ratio: still a normal float at the minimum zoom.
    Camera small({1e30f, 1e30f}, {1e-6f, 1e-6f});
    small.zoomAt({0.0f, 0.0f}, 0.001f);
    REQUIRE(small.pixelsPerUnit() >= std::numeric_limits<float>::min());
    REQUIRE(std::isfinite(1.0f / small.pixelsPerUnit()));
}
